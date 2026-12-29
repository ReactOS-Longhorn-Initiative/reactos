/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     NtTraceControl, the way to event tracing without the WMI device
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#define _WMIKM_
#include <evntrace.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

/* The buffer sizes that a function takes */
typedef struct _WMIP_CONTROL_SIZES
{
    ULONG Function;
    ULONG MinimumInput;
    ULONG MaximumInput;
    ULONG MinimumOutput;
    ULONG MaximumOutput;
} WMIP_CONTROL_SIZES, *PWMIP_CONTROL_SIZES;

#define WMIP_MESSAGE_SIZE sizeof(WMI_TRACE_MESSAGE_HEADER)
#define WMIP_ADD_SIZE sizeof(WMI_TRACE_ADD_PROVIDER_REQUEST)
#define WMIP_SCENARIO_SIZE sizeof(WMI_TRACE_SCENARIO_REQUEST)

static const WMIP_CONTROL_SIZES ControlSizes[] =
{
    { WMI_TRACE_CONNECT_CONSUMER, 32, 32, 32, 32 },
    { WMI_TRACE_CREATE_ACTIVITY, sizeof(GUID), sizeof(GUID), sizeof(GUID), sizeof(GUID) },
    { WMI_TRACE_SWITCH_SCENARIO, WMIP_SCENARIO_SIZE, WMIP_SCENARIO_SIZE, 0, 0 },
    { WMI_TRACE_DISCONNECT_CONSUMER, sizeof(ULONG64), sizeof(ULONG64), 0, 0 },
    { WMI_TRACE_ADD_PROVIDER, WMIP_ADD_SIZE, WMIP_ADD_SIZE, WMIP_ADD_SIZE, WMIP_ADD_SIZE },
    { WMI_TRACE_GET_MESSAGE, 0, 0, WMIP_MESSAGE_SIZE, WMI_TRACE_MAX_MESSAGE_SIZE },
    { WMI_TRACE_SEND_MESSAGE, WMIP_MESSAGE_SIZE, MAXULONG, 0, WMIP_MESSAGE_SIZE },
    { WMI_TRACE_SEND_REPLY, WMIP_MESSAGE_SIZE, MAXULONG, 0, MAXULONG },
    { WMI_TRACE_GET_REPLY, sizeof(ULONG64), sizeof(ULONG64), WMIP_MESSAGE_SIZE, MAXULONG },
    { WMI_TRACE_UPDATE_SCENARIOS, 0, 0, 0, 0 },
    { WMI_TRACE_LIST_GUIDS, 0, MAXULONG, 0, MAXULONG },
    { WMI_TRACE_DESCRIBE_GUID, sizeof(GUID), sizeof(GUID), 0, MAXULONG },
    { WMI_TRACE_LIST_GUID_SETTINGS, 0, MAXULONG, 0, MAXULONG },
    { WMI_TRACE_SET_SECURITY_PROCESS, 0, 0, 0, 0 }
};

/* The one process that may write to the security log, 0 until it says so */
static volatile LONG SecurityProcessId;

/* Activities are numbered, the rest of the GUID comes from the start time */
static volatile LONG64 ActivityCount;

/* FUNCTIONS ******************************************************************/

/**
 * @brief Tells if the current process writes the events of the security log.
 */
BOOLEAN
NTAPI
WmipIsSecurityProcess(VOID)
{
    return SecurityProcessId == HandleToLong(PsGetCurrentProcessId());
}

static
VOID
WmipCreateActivityId(
    _Out_ PGUID ActivityId)
{
    LONG64 Number = InterlockedIncrement64(&ActivityCount);

    RtlCopyMemory(ActivityId, &KeBootTime, sizeof(KeBootTime));
    RtlCopyMemory(ActivityId->Data4, &Number, sizeof(Number));
}

/**
 * @brief Handles the functions that work on sessions.
 */
