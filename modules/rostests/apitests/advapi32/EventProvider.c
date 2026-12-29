/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for the event providers and event records of Vista
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <initguid.h>
#include <wmitracectl.h>

#define SESSION_NAME L"ReactOS provider test"
#define SECOND_SESSION_NAME L"ReactOS provider test 2"
#define EVENT_TEXT L"The text of an event"
#define EVENT_MARK 0x54534554
#define FILTER_TYPE 0x80000000

/* Events need the first keyword, and one of both */
#define KEYWORD_NEEDED 0x10
#define KEYWORD_OTHER 0x20
#define KEYWORD_HIGH 0x100000000ULL

/* Any number that isn't used by Windows */
#define MESSAGE_TYPE 0x52

/* The type that marks have in the kernel session */
#define MARK_EVENT_TYPE 0x22

static const GUID ProviderGuid =
    { 0x2f8c71a4, 0x5b0e, 0x4d63, { 0x9a, 0x17, 0xe4, 0x3d, 0x06, 0xbb, 0x58, 0xc2 } };
static const GUID SourceGuid =
    { 0x2f8c71a5, 0x5b0e, 0x4d63, { 0x9a, 0x17, 0xe4, 0x3d, 0x06, 0xbb, 0x58, 0xc2 } };
static const GUID NotificationGuid =
    { 0x2f8c71a6, 0x5b0e, 0x4d63, { 0x9a, 0x17, 0xe4, 0x3d, 0x06, 0xbb, 0x58, 0xc2 } };
static const GUID UnknownGuid =
    { 0x2f8c71a7, 0x5b0e, 0x4d63, { 0x9a, 0x17, 0xe4, 0x3d, 0x06, 0xbb, 0x58, 0xc2 } };
static const GUID FirstActivity =
    { 0x2f8c71a8, 0x5b0e, 0x4d63, { 0x9a, 0x17, 0xe4, 0x3d, 0x06, 0xbb, 0x58, 0xc2 } };
static const GUID SecondActivity =
    { 0x2f8c71a9, 0x5b0e, 0x4d63, { 0x9a, 0x17, 0xe4, 0x3d, 0x06, 0xbb, 0x58, 0xc2 } };
static const GUID NullGuid;

typedef ULONG
(NTAPI *PMESSAGE_CALLBACK)(
    PWMI_TRACE_MESSAGE_HEADER Message,
    PVOID Context);

static ULONG (WINAPI *pEnableTraceEx)(LPCGUID, LPCGUID, TRACEHANDLE, ULONG, UCHAR, ULONGLONG,
                                      ULONGLONG, ULONG, PEVENT_FILTER_DESCRIPTOR);
static ULONG (WINAPI *pEnumerateTraceGuidsEx)(TRACE_QUERY_INFO_CLASS, PVOID, ULONG, PVOID, ULONG,
                                              PULONG);
static ULONG (WINAPI *pEventActivityIdControl)(ULONG, LPGUID);
static BOOLEAN (WINAPI *pEventEnabled)(REGHANDLE, PCEVENT_DESCRIPTOR);
static BOOLEAN (WINAPI *pEventProviderEnabled)(REGHANDLE, UCHAR, ULONGLONG);
static ULONG (WINAPI *pEventRegister)(LPCGUID, PENABLECALLBACK, PVOID, PREGHANDLE);
static ULONG (WINAPI *pEventUnregister)(REGHANDLE);
static ULONG (WINAPI *pEventWrite)(REGHANDLE, PCEVENT_DESCRIPTOR, ULONG, PEVENT_DATA_DESCRIPTOR);
static ULONG (WINAPI *pEventWriteEndScenario)(REGHANDLE, PCEVENT_DESCRIPTOR, ULONG,
                                              PEVENT_DATA_DESCRIPTOR);
static ULONG (WINAPI *pEventWriteStartScenario)(REGHANDLE, PCEVENT_DESCRIPTOR, ULONG,
                                                PEVENT_DATA_DESCRIPTOR);
static ULONG (WINAPI *pEventWriteString)(REGHANDLE, UCHAR, ULONGLONG, PCWSTR);
static ULONG (WINAPI *pEventWriteTransfer)(REGHANDLE, PCEVENT_DESCRIPTOR, LPCGUID, LPCGUID, ULONG,
                                           PEVENT_DATA_DESCRIPTOR);

static ULONG (NTAPI *pEtwNotificationRegister)(LPCGUID, ULONG, PMESSAGE_CALLBACK, PVOID,
                                               PREGHANDLE);
static ULONG (NTAPI *pEtwNotificationUnregister)(REGHANDLE, PVOID*);
static ULONG (NTAPI *pEtwReplyNotification)(PWMI_TRACE_MESSAGE_HEADER);
static ULONG (NTAPI *pEtwSendNotification)(PWMI_TRACE_MESSAGE_HEADER, ULONG, PVOID, PULONG,
                                           PULONG);
static ULONG (NTAPI *pEtwSetMark)(TRACEHANDLE, PWMI_TRACE_MARK, ULONG);
static NTSTATUS (NTAPI *pEtwpGetCpuSpeed)(PULONG, PULONG);
static NTSTATUS (NTAPI *pNtTraceControl)(ULONG, PVOID, ULONG, PVOID, ULONG, PULONG);

typedef struct _SESSION_PROPERTIES
{
    EVENT_TRACE_PROPERTIES Properties;
    WCHAR SessionName[128];
    WCHAR FileName[MAX_PATH];
} SESSION_PROPERTIES;

/* What the provider was told last */
typedef struct _ENABLE_STATE
{
    volatile LONG CallCount;
    GUID SourceId;
    ULONG IsEnabled;
    UCHAR Level;
    ULONGLONG MatchAnyKeyword;
    ULONGLONG MatchAllKeyword;
    ULONG FilterSize;
    ULONG FilterType;
    ULONG64 FilterData;
    DWORD ThreadId;
} ENABLE_STATE;

