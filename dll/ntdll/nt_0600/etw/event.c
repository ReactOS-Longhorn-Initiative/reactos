/*
 * PROJECT:     ReactOS NT Layer/System API
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Writing the events of Vista
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/* INCLUDES *******************************************************************/

#include "provider.h"

#define NDEBUG
#include <debug.h>

#define TRACE_HEADER_TYPE(Type) ((USHORT)(WMI_TRACE_IS_EVENT | (Type)))

/* FUNCTIONS ******************************************************************/

/**
 * @brief Returns where the activity of the current thread is stored.
 */
static
LPGUID
TraceGetThreadActivity(VOID)
{
#if (NTDDI_VERSION >= NTDDI_LONGHORN)
    return &NtCurrentTeb()->ActivityId;
#else
    /* Vista gave the last pointers of this array to the activity */
    return (LPGUID)&NtCurrentTeb()->Instrumentation[13 - sizeof(GUID) / sizeof(PVOID)];
#endif
}

/**
 * @brief Fills in everything but the related activity.
 */
static
VOID
TraceInitializeRequest(
    _Out_ PWMI_TRACE_EVENT_REQUEST Request,
    _In_ PCEVENT_DESCRIPTOR Descriptor,
    _In_opt_ LPCGUID ActivityId,
    _In_ ULONG DataCount,
    _In_reads_opt_(DataCount) PEVENT_DATA_DESCRIPTOR Data)
{
    RtlZeroMemory(Request, sizeof(*Request));
    Request->Header.Size = sizeof(*Request);
    Request->Header.HeaderType = TRACE_HEADER_TYPE(WMI_TRACE_HEADER_PROVIDER);
    Request->Header.EventDescriptor = *Descriptor;
    Request->Header.ActivityId = ActivityId ? *ActivityId : *TraceGetThreadActivity();
    Request->DataCount = DataCount;
    Request->Data = (ULONG_PTR)Data;
}

static
ULONG
TraceSendEvent(
    _In_opt_ HANDLE KernelHandle,
    _In_ ULONG Function,
    _In_ PWMI_TRACE_EVENT_REQUEST Request)
{
    NTSTATUS Status;

    Status = NtTraceEvent(HandleToUlong(KernelHandle),
                          Function,
                          sizeof(*Request),
                          (PEVENT_TRACE_HEADER)Request);
    return RtlNtStatusToDosError(Status);
}

/*
 * @implemented
 */
BOOLEAN
NTAPI
EtwEventProviderEnabled(
    _In_ REGHANDLE RegHandle,
    _In_ UCHAR Level,
    _In_ ULONGLONG Keyword)
{
    PTRACE_PROVIDER Provider = TraceFindProvider(RegHandle);

    return Provider && TraceIsEventEnabled(Provider, Level, Keyword);
}

/*
 * @implemented
 */