static
NTSTATUS
WmipControlSessionByNumber(
    _In_ ULONG Function,
    _Inout_ PWMI_TRACE_SESSION_INFO Info,
    _In_ ULONG InputLength,
    _In_ ULONG OutputLength,
    _Out_ PULONG ReturnSize)
{
    static const ULONG IoControlCodes[] =
    {
        IOCTL_WMI_START_TRACE,
        IOCTL_WMI_STOP_TRACE,
        IOCTL_WMI_QUERY_TRACE,
        IOCTL_WMI_UPDATE_TRACE,
        IOCTL_WMI_FLUSH_TRACE
    };

    if ((InputLength < sizeof(*Info)) || (OutputLength < sizeof(*Info)))
        return STATUS_INVALID_BUFFER_SIZE;

    if ((Info->Wnode.BufferSize >= sizeof(*Info)) &&
        (Info->Wnode.Flags & WNODE_FLAG_TRACED_GUID) &&
        (Info->Wnode.BufferSize > InputLength))
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    *ReturnSize = sizeof(*Info);
    return WmipControlSession(IoControlCodes[Function - WMI_TRACE_START_SESSION], Info);
}

/**
 * @brief Lists all trace providers, with or without the session that turned them on last.
 */
static
NTSTATUS
WmipListTraceGuids(
    _Out_writes_bytes_(OutputLength) PVOID Buffer,
    _In_ ULONG OutputLength,
    _In_ BOOLEAN WithSettings,
    _Out_ PULONG ReturnSize)
{
    PTRACE_GUID_PROPERTIES Properties = Buffer;
    ULONG MaximumCount = 0, Count = 0, i;
    PWMI_GUID_LIST List = NULL;
    LPGUID Guids = Buffer;

    *ReturnSize = 0;

    /* Leave some room in case that more providers are registered in the meantime */
    for (;;)
    {
        List = ExAllocatePoolWithTag(PagedPool,
                                     FIELD_OFFSET(WMI_GUID_LIST, Entries[MaximumCount]),
                                     TAG_WMI_TRACE);
        if (!List)
            return STATUS_NO_MEMORY;

        RtlZeroMemory(List, FIELD_OFFSET(WMI_GUID_LIST, Entries[MaximumCount]));
        WmipListProvidedGuids(List, MaximumCount);
        WmipListOpenGuids(List, MaximumCount);
        WmipListTraceProviders(List, MaximumCount);
        if (List->TotalCount <= MaximumCount)
            break;

        MaximumCount = List->TotalCount + 16;
        ExFreePoolWithTag(List, TAG_WMI_TRACE);
    }

    MaximumCount = OutputLength / (WithSettings ? sizeof(*Properties) : sizeof(*Guids));
    for (i = 0; i < List->ReturnedCount; i++)
    {
        if (!List->Entries[i].Trace.IsProvider || (Count++ >= MaximumCount))
            continue;

        if (!WithSettings)
        {
            *Guids++ = List->Entries[i].Guid;
            continue;
        }

        RtlZeroMemory(Properties, sizeof(*Properties));
        Properties->Guid = List->Entries[i].Guid;
        Properties->LoggerId = List->Entries[i].Trace.SessionId;
        Properties->EnableLevel = List->Entries[i].Trace.EnableLevel;
        Properties->EnableFlags = List->Entries[i].Trace.EnableFlags;
        Properties->IsEnable = !!List->Entries[i].Trace.IsEnabled;
        Properties++;
    }
    ExFreePoolWithTag(List, TAG_WMI_TRACE);

    *ReturnSize = Count * (WithSettings ? sizeof(*Properties) : sizeof(*Guids));
    return (Count > MaximumCount) ? STATUS_BUFFER_TOO_SMALL : STATUS_SUCCESS;
}

/**
 * @brief Checks a scenario. There is no diagnostic infrastructure that could handle it.
 */
