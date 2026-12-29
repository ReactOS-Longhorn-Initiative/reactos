/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Registers event trace providers and tells them when a session wants their events
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "etw.h"
#include <stdio.h>

#define NDEBUG
#include <debug.h>

#define TRACE_MAX_REGISTERED_GUIDS 0x10000
#define TRACE_EVENT_BUFFER_SIZE 0x1000

/* The RegHandle of an event class, instances of it are counted here */
typedef struct _TRACE_EVENT_CLASS
{
    GUID Guid;
    HANDLE ProcessId;
    volatile LONG LastInstanceId;
} TRACE_EVENT_CLASS, *PTRACE_EVENT_CLASS;

typedef struct _TRACE_REGISTRATION
{
    LIST_ENTRY ListEntry;
    volatile LONG ReferenceCount;

    /* What the application knows it by, and what the kernel sends along */
    ULONG64 Id;
    HANDLE KernelHandle;

    /* Held while the callback runs. The callback is NULL after the application unregistered */
    RTL_CRITICAL_SECTION CallbackLock;
    WMIDPREQUEST Callback;
    PVOID Context;
    GUID Guid;

    ULONG ClassCount;
    TRACE_EVENT_CLASS Classes[ANYSIZE_ARRAY];
} TRACE_REGISTRATION, *PTRACE_REGISTRATION;

/* Protects everything below. The callback lock of a registration is never taken with it held */
static RTL_CRITICAL_SECTION RegistrationLock = { NULL, -1, 0, 0, 0, 0 };
static LIST_ENTRY RegistrationList = { &RegistrationList, &RegistrationList };
static ULONG RegistrationCount;
static ULONG64 LastRegistrationId;
static HANDLE RegistrationsChanged;
static BOOLEAN IsThreadRunning;

static
VOID
TraceDereferenceRegistration(
    _In_ PTRACE_REGISTRATION Registration)
{
    if (InterlockedDecrement(&Registration->ReferenceCount))
        return;

    RtlDeleteCriticalSection(&Registration->CallbackLock);
    RtlFreeHeap(RtlGetProcessHeap(), 0, Registration);
}

_Requires_lock_held_(RegistrationLock)
static
PTRACE_REGISTRATION
TraceFindRegistration(
    _In_ ULONG64 Id)
{
    PTRACE_REGISTRATION Registration;
    PLIST_ENTRY Entry;

    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, TRACE_REGISTRATION, ListEntry);
        if (Registration->Id == Id)
            return Registration;
    }

    return NULL;
}

/**
 * @brief Calls the control callback of a provider, with a header that has the trace handle.
 */
_Requires_lock_held_(Registration->CallbackLock)
static
VOID
TraceCallProvider(
    _In_ PTRACE_REGISTRATION Registration,
    _In_ TRACEHANDLE TraceHandle,
    _In_ BOOLEAN Enable)
{
    WMIDPREQUESTCODE Request = Enable ? WMI_ENABLE_EVENTS : WMI_DISABLE_EVENTS;
    ULONG BufferSize = sizeof(WNODE_HEADER);
    WNODE_HEADER Wnode = { 0 };

    if (!Registration->Callback)
        return;

    Wnode.BufferSize = sizeof(Wnode);
    Wnode.ProviderId = Request;
    Wnode.HistoricalContext = TraceHandle;
    Wnode.Guid = Registration->Guid;

    _SEH2_TRY
    {
        Registration->Callback(Request, Registration->Context, &BufferSize, &Wnode);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        DPRINT1("A trace callback raised exception 0x%lx\n", _SEH2_GetExceptionCode());
    }
    _SEH2_END;
}

static
VOID
TraceDispatchEvent(
    _In_ PWMI_TRACE_CONTROL_EVENT Event)
{
    PTRACE_REGISTRATION Registration;

    RtlEnterCriticalSection(&RegistrationLock);
    Registration = TraceFindRegistration(Event->Cookie);
    if (Registration)
        InterlockedIncrement(&Registration->ReferenceCount);
    RtlLeaveCriticalSection(&RegistrationLock);

    if (!Registration)
        return;

    RtlEnterCriticalSection(&Registration->CallbackLock);
    TraceCallProvider(Registration, Event->TraceHandle, Event->Enable != 0);
    RtlLeaveCriticalSection(&Registration->CallbackLock);

    TraceDereferenceRegistration(Registration);
}

