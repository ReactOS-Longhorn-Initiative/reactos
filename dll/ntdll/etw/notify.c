/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Gives the events of WMI data blocks to applications
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "etw.h"
#include <wmium.h>

#define NDEBUG
#include <debug.h>

#define EVENT_BUFFER_SIZE 0x1000

typedef struct _EVENT_REGISTRATION
{
    LIST_ENTRY ListEntry;
    GUID Guid;
    NOTIFICATIONCALLBACK Callback;
    UINT_PTR Context;
    HANDLE Block;
    ULONG Flags;
    ULONG LastEvent;
    BOOLEAN IsAnsi;
} EVENT_REGISTRATION, *PEVENT_REGISTRATION;

/* The dispatch lock is held while callbacks run and is always taken first */
static RTL_CRITICAL_SECTION EventDispatchLock = { NULL, -1, 0, 0, 0, 0 };
static RTL_CRITICAL_SECTION RegistrationLock = { NULL, -1, 0, 0, 0, 0 };
static LIST_ENTRY RegistrationList = { &RegistrationList, &RegistrationList };
static HANDLE RegistrationsChanged;
static BOOLEAN IsEventThreadRunning;
static ULONG CurrentEvent;

/**
 * @brief Finishes a call, the WMI functions always set the last error.
 */
static
ULONG
TraceReturnError(
    _In_ ULONG Error)
{
    RtlSetLastWin32Error(Error);
    return Error;
}

static
NTSTATUS
TraceOpenDataBlock(
    _In_ ULONG IoControlCode,
    _In_ LPCGUID Guid,
    _Out_ PHANDLE Block)
{
    WCHAR NameBuffer[TRACE_GUID_NAME_LENGTH];
    OBJECT_ATTRIBUTES ObjectAttributes;
    WMI_OPEN_DATA_BLOCK_REQUEST Request;
    UNICODE_STRING ObjectName;
    NTSTATUS Status;

    TraceMakeGuidName(Guid, NameBuffer, &ObjectName);
    InitializeObjectAttributes(&ObjectAttributes, &ObjectName, 0, NULL, NULL);

    RtlZeroMemory(&Request, sizeof(Request));
    Request.ObjectAttributes = &ObjectAttributes;
    Request.DesiredAccess = WMIGUID_NOTIFICATION;

    Status = TraceSendRequest(IoControlCode,
                              &Request,
                              sizeof(Request),
                              &Request,
                              sizeof(Request),
                              NULL);
    if (NT_SUCCESS(Status))
        *Block = Request.Handle;

    return Status;
}

/* EVENTS *********************************************************************/

/**
 * @brief Converts a name with a leading byte count to ANSI, in place.
 */
static
NTSTATUS
TraceNameToAnsi(
    _Inout_ PUSHORT CountedName)
{
    ULONG Length = *CountedName;
    ULONG AnsiLength;
    NTSTATUS Status;
    PCHAR Ansi;

    if (!Length)
        return STATUS_SUCCESS;

    Ansi = RtlAllocateHeap(RtlGetProcessHeap(), 0, Length);
    if (!Ansi)
        return STATUS_NO_MEMORY;

    Status = RtlUnicodeToMultiByteN(Ansi, Length, &AnsiLength, (PWCH)(CountedName + 1), Length);
    if (NT_SUCCESS(Status))
    {
        RtlCopyMemory(CountedName + 1, Ansi, AnsiLength);
        *CountedName = (USHORT)AnsiLength;
    }

    RtlFreeHeap(RtlGetProcessHeap(), 0, Ansi);
    return Status;
}

/**
 * @brief Converts the instance names of an event to ANSI.
 */