static
NTSTATUS
WmipSwitchScenario(
    _In_ PWMI_TRACE_SCENARIO_REQUEST Request)
{
    PWMIP_TRACE_PROVIDER Provider;
    GUID NullGuid = { 0 };
    UCHAR SessionMask;
    PVOID Object;
    NTSTATUS Status;

    Status = WmipReferenceRegistration(UlongToHandle((ULONG)Request->Handle),
                                       ExGetPreviousMode(),
                                       &Object,
                                       &Provider,
                                       &SessionMask);
    if (!NT_SUCCESS(Status))
        return Status;

    ObDereferenceObject(Object);
    if (IsEqualGUID(&Request->ActivityId, &NullGuid))
        return STATUS_INVALID_PARAMETER;

    return STATUS_UNSUCCESSFUL;
}

static
NTSTATUS
WmipCheckControlSizes(
    _In_ ULONG Function,
    _In_ ULONG InputLength,
    _In_ ULONG OutputLength)
{
    const WMIP_CONTROL_SIZES *Sizes;
    ULONG i;

    for (i = 0; i < RTL_NUMBER_OF(ControlSizes); i++)
    {
        Sizes = &ControlSizes[i];
        if (Sizes->Function != Function)
            continue;

        if ((InputLength < Sizes->MinimumInput) || (InputLength > Sizes->MaximumInput) ||
            (OutputLength < Sizes->MinimumOutput) || (OutputLength > Sizes->MaximumOutput))
        {
            return STATUS_INVALID_PARAMETER;
        }
        return STATUS_SUCCESS;
    }

    return STATUS_INVALID_DEVICE_REQUEST;
}

/**
 * @brief Runs a function on the captured buffer, which holds the input as well as the output.
 */
static
NTSTATUS
WmipControlTrace(
    _In_ ULONG Function,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _In_ ULONG OutputLength,
    _Out_ PULONG ReturnSize)
{
    PWMI_TRACE_MESSAGE_HEADER Message = Buffer;
    NTSTATUS Status;
    GUID Guid;

    *ReturnSize = 0;
    if ((Function >= WMI_TRACE_START_SESSION) && (Function <= WMI_TRACE_FLUSH_SESSION))
    {
        return WmipControlSessionByNumber(Function,
                                          Buffer,
                                          InputLength,
                                          OutputLength,
                                          ReturnSize);
    }

    Status = WmipCheckControlSizes(Function, InputLength, OutputLength);
    if (!NT_SUCCESS(Status))
        return Status;

    switch (Function)
    {
        case WMI_TRACE_CREATE_ACTIVITY:
            WmipCreateActivityId(Buffer);
            *ReturnSize = sizeof(GUID);
            return STATUS_SUCCESS;

        case WMI_TRACE_SWITCH_SCENARIO:
            return WmipSwitchScenario(Buffer);

        case WMI_TRACE_ADD_PROVIDER:
            *ReturnSize = sizeof(WMI_TRACE_ADD_PROVIDER_REQUEST);
            return WmipAddTraceProvider(Buffer);

        case WMI_TRACE_GET_MESSAGE:
            return WmipGetTraceMessage(Buffer, OutputLength, ReturnSize);

        case WMI_TRACE_SEND_MESSAGE:
            if ((Message->Size != InputLength) ||
                (OutputLength && (OutputLength != sizeof(*Message))))
            {
                return STATUS_INVALID_PARAMETER;
            }
            if (Message->Type == WMI_TRACE_MESSAGE_ENABLE)
                return WmipSwitchTraceProvider(Buffer, FALSE);

            *ReturnSize = OutputLength;
            return WmipSendTraceMessage(Message);

        case WMI_TRACE_SEND_REPLY:
            if (Message->Size != InputLength)
                return STATUS_INVALID_PARAMETER;

            return WmipSendTraceReply(Message);

        case WMI_TRACE_GET_REPLY:
            return WmipGetTraceReply(UlongToHandle(*(PULONG)Buffer),
                                     Buffer,
                                     OutputLength,
                                     ReturnSize);

        case WMI_TRACE_LIST_GUIDS:
        case WMI_TRACE_LIST_GUID_SETTINGS:
            return WmipListTraceGuids(Buffer,
                                      OutputLength,
                                      Function == WMI_TRACE_LIST_GUID_SETTINGS,
                                      ReturnSize);

        case WMI_TRACE_DESCRIBE_GUID:
            Guid = *(LPGUID)Buffer;
            return WmipDescribeTraceProvider(&Guid, Buffer, OutputLength, ReturnSize);

        case WMI_TRACE_SET_SECURITY_PROCESS:
            if (InterlockedCompareExchange(&SecurityProcessId,
                                           HandleToLong(PsGetCurrentProcessId()),
                                           0))
            {
                return STATUS_ACCESS_DENIED;
            }
            return STATUS_SUCCESS;

        default:
            /* The real time connection and the scenarios of the diagnostic infrastructure */
            return STATUS_NOT_SUPPORTED;
    }
}