typedef struct _TEST_MESSAGE
{
    WMI_TRACE_MESSAGE_HEADER Header;
    ULONG Mark;
} TEST_MESSAGE;

/* What a callback does with a message */
typedef enum _MESSAGE_ACTION
{
    ActionReturn,
    ActionFail,
    ActionReply
} MESSAGE_ACTION;

typedef struct _MESSAGE_STATE
{
    volatile LONG CallCount;
    MESSAGE_ACTION Action;
    ULONG Mark;
    ULONG SourceProcessId;
    ULONG64 Handle;
} MESSAGE_STATE;

static WCHAR FilePath[MAX_PATH];
static const EVENT_DESCRIPTOR DataEvent = { 1, 2, 0, 3, 5, 6, KEYWORD_NEEDED | KEYWORD_HIGH };
static const EVENT_DESCRIPTOR TransferEvent = { 2, 0, 0, 4, 7, 0, 0 };
static ULONG DataEvents, TransferEvents, StringEvents, MarkEvents, ClassicEvents, OtherEvents;

static
BOOL
LoadFunctions(VOID)
{
    HMODULE Advapi32 = GetModuleHandleW(L"advapi32.dll");
    HMODULE Ntdll = GetModuleHandleW(L"ntdll.dll");

    /* Without the compatibility of Vista, both are in libraries of their own */
    if (!GetProcAddress(Advapi32, "EventRegister"))
    {
        Advapi32 = LoadLibraryW(L"advapi32_vista.dll");
        Ntdll = LoadLibraryW(L"ntdll_vista.dll");
    }
    if (!Advapi32 || !Ntdll)
        return FALSE;

#define LOAD_FUNCTION(Module, Name) \
    p##Name = (PVOID)GetProcAddress(Module, #Name); \
    ok(p##Name != NULL, #Name " is missing\n"); \
    if (!p##Name) \
        return FALSE

    LOAD_FUNCTION(Advapi32, EnableTraceEx);
    LOAD_FUNCTION(Advapi32, EnumerateTraceGuidsEx);
    LOAD_FUNCTION(Advapi32, EventActivityIdControl);
    LOAD_FUNCTION(Advapi32, EventEnabled);
    LOAD_FUNCTION(Advapi32, EventProviderEnabled);
    LOAD_FUNCTION(Advapi32, EventRegister);
    LOAD_FUNCTION(Advapi32, EventUnregister);
    LOAD_FUNCTION(Advapi32, EventWrite);
    LOAD_FUNCTION(Advapi32, EventWriteEndScenario);
    LOAD_FUNCTION(Advapi32, EventWriteStartScenario);
    LOAD_FUNCTION(Advapi32, EventWriteString);
    LOAD_FUNCTION(Advapi32, EventWriteTransfer);
    LOAD_FUNCTION(Ntdll, EtwNotificationRegister);
    LOAD_FUNCTION(Ntdll, EtwNotificationUnregister);
    LOAD_FUNCTION(Ntdll, EtwReplyNotification);
    LOAD_FUNCTION(Ntdll, EtwSendNotification);
    LOAD_FUNCTION(Ntdll, EtwSetMark);
    LOAD_FUNCTION(Ntdll, EtwpGetCpuSpeed);
    LOAD_FUNCTION(Ntdll, NtTraceControl);
#undef LOAD_FUNCTION

    return TRUE;
}

static
VOID
InitializeProperties(
    _Out_ SESSION_PROPERTIES *Session)
{
    ZeroMemory(Session, sizeof(*Session));
    Session->Properties.Wnode.BufferSize = sizeof(*Session);
    Session->Properties.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    Session->Properties.BufferSize = 16;
    Session->Properties.LogFileMode = EVENT_TRACE_FILE_MODE_SEQUENTIAL;
    Session->Properties.LoggerNameOffset = FIELD_OFFSET(SESSION_PROPERTIES, SessionName);
    Session->Properties.LogFileNameOffset = FIELD_OFFSET(SESSION_PROPERTIES, FileName);
}

static
TRACEHANDLE
StartTestSession(
    _In_ LPCWSTR Name,
    _In_ BOOL HasFile)
{
    SESSION_PROPERTIES Session;
    TRACEHANDLE Handle = 0;
    ULONG Error;

    InitializeProperties(&Session);
    if (HasFile)
    {
        StringCchCopyW(Session.FileName, _countof(Session.FileName), FilePath);
    }
    else
    {
        Session.Properties.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
        Session.Properties.LogFileNameOffset = 0;
    }
    if (!lstrcmpW(Name, KERNEL_LOGGER_NAMEW))
        Session.Properties.Wnode.Guid = SystemTraceControlGuid;

    Error = StartTraceW(&Handle, Name, &Session.Properties);
    ok_long(Error, ERROR_SUCCESS);
    return (Error == ERROR_SUCCESS) ? Handle : 0;
}

static
ULONG
StopTestSession(
    _In_ LPCWSTR Name)
{
    SESSION_PROPERTIES Session;

    InitializeProperties(&Session);
    return ControlTraceW(0, Name, &Session.Properties, EVENT_TRACE_CONTROL_STOP);
}

static
BOOL
WaitForCount(
    _In_ volatile LONG *Counter,
    _In_ LONG Expected)
{
    ULONG i;

    for (i = 0; (i < 200) && (*Counter < Expected); i++)
        Sleep(50);

    return *Counter == Expected;
}

static
VOID
NTAPI
EnableCallback(
    _In_ LPCGUID SourceId,
    _In_ ULONG IsEnabled,
    _In_ UCHAR Level,
    _In_ ULONGLONG MatchAnyKeyword,
    _In_ ULONGLONG MatchAllKeyword,
    _In_opt_ PEVENT_FILTER_DESCRIPTOR FilterData,
    _Inout_opt_ PVOID CallbackContext)
{
    ENABLE_STATE *State = CallbackContext;

    State->SourceId = *SourceId;
    State->IsEnabled = IsEnabled;
    State->Level = Level;
    State->MatchAnyKeyword = MatchAnyKeyword;
    State->MatchAllKeyword = MatchAllKeyword;
    State->FilterSize = FilterData ? FilterData->Size : 0;
    State->FilterType = FilterData ? FilterData->Type : 0;
    State->FilterData = 0;
    if (FilterData && (FilterData->Size == sizeof(State->FilterData)))
        CopyMemory(&State->FilterData, (PVOID)(ULONG_PTR)FilterData->Ptr, FilterData->Size);
    State->ThreadId = GetCurrentThreadId();
    InterlockedIncrement(&State->CallCount);
}

static
VOID
Test_Parameters(VOID)
{
    ENABLE_STATE State = { 0 };
    REGHANDLE RegHandle = 0, SecondHandle = 0;
    ULONG ReturnLength, Speed, Processor = 0;
    GUID Guid = UnknownGuid;
    NTSTATUS Status;

    ok_long(pEventRegister(NULL, NULL, NULL, &RegHandle), ERROR_INVALID_PARAMETER);
    ok_long(pEventRegister(&ProviderGuid, NULL, NULL, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEventRegister(&ProviderGuid, NULL, &State, &RegHandle), ERROR_INVALID_PARAMETER);
    ok_long(pEventUnregister(0), ERROR_INVALID_HANDLE);
    ok_long(pEventUnregister(~0ULL), ERROR_INVALID_HANDLE);

    /* A handle is only good until it is closed, even if its slot is used again */
    ok_long(pEventRegister(&ProviderGuid, NULL, NULL, &RegHandle), ERROR_SUCCESS);
    ok(RegHandle != 0, "Got no handle\n");
    ok_long(pEventUnregister(RegHandle), ERROR_SUCCESS);
    ok_long(pEventUnregister(RegHandle), ERROR_INVALID_HANDLE);
    ok_long(pEventRegister(&ProviderGuid, EnableCallback, &State, &SecondHandle), ERROR_SUCCESS);
    ok(RegHandle != SecondHandle, "Got the same handle again\n");
    ok_long(pEventWrite(RegHandle, &DataEvent, 0, NULL), ERROR_INVALID_HANDLE);

    /* Nobody wants the events */
    ok_long(State.CallCount, 0);
    ok_long(pEventEnabled(SecondHandle, &DataEvent), FALSE);
    ok_long(pEventProviderEnabled(SecondHandle, 0, 0), FALSE);
    ok_long(pEventWrite(SecondHandle, &DataEvent, 0, NULL), ERROR_SUCCESS);
    ok_long(pEventWrite(SecondHandle, NULL, 0, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEventWriteString(SecondHandle, 0, 0, EVENT_TEXT), ERROR_SUCCESS);
    ok_long(pEventWriteString(SecondHandle, 0, 0, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEventWriteString(0, 0, 0, NULL), ERROR_INVALID_HANDLE);
    ok_long(pEventWriteStartScenario(SecondHandle, NULL, 0, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEventWriteStartScenario(SecondHandle, &DataEvent, 0, NULL), ERROR_INVALID_HANDLE);
    ok_long(pEventWriteEndScenario(SecondHandle, &DataEvent, 0, NULL), ERROR_INVALID_HANDLE);
    ok_long(pEventUnregister(SecondHandle), ERROR_SUCCESS);

    ok_long(pEnableTraceEx(NULL, NULL, 1, TRUE, 0, 0, 0, 0, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEnableTraceEx(&Guid, NULL, 0, TRUE, 0, 0, 0, 0, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEnableTraceEx(&Guid, NULL, 1, 2, 0, 0, 0, 0, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEnableTraceEx(&Guid, NULL, 64, TRUE, 0, 0, 0, 0, NULL), ERROR_INVALID_PARAMETER);

    ok_long(pEnumerateTraceGuidsEx(TraceGuidQueryList, NULL, 0, NULL, 0, NULL),
            ERROR_INVALID_PARAMETER);
    ok_long(pEnumerateTraceGuidsEx(TraceGuidQueryInfo, NULL, 0, NULL, 0, &ReturnLength),
            ERROR_INVALID_PARAMETER);
    ok_long(pEnumerateTraceGuidsEx(TraceGuidQueryInfo, &Guid, 8, NULL, 0, &ReturnLength),
            ERROR_INVALID_PARAMETER);
    ok_long(pEnumerateTraceGuidsEx(MaxTraceSetInfoClass, NULL, 0, NULL, 0, &ReturnLength),
            ERROR_INVALID_PARAMETER);

    /* The system call */
    Status = pNtTraceControl(WMI_TRACE_CREATE_ACTIVITY, &Guid, sizeof(Guid), &Guid, 8,
                             &ReturnLength);
    ok_hex(Status, STATUS_INVALID_PARAMETER);
    Status = pNtTraceControl(WMI_TRACE_CREATE_ACTIVITY, &Guid, sizeof(Guid), &Guid, sizeof(Guid),
                             NULL);
    ok_hex(Status, STATUS_INVALID_PARAMETER);
    Status = pNtTraceControl(WMI_TRACE_CREATE_ACTIVITY, (PVOID)(ULONG_PTR)-0x1000, sizeof(Guid),
                             &Guid, sizeof(Guid), &ReturnLength);
    ok_hex(Status, STATUS_ACCESS_VIOLATION);
    Status = pNtTraceControl(0x1000, NULL, 0, NULL, 0, &ReturnLength);
    ok_hex(Status, STATUS_INVALID_DEVICE_REQUEST);

    ok_hex(pEtwpGetCpuSpeed(&Processor, &Speed), STATUS_SUCCESS);
    ok(Speed != 0, "The processor has no speed\n");
    Processor = 1000;
    ok_hex(pEtwpGetCpuSpeed(&Processor, &Speed), STATUS_OBJECT_NAME_NOT_FOUND);
    ok_long(Speed, 0);
}

static
VOID
Test_Activity(VOID)
{
    GUID Activity, Created;

    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_GET_ID, NULL), ERROR_INVALID_PARAMETER);
    ok_long(pEventActivityIdControl(0, &Activity), ERROR_INVALID_PARAMETER);
    ok_long(pEventActivityIdControl(6, &Activity), ERROR_INVALID_PARAMETER);

    Activity = FirstActivity;
    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_SET_ID, &Activity), ERROR_SUCCESS);
    ZeroMemory(&Activity, sizeof(Activity));
    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_GET_ID, &Activity), ERROR_SUCCESS);
    ok(IsEqualGUID(&Activity, &FirstActivity), "Got another activity\n");

    Activity = SecondActivity;
    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_GET_SET_ID, &Activity), ERROR_SUCCESS);
    ok(IsEqualGUID(&Activity, &FirstActivity), "Got another activity\n");

    /* A new one is only set on demand */
    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_CREATE_ID, &Created), ERROR_SUCCESS);
    ok(!IsEqualGUID(&Created, &NullGuid), "Got an empty activity\n");
    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_CREATE_SET_ID, &Activity), ERROR_SUCCESS);
    ok(IsEqualGUID(&Activity, &SecondActivity), "Got another activity\n");
    ok_long(pEventActivityIdControl(EVENT_ACTIVITY_CTRL_GET_ID, &Activity), ERROR_SUCCESS);
    ok(!IsEqualGUID(&Activity, &SecondActivity), "The activity was not set\n");
    ok(!IsEqualGUID(&Activity, &Created), "Got the same activity again\n");

    Activity = FirstActivity;
    pEventActivityIdControl(EVENT_ACTIVITY_CTRL_SET_ID, &Activity);
}