static
VOID
TraceDispatchEvents(
    _In_reads_bytes_(Size) PVOID Buffer,
    _In_ ULONG Size)
{
    PWNODE_HEADER Wnode;
    ULONG Offset = 0;

    while (Size - Offset >= sizeof(*Wnode))
    {
        Wnode = (PWNODE_HEADER)((PUCHAR)Buffer + Offset);
        if ((Wnode->BufferSize >= sizeof(WMI_TRACE_CONTROL_EVENT)) &&
            (Size - Offset >= sizeof(WMI_TRACE_CONTROL_EVENT)))
        {
            TraceDispatchEvent((PWMI_TRACE_CONTROL_EVENT)Wnode);
        }

        if (!Wnode->Linkage || (Wnode->Linkage > Size - Offset))
            break;

        Offset += Wnode->Linkage;
    }
}

/**
 * @brief Makes a list with the kernel handles of all providers, or returns NULL.
 */
_Requires_lock_held_(RegistrationLock)
static
PWMI_DATA_BLOCK_LIST
TraceListKernelHandles(
    _Out_ PULONG ListSize)
{
    PTRACE_REGISTRATION Registration;
    PWMI_DATA_BLOCK_LIST List;
    PLIST_ENTRY Entry;
    ULONG Size;

    Size = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks) + RegistrationCount * sizeof(*List->Blocks);
    List = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!List)
        return NULL;

    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, TRACE_REGISTRATION, ListEntry);
        List->Blocks[List->HandleCount++].Handle = Registration->KernelHandle;
    }

    *ListSize = Size;
    return List;
}

/**
 * @brief Waits until a session turns on or off one of the providers, or until their list changes.
 */
static
NTSTATUS
TraceWaitForEvents(
    _In_ HANDLE Device,
    _In_ HANDLE WaitEvent,
    _In_reads_bytes_(ListSize) PWMI_DATA_BLOCK_LIST List,
    _In_ ULONG ListSize,
    _Inout_ PVOID *Buffer,
    _Inout_ PULONG BufferSize)
{
    HANDLE Handles[2] = { WaitEvent, RegistrationsChanged };
    IO_STATUS_BLOCK IoStatus, CancelStatus;
    PWNODE_TOO_SMALL TooSmall;
    PVOID NewBuffer;
    ULONG NewSize;
    NTSTATUS Status;

    IoStatus.Information = 0;
    Status = NtDeviceIoControlFile(Device,
                                   WaitEvent,
                                   NULL,
                                   NULL,
                                   &IoStatus,
                                   IOCTL_WMI_WAIT_FOR_EVENTS,
                                   List,
                                   ListSize,
                                   *Buffer,
                                   *BufferSize);
    if (Status == STATUS_PENDING)
    {
        Status = NtWaitForMultipleObjects(RTL_NUMBER_OF(Handles), Handles, WaitAny, FALSE, NULL);
        if (Status != STATUS_WAIT_0)
        {
            NtCancelIoFile(Device, &CancelStatus);
            NtWaitForSingleObject(WaitEvent, FALSE, NULL);
        }
        Status = IoStatus.Status;
    }

    if (!NT_SUCCESS(Status))
        return Status;

    TooSmall = *Buffer;
    if ((IoStatus.Information >= sizeof(*TooSmall)) &&
        (TooSmall->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL))
    {
        NewSize = TooSmall->SizeNeeded;
        NewBuffer = RtlAllocateHeap(RtlGetProcessHeap(), 0, NewSize);
        if (!NewBuffer)
            return STATUS_NO_MEMORY;

        RtlFreeHeap(RtlGetProcessHeap(), 0, *Buffer);
        *Buffer = NewBuffer;
        *BufferSize = NewSize;
        return STATUS_SUCCESS;
    }

    TraceDispatchEvents(*Buffer, (ULONG)IoStatus.Information);
    return STATUS_SUCCESS;
}

/**
 * @brief Runs as long as there are providers, and calls their callbacks.
 */
