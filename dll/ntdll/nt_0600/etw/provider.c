/*
 * PROJECT:     ReactOS NT Layer/System API
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Registration of the event providers of Vista
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/* INCLUDES *******************************************************************/

#include "provider.h"

#define NDEBUG
#include <debug.h>

/* GLOBALS ********************************************************************/

/* What the callback of EtwEventRegister needs */
typedef struct _TRACE_EVENT_CALLBACK
{
    PENABLECALLBACK Routine;
    PVOID Context;
} TRACE_EVENT_CALLBACK, *PTRACE_EVENT_CALLBACK;

RTL_CRITICAL_SECTION TraceProviderLock = { NULL, -1, 0, 0, 0, 0 };

/* Entries are never freed, so events can be written without the lock */
PTRACE_PROVIDER TraceProviders[TRACE_MAX_PROVIDERS];

/* FUNCTIONS ******************************************************************/

/**
 * @brief Sets the last error, unless there is none, and returns it.
 */
ULONG
NTAPI
TraceFinishCall(
    _In_ ULONG Error)
{
    if (Error != ERROR_SUCCESS)
        RtlSetLastWin32Error(Error);

    return Error;
}

/**
 * @brief Finds the provider of a handle. The lower half of a handle is the index plus one.
 */
PTRACE_PROVIDER
NTAPI
TraceFindProvider(
    _In_ REGHANDLE RegHandle)
{
    ULONG Index = (ULONG)RegHandle - 1;
    ULONG Generation = (ULONG)(RegHandle >> 32);
    PTRACE_PROVIDER Provider;

    if ((Index >= TRACE_MAX_PROVIDERS) || !Generation)
        return NULL;

    Provider = TraceProviders[Index];
    if (Provider && (Provider->Generation == Generation))
        return Provider;

    return NULL;
}

/**
 * @brief Takes the first entry that is not in use.
 */
static
PTRACE_PROVIDER
TraceAllocateProvider(
    _Out_ PULONG Index)
{
    PTRACE_PROVIDER Provider;
    ULONG i;

    for (i = 0; i < TRACE_MAX_PROVIDERS; i++)
    {
        Provider = TraceProviders[i];
        if (!Provider)
        {
            Provider = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*Provider));
            TraceProviders[i] = Provider;
        }
        else if (Provider->Generation)
        {
            continue;
        }

        *Index = i;
        return Provider;
    }

    return NULL;
}

/**
 * @brief Tells if a session wants an event with this level and keyword.
 */
BOOLEAN
NTAPI
TraceIsEventEnabled(
    _In_ PTRACE_PROVIDER Provider,
    _In_ UCHAR Level,
    _In_ ULONGLONG Keyword)
{
    const TRACE_ENABLE_INFO *Settings = &Provider->Settings;

    if (!Settings->IsEnabled)
        return FALSE;

    if (Settings->Level && (Level > Settings->Level))
        return FALSE;

    if (!Keyword)
        return TRUE;

    return (Keyword & Settings->MatchAnyKeyword) &&
           !(~Keyword & Settings->MatchAllKeyword);
}

/**
 * @brief Stores what the sessions want from a provider, and tells the provider.
 */
VOID
NTAPI
TraceApplySettings(
    _Inout_ PTRACE_PROVIDER Provider,
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ BOOLEAN AlwaysNotify)
{
    BOOLEAN IsEnabled = (Message->Settings.IsEnabled == TRUE);

    /* Sessions inside of the application don't exist yet */
    if (Message->Settings.LoggerId & WMI_TRACE_PRIVATE_SESSION)
        return;

    Provider->Settings = Message->Settings;
    Provider->Settings.IsEnabled = IsEnabled;

    if (!IsEnabled && !AlwaysNotify)
        return;

    _SEH2_TRY
    {
        Provider->Callback(&Message->Header, Provider->Context);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        DPRINT1("The callback of a provider failed: 0x%lx\n", _SEH2_GetExceptionCode());
    }
    _SEH2_END;
}