/* Checks the lists of the kernel and of this process */
static
VOID
CheckProviderLists(
    _In_ TRACEHANDLE SessionHandle)
{
    PTRACE_PROVIDER_INSTANCE_INFO Instance;
    PTRACE_ENABLE_INFO Settings;
    PTRACE_GUID_INFO Info;
    ULONG Size = 0, Error, i, Class;
    GUID Guid = ProviderGuid;
    ULONG Buffer[256];
    LPGUID Guids;
    BOOL IsFound;

    for (Class = TraceGuidQueryList; Class <= TraceGuidQueryProcess; Class++)
    {
        if (Class == TraceGuidQueryInfo)
            continue;

        Error = pEnumerateTraceGuidsEx(Class, NULL, 0, NULL, 0, &Size);
        ok_long(Error, ERROR_INSUFFICIENT_BUFFER);
        ok(Size && !(Size % sizeof(GUID)), "Got size %lu\n", Size);

        Size += 16 * sizeof(GUID);
        Guids = HeapAlloc(GetProcessHeap(), 0, Size);
        if (!Guids)
            return;

        ok_long(pEnumerateTraceGuidsEx(Class, NULL, 0, Guids, Size, &Size), ERROR_SUCCESS);
        for (IsFound = FALSE, i = 0; i < Size / sizeof(GUID); i++)
        {
            if (IsEqualGUID(&Guids[i], &ProviderGuid))
                IsFound = TRUE;
        }
        ok(IsFound, "The provider isn't in list %lu\n", Class);
        HeapFree(GetProcessHeap(), 0, Guids);
    }

    ZeroMemory(Buffer, sizeof(Buffer));
    Error = pEnumerateTraceGuidsEx(TraceGuidQueryInfo, &Guid, sizeof(Guid), Buffer, sizeof(Buffer),
                                   &Size);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    ok_long(Size, sizeof(*Info) + sizeof(*Instance) + sizeof(*Settings));
    Info = (PTRACE_GUID_INFO)Buffer;
    Instance = (PTRACE_PROVIDER_INSTANCE_INFO)(Info + 1);
    Settings = (PTRACE_ENABLE_INFO)(Instance + 1);
    ok_long(Info->InstanceCount, 1);
    ok_long(Instance->NextOffset, 0);
    ok_long(Instance->EnableCount, 1);
    ok_long(Instance->Pid, GetCurrentProcessId());
    ok_long(Instance->Flags, 0);
    ok_long(Settings->IsEnabled, TRUE);
    ok_long(Settings->Level, 4);
    ok_long(Settings->LoggerId, (USHORT)SessionHandle);
    ok_long(Settings->EnableProperty, EVENT_ENABLE_PROPERTY_SID | EVENT_ENABLE_PROPERTY_TS_ID);

    Guid = UnknownGuid;
    Error = pEnumerateTraceGuidsEx(TraceGuidQueryInfo, &Guid, sizeof(Guid), Buffer, sizeof(Buffer),
                                   &Size);
    ok_long(Error, ERROR_WMI_GUID_NOT_FOUND);
}