/**
 * @brief Tells if the size is returned along with this status.
 */
static
BOOLEAN
WmipIsSizeReturned(
    _In_ ULONG Function,
    _In_ NTSTATUS Status)
{
    if (NT_SUCCESS(Status))
        return TRUE;

    if ((Function == WMI_TRACE_GET_REPLY) || (Function == WMI_TRACE_LIST_GUID_SETTINGS))
        return TRUE;

    return (Status == STATUS_BUFFER_TOO_SMALL) &&
           ((Function == WMI_TRACE_GET_MESSAGE) ||
            (Function == WMI_TRACE_LIST_GUIDS) ||
            (Function == WMI_TRACE_DESCRIBE_GUID));
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
NtTraceControl(
    _In_ ULONG FunctionCode,
    _In_reads_bytes_opt_(InBufferLen) PVOID InBuffer,
    _In_ ULONG InBufferLen,
    _Out_writes_bytes_opt_(OutBufferLen) PVOID OutBuffer,
    _In_ ULONG OutBufferLen,
    _Out_ PULONG ReturnLength)
{
    KPROCESSOR_MODE PreviousMode = ExGetPreviousMode();
    ULONG BufferSize, ReturnSize = 0;
    NTSTATUS Status = STATUS_SUCCESS;
    PVOID Buffer = NULL;

    PAGED_CODE();

    if (!InBuffer)
        InBufferLen = 0;
    if (!OutBuffer)
        OutBufferLen = 0;

    if (PreviousMode != KernelMode)
    {
        _SEH2_TRY
        {
            ProbeForRead(InBuffer, InBufferLen, sizeof(UCHAR));
            ProbeForWrite(OutBuffer, OutBufferLen, sizeof(UCHAR));
            if (ReturnLength)
                ProbeForWriteUlong(ReturnLength);
        }
        _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
        {
            _SEH2_YIELD(return _SEH2_GetExceptionCode());
        }
        _SEH2_END;
    }

    if (!ReturnLength)
        return STATUS_INVALID_PARAMETER;

    BufferSize = max(InBufferLen, OutBufferLen);
    if (BufferSize)
    {
        Buffer = ExAllocatePoolWithQuotaTag(PagedPool | POOL_QUOTA_FAIL_INSTEAD_OF_RAISE,
                                            BufferSize,
                                            TAG_WMI_TRACE);
        if (!Buffer)
            return STATUS_NO_MEMORY;

        /* Nothing of an old allocation may get out */
        RtlZeroMemory((PUCHAR)Buffer + InBufferLen, BufferSize - InBufferLen);

        _SEH2_TRY
        {
            RtlCopyMemory(Buffer, InBuffer, InBufferLen);
        }
        _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
        {
            Status = _SEH2_GetExceptionCode();
        }
        _SEH2_END;
    }

    if (NT_SUCCESS(Status))
    {
        Status = WmipControlTrace(FunctionCode, Buffer, InBufferLen, OutBufferLen, &ReturnSize);

        _SEH2_TRY
        {
            if (NT_SUCCESS(Status) && ReturnSize)
                RtlCopyMemory(OutBuffer, Buffer, ReturnSize);
            if (WmipIsSizeReturned(FunctionCode, Status))
                *ReturnLength = ReturnSize;
        }
        _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
        {
            Status = _SEH2_GetExceptionCode();
        }
        _SEH2_END;
    }

    if (Buffer)
        ExFreePoolWithTag(Buffer, TAG_WMI_TRACE);
    return Status;
}