static
ULONG
NTAPI
TraceProviderThread(
    _In_ PVOID Parameter)
{
    ULONG BufferSize = TRACE_EVENT_BUFFER_SIZE, ListSize;
    HANDLE Device = NULL, WaitEvent = NULL;
    PWMI_DATA_BLOCK_LIST List;
    LARGE_INTEGER Delay;
    PVOID Buffer;
    NTSTATUS Status;

    Delay.QuadPart = -10 * 1000 * 100;

    Buffer = RtlAllocateHeap(RtlGetProcessHeap(), 0, BufferSize);
    Status = TraceOpenDevice(&Device);
    if (NT_SUCCESS(Status))
        Status = NtCreateEvent(&WaitEvent, EVENT_ALL_ACCESS, NULL, NotificationEvent, FALSE);

    for (;;)
    {
        RtlEnterCriticalSection(&RegistrationLock);
        if (!RegistrationCount || !NT_SUCCESS(Status) || !Buffer)
        {
            IsThreadRunning = FALSE;
            RtlLeaveCriticalSection(&RegistrationLock);
            break;
        }
        List = TraceListKernelHandles(&ListSize);
        RtlLeaveCriticalSection(&RegistrationLock);

        /* It fails if a provider was removed while we got here, the next list is right again */
        if (!List ||
            !NT_SUCCESS(TraceWaitForEvents(Device,
                                           WaitEvent,
                                           List,
                                           ListSize,
                                           &Buffer,
                                           &BufferSize)))
        {
            NtWaitForSingleObject(RegistrationsChanged, FALSE, &Delay);
        }

        if (List)
            RtlFreeHeap(RtlGetProcessHeap(), 0, List);
    }

    if (WaitEvent)
        NtClose(WaitEvent);
    if (Buffer)
        RtlFreeHeap(RtlGetProcessHeap(), 0, Buffer);

    RtlExitUserThread(STATUS_SUCCESS);
    return 0;
}

/**
 * @brief Makes sure that the thread runs and knows about all providers.
 */