static
VOID
WriteTestEvents(
    _In_ REGHANDLE RegHandle)
{
    static const EVENT_DESCRIPTOR TooDetailed = { 9, 0, 0, 5, 0, 0, 0 };
    static const EVENT_DESCRIPTOR WrongKeyword = { 9, 0, 0, 1, 0, 0, KEYWORD_OTHER };
    static const ULONG Mark = EVENT_MARK;
    EVENT_DATA_DESCRIPTOR Data[2];
    EVENT_DATA_DESCRIPTOR BadData;

    ok_long(pEventEnabled(RegHandle, &DataEvent), TRUE);
    ok_long(pEventEnabled(RegHandle, NULL), FALSE);
    ok_long(pEventEnabled(RegHandle, &TooDetailed), FALSE);
    ok_long(pEventEnabled(RegHandle, &WrongKeyword), FALSE);
    ok_long(pEventProviderEnabled(RegHandle, 4, 0), TRUE);
    ok_long(pEventProviderEnabled(RegHandle, 5, 0), FALSE);
    ok_long(pEventProviderEnabled(RegHandle, 4, KEYWORD_HIGH), FALSE);

    EventDataDescCreate(&Data[0], &Mark, sizeof(Mark));
    EventDataDescCreate(&Data[1], EVENT_TEXT, sizeof(EVENT_TEXT));
    ok_long(pEventWrite(RegHandle, &DataEvent, 2, Data), ERROR_SUCCESS);
    ok_long(pEventWrite(RegHandle, &TooDetailed, 2, Data), ERROR_SUCCESS);
    ok_long(pEventWrite(RegHandle, &WrongKeyword, 2, Data), ERROR_SUCCESS);
    ok_long(pEventWriteTransfer(RegHandle, &TransferEvent, &SecondActivity, NULL, 0, NULL),
            ERROR_INVALID_PARAMETER);
    ok_long(pEventWriteTransfer(RegHandle, &TransferEvent, &SecondActivity, &FirstActivity, 0,
                                NULL),
            ERROR_SUCCESS);
    ok_long(pEventWriteString(RegHandle, 2, 0, EVENT_TEXT), ERROR_SUCCESS);

    /* A bad pointer must not leave anything in the log */
    EventDataDescCreate(&BadData, (PVOID)(ULONG_PTR)0x10, sizeof(Mark));
    ok_long(pEventWrite(RegHandle, &DataEvent, 1, &BadData), ERROR_NOACCESS);
}