static
VOID
TraceEventToAnsi(
    _Inout_ PWNODE_HEADER Wnode)
{
    static const ULONG NameFlags =
        WNODE_FLAG_SINGLE_INSTANCE | WNODE_FLAG_SINGLE_ITEM | WNODE_FLAG_METHOD_ITEM;
    PWNODE_ALL_DATA AllData = (PWNODE_ALL_DATA)Wnode;
    PULONG NameOffsets;
    ULONG NameOffset, i;

    /* Not every driver names its instances */
    if ((Wnode->Flags & WNODE_FLAG_ALL_DATA) && AllData->OffsetInstanceNameOffsets)
    {
        NameOffsets = (PULONG)((PUCHAR)Wnode + AllData->OffsetInstanceNameOffsets);
        for (i = 0; i < AllData->InstanceCount; i++)
        {
            if (!NT_SUCCESS(TraceNameToAnsi((PUSHORT)((PUCHAR)Wnode + NameOffsets[i]))))
                break;
        }
    }
    else if (!(Wnode->Flags & WNODE_FLAG_ALL_DATA) && (Wnode->Flags & NameFlags))
    {
        NameOffset = ((PWNODE_SINGLE_INSTANCE)Wnode)->OffsetInstanceName;
        if (NameOffset)
            TraceNameToAnsi((PUSHORT)((PUCHAR)Wnode + NameOffset));
    }

    Wnode->Flags |= WNODE_FLAG_ANSI_INSTANCENAMES;
}

/**
 * @brief Calls all registrations for an event that want the names in the given format.
 *
 * The list may change during a callback, so every step starts from its head.
 */
static
BOOLEAN
TraceCallRegistrations(
    _In_ PWNODE_HEADER Wnode,
    _In_ BOOLEAN IsAnsi)
{
    PEVENT_REGISTRATION Registration;
    NOTIFICATIONCALLBACK Callback;
    BOOLEAN IsOtherFormatWanted;
    PLIST_ENTRY Entry;
    UINT_PTR Context;

    do
    {
        Callback = NULL;
        Context = 0;
        IsOtherFormatWanted = FALSE;

        RtlEnterCriticalSection(&RegistrationLock);
        for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
        {
            Registration = CONTAINING_RECORD(Entry, EVENT_REGISTRATION, ListEntry);
            if ((Registration->LastEvent == CurrentEvent) ||
                !(Registration->Flags & NOTIFICATION_CALLBACK_DIRECT) ||
                !IsEqualGUID(&Registration->Guid, &Wnode->Guid))
            {
                continue;
            }

            if (Registration->IsAnsi != IsAnsi)
            {
                IsOtherFormatWanted = TRUE;
                continue;
            }

            Registration->LastEvent = CurrentEvent;
            Callback = Registration->Callback;
            Context = Registration->Context;
            break;
        }
        RtlLeaveCriticalSection(&RegistrationLock);

        if (Callback)
            Callback(Wnode, Context);
    } while (Callback);

    return IsOtherFormatWanted;
}

static
VOID
TraceDispatchNotifications(
    _Inout_ PWNODE_HEADER Wnode)
{
    ULONG NextOffset;

    RtlEnterCriticalSection(&EventDispatchLock);

    for (;;)
    {
        NextOffset = Wnode->Linkage;
        Wnode->Linkage = 0;

        RtlEnterCriticalSection(&RegistrationLock);
        CurrentEvent++;
        RtlLeaveCriticalSection(&RegistrationLock);

        if (TraceCallRegistrations(Wnode, FALSE))
        {
            TraceEventToAnsi(Wnode);
            TraceCallRegistrations(Wnode, TRUE);
        }

        if (!NextOffset)
            break;

        Wnode = (PWNODE_HEADER)((PUCHAR)Wnode + NextOffset);
    }

    RtlLeaveCriticalSection(&EventDispatchLock);
}

/* REGISTRATIONS **************************************************************/

/**
 * @brief Finds a registration for some events. All for the same events share one handle.
 */
_Requires_lock_held_(RegistrationLock)
static
PEVENT_REGISTRATION
TraceFindNotification(
    _In_ LPCGUID Guid,
    _In_opt_ NOTIFICATIONCALLBACK Callback,
    _In_ BOOLEAN IsAnyCallback,
    _Out_opt_ PULONG Count)
{
    PEVENT_REGISTRATION Registration, Found = NULL;
    PLIST_ENTRY Entry;
    ULONG Matches = 0;

    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, EVENT_REGISTRATION, ListEntry);
        if (!IsEqualGUID(&Registration->Guid, Guid))
            continue;

        Matches++;
        if (!Found && (IsAnyCallback || (Registration->Callback == Callback)))
            Found = Registration;
    }

    if (Count)
        *Count = Matches;

    return Found;
}

/**
 * @brief Allocates a request to wait for the events of all registrations.
 */