/**
 * @brief Registers a provider in the kernel, which returns what it is set to.
 */
static
ULONG
TraceRegisterInKernel(
    _Inout_ PTRACE_PROVIDER Provider,
    _In_ ULONG Index)
{
    WMI_TRACE_ADD_PROVIDER_REQUEST Request = { { 0 } };
    ULONG ReturnLength;
    NTSTATUS Status;

    Request.Guid = Provider->Guid;
    Request.Type = Provider->Type;
    Request.ProviderIndex = Index;
    Request.ThreadRoutine = (ULONG_PTR)EtwpNotificationThread;

    Status = NtTraceControl(WMI_TRACE_ADD_PROVIDER,
                            &Request,
                            sizeof(Request),
                            &Request,
                            sizeof(Request),
                            &ReturnLength);
    if (!NT_SUCCESS(Status))
        return RtlNtStatusToDosError(Status);

    Provider->KernelHandle = UlongToHandle((ULONG)Request.Handle);
    TraceApplySettings(Provider, &Request.Current, FALSE);
    return ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwNotificationRegister(
    _In_ LPCGUID Guid,
    _In_ ULONG Type,
    _In_ PTRACE_MESSAGE_CALLBACK Callback,
    _In_opt_ PVOID Context,
    _Out_ PREGHANDLE RegHandle)
{
    PTRACE_PROVIDER Provider;
    ULONG Index, Error;

    if (!Guid || !RegHandle)
        return TraceFinishCall(ERROR_INVALID_PARAMETER);

    /* This can take the loader lock, so it has to come first */
    if (!TracePrepareMessageThread())
        return TraceFinishCall(ERROR_OUTOFMEMORY);

    RtlEnterCriticalSection(&TraceProviderLock);

    Provider = TraceAllocateProvider(&Index);
    if (!Provider)
    {
        RtlLeaveCriticalSection(&TraceProviderLock);
        return TraceFinishCall(ERROR_OUTOFMEMORY);
    }

    Provider->Guid = *Guid;
    Provider->Type = Type;
    Provider->Callback = Callback;
    Provider->Context = Context;
    Provider->KernelHandle = NULL;
    RtlZeroMemory(&Provider->Settings, sizeof(Provider->Settings));

    /* 0 is not a generation */
    if (!++Provider->LastGeneration)
        Provider->LastGeneration = 1;
    Provider->Generation = Provider->LastGeneration;

    Error = TraceRegisterInKernel(Provider, Index);
    if (Error == ERROR_SUCCESS)
    {
        *RegHandle = ((REGHANDLE)Provider->LastGeneration << 32) | (Index + 1);
    }
    else
    {
        Provider->Generation = 0;
        *RegHandle = 0;
    }

    RtlLeaveCriticalSection(&TraceProviderLock);
    return TraceFinishCall(Error);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwNotificationUnregister(
    _In_ REGHANDLE RegHandle,
    _Out_opt_ PVOID *Context)
{
    PTRACE_PROVIDER Provider;
    NTSTATUS Status;

    RtlEnterCriticalSection(&TraceProviderLock);

    Provider = TraceFindProvider(RegHandle);
    if (!Provider)
    {
        RtlLeaveCriticalSection(&TraceProviderLock);
        return TraceFinishCall(ERROR_INVALID_HANDLE);
    }

    Status = NtClose(Provider->KernelHandle);
    if (Context)
        *Context = Provider->Context;
    Provider->Generation = 0;

    RtlLeaveCriticalSection(&TraceProviderLock);
    return RtlNtStatusToDosError(Status);
}

/**
 * @brief Calls the routine of a provider that writes events. Data of a filter follows the message.
 */
static
ULONG
NTAPI
TraceCallEventProvider(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Header,
    _In_opt_ PVOID Context)
{
    PWMI_TRACE_ENABLE_MESSAGE Message = (PWMI_TRACE_ENABLE_MESSAGE)Header;
    PTRACE_EVENT_CALLBACK Callback = Context;
    PEVENT_FILTER_DESCRIPTOR UsedFilter = NULL;
    EVENT_FILTER_DESCRIPTOR Filter;

    if (!Callback->Routine)
        return ERROR_SUCCESS;

    if (Header->Size > sizeof(*Message))
    {
        Filter.Ptr = (ULONG_PTR)(Message + 1);
        Filter.Size = Header->Size - sizeof(*Message);
        Filter.Type = Message->FilterType;
        UsedFilter = &Filter;
    }

    Callback->Routine(&Header->SourceGuid,
                      Message->Settings.IsEnabled,
                      Message->Settings.Level,
                      Message->Settings.MatchAnyKeyword,
                      Message->Settings.MatchAllKeyword,
                      UsedFilter,
                      Callback->Context);
    return ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventRegister(
    _In_ LPCGUID ProviderId,
    _In_opt_ PENABLECALLBACK EnableCallback,
    _In_opt_ PVOID CallbackContext,
    _Out_ PREGHANDLE RegHandle)
{
    PTRACE_EVENT_CALLBACK Callback;
    ULONG Error;

    if (CallbackContext && !EnableCallback)
        return ERROR_INVALID_PARAMETER;

    Callback = RtlAllocateHeap(RtlGetProcessHeap(), 0, sizeof(*Callback));
    if (!Callback)
        return TraceFinishCall(ERROR_NOT_ENOUGH_MEMORY);

    Callback->Routine = EnableCallback;
    Callback->Context = CallbackContext;

    Error = EtwNotificationRegister(ProviderId,
                                    WMI_TRACE_PROVIDER_MANIFEST,
                                    TraceCallEventProvider,
                                    Callback,
                                    RegHandle);
    if (Error != ERROR_SUCCESS)
        RtlFreeHeap(RtlGetProcessHeap(), 0, Callback);

    return TraceFinishCall(Error);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventUnregister(
    _In_ REGHANDLE RegHandle)
{
    PVOID Callback = NULL;
    ULONG Error;

    Error = EtwNotificationUnregister(RegHandle, &Callback);
    if (Error == ERROR_SUCCESS)
        RtlFreeHeap(RtlGetProcessHeap(), 0, Callback);

    return TraceFinishCall(Error);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEnumerateProcessRegGuids(
    _Out_writes_bytes_opt_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnLength)
{
    ULONG MaximumCount = BufferSize / sizeof(GUID);
    ULONG Count = 0, i, j;
    LPGUID Guids = Buffer;

    if (!Buffer && BufferSize)
        return ERROR_INVALID_PARAMETER;

    RtlEnterCriticalSection(&TraceProviderLock);

    /* Entries that were in use before are listed as well */
    for (i = 0; i < TRACE_MAX_PROVIDERS; i++)
    {
        if (!TraceProviders[i])
            continue;

        for (j = 0; j < min(Count, MaximumCount); j++)
        {
            if (IsEqualGUID(&Guids[j], &TraceProviders[i]->Guid))
                break;
        }
        if (j < min(Count, MaximumCount))
            continue;

        if (Count < MaximumCount)
            Guids[Count] = TraceProviders[i]->Guid;
        Count++;
    }

    RtlLeaveCriticalSection(&TraceProviderLock);

    *ReturnLength = Count * sizeof(*Guids);
    return (Count > MaximumCount) ? ERROR_INSUFFICIENT_BUFFER : ERROR_SUCCESS;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwRegisterSecurityProvider(VOID)
{
    ULONG ReturnLength;
    NTSTATUS Status;

    Status = NtTraceControl(WMI_TRACE_SET_SECURITY_PROCESS, NULL, 0, NULL, 0, &ReturnLength);
    return TraceFinishCall(RtlNtStatusToDosError(Status));
}