/* Checks the extended data, which SID and TS_ID asked for */
static
VOID
CheckExtendedData(
    _In_ PEVENT_RECORD Record,
    _In_ BOOL HasRelated)
{
    BOOL FoundSid = FALSE, FoundSession = FALSE, FoundRelated = FALSE;
    PEVENT_HEADER_EXTENDED_DATA_ITEM Item;
    ULONG SessionId;
    PVOID Data;
    ULONG i;

    ok(Record->EventHeader.Flags & EVENT_HEADER_FLAG_EXTENDED_INFO, "There is no extra data\n");
    ok_long(Record->ExtendedDataCount, HasRelated ? 3 : 2);
    ProcessIdToSessionId(GetCurrentProcessId(), &SessionId);

    for (i = 0; i < Record->ExtendedDataCount; i++)
    {
        Item = &Record->ExtendedData[i];
        Data = (PVOID)(ULONG_PTR)Item->DataPtr;
        switch (Item->ExtType)
        {
            case EVENT_HEADER_EXT_TYPE_RELATED_ACTIVITYID:
                FoundRelated = IsEqualGUID((LPGUID)Data, &FirstActivity);
                break;

            case EVENT_HEADER_EXT_TYPE_SID:
                FoundSid = IsValidSid(Data) && (GetLengthSid(Data) == Item->DataSize);
                break;

            case EVENT_HEADER_EXT_TYPE_TS_ID:
                FoundSession = (*(PULONG)Data == SessionId);
                break;

            default:
                ok(FALSE, "Got extra data of type %u\n", Item->ExtType);
                break;
        }
    }

    ok(FoundSid, "There is no SID\n");
    ok(FoundSession, "There is no session id\n");
    ok(FoundRelated == HasRelated, "The related activity is wrong\n");
}

static
VOID
WINAPI
RecordCallback(
    PEVENT_RECORD Record)
{
    PEVENT_HEADER Header = &Record->EventHeader;
    PUCHAR Data = Record->UserData;

    ok(Record->UserContext == &DataEvents, "Got context %p\n", Record->UserContext);

    if (IsEqualGUID(&Header->ProviderId, &EventTraceGuid))
    {
        ok(Header->Flags & EVENT_HEADER_FLAG_CLASSIC_HEADER, "Got flags 0x%x\n", Header->Flags);
        ok_long(Header->EventDescriptor.Id, 0);
        return;
    }

    if ((Header->Flags & EVENT_HEADER_FLAG_CLASSIC_HEADER) &&
        (Header->EventDescriptor.Opcode == MARK_EVENT_TYPE))
    {
        ok_long(Record->UserDataLength, sizeof("mark") + sizeof(WCHAR));
        ok(!strcmp((PCSTR)Data, "mark"), "Got another text\n");
        MarkEvents++;
        return;
    }

    if (!IsEqualGUID(&Header->ProviderId, &ProviderGuid))
    {
        OtherEvents++;
        return;
    }

    ok(!(Header->Flags & EVENT_HEADER_FLAG_CLASSIC_HEADER), "Got flags 0x%x\n", Header->Flags);
    ok(Header->Flags & ((sizeof(PVOID) == 8) ? EVENT_HEADER_FLAG_64_BIT_HEADER :
                                               EVENT_HEADER_FLAG_32_BIT_HEADER),
       "Got flags 0x%x\n", Header->Flags);
    ok_long(Header->HeaderType, 0);
    ok_long(Header->ProcessId, GetCurrentProcessId());
    ok_long(Header->ThreadId, GetCurrentThreadId());

    if (Header->EventDescriptor.Id == DataEvent.Id)
    {
        ok(!memcmp(&Header->EventDescriptor, &DataEvent, sizeof(DataEvent)),
           "Got another descriptor\n");
        ok(IsEqualGUID(&Header->ActivityId, &FirstActivity), "Got another activity\n");
        ok_long(Record->UserDataLength, sizeof(ULONG) + sizeof(EVENT_TEXT));
        ok_long(*(PULONG)Data, EVENT_MARK);
        ok(!memcmp(Data + sizeof(ULONG), EVENT_TEXT, sizeof(EVENT_TEXT)), "Got another text\n");
        CheckExtendedData(Record, FALSE);
        DataEvents++;
    }
    else if (Header->EventDescriptor.Id == TransferEvent.Id)
    {
        ok(IsEqualGUID(&Header->ActivityId, &SecondActivity), "Got another activity\n");
        ok_long(Record->UserDataLength, 0);
        CheckExtendedData(Record, TRUE);
        TransferEvents++;
    }
    else
    {
        ok(Header->Flags & EVENT_HEADER_FLAG_STRING_ONLY, "Got flags 0x%x\n", Header->Flags);
        ok_long(Header->EventDescriptor.Id, 0);
        ok_long(Header->EventDescriptor.Level, 2);
        ok_long(Record->UserDataLength, sizeof(EVENT_TEXT));
        ok(!memcmp(Data, EVENT_TEXT, sizeof(EVENT_TEXT)), "Got another text\n");
        StringEvents++;
    }
}

