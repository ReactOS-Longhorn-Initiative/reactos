/*
 * PROJECT:     ReactOS Advapi32
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Control of the event providers of Vista
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#define WIN32_NO_STATUS
#ifndef _WMI_SOURCE_
#define _WMI_SOURCE_
#endif
#include <windef.h>
#include <winbase.h>
#include <ndk/exfuncs.h>
#include <ndk/rtlfuncs.h>
#include <wmistr.h>
#include <evntrace.h>
#include <wmitracectl.h>

/* The number of sessions that the kernel can run */
#define TRACE_MAX_SESSIONS 64

/* Both come from the library that has the list of the providers */
ULONG
NTAPI
EtwEnumerateProcessRegGuids(
    _Out_writes_bytes_opt_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnLength);

ULONG
NTAPI
EtwSendNotification(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_ ULONG ReplySize,
    _Out_writes_bytes_opt_(ReplySize) PVOID ReplyBuffer,
    _Out_ PULONG ReplyReceived,
    _Out_ PULONG ReplySizeNeeded);

static
ULONG
FinishCall(
    _In_ ULONG Error)
{
    if (Error != ERROR_SUCCESS)
        SetLastError(Error);

    return Error;
}

/*
 * @implemented
 */
ULONG
WMIAPI
EnableTraceEx(
    _In_ LPCGUID ProviderId,
    _In_opt_ LPCGUID SourceId,
    _In_ TRACEHANDLE TraceHandle,
    _In_ ULONG IsEnabled,
    _In_ UCHAR Level,
    _In_ ULONGLONG MatchAnyKeyword,
    _In_ ULONGLONG MatchAllKeyword,
    _In_ ULONG EnableProperty,
    _In_opt_ PEVENT_FILTER_DESCRIPTOR EnableFilterDesc)
{
    ULONG FilterSize = 0, ReplyReceived, ReplySize, Error;
    USHORT SessionId = (USHORT)TraceHandle;
    PWMI_TRACE_ENABLE_MESSAGE Message;

    if (SessionId == WMI_KERNEL_SESSION_HANDLE)
        SessionId = 0;

    if (!ProviderId || (IsEnabled > TRUE) || (SessionId >= TRACE_MAX_SESSIONS) ||
        !TraceHandle || (TraceHandle == INVALID_PROCESSTRACE_HANDLE))
    {
        return FinishCall(ERROR_INVALID_PARAMETER);
    }

    /* A filter only matters when the provider is turned on */
    if (EnableFilterDesc && IsEnabled)
    {
        FilterSize = EnableFilterDesc->Size;
        if (FilterSize > MAX_EVENT_FILTER_DATA_SIZE)
            return FinishCall(ERROR_INVALID_PARAMETER);
    }

    Message = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*Message) + FilterSize);
    if (!Message)
        return FinishCall(ERROR_OUTOFMEMORY);

    Message->Header.Type = WMI_TRACE_MESSAGE_ENABLE;
    Message->Header.Size = sizeof(*Message) + FilterSize;
    Message->Header.ProviderIndex = MAXULONG;
    Message->Header.TargetGuid = *ProviderId;
    if (SourceId)
        Message->Header.SourceGuid = *SourceId;

    Message->Settings.IsEnabled = IsEnabled;
    Message->Settings.Level = Level;
    Message->Settings.LoggerId = SessionId;
    Message->Settings.EnableProperty = EnableProperty;
    Message->Settings.MatchAnyKeyword = MatchAnyKeyword;
    Message->Settings.MatchAllKeyword = MatchAllKeyword;
    if (EnableFilterDesc && IsEnabled)
    {
        Message->FilterType = EnableFilterDesc->Type;
        CopyMemory(Message + 1, (PVOID)(ULONG_PTR)EnableFilterDesc->Ptr, FilterSize);
    }

    Error = EtwSendNotification(&Message->Header, 0, NULL, &ReplyReceived, &ReplySize);
    HeapFree(GetProcessHeap(), 0, Message);
    return FinishCall(Error);
}

/*
 * @implemented
 */
ULONG
WMIAPI
EnumerateTraceGuidsEx(
    _In_ TRACE_QUERY_INFO_CLASS TraceQueryInfoClass,
    _In_reads_bytes_opt_(InBufferSize) PVOID InBuffer,
    _In_ ULONG InBufferSize,
    _Out_writes_bytes_opt_(OutBufferSize) PVOID OutBuffer,
    _In_ ULONG OutBufferSize,
    _Out_ PULONG ReturnLength)
{
    ULONG Function;
    NTSTATUS Status;

    if (!ReturnLength)
        return FinishCall(ERROR_INVALID_PARAMETER);

    switch (TraceQueryInfoClass)
    {
        case TraceGuidQueryList:
            Function = WMI_TRACE_LIST_GUIDS;
            break;

        case TraceGuidQueryInfo:
            if (!InBuffer || (InBufferSize != sizeof(GUID)))
                return FinishCall(ERROR_INVALID_PARAMETER);
            Function = WMI_TRACE_DESCRIBE_GUID;
            break;

        case TraceGuidQueryProcess:
            return FinishCall(EtwEnumerateProcessRegGuids(OutBuffer, OutBufferSize, ReturnLength));

        default:
            return FinishCall(ERROR_INVALID_PARAMETER);
    }

    Status = NtTraceControl(Function,
                            InBuffer,
                            InBufferSize,
                            OutBuffer,
                            OutBufferSize,
                            ReturnLength);
    return FinishCall(RtlNtStatusToDosError(Status));
}