BOOLEAN
NTAPI
EtwEventEnabled(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor)
{
    if (!EventDescriptor)
        return FALSE;

    return EtwEventProviderEnabled(RegHandle, EventDescriptor->Level, EventDescriptor->Keyword);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventWriteFull(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_ USHORT EventProperty,
    _In_opt_ LPCGUID ActivityId,
    _In_opt_ LPCGUID RelatedActivityId,
    _In_ ULONG UserDataCount,
    _In_reads_opt_(UserDataCount) PEVENT_DATA_DESCRIPTOR UserData)
{
    WMI_TRACE_EVENT_REQUEST Request;
    PTRACE_PROVIDER Provider;

    if (!EventDescriptor)
        return ERROR_INVALID_PARAMETER;

    Provider = TraceFindProvider(RegHandle);
    if (!Provider)
        return ERROR_INVALID_HANDLE;

    if (!TraceIsEventEnabled(Provider, EventDescriptor->Level, EventDescriptor->Keyword))
        return ERROR_SUCCESS;

    TraceInitializeRequest(&Request, EventDescriptor, ActivityId, UserDataCount, UserData);
    Request.Header.EventProperty = EventProperty;
    if (RelatedActivityId)
    {
        Request.HasRelatedActivityId = TRUE;
        Request.RelatedActivityId = *RelatedActivityId;
    }

    return TraceSendEvent(Provider->KernelHandle, WMI_TRACE_WRITE_PROVIDER_EVENT, &Request);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventWrite(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_ ULONG UserDataCount,
    _In_reads_opt_(UserDataCount) PEVENT_DATA_DESCRIPTOR UserData)
{
    return EtwEventWriteFull(RegHandle,
                             EventDescriptor,
                             0,
                             NULL,
                             NULL,
                             UserDataCount,
                             UserData);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventWriteTransfer(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_opt_ LPCGUID ActivityId,
    _In_ LPCGUID RelatedActivityId,
    _In_ ULONG UserDataCount,
    _In_reads_opt_(UserDataCount) PEVENT_DATA_DESCRIPTOR UserData)
{
    if (!RelatedActivityId)
        return ERROR_INVALID_PARAMETER;

    return EtwEventWriteFull(RegHandle,
                             EventDescriptor,
                             0,
                             ActivityId,
                             RelatedActivityId,
                             UserDataCount,
                             UserData);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventWriteString(
    _In_ REGHANDLE RegHandle,
    _In_ UCHAR Level,
    _In_ ULONGLONG Keyword,
    _In_ PCWSTR String)
{
    EVENT_DESCRIPTOR Descriptor = { 0 };
    WMI_TRACE_EVENT_REQUEST Request;
    EVENT_DATA_DESCRIPTOR Data;
    PTRACE_PROVIDER Provider;

    Provider = TraceFindProvider(RegHandle);
    if (!Provider)
        return ERROR_INVALID_HANDLE;

    if (!String)
        return ERROR_INVALID_PARAMETER;

    if (!TraceIsEventEnabled(Provider, Level, Keyword))
        return ERROR_SUCCESS;

    Descriptor.Level = Level;
    Descriptor.Keyword = Keyword;
    EventDataDescCreate(&Data, String, (ULONG)(wcslen(String) + 1) * sizeof(*String));

    TraceInitializeRequest(&Request, &Descriptor, NULL, 1, &Data);
    Request.Header.Flags = EVENT_HEADER_FLAG_STRING_ONLY;
    return TraceSendEvent(Provider->KernelHandle, WMI_TRACE_WRITE_PROVIDER_EVENT, &Request);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwWriteUMSecurityEvent(
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_ USHORT EventProperty,
    _In_ ULONG UserDataCount,
    _In_reads_opt_(UserDataCount) PEVENT_DATA_DESCRIPTOR UserData)
{
    WMI_TRACE_EVENT_REQUEST Request;

    if (!EventDescriptor)
        return ERROR_INVALID_PARAMETER;

    TraceInitializeRequest(&Request, EventDescriptor, NULL, UserDataCount, UserData);
    Request.Header.EventProperty = EventProperty;
    return TraceSendEvent(NULL, WMI_TRACE_WRITE_SECURITY_EVENT, &Request);
}

/* ACTIVITIES *****************************************************************/

static
ULONG
TraceCreateActivity(
    _Out_ LPGUID ActivityId)
{
    ULONG ReturnLength;
    NTSTATUS Status;

    Status = NtTraceControl(WMI_TRACE_CREATE_ACTIVITY,
                            ActivityId,
                            sizeof(*ActivityId),
                            ActivityId,
                            sizeof(*ActivityId),
                            &ReturnLength);
    return RtlNtStatusToDosError(Status);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventActivityIdControl(
    _In_ ULONG ControlCode,
    _Inout_ LPGUID ActivityId)
{
    LPGUID ThreadActivity = TraceGetThreadActivity();
    ULONG Error = ERROR_SUCCESS;
    GUID NewActivity;

    if (!ActivityId)
        return TraceFinishCall(ERROR_INVALID_PARAMETER);

    switch (ControlCode)
    {
        case EVENT_ACTIVITY_CTRL_GET_ID:
            *ActivityId = *ThreadActivity;
            break;

        case EVENT_ACTIVITY_CTRL_SET_ID:
            *ThreadActivity = *ActivityId;
            break;

        case EVENT_ACTIVITY_CTRL_CREATE_ID:
            Error = TraceCreateActivity(ActivityId);
            break;

        case EVENT_ACTIVITY_CTRL_GET_SET_ID:
            NewActivity = *ActivityId;
            *ActivityId = *ThreadActivity;
            *ThreadActivity = NewActivity;
            break;

        case EVENT_ACTIVITY_CTRL_CREATE_SET_ID:
            RtlZeroMemory(&NewActivity, sizeof(NewActivity));
            Error = TraceCreateActivity(&NewActivity);
            if (Error == ERROR_SUCCESS)
            {
                *ActivityId = *ThreadActivity;
                *ThreadActivity = NewActivity;
            }
            break;

        default:
            Error = ERROR_INVALID_PARAMETER;
            break;
    }

    return TraceFinishCall(Error);
}

/**
 * @brief Tells the diagnostic infrastructure about a scenario. Nobody cares if it listens.
 */
static
VOID
TraceSwitchScenario(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_ LPCGUID ActivityId,
    _In_ ULONG Type)
{
    WMI_TRACE_SCENARIO_REQUEST Request = { 0 };
    PTRACE_PROVIDER Provider;
    ULONG ReturnLength;

    Provider = TraceFindProvider(RegHandle);
    if (!Provider)
        return;

    Request.Handle = HandleToUlong(Provider->KernelHandle);
    Request.Event = *EventDescriptor;
    Request.ActivityId = *ActivityId;
    Request.Type = Type;
    NtTraceControl(WMI_TRACE_SWITCH_SCENARIO, &Request, sizeof(Request), NULL, 0, &ReturnLength);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventWriteStartScenario(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_ ULONG UserDataCount,
    _In_reads_opt_(UserDataCount) PEVENT_DATA_DESCRIPTOR UserData)
{
    LPGUID ActivityId = TraceGetThreadActivity();
    GUID NullGuid = { 0 };
    GUID NewActivity = { 0 };
    ULONG Error;

    if (!EventDescriptor)
        return ERROR_INVALID_PARAMETER;

    if (!EtwEventEnabled(RegHandle, EventDescriptor))
        return ERROR_INVALID_HANDLE;

    if (IsEqualGUID(ActivityId, &NullGuid))
    {
        Error = TraceFinishCall(TraceCreateActivity(&NewActivity));
        if (Error != ERROR_SUCCESS)
            return Error;

        *ActivityId = NewActivity;
    }

    Error = EtwEventWrite(RegHandle, EventDescriptor, UserDataCount, UserData);
    TraceSwitchScenario(RegHandle, EventDescriptor, ActivityId, WMI_TRACE_SCENARIO_START);
    return Error;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEventWriteEndScenario(
    _In_ REGHANDLE RegHandle,
    _In_ PCEVENT_DESCRIPTOR EventDescriptor,
    _In_ ULONG UserDataCount,
    _In_reads_opt_(UserDataCount) PEVENT_DATA_DESCRIPTOR UserData)
{
    if (!EventDescriptor)
        return ERROR_INVALID_PARAMETER;

    if (!EtwEventEnabled(RegHandle, EventDescriptor))
        return ERROR_INVALID_HANDLE;

    TraceSwitchScenario(RegHandle,
                        EventDescriptor,
                        TraceGetThreadActivity(),
                        WMI_TRACE_SCENARIO_END);
    return EtwEventWrite(RegHandle, EventDescriptor, UserDataCount, UserData);
}

/* HELPERS ********************************************************************/

/*
 * @implemented
 */
ULONG
NTAPI
EtwLogTraceEvent(
    _In_ TRACEHANDLE SessionHandle,
    _Inout_ PEVENT_TRACE_HEADER EventTrace)
{
    USHORT OldTypeFlags;
    ULONG OldFlags;
    NTSTATUS Status;

    if (!EventTrace || (EventTrace->Size < sizeof(*EventTrace)))
        return ERROR_INVALID_PARAMETER;

    OldTypeFlags = EventTrace->FieldTypeFlags;
    OldFlags = EventTrace->Flags;
    EventTrace->FieldTypeFlags = TRACE_HEADER_TYPE(WMI_TRACE_HEADER_FULL);
    EventTrace->Flags |= WNODE_FLAG_TRACED_GUID;

    Status = NtTraceEvent((USHORT)SessionHandle,
                          WMI_TRACE_WRITE_EVENT,
                          sizeof(*EventTrace),
                          EventTrace);

    EventTrace->FieldTypeFlags = OldTypeFlags;
    EventTrace->Flags = OldFlags;
    return RtlNtStatusToDosError(Status);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwSetMark(
    _In_ TRACEHANDLE SessionHandle,
    _In_reads_bytes_(Size) PWMI_TRACE_MARK Mark,
    _In_ ULONG Size)
{
    NTSTATUS Status;

    Status = NtTraceEvent((ULONG)SessionHandle,
                          WMI_TRACE_WRITE_MARK,
                          Size,
                          (PEVENT_TRACE_HEADER)Mark);
    return RtlNtStatusToDosError(Status);
}

/*
 * @implemented
 */
HANDLE
NTAPI
EtwpCreateEtwThread(
    _In_ PTHREAD_START_ROUTINE StartAddress,
    _In_opt_ PVOID Parameter)
{
    HANDLE ThreadHandle;
    NTSTATUS Status;

    Status = RtlCreateUserThread(NtCurrentProcess(),
                                 NULL,
                                 TRUE,
                                 0,
                                 0,
                                 0,
                                 StartAddress,
                                 Parameter,
                                 &ThreadHandle,
                                 NULL);
    if (!NT_SUCCESS(Status))
    {
        RtlSetLastWin32Error(RtlNtStatusToDosError(Status));
        return NULL;
    }

    NtResumeThread(ThreadHandle, NULL);
    return ThreadHandle;
}

/**
 * @brief Returns the speed of a processor in MHz.
 *
 * @implemented
 */
NTSTATUS
NTAPI
EtwpGetCpuSpeed(
    _In_ PULONG ProcessorNumber,
    _Out_ PULONG Speed)
{
    UCHAR Buffer[FIELD_OFFSET(KEY_VALUE_PARTIAL_INFORMATION, Data) + sizeof(ULONG)];
    PKEY_VALUE_PARTIAL_INFORMATION Value = (PKEY_VALUE_PARTIAL_INFORMATION)Buffer;
    UNICODE_STRING ValueName = RTL_CONSTANT_STRING(L"~MHz");
    OBJECT_ATTRIBUTES ObjectAttributes;
    UNICODE_STRING KeyName;
    WCHAR KeyPath[80];
    ULONG ResultLength;
    NTSTATUS Status;
    HANDLE Key;

    *Speed = 0;

    _snwprintf(KeyPath,
               RTL_NUMBER_OF(KeyPath),
               L"\\Registry\\Machine\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\%lu",
               *ProcessorNumber);
    RtlInitUnicodeString(&KeyName, KeyPath);
    InitializeObjectAttributes(&ObjectAttributes, &KeyName, OBJ_CASE_INSENSITIVE, NULL, NULL);

    Status = NtOpenKey(&Key, KEY_READ, &ObjectAttributes);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = NtQueryValueKey(Key,
                             &ValueName,
                             KeyValuePartialInformation,
                             Value,
                             sizeof(Buffer),
                             &ResultLength);
    if (NT_SUCCESS(Status))
        *Speed = *(PULONG)Value->Data;

    NtClose(Key);
    return Status;
}