/* Without records, the same events look like the ones of a classic provider */
static
VOID
WINAPI
ClassicCallback(
    PEVENT_TRACE Event)
{
    if (!IsEqualGUID(&Event->Header.Guid, &ProviderGuid))
        return;

    ok_long(Event->Header.ProcessId, GetCurrentProcessId());
    ok_long(Event->MofLength, Event->Header.Size - sizeof(EVENT_HEADER));
    if (Event->Header.Class.Type == DataEvent.Opcode)
    {
        ok_long(Event->Header.Class.Level, DataEvent.Level);
        ok_long(Event->Header.Class.Version, DataEvent.Version);
    }
    ClassicEvents++;
}

static
VOID
ReadTestFile(
    _In_ BOOL WantsRecords)
{
    EVENT_TRACE_LOGFILEW Logfile;
    TRACEHANDLE Handle;

    DataEvents = TransferEvents = StringEvents = MarkEvents = ClassicEvents = OtherEvents = 0;

    ZeroMemory(&Logfile, sizeof(Logfile));
    Logfile.LogFileName = FilePath;
    Logfile.Context = &DataEvents;
    if (WantsRecords)
    {
        Logfile.ProcessTraceMode = PROCESS_TRACE_MODE_EVENT_RECORD;
        Logfile.EventRecordCallback = RecordCallback;
    }
    else
    {
        Logfile.EventCallback = ClassicCallback;
    }

    Handle = OpenTraceW(&Logfile);
    ok(Handle != INVALID_PROCESSTRACE_HANDLE, "OpenTrace failed with %lu\n", GetLastError());
    if (Handle == INVALID_PROCESSTRACE_HANDLE)
        return;

    ok_long(ProcessTrace(&Handle, 1, NULL, NULL), ERROR_SUCCESS);
    ok_long(CloseTrace(Handle), ERROR_SUCCESS);
}