_Requires_lock_held_(RegistrationLock)
static
PWMI_DATA_BLOCK_LIST
TraceCreateWaitRequest(
    _Inout_ PULONG BufferSize,
    _Out_ PULONG InputSize)
{
    PWMI_DATA_BLOCK_LIST Request;
    PEVENT_REGISTRATION Registration;
    PLIST_ENTRY Entry;
    ULONG Count = 0;

    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
        Count++;

    *InputSize = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks) + Count * sizeof(*Request->Blocks);
    *BufferSize = max(*BufferSize, *InputSize);

    Request = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, *BufferSize);
    if (!Request)
        return NULL;

    /* The kernel ignores handles that it already got */
    for (Entry = RegistrationList.Flink; Entry != &RegistrationList; Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, EVENT_REGISTRATION, ListEntry);
        Request->Blocks[Request->HandleCount++].Handle = Registration->Block;
    }

    return Request;
}

/**
 * @brief Waits for events until the last registration is gone.
 */
static
ULONG
NTAPI
TraceNotificationThread(
    _In_ PVOID Parameter)
{
    ULONG BufferSize = EVENT_BUFFER_SIZE, InputSize;
    HANDLE WaitHandles[2] = { NULL, RegistrationsChanged };
    IO_STATUS_BLOCK IoStatus, CancelStatus;
    PWMI_DATA_BLOCK_LIST Request;
    NTSTATUS Status;
    HANDLE Device;

    /* The callbacks can do whatever an application does */
    CsrNewThread();
    NtCreateEvent(&WaitHandles[0], EVENT_ALL_ACCESS, NULL, NotificationEvent, FALSE);

    for (;;)
    {
        RtlEnterCriticalSection(&RegistrationLock);

        if (IsListEmpty(&RegistrationList) || !WaitHandles[0])
        {
            IsEventThreadRunning = FALSE;
            RtlLeaveCriticalSection(&RegistrationLock);
            break;
        }

        /* Under the lock, so nobody closes the handles before the kernel has seen them */
        NtClearEvent(RegistrationsChanged);
        Request = TraceCreateWaitRequest(&BufferSize, &InputSize);
        Status = Request ? TraceOpenDevice(&Device) : STATUS_NO_MEMORY;
        if (NT_SUCCESS(Status))
        {
            Status = NtDeviceIoControlFile(Device,
                                           WaitHandles[0],
                                           NULL,
                                           NULL,
                                           &IoStatus,
                                           IOCTL_WMI_WAIT_FOR_EVENTS,
                                           Request,
                                           InputSize,
                                           Request,
                                           BufferSize);
        }

        RtlLeaveCriticalSection(&RegistrationLock);

        if (Status == STATUS_PENDING)
        {
            Status = NtWaitForMultipleObjects(RTL_NUMBER_OF(WaitHandles),
                                              WaitHandles,
                                              WaitAny,
                                              FALSE,
                                              NULL);
            if (Status != STATUS_WAIT_0)
            {
                NtCancelIoFile(Device, &CancelStatus);
                NtWaitForSingleObject(WaitHandles[0], FALSE, NULL);
            }
            Status = IoStatus.Status;
        }

        if (NT_SUCCESS(Status))
        {
            if (((PWNODE_HEADER)Request)->Flags & WNODE_FLAG_TOO_SMALL)
                BufferSize = ((PWNODE_TOO_SMALL)Request)->SizeNeeded;
            else
                TraceDispatchNotifications((PWNODE_HEADER)Request);
        }
        else if (Status != STATUS_CANCELLED)
        {
            /* The same request would only fail again */
            NtWaitForSingleObject(RegistrationsChanged, FALSE, NULL);
        }

        if (Request)
            RtlFreeHeap(RtlGetProcessHeap(), 0, Request);
    }

    if (WaitHandles[0])
        NtClose(WaitHandles[0]);

    RtlExitUserThread(STATUS_SUCCESS);
    return 0;
}

/**
 * @brief Has the thread wait for the current registrations, starts it if necessary.
 */