_Requires_lock_held_(RegistrationLock)
static
NTSTATUS
TraceUpdateThread(VOID)
{
    HANDLE Thread;
    NTSTATUS Status;

    if (!RegistrationsChanged)
    {
        Status = NtCreateEvent(&RegistrationsChanged,
                               EVENT_ALL_ACCESS,
                               NULL,
                               SynchronizationEvent,
                               FALSE);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    if (IsThreadRunning)
        return NtSetEvent(RegistrationsChanged, NULL);

    Status = RtlCreateUserThread(NtCurrentProcess(),
                                 NULL,
                                 FALSE,
                                 0,
                                 0,
                                 0,
                                 TraceProviderThread,
                                 NULL,
                                 &Thread,
                                 NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    IsThreadRunning = TRUE;
    NtClose(Thread);
    return STATUS_SUCCESS;
}

/**
 * @brief Registers a provider with the kernel. Returns the trace handle if it already is on.
 */
static
NTSTATUS
TraceRegisterWithKernel(
    _Inout_ PTRACE_REGISTRATION Registration,
    _Out_ PTRACEHANDLE TraceHandle)
{
    WCHAR NameBuffer[RTL_NUMBER_OF(L"\\WmiGuid\\00000000-0000-0000-0000-000000000000")];
    struct
    {
        union
        {
            WMI_ADD_PROVIDER_REQUEST Request;
            WMI_ADD_PROVIDER_RESULT Result;
        };
        WMIREGGUIDW Guid;
    } Data;
    PWMIREGINFOW RegInfo = &Data.Request.RegInfo;
    LPCGUID Guid = &Registration->Guid;
    OBJECT_ATTRIBUTES ObjectAttributes;
    UNICODE_STRING ObjectName;
    NTSTATUS Status;

    _snwprintf(NameBuffer,
               RTL_NUMBER_OF(NameBuffer),
               L"\\WmiGuid\\%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
               Guid->Data1, Guid->Data2, Guid->Data3,
               Guid->Data4[0], Guid->Data4[1], Guid->Data4[2], Guid->Data4[3],
               Guid->Data4[4], Guid->Data4[5], Guid->Data4[6], Guid->Data4[7]);
    RtlInitUnicodeString(&ObjectName, NameBuffer);
    InitializeObjectAttributes(&ObjectAttributes, &ObjectName, 0, NULL, NULL);

    RtlZeroMemory(&Data, sizeof(Data));
    Data.Request.ObjectAttributes = &ObjectAttributes;
    Data.Request.Cookie = Registration->Id;
    RegInfo->BufferSize = FIELD_OFFSET(WMIREGINFOW, WmiRegGuid) + sizeof(RegInfo->WmiRegGuid[0]);
    RegInfo->GuidCount = 1;
    RegInfo->WmiRegGuid[0].Guid = *Guid;
    RegInfo->WmiRegGuid[0].Flags = WMIREG_FLAG_TRACED_GUID | WMIREG_FLAG_TRACE_CONTROL_GUID;

    Status = TraceSendRequest(IOCTL_WMI_ADD_PROVIDER,
                              &Data,
                              sizeof(Data),
                              &Data,
                              sizeof(Data),
                              NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    Registration->KernelHandle = Data.Result.Handle;
    *TraceHandle = Data.Result.TraceHandle;
    return STATUS_SUCCESS;
}

/**
 * @brief Adds a provider that is ready to be called, and calls it if a session waits for it.
 */
static
NTSTATUS
TraceAddRegistration(
    _Inout_ PTRACE_REGISTRATION Registration,
    _Out_ PTRACEHANDLE RegistrationHandle)
{
    TRACEHANDLE TraceHandle;
    NTSTATUS Status;

    RtlEnterCriticalSection(&RegistrationLock);
    Registration->Id = ++LastRegistrationId;
    RtlLeaveCriticalSection(&RegistrationLock);

    Status = TraceRegisterWithKernel(Registration, &TraceHandle);
    if (!NT_SUCCESS(Status))
        return Status;

    /* The thread has to wait until the first call is over */
    InterlockedIncrement(&Registration->ReferenceCount);
    RtlEnterCriticalSection(&Registration->CallbackLock);

    RtlEnterCriticalSection(&RegistrationLock);
    InsertTailList(&RegistrationList, &Registration->ListEntry);
    RegistrationCount++;
    Status = TraceUpdateThread();
    if (!NT_SUCCESS(Status))
    {
        RemoveEntryList(&Registration->ListEntry);
        RegistrationCount--;
    }
    RtlLeaveCriticalSection(&RegistrationLock);

    if (NT_SUCCESS(Status))
    {
        *RegistrationHandle = Registration->Id;
        if (TraceHandle)
            TraceCallProvider(Registration, TraceHandle, TRUE);
    }
    else
    {
        NtClose(Registration->KernelHandle);
    }

    RtlLeaveCriticalSection(&Registration->CallbackLock);
    TraceDereferenceRegistration(Registration);
    return Status;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwRegisterTraceGuidsW(
    _In_ WMIDPREQUEST RequestAddress,
    _In_opt_ PVOID RequestContext,
    _In_ LPCGUID ControlGuid,
    _In_ ULONG GuidCount,
    _Inout_updates_opt_(GuidCount) PTRACE_GUID_REGISTRATION TraceGuidReg,
    _In_opt_ LPCWSTR MofImagePath,
    _In_opt_ LPCWSTR MofResourceName,
    _Out_ PTRACEHANDLE RegistrationHandle)
{
    PTRACE_REGISTRATION Registration;
    NTSTATUS Status = STATUS_SUCCESS;
    ULONG i;

    if (!RequestAddress || !RegistrationHandle || !ControlGuid ||
        (GuidCount > TRACE_MAX_REGISTERED_GUIDS))
    {
        return TraceSetError(ERROR_INVALID_PARAMETER);
    }

    Registration = RtlAllocateHeap(RtlGetProcessHeap(),
                                   HEAP_ZERO_MEMORY,
                                   FIELD_OFFSET(TRACE_REGISTRATION, Classes[GuidCount]));
    if (!Registration)
        return TraceSetError(ERROR_OUTOFMEMORY);

    Status = RtlInitializeCriticalSection(&Registration->CallbackLock);
    if (!NT_SUCCESS(Status))
    {
        RtlFreeHeap(RtlGetProcessHeap(), 0, Registration);
        return TraceSetError(RtlNtStatusToDosError(Status));
    }

    Registration->ReferenceCount = 1;
    Registration->Callback = RequestAddress;
    Registration->Context = RequestContext;
    Registration->ClassCount = GuidCount;

    _SEH2_TRY
    {
        *RegistrationHandle = 0;
        Registration->Guid = *ControlGuid;

        for (i = 0; i < GuidCount; i++)
        {
            Registration->Classes[i].Guid = *TraceGuidReg[i].Guid;
            Registration->Classes[i].ProcessId = NtCurrentTeb()->ClientId.UniqueProcess;
            TraceGuidReg[i].RegHandle = &Registration->Classes[i];
        }

        Status = TraceAddRegistration(Registration, RegistrationHandle);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    if (!NT_SUCCESS(Status))
        TraceDereferenceRegistration(Registration);

    return TraceSetError(RtlNtStatusToDosError(Status));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwRegisterTraceGuidsA(
    _In_ WMIDPREQUEST RequestAddress,
    _In_opt_ PVOID RequestContext,
    _In_ LPCGUID ControlGuid,
    _In_ ULONG GuidCount,
    _Inout_updates_opt_(GuidCount) PTRACE_GUID_REGISTRATION TraceGuidReg,
    _In_opt_ LPCSTR MofImagePath,
    _In_opt_ LPCSTR MofResourceName,
    _Out_ PTRACEHANDLE RegistrationHandle)
{
    /* Nothing uses the names of the MOF resource */
    return EtwRegisterTraceGuidsW(RequestAddress,
                                  RequestContext,
                                  ControlGuid,
                                  GuidCount,
                                  TraceGuidReg,
                                  NULL,
                                  NULL,
                                  RegistrationHandle);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwUnregisterTraceGuids(
    _In_ TRACEHANDLE RegistrationHandle)
{
    PTRACE_REGISTRATION Registration;

    RtlEnterCriticalSection(&RegistrationLock);
    Registration = TraceFindRegistration(RegistrationHandle);
    if (Registration)
    {
        RemoveEntryList(&Registration->ListEntry);
        RegistrationCount--;
        NtSetEvent(RegistrationsChanged, NULL);
    }
    RtlLeaveCriticalSection(&RegistrationLock);

    if (!Registration)
        return TraceSetError(ERROR_INVALID_HANDLE);

    NtClose(Registration->KernelHandle);

    /* The caller may unload the callback after this, so wait for it */
    RtlEnterCriticalSection(&Registration->CallbackLock);
    Registration->Callback = NULL;
    RtlLeaveCriticalSection(&Registration->CallbackLock);

    TraceDereferenceRegistration(Registration);
    return ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwCreateTraceInstanceId(
    _In_ HANDLE RegHandle,
    _Out_ PEVENT_INSTANCE_INFO InstInfo)
{
    PTRACE_EVENT_CLASS Class = RegHandle;

    if (!Class || !InstInfo)
        return TraceSetError(ERROR_INVALID_PARAMETER);

    InstInfo->RegHandle = RegHandle;
    if (Class->ProcessId != NtCurrentTeb()->ClientId.UniqueProcess)
        return TraceSetError(ERROR_INVALID_PARAMETER);

    /* 0 means that there is no instance */
    InterlockedCompareExchange(&Class->LastInstanceId, 0, -1);
    InstInfo->InstanceId = InterlockedIncrement(&Class->LastInstanceId);
    return ERROR_SUCCESS;
}

/**
 * @brief Gets a list of all GUIDs that the kernel knows, the caller frees it.
 */
static
NTSTATUS
TraceListGuids(
    _Outptr_ PWMI_GUID_LIST *GuidList)
{
    PWMI_GUID_LIST List;
    ULONG MaximumCount = 256, Size;
    NTSTATUS Status;

    for (;;)
    {
        Size = FIELD_OFFSET(WMI_GUID_LIST, Entries[MaximumCount]);
        List = RtlAllocateHeap(RtlGetProcessHeap(), 0, Size);
        if (!List)
            return STATUS_NO_MEMORY;

        Status = TraceSendRequest(IOCTL_WMI_LIST_DATA_BLOCKS, NULL, 0, List, Size, NULL);
        if (NT_SUCCESS(Status) && (List->TotalCount <= List->ReturnedCount))
        {
            *GuidList = List;
            return STATUS_SUCCESS;
        }

        if (NT_SUCCESS(Status))
            MaximumCount = List->TotalCount + 16;
        RtlFreeHeap(RtlGetProcessHeap(), 0, List);
        if (!NT_SUCCESS(Status))
            return Status;
    }
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEnumerateTraceGuids(
    _Inout_updates_(PropertyArrayCount) PTRACE_GUID_PROPERTIES *GuidPropertiesArray,
    _In_ ULONG PropertyArrayCount,
    _Out_ PULONG GuidCount)
{
    PTRACE_GUID_PROPERTIES Properties;
    PWMI_GUID_LIST List;
    ULONG Count = 0, i;
    NTSTATUS Status;

    if (!GuidPropertiesArray || !PropertyArrayCount || !GuidCount)
        return TraceSetError(ERROR_INVALID_PARAMETER);

    Status = TraceListGuids(&List);
    if (!NT_SUCCESS(Status))
        return TraceSetError(RtlNtStatusToDosError(Status));

    _SEH2_TRY
    {
        for (i = 0; i < List->ReturnedCount; i++)
        {
            if (!List->Entries[i].Trace.IsProvider)
                continue;

            if (Count < PropertyArrayCount)
            {
                Properties = GuidPropertiesArray[Count];
                Properties->Guid = List->Entries[i].Guid;
                Properties->GuidType = 0;
                Properties->LoggerId = List->Entries[i].Trace.SessionId;
                Properties->EnableLevel = List->Entries[i].Trace.EnableLevel;
                Properties->EnableFlags = List->Entries[i].Trace.EnableFlags;
                Properties->IsEnable = (List->Entries[i].Trace.IsEnabled != 0);
            }
            Count++;
        }

        *GuidCount = Count;
        if (Count > PropertyArrayCount)
            Status = STATUS_MORE_ENTRIES;
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    RtlFreeHeap(RtlGetProcessHeap(), 0, List);
    return TraceSetError(RtlNtStatusToDosError(Status));
}