static
VOID
Test_Session(VOID)
{
    ENABLE_STATE State = { 0 }, LateState = { 0 };
    EVENT_FILTER_DESCRIPTOR Filter;
    REGHANDLE RegHandle = 0, LateHandle = 0;
    ULONG64 FilterData = 0x1122334455667788;
    TRACEHANDLE Session, SecondSession;
    ULONG Error;

    Session = StartTestSession(SESSION_NAME, TRUE);
    if (!Session)
        return;

    ok_long(pEventRegister(&ProviderGuid, EnableCallback, &State, &RegHandle), ERROR_SUCCESS);
    ok_long(State.CallCount, 0);

    Filter.Ptr = (ULONG_PTR)&FilterData;
    Filter.Size = MAX_EVENT_FILTER_DATA_SIZE + 1;
    Filter.Type = FILTER_TYPE;
    ok_long(pEnableTraceEx(&ProviderGuid, NULL, Session, TRUE, 4, 0, 0, 0, &Filter),
            ERROR_INVALID_PARAMETER);

    Filter.Size = sizeof(FilterData);
    Error = pEnableTraceEx(&ProviderGuid,
                           &SourceGuid,
                           Session,
                           TRUE,
                           4,
                           KEYWORD_NEEDED | KEYWORD_OTHER,
                           KEYWORD_NEEDED,
                           EVENT_ENABLE_PROPERTY_SID | EVENT_ENABLE_PROPERTY_TS_ID,
                           &Filter);
    ok_long(Error, ERROR_SUCCESS);
    ok(WaitForCount(&State.CallCount, 1), "The provider was called %ld times\n", State.CallCount);
    ok(IsEqualGUID(&State.SourceId, &SourceGuid), "Got another source\n");
    ok_long(State.IsEnabled, TRUE);
    ok_long(State.Level, 4);
    ok(State.MatchAnyKeyword == (KEYWORD_NEEDED | KEYWORD_OTHER), "Got another keyword\n");
    ok(State.MatchAllKeyword == KEYWORD_NEEDED, "Got another keyword\n");
    ok_long(State.FilterSize, sizeof(FilterData));
    ok_hex(State.FilterType, FILTER_TYPE);
    ok(State.FilterData == FilterData, "Got another filter\n");
    ok(State.ThreadId != GetCurrentThreadId(), "The callback ran in this thread\n");

    CheckProviderLists(Session);
    WriteTestEvents(RegHandle);

    /* Somebody who registers now is told right away */
    ok_long(pEventRegister(&ProviderGuid, EnableCallback, &LateState, &LateHandle), ERROR_SUCCESS);
    ok_long(LateState.CallCount, 1);
    ok_long(LateState.IsEnabled, TRUE);
    ok_long(LateState.Level, 4);
    ok_long(LateState.FilterSize, 0);
    ok_long(LateState.ThreadId, GetCurrentThreadId());
    ok_long(pEventUnregister(LateHandle), ERROR_SUCCESS);

    /* With a second session, the provider has to write everything that one of them wants */
    SecondSession = StartTestSession(SECOND_SESSION_NAME, FALSE);
    if (SecondSession)
    {
        Error = pEnableTraceEx(&ProviderGuid, NULL, SecondSession, TRUE, 5, KEYWORD_HIGH, 0, 0,
                               NULL);
        ok_long(Error, ERROR_SUCCESS);
        ok(WaitForCount(&State.CallCount, 2), "Called %ld times\n", State.CallCount);
        ok_long(State.Level, 5);
        ok(State.MatchAnyKeyword == (KEYWORD_NEEDED | KEYWORD_OTHER | KEYWORD_HIGH),
           "Got another keyword\n");
        ok(State.MatchAllKeyword == 0, "Got another keyword\n");
        ok_long(pEventProviderEnabled(RegHandle, 5, KEYWORD_HIGH), TRUE);

        /* The end of a session turns its providers off */
        ok_long(StopTestSession(SECOND_SESSION_NAME), ERROR_SUCCESS);
        ok(WaitForCount(&State.CallCount, 3), "Called %ld times\n", State.CallCount);
        ok_long(State.IsEnabled, TRUE);
        ok_long(State.Level, 4);
    }

    State.CallCount = 0;
    ok_long(pEnableTraceEx(&ProviderGuid, NULL, Session, FALSE, 0, 0, 0, 0, NULL), ERROR_SUCCESS);
    ok(WaitForCount(&State.CallCount, 1), "Called %ld times\n", State.CallCount);
    ok_long(State.IsEnabled, FALSE);
    ok_long(pEventEnabled(RegHandle, &DataEvent), FALSE);

    ok_long(pEventUnregister(RegHandle), ERROR_SUCCESS);
    ok_long(StopTestSession(SESSION_NAME), ERROR_SUCCESS);

    ReadTestFile(TRUE);
    ok_long(DataEvents, 1);
    ok_long(TransferEvents, 1);
    ok_long(StringEvents, 1);
    ok_long(OtherEvents, 0);

    ReadTestFile(FALSE);
    ok_long(ClassicEvents, 3);
    DeleteFileW(FilePath);
}

static
ULONG
NTAPI
MessageCallback(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_opt_ PVOID Context)
{
    TEST_MESSAGE *TestMessage = (TEST_MESSAGE*)Message;
    MESSAGE_STATE *State = Context;
    ULONG Result = ERROR_SUCCESS;

    State->Mark = TestMessage->Mark;
    State->SourceProcessId = Message->SourceProcessId;
    State->Handle = Message->Handle;
    TestMessage->Mark++;

    if (State->Action == ActionFail)
    {
        Result = ERROR_GEN_FAILURE;
    }
    else if (State->Action == ActionReply)
    {
        TestMessage->Mark++;
        Message->WantsReply = FALSE;
        ok_long(pEtwReplyNotification(Message), ERROR_SUCCESS);
    }

    InterlockedIncrement(&State->CallCount);
    return Result;
}

static
VOID
InitializeMessage(
    _Out_ TEST_MESSAGE *Message,
    _In_ BOOLEAN WantsReply)
{
    ZeroMemory(Message, sizeof(*Message));
    Message->Header.Type = MESSAGE_TYPE;
    Message->Header.Size = sizeof(*Message);
    Message->Header.WantsReply = WantsReply;
    Message->Header.TargetGuid = NotificationGuid;
    Message->Header.SourceGuid = SourceGuid;
    Message->Mark = EVENT_MARK;
}