_Requires_lock_held_(RegistrationLock)
static
NTSTATUS
TraceUpdateNotificationThread(VOID)
{
    NTSTATUS Status;
    HANDLE Thread;

    if (IsEventThreadRunning)
        return NtSetEvent(RegistrationsChanged, NULL);

    if (!RegistrationsChanged)
    {
        Status = NtCreateEvent(&RegistrationsChanged,
                               EVENT_ALL_ACCESS,
                               NULL,
                               NotificationEvent,
                               FALSE);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    Status = RtlCreateUserThread(NtCurrentProcess(),
                                 NULL,
                                 FALSE,
                                 0,
                                 0,
                                 0,
                                 TraceNotificationThread,
                                 NULL,
                                 &Thread,
                                 NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    NtClose(Thread);
    IsEventThreadRunning = TRUE;
    return STATUS_SUCCESS;
}

static
ULONG
TraceAddNotification(
    _In_ LPCGUID Guid,
    _In_opt_ NOTIFICATIONCALLBACK Callback,
    _In_ UINT_PTR Context,
    _In_ ULONG Flags,
    _In_ BOOLEAN IsAnsi)
{
    PEVENT_REGISTRATION Registration, Other;
    ULONG Error = ERROR_SUCCESS;
    NTSTATUS Status;
    HANDLE Block;

    Status = TraceOpenDataBlock(IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS, Guid, &Block);
    if (!NT_SUCCESS(Status))
        return RtlNtStatusToDosError(Status);

    Registration = RtlAllocateHeap(RtlGetProcessHeap(), 0, sizeof(*Registration));
    if (!Registration)
    {
        NtClose(Block);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    Registration->Guid = *Guid;
    Registration->Callback = Callback;
    Registration->Context = Context;
    Registration->Block = Block;
    Registration->Flags = Flags;
    Registration->IsAnsi = IsAnsi;

    RtlEnterCriticalSection(&RegistrationLock);

    Other = TraceFindNotification(Guid, NULL, TRUE, NULL);
    if (Other)
    {
        if (TraceFindNotification(Guid, Callback, FALSE, NULL))
            Error = ERROR_WMI_ALREADY_ENABLED;
        else
            Registration->Block = Other->Block;
    }

    if (Error == ERROR_SUCCESS)
    {
        Registration->LastEvent = CurrentEvent;
        InsertTailList(&RegistrationList, &Registration->ListEntry);

        if (!Other)
            Error = RtlNtStatusToDosError(TraceUpdateNotificationThread());
        if (Error != ERROR_SUCCESS)
            RemoveEntryList(&Registration->ListEntry);
    }

    RtlLeaveCriticalSection(&RegistrationLock);

    if (Error != ERROR_SUCCESS)
        RtlFreeHeap(RtlGetProcessHeap(), 0, Registration);
    if (Other || (Error != ERROR_SUCCESS))
        NtClose(Block);

    return Error;
}

static
ULONG
TraceRemoveNotification(
    _In_ LPCGUID Guid,
    _In_opt_ NOTIFICATIONCALLBACK Callback)
{
    PEVENT_REGISTRATION Registration;
    ULONG Count;

    RtlEnterCriticalSection(&RegistrationLock);

    /* The callback only matters if there is a choice */
    Registration = TraceFindNotification(Guid, NULL, TRUE, &Count);
    if (Count > 1)
        Registration = TraceFindNotification(Guid, Callback, FALSE, NULL);

    if (Registration)
    {
        RemoveEntryList(&Registration->ListEntry);
        if (Count == 1)
        {
            TraceUpdateNotificationThread();
            NtClose(Registration->Block);
        }
    }

    RtlLeaveCriticalSection(&RegistrationLock);

    if (!Registration)
        return ERROR_WMI_ALREADY_DISABLED;

    /* Wait for callbacks that are still running, unless this is one */
    RtlEnterCriticalSection(&EventDispatchLock);
    RtlLeaveCriticalSection(&EventDispatchLock);

    RtlFreeHeap(RtlGetProcessHeap(), 0, Registration);
    return ERROR_SUCCESS;
}

static
ULONG
TraceChangeNotification(
    _In_opt_ LPCGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags,
    _In_ BOOLEAN IsAnsi)
{
    NTSTATUS Status;
    HANDLE Block;

    if (RtlDllShutdownInProgress())
        return ERROR_PROCESS_ABORTED;

    if (!Guid)
        return ERROR_INVALID_PARAMETER;

    if (Flags == NOTIFICATION_CHECK_ACCESS)
    {
        Status = TraceOpenDataBlock(IOCTL_WMI_OPEN_DATA_BLOCK, Guid, &Block);
        if (NT_SUCCESS(Status))
            NtClose(Block);
        return RtlNtStatusToDosError(Status);
    }

    if (Flags & NOTIFICATION_TRACE_FLAG)
        return ERROR_INVALID_PARAMETER;

    if (!Enable)
        return TraceRemoveNotification(Guid, DeliveryInfo);

    if ((Flags & ~NOTIFICATION_CALLBACK_DIRECT) ||
        ((Flags & NOTIFICATION_CALLBACK_DIRECT) && !DeliveryInfo))
    {
        return ERROR_INVALID_PARAMETER;
    }

    return TraceAddNotification(Guid, DeliveryInfo, DeliveryContext, Flags, IsAnsi);
}

/**
 * @brief Waits until there are events for some data blocks and gives them to the callback.
 */
static
ULONG
TraceReceiveNotifications(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext,
    _In_ BOOLEAN IsAnsi)
{
    ULONG BufferSize = EVENT_BUFFER_SIZE, InputSize, NextOffset, i;
    PWMI_DATA_BLOCK_LIST Request;
    PWNODE_HEADER Wnode;
    NTSTATUS Status;

    if (RtlDllShutdownInProgress())
        return ERROR_PROCESS_ABORTED;

    if (!HandleCount)
        return ERROR_INVALID_PARAMETER;

    if (HandleCount > MAXLONG / sizeof(*Request->Blocks) - 1)
        return ERROR_NOT_ENOUGH_MEMORY;

    InputSize = FIELD_OFFSET(WMI_DATA_BLOCK_LIST, Blocks) + HandleCount * sizeof(*Request->Blocks);

    for (;;)
    {
        BufferSize = max(BufferSize, InputSize);
        Request = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, BufferSize);
        if (!Request)
            return ERROR_NOT_ENOUGH_MEMORY;

        Request->HandleCount = HandleCount;
        for (i = 0; i < HandleCount; i++)
            Request->Blocks[i].Handle = HandleList[i];

        Status = TraceSendRequest(IOCTL_WMI_WAIT_FOR_EVENTS,
                                  Request,
                                  InputSize,
                                  Request,
                                  BufferSize,
                                  NULL);
        Wnode = (PWNODE_HEADER)Request;
        if (!NT_SUCCESS(Status) || !(Wnode->Flags & WNODE_FLAG_TOO_SMALL))
            break;

        BufferSize = ((PWNODE_TOO_SMALL)Wnode)->SizeNeeded;
        RtlFreeHeap(RtlGetProcessHeap(), 0, Request);
    }

    while (NT_SUCCESS(Status))
    {
        NextOffset = Wnode->Linkage;
        Wnode->Linkage = 0;

        if (IsAnsi)
            TraceEventToAnsi(Wnode);
        Callback(Wnode, DeliveryContext);

        if (!NextOffset)
            break;

        Wnode = (PWNODE_HEADER)((PUCHAR)Wnode + NextOffset);
    }

    RtlFreeHeap(RtlGetProcessHeap(), 0, Request);
    return RtlNtStatusToDosError(Status);
}

/* PUBLIC FUNCTIONS ***********************************************************/

/*
 * @implemented
 */
ULONG
NTAPI
EtwNotificationRegistrationW(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags)
{
    return TraceReturnError(TraceChangeNotification(Guid,
                                                    Enable,
                                                    DeliveryInfo,
                                                    DeliveryContext,
                                                    Flags,
                                                    FALSE));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwNotificationRegistrationA(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN Enable,
    _In_opt_ PVOID DeliveryInfo,
    _In_ ULONG_PTR DeliveryContext,
    _In_ ULONG Flags)
{
    return TraceReturnError(TraceChangeNotification(Guid,
                                                    Enable,
                                                    DeliveryInfo,
                                                    DeliveryContext,
                                                    Flags,
                                                    TRUE));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwReceiveNotificationsW(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext)
{
    return TraceReturnError(TraceReceiveNotifications(HandleCount,
                                                      HandleList,
                                                      Callback,
                                                      DeliveryContext,
                                                      FALSE));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwReceiveNotificationsA(
    _In_ ULONG HandleCount,
    _In_reads_(HandleCount) HANDLE *HandleList,
    _In_ NOTIFICATIONCALLBACK Callback,
    _In_ ULONG_PTR DeliveryContext)
{
    return TraceReturnError(TraceReceiveNotifications(HandleCount,
                                                      HandleList,
                                                      Callback,
                                                      DeliveryContext,
                                                      TRUE));
}