static
VOID
Test_Messages(VOID)
{
    MESSAGE_STATE States[2] = { { 0 } };
    REGHANDLE Handles[2] = { 0 };
    ULONG Received = 0, SizeNeeded = 0, i;
    ULONG64 Buffer[64];
    TEST_MESSAGE *Reply = (TEST_MESSAGE*)Buffer;
    TEST_MESSAGE Message;
    PVOID Context = NULL;
    HANDLE Duplicate;

    InitializeMessage(&Message, FALSE);
    ok_long(pEtwSendNotification(&Message.Header, 0, NULL, &Received, &SizeNeeded),
            ERROR_WMI_GUID_NOT_FOUND);

    for (i = 0; i < 2; i++)
    {
        ok_long(pEtwNotificationRegister(&NotificationGuid,
                                         MESSAGE_TYPE,
                                         MessageCallback,
                                         &States[i],
                                         &Handles[i]),
                ERROR_SUCCESS);
    }

    ok_long(pEtwSendNotification(&Message.Header, 0, NULL, &Received, &SizeNeeded), ERROR_SUCCESS);
    ok_long(Message.Header.ReceiverCount, 2);
    for (i = 0; i < 2; i++)
    {
        ok(WaitForCount(&States[i].CallCount, 1), "Called %ld times\n", States[i].CallCount);
        ok_long(States[i].Mark, EVENT_MARK);
        ok_long(States[i].SourceProcessId, GetCurrentProcessId());
        ok(States[i].Handle != 0, "Got no handle\n");
    }

    /* The object belongs to this process and to nobody else */
    SetLastError(ERROR_SUCCESS);
    ok_long(DuplicateHandle(GetCurrentProcess(),
                            UlongToHandle((ULONG)States[0].Handle),
                            GetCurrentProcess(),
                            &Duplicate,
                            0,
                            FALSE,
                            DUPLICATE_SAME_ACCESS),
            FALSE);
    ok_long(GetLastError(), ERROR_NOT_SUPPORTED);

    /* The order of the answers is the one in which the callbacks ran */
    InitializeMessage(&Message, TRUE);
    ok_long(pEtwSendNotification(&Message.Header, 0, NULL, &Received, &SizeNeeded),
            ERROR_INVALID_PARAMETER);
    ZeroMemory(Buffer, sizeof(Buffer));
    ok_long(pEtwSendNotification(&Message.Header, sizeof(Buffer), Buffer, &Received, &SizeNeeded),
            ERROR_SUCCESS);
    ok_long(Received, 2);
    ok_long(SizeNeeded, 2 * sizeof(Message));
    ok_long(Reply->Header.Type, MESSAGE_TYPE);
    ok_long(Reply->Header.Size, sizeof(Message));
    ok_long(Reply->Header.Reserved, sizeof(Message));
    ok_long(Reply->Header.WantsReply, FALSE);
    ok_long(Reply->Header.SourceProcessId, GetCurrentProcessId());
    ok_long(Reply->Mark, EVENT_MARK + 1);
    ok_long(Reply[1].Header.Reserved, 0);
    ok_long(Reply[1].Mark, EVENT_MARK + 1);

    /* There is no room for any of them */
    InitializeMessage(&Message, TRUE);
    ok_long(pEtwSendNotification(&Message.Header, sizeof(Message.Header), Buffer, &Received,
                                 &SizeNeeded),
            ERROR_INSUFFICIENT_BUFFER);
    ok_long(SizeNeeded, 2 * sizeof(Message));

    ok_long(pEtwNotificationUnregister(Handles[1], &Context), ERROR_SUCCESS);
    ok(Context == &States[1], "Got context %p\n", Context);
    ok_long(pEtwNotificationUnregister(Handles[1], &Context), ERROR_INVALID_HANDLE);

    /* A failure is only announced, without the data */
    States[0].Action = ActionFail;
    InitializeMessage(&Message, TRUE);
    ok_long(pEtwSendNotification(&Message.Header, sizeof(Buffer), Buffer, &Received, &SizeNeeded),
            ERROR_SUCCESS);
    ok_long(Received, 1);
    ok_long(Reply->Header.Type, WMI_TRACE_MESSAGE_NO_REPLY);
    ok_long(Reply->Header.Size, sizeof(Message.Header));

    /* If the callback answers, nothing else is sent */
    States[0].Action = ActionReply;
    InitializeMessage(&Message, TRUE);
    ok_long(pEtwSendNotification(&Message.Header, sizeof(Buffer), Buffer, &Received, &SizeNeeded),
            ERROR_SUCCESS);
    ok_long(Received, 1);
    ok_long(Reply->Mark, EVENT_MARK + 2);

    /* Another process doesn't have this provider, and another type isn't for this one */
    InitializeMessage(&Message, FALSE);
    Message.Header.TargetProcessId = 4;
    pEtwSendNotification(&Message.Header, 0, NULL, &Received, &SizeNeeded);
    ok_long(Message.Header.ReceiverCount, 0);

    ok_long(pEtwNotificationUnregister(Handles[0], NULL), ERROR_SUCCESS);
    InitializeMessage(&Message, FALSE);
    ok(pEtwSendNotification(&Message.Header, 0, NULL, &Received, &SizeNeeded) != ERROR_SUCCESS,
       "Somebody got a message\n");
}

static
VOID
Test_Mark(VOID)
{
    static const CHAR Text[] = "mark";
    ULONG Buffer[4] = { 0 };
    PWMI_TRACE_MARK Mark = (PWMI_TRACE_MARK)Buffer;
    TRACEHANDLE Session;

    CopyMemory(Mark->Text, Text, sizeof(Text));
    ok_long(pEtwSetMark(0, Mark, FIELD_OFFSET(WMI_TRACE_MARK, Text)), ERROR_INVALID_PARAMETER);

    Session = StartTestSession(KERNEL_LOGGER_NAMEW, TRUE);
    if (!Session)
        return;

    ok_long(pEtwSetMark(0, Mark, FIELD_OFFSET(WMI_TRACE_MARK, Text) + sizeof(Text)),
            ERROR_SUCCESS);
    ok_long(StopTestSession(KERNEL_LOGGER_NAMEW), ERROR_SUCCESS);

    ReadTestFile(TRUE);
    ok_long(MarkEvents, 1);
    DeleteFileW(FilePath);
}

START_TEST(EventProvider)
{
    WCHAR Directory[MAX_PATH];
    SESSION_PROPERTIES Query;

    if (!LoadFunctions())
    {
        skip("There are no event providers\n");
        return;
    }

    GetTempPathW(_countof(Directory), Directory);
    StringCchPrintfW(FilePath, _countof(FilePath), L"%srosprov.etl", Directory);
    StopTestSession(SESSION_NAME);
    StopTestSession(SECOND_SESSION_NAME);
    DeleteFileW(FilePath);

    Test_Parameters();
    Test_Activity();
    Test_Session();
    Test_Messages();

    /* Somebody else may use the only kernel session */
    InitializeProperties(&Query);
    if (ControlTraceW(0, KERNEL_LOGGER_NAMEW, &Query.Properties, EVENT_TRACE_CONTROL_QUERY) ==
        ERROR_WMI_INSTANCE_NOT_FOUND)
    {
        Test_Mark();
    }
    else
    {
        skip("The kernel session is in use\n");
    }
}
