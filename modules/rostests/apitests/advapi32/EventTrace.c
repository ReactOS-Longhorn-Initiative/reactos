/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for event trace sessions, their providers and consumers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <initguid.h>
#include <wmistr.h>
#include <evntrace.h>

#define SESSION_NAME L"ReactOS test session"
#define EVENT_COUNT 500
#define TEST_LEVEL 4
#define TEST_FLAGS 0x1234

/* Extra data in the events of the test provider */
#define EVENT_MARK 0x54534554

/* What the child process of the kernel session test runs */
#define CHILD_COMMAND L"cmd.exe /c exit 42"

static GUID ProviderGuid =
    { 0x6c1f3b52, 0x9d07, 0x4a8e, { 0xb3, 0x61, 0x0e, 0x5a, 0x77, 0xc8, 0x12, 0xf4 } };
static GUID EventGuid =
    { 0x6c1f3b53, 0x9d07, 0x4a8e, { 0xb3, 0x61, 0x0e, 0x5a, 0x77, 0xc8, 0x12, 0xf4 } };
static GUID MessageGuid =
    { 0x6c1f3b54, 0x9d07, 0x4a8e, { 0xb3, 0x61, 0x0e, 0x5a, 0x77, 0xc8, 0x12, 0xf4 } };
static GUID UnknownGuid =
    { 0x6c1f3b55, 0x9d07, 0x4a8e, { 0xb3, 0x61, 0x0e, 0x5a, 0x77, 0xc8, 0x12, 0xf4 } };

static const GUID ProcessGuid =
    { 0x3d6fa8d0, 0xfe05, 0x11d0, { 0x9d, 0xda, 0x00, 0xc0, 0x4f, 0xd7, 0xba, 0x7c } };
static const GUID ThreadGuid =
    { 0x3d6fa8d1, 0xfe05, 0x11d0, { 0x9d, 0xda, 0x00, 0xc0, 0x4f, 0xd7, 0xba, 0x7c } };
static const GUID ImageGuid =
    { 0x2cb15d1d, 0x5fc1, 0x11d2, { 0xab, 0xe1, 0x00, 0xa0, 0xc9, 0x11, 0xf5, 0x18 } };

typedef struct _SESSION_PROPERTIES
{
    EVENT_TRACE_PROPERTIES Properties;
    WCHAR SessionName[128];
    WCHAR FileName[MAX_PATH];
} SESSION_PROPERTIES;

typedef struct _TEST_EVENT
{
    EVENT_TRACE_HEADER Header;
    ULONG Mark;
    ULONG Number;
} TEST_EVENT;

typedef struct _TEST_INSTANCE_EVENT
{
    EVENT_INSTANCE_HEADER Header;
    ULONG Mark;
} TEST_INSTANCE_EVENT;

/* The start of the kernel events */
typedef struct _PROCESS_DATA
{
    PVOID Key;
    ULONG ProcessId;
    ULONG ParentId;
    ULONG SessionId;
    LONG ExitStatus;
} PROCESS_DATA;

typedef struct _THREAD_DATA
{
    ULONG ProcessId;
    ULONG ThreadId;
} THREAD_DATA;

typedef struct _IMAGE_DATA
{
    PVOID ImageBase;
    SIZE_T ImageSize;
    ULONG ProcessId;
    ULONG Other[4];
    PVOID DefaultBase;
    ULONG Reserved[4];
    WCHAR FileName[1];
} IMAGE_DATA;

static WCHAR FilePath[MAX_PATH];

/* What the provider was told */
static volatile LONG EnableCount, DisableCount;
static TRACEHANDLE EnabledHandle;

/* What the consumer saw */
static ULONG HeaderEvents, NumberedEvents, InstanceEvents, MessageEvents, GuidCallbacks;
static ULONG BufferCallbacks, StopAfterBuffers;
static ULONG64 LastTime;
static ULONG OutOfOrder;

/* The child process, and what the kernel session told about it and this process */
static ULONG ChildId, ChildThreadId, ChildExitCode;
static ULONG ChildStarts, ChildEnds, ChildThreadStarts, ChildThreadEnds;
static ULONG OwnListed, OwnThreadsListed, SystemImages, ChildImages, DllLoads, DllUnloads;
static HMODULE LoadedDll;

static
VOID
InitializeProperties(
    _Out_ SESSION_PROPERTIES *Session,
    _In_ ULONG Mode)
{
    ZeroMemory(Session, sizeof(*Session));
    Session->Properties.Wnode.BufferSize = sizeof(*Session);
    Session->Properties.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    Session->Properties.BufferSize = 16;
    Session->Properties.MinimumBuffers = 4;
    Session->Properties.MaximumBuffers = 64;
    Session->Properties.LogFileMode = Mode;
    Session->Properties.LoggerNameOffset = FIELD_OFFSET(SESSION_PROPERTIES, SessionName);

    if (Mode & EVENT_TRACE_REAL_TIME_MODE)
        return;

    Session->Properties.LogFileNameOffset = FIELD_OFFSET(SESSION_PROPERTIES, FileName);
    StringCchCopyW(Session->FileName, _countof(Session->FileName), FilePath);
}

/* Ends what an earlier run of the test may have left behind */
static
VOID
StopOldSession(
    _In_ LPCWSTR Name)
{
    SESSION_PROPERTIES Session;

    InitializeProperties(&Session, 0);
    ControlTraceW(0, Name, &Session.Properties, EVENT_TRACE_CONTROL_STOP);
}

static
ULONG
WINAPI
ControlCallback(
    WMIDPREQUESTCODE RequestCode,
    PVOID Context,
    ULONG *Reserved,
    PVOID Buffer)
{
    ok(Context == &ProviderGuid, "Got context %p\n", Context);

    if (RequestCode == WMI_ENABLE_EVENTS)
    {
        EnabledHandle = GetTraceLoggerHandle(Buffer);
        ok_long(GetTraceEnableLevel(EnabledHandle), TEST_LEVEL);
        ok_long(GetTraceEnableFlags(EnabledHandle), TEST_FLAGS);
        InterlockedIncrement(&EnableCount);
    }
    else if (RequestCode == WMI_DISABLE_EVENTS)
    {
        InterlockedIncrement(&DisableCount);
    }
    else
    {
        ok(FALSE, "Unexpected request %d\n", RequestCode);
    }

    return ERROR_SUCCESS;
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
WINAPI
EventGuidCallback(
    PEVENT_TRACE Event)
{
    ok(IsEqualGUID(&Event->Header.Guid, &EventGuid), "Got the event of another class\n");
    GuidCallbacks++;
}

static
VOID
WINAPI
EventCallback(
    PEVENT_TRACE Event)
{
    PULONG Data = Event->MofData;

    if ((ULONG64)Event->Header.TimeStamp.QuadPart < LastTime)
        OutOfOrder++;
    LastTime = Event->Header.TimeStamp.QuadPart;

    if (IsEqualGUID(&Event->Header.Guid, &EventTraceGuid))
    {
        if (Event->Header.Class.Type == EVENT_TRACE_TYPE_INFO)
            HeaderEvents++;
    }
    else if (IsEqualGUID(&Event->Header.Guid, &MessageGuid))
    {
        ok_long(Event->MofLength,
                2 * sizeof(ULONG) + sizeof(GUID) + sizeof(LARGE_INTEGER) + 2 * sizeof(ULONG));
        ok_long(Event->InstanceId, 1);
        ok_long(Event->Header.ProcessId, GetCurrentProcessId());
        ok_long(Event->Header.ThreadId, GetCurrentThreadId());
        MessageEvents++;
    }
    else if (IsEqualGUID(&Event->Header.Guid, &EventGuid))
    {
        ok_long(Data[0], EVENT_MARK);
        ok_long(Event->Header.ProcessId, GetCurrentProcessId());
        if (Event->InstanceId)
        {
            ok_long(Event->MofLength,
                    sizeof(TEST_INSTANCE_EVENT) - sizeof(EVENT_INSTANCE_HEADER));
            ok_long(Event->ParentInstanceId, 0);
            InstanceEvents++;
            return;
        }

        ok_long(Event->MofLength, 2 * sizeof(ULONG));
        ok_long(Event->Header.Class.Type, EVENT_TRACE_TYPE_INFO);
        ok_long(Event->Header.Class.Level, TEST_LEVEL);
        ok_long(Event->Header.Class.Version, 7);
        if (Data[1] != NumberedEvents)
            ok(FALSE, "Got event %lu instead of %lu\n", Data[1], NumberedEvents);
        NumberedEvents++;
    }
    else
    {
        ok(FALSE, "Got an event of an unknown class\n");
    }
}

static
ULONG
WINAPI
BufferCallback(
    PEVENT_TRACE_LOGFILEW Logfile)
{
    BufferCallbacks++;
    ok_long(Logfile->BuffersRead, BufferCallbacks);
    ok(Logfile->Filled && (Logfile->Filled <= Logfile->LogfileHeader.BufferSize),
       "A buffer has %lu bytes\n", Logfile->Filled);

    return BufferCallbacks != StopAfterBuffers;
}

static
VOID
ResetConsumer(VOID)
{
    HeaderEvents = NumberedEvents = InstanceEvents = MessageEvents = GuidCallbacks = 0;
    BufferCallbacks = StopAfterBuffers = 0;
    LastTime = 0;
    OutOfOrder = 0;
}

static
TRACEHANDLE
OpenTestFile(
    _Out_ PEVENT_TRACE_LOGFILEW Logfile,
    _In_ PEVENT_CALLBACK Callback)
{
    ZeroMemory(Logfile, sizeof(*Logfile));
    Logfile->LogFileName = FilePath;
    Logfile->BufferCallback = BufferCallback;
    Logfile->EventCallback = Callback;
    return OpenTraceW(Logfile);
}

/* Writes numbered events, an event of an instance and a message */
static
VOID
WriteTestEvents(
    _In_ TRACEHANDLE Handle,
    _In_ HANDLE RegHandle)
{
    TEST_INSTANCE_EVENT InstanceEvent;
    EVENT_INSTANCE_INFO Instance;
    TEST_EVENT Event;
    ULONG Error, i;

    ZeroMemory(&Event, sizeof(Event));
    Event.Header.Size = sizeof(Event);
    Event.Header.Class.Type = EVENT_TRACE_TYPE_INFO;
    Event.Header.Class.Level = TEST_LEVEL;
    Event.Header.Class.Version = 7;
    Event.Header.Guid = EventGuid;
    Event.Header.Flags = WNODE_FLAG_TRACED_GUID;
    Event.Mark = EVENT_MARK;
    for (i = 0; i < EVENT_COUNT; i++)
    {
        Event.Number = i;
        Error = TraceEvent(Handle, &Event.Header);
        if (Error != ERROR_SUCCESS)
        {
            ok(FALSE, "Event %lu failed with %lu\n", i, Error);
            break;
        }
    }

    ZeroMemory(&Instance, sizeof(Instance));
    ok_long(CreateTraceInstanceId(RegHandle, &Instance), ERROR_SUCCESS);
    ok(Instance.InstanceId != 0, "Got no instance id\n");
    ZeroMemory(&InstanceEvent, sizeof(InstanceEvent));
    InstanceEvent.Header.Size = sizeof(InstanceEvent);
    InstanceEvent.Header.Class.Type = EVENT_TRACE_TYPE_START;
    InstanceEvent.Header.Flags = WNODE_FLAG_TRACED_GUID;
    InstanceEvent.Mark = EVENT_MARK;
    ok_long(TraceEventInstance(Handle, &InstanceEvent.Header, &Instance, NULL), ERROR_SUCCESS);

    ok_long(TraceMessage(Handle,
                         TRACE_MESSAGE_SEQUENCE | TRACE_MESSAGE_GUID | TRACE_MESSAGE_TIMESTAMP |
                         TRACE_MESSAGE_SYSTEMINFO,
                         &MessageGuid,
                         10,
                         &Event.Mark,
                         sizeof(Event.Mark),
                         NULL),
            ERROR_SUCCESS);
}

static
VOID
Test_Parameters(VOID)
{
    TRACEHANDLE Handle = 0, Handles[2] = { 0 };
    FILETIME Start = { 2, 0 }, End = { 1, 0 };
    SESSION_PROPERTIES Session;
    EVENT_TRACE_LOGFILEW Logfile;

    InitializeProperties(&Session, 0);
    ok_long(StartTraceW(NULL, SESSION_NAME, &Session.Properties), ERROR_INVALID_PARAMETER);
    ok_long(StartTraceW(&Handle, NULL, &Session.Properties), ERROR_INVALID_NAME);
    ok_long(StartTraceW(&Handle, SESSION_NAME, NULL), ERROR_INVALID_PARAMETER);

    Session.Properties.Wnode.BufferSize = 0;
    ok_long(StartTraceW(&Handle, SESSION_NAME, &Session.Properties), ERROR_BAD_LENGTH);

    InitializeProperties(&Session,
                         EVENT_TRACE_FILE_MODE_SEQUENTIAL | EVENT_TRACE_FILE_MODE_CIRCULAR);
    ok_long(StartTraceW(&Handle, SESSION_NAME, &Session.Properties), ERROR_INVALID_PARAMETER);

    InitializeProperties(&Session, 0);
    ok_long(ControlTraceW(0, SESSION_NAME, &Session.Properties, EVENT_TRACE_CONTROL_QUERY),
            ERROR_WMI_INSTANCE_NOT_FOUND);
    ok_long(ControlTraceW(0, SESSION_NAME, &Session.Properties, EVENT_TRACE_CONTROL_STOP),
            ERROR_WMI_INSTANCE_NOT_FOUND);

    /* Consumers */
    SetLastError(0xdeadbeef);
    ok(OpenTraceW(NULL) == INVALID_PROCESSTRACE_HANDLE, "Opened a trace without parameters\n");
    ok_long(GetLastError(), ERROR_INVALID_PARAMETER);

    ZeroMemory(&Logfile, sizeof(Logfile));
    SetLastError(0xdeadbeef);
    ok(OpenTraceW(&Logfile) == INVALID_PROCESSTRACE_HANDLE, "Opened a trace without a name\n");
    ok_long(GetLastError(), ERROR_BAD_PATHNAME);

    Logfile.LogFileName = L"C:\\there is no such file.etl";
    SetLastError(0xdeadbeef);
    ok(OpenTraceW(&Logfile) == INVALID_PROCESSTRACE_HANDLE, "Opened a missing file\n");
    ok_long(GetLastError(), ERROR_FILE_NOT_FOUND);

    ZeroMemory(&Logfile, sizeof(Logfile));
    Logfile.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    SetLastError(0xdeadbeef);
    ok(OpenTraceW(&Logfile) == INVALID_PROCESSTRACE_HANDLE, "Opened a session without a name\n");
    ok_long(GetLastError(), ERROR_INVALID_NAME);

    /* Only processing needs the session */
    Logfile.LoggerName = SESSION_NAME;
    Handle = OpenTraceW(&Logfile);
    ok(Handle != INVALID_PROCESSTRACE_HANDLE, "OpenTrace failed with %lu\n", GetLastError());
    ok_long(ProcessTrace(&Handle, 1, NULL, NULL), ERROR_WMI_INSTANCE_NOT_FOUND);
    ok_long(CloseTrace(Handle), ERROR_SUCCESS);
    ok_long(CloseTrace(Handle), ERROR_INVALID_HANDLE);

    ok_long(ProcessTrace(Handles, 0, NULL, NULL), ERROR_BAD_LENGTH);
    ok_long(ProcessTrace(NULL, 1, NULL, NULL), ERROR_INVALID_PARAMETER);
    ok_long(ProcessTrace(Handles, 1, &Start, &End), ERROR_INVALID_TIME);
    ok_long(ProcessTrace(Handles, 1, NULL, NULL), ERROR_INVALID_HANDLE);
    ok_long(CloseTrace(0), ERROR_INVALID_HANDLE);
    ok_long(CloseTrace(INVALID_PROCESSTRACE_HANDLE), ERROR_INVALID_HANDLE);

    ok_long(SetTraceCallback(NULL, EventGuidCallback), ERROR_INVALID_PARAMETER);
    ok_long(SetTraceCallback(&EventGuid, NULL), ERROR_INVALID_PARAMETER);
    ok_long(RemoveTraceCallback(NULL), ERROR_INVALID_PARAMETER);
    ok_long(RemoveTraceCallback(&EventGuid), ERROR_WMI_GUID_NOT_FOUND);
}

static
VOID
Test_ReadFile(VOID)
{
    EVENT_TRACE_LOGFILEW Logfile;
    TRACEHANDLE Handle, Handles[2];
    SYSTEM_INFO SystemInfo;

    /* The header is there before any events are read */
    ResetConsumer();
    Handle = OpenTestFile(&Logfile, EventCallback);
    ok(Handle != INVALID_PROCESSTRACE_HANDLE, "OpenTrace failed with %lu\n", GetLastError());
    if (Handle == INVALID_PROCESSTRACE_HANDLE)
        return;

    GetSystemInfo(&SystemInfo);
    ok_long(Logfile.IsKernelTrace, FALSE);
    ok_long(Logfile.LogfileHeader.BufferSize, 16 * 1024);
    ok_long(Logfile.LogfileHeader.NumberOfProcessors, SystemInfo.dwNumberOfProcessors);
    ok_long(Logfile.LogfileHeader.PointerSize, sizeof(PVOID));
    ok_long(Logfile.LogfileHeader.EventsLost, 0);
    ok(Logfile.LogfileHeader.BuffersWritten >= 3, "The file has %lu buffers\n",
       Logfile.LogfileHeader.BuffersWritten);
    ok(Logfile.LogfileHeader.StartTime.QuadPart != 0, "The file has no start\n");
    ok(Logfile.LogfileHeader.EndTime.QuadPart > Logfile.LogfileHeader.StartTime.QuadPart,
       "The file has no end\n");

    ok_long(SetTraceCallback(&EventGuid, EventGuidCallback), ERROR_SUCCESS);
    ok_long(ProcessTrace(&Handle, 1, NULL, NULL), ERROR_SUCCESS);
    ok_long(RemoveTraceCallback(&EventGuid), ERROR_SUCCESS);
    ok_long(HeaderEvents, 1);
    ok_long(NumberedEvents, EVENT_COUNT);
    ok_long(InstanceEvents, 1);
    ok_long(MessageEvents, 1);
    ok_long(GuidCallbacks, EVENT_COUNT + 1);
    ok_long(OutOfOrder, 0);
    ok_long(BufferCallbacks, Logfile.LogfileHeader.BuffersWritten);
    ok(LastTime >= (ULONG64)Logfile.LogfileHeader.StartTime.QuadPart, "Events before the start\n");

    /* The end comes from the system time, which only changes with each clock tick */
    LastTime -= Logfile.LogfileHeader.TimerResolution;
    ok(LastTime <= (ULONG64)Logfile.LogfileHeader.EndTime.QuadPart, "Events after the end\n");
    ok_long(CloseTrace(Handle), ERROR_SUCCESS);

    /* The application can stop after any buffer */
    ResetConsumer();
    StopAfterBuffers = 1;
    Handle = OpenTestFile(&Logfile, EventCallback);
    ok_long(ProcessTrace(&Handle, 1, NULL, NULL), ERROR_CANCELLED);
    ok_long(BufferCallbacks, 1);
    ok_long(CloseTrace(Handle), ERROR_SUCCESS);

    /* One handle can't be there twice */
    ResetConsumer();
    Handle = OpenTestFile(&Logfile, EventCallback);
    Handles[0] = Handles[1] = Handle;
    ok_long(ProcessTrace(Handles, 2, NULL, NULL), ERROR_INVALID_HANDLE);
    ok_long(CloseTrace(Handle), ERROR_SUCCESS);
}

static
VOID
Test_File(
    _In_ HANDLE RegHandle)
{
    SESSION_PROPERTIES Session, Query;
    TRACEHANDLE Handle = 0, Handle2 = 0;
    ULONG Error;

    InitializeProperties(&Session, EVENT_TRACE_FILE_MODE_SEQUENTIAL);
    Session.Properties.LogFileMode |= EVENT_TRACE_USE_LOCAL_SEQUENCE;
    Error = StartTraceW(&Handle, SESSION_NAME, &Session.Properties);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;
    ok(Handle != 0, "Got no handle\n");

    InitializeProperties(&Query, EVENT_TRACE_FILE_MODE_SEQUENTIAL);
    ok_long(StartTraceW(&Handle2, SESSION_NAME, &Query.Properties), ERROR_ALREADY_EXISTS);

    InitializeProperties(&Query, 0);
    ok_long(ControlTraceW(0, SESSION_NAME, &Query.Properties, EVENT_TRACE_CONTROL_QUERY),
            ERROR_SUCCESS);
    ok_long(Query.Properties.BufferSize, 16);
    ok_long(Query.Properties.EventsLost, 0);
    ok_wstr(Query.SessionName, SESSION_NAME);
    ok_wstr(Query.FileName, FilePath);

    EnableCount = DisableCount = 0;
    ok_long(EnableTrace(TRUE, TEST_FLAGS, TEST_LEVEL, &ProviderGuid, Handle), ERROR_SUCCESS);
    ok(WaitForCount(&EnableCount, 1), "Got %ld enable calls\n", EnableCount);
    ok((USHORT)EnabledHandle == (USHORT)Handle, "The provider got another session\n");

    WriteTestEvents(EnabledHandle, RegHandle);

    /* Stopping turns the provider off, too */
    InitializeProperties(&Query, 0);
    ok_long(ControlTraceW(Handle, NULL, &Query.Properties, EVENT_TRACE_CONTROL_STOP),
            ERROR_SUCCESS);
    ok_long(Query.Properties.EventsLost, 0);
    ok(WaitForCount(&DisableCount, 1), "Got %ld disable calls\n", DisableCount);
    ok_long(ControlTraceW(Handle, NULL, &Query.Properties, EVENT_TRACE_CONTROL_STOP),
            ERROR_WMI_INSTANCE_NOT_FOUND);

    Test_ReadFile();
    ok(DeleteFileW(FilePath), "DeleteFile failed with %lu\n", GetLastError());
}

static
DWORD
WINAPI
ConsumerThread(
    PVOID Parameter)
{
    return ProcessTrace(Parameter, 1, NULL, NULL);
}

static
VOID
WINAPI
RealTimeCallback(
    PEVENT_TRACE Event)
{
    PULONG Data = Event->MofData;

    if (!IsEqualGUID(&Event->Header.Guid, &EventGuid))
        return;

    if ((Data[0] == EVENT_MARK) && (Data[1] == NumberedEvents))
        NumberedEvents++;
}

static
VOID
Test_RealTime(VOID)
{
    SESSION_PROPERTIES Session, Query;
    EVENT_TRACE_LOGFILEW Logfile;
    TRACEHANDLE Handle = 0, Consumer;
    TEST_EVENT Event;
    HANDLE Thread;
    ULONG Error, ExitCode, i;

    InitializeProperties(&Session, EVENT_TRACE_REAL_TIME_MODE);
    Error = StartTraceW(&Handle, SESSION_NAME, &Session.Properties);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    ResetConsumer();
    ZeroMemory(&Logfile, sizeof(Logfile));
    Logfile.LoggerName = SESSION_NAME;
    Logfile.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    Logfile.BufferCallback = BufferCallback;
    Logfile.EventCallback = RealTimeCallback;
    Consumer = OpenTraceW(&Logfile);
    ok(Consumer != INVALID_PROCESSTRACE_HANDLE, "OpenTrace failed with %lu\n", GetLastError());
    ok_long(Logfile.LogfileHeader.BufferSize, 16 * 1024);

    Thread = CreateThread(NULL, 0, ConsumerThread, &Consumer, 0, NULL);
    ok(Thread != NULL, "CreateThread failed with %lu\n", GetLastError());

    /* Buffers without a consumer are lost, so it has to be there first */
    Sleep(1000);
    ZeroMemory(&Event, sizeof(Event));
    Event.Header.Size = sizeof(Event);
    Event.Header.Guid = EventGuid;
    Event.Header.Flags = WNODE_FLAG_TRACED_GUID;
    Event.Mark = EVENT_MARK;
    for (i = 0; i < EVENT_COUNT; i++)
    {
        Event.Number = i;
        Error = TraceEvent(Handle, &Event.Header);
        ok(Error == ERROR_SUCCESS, "Event %lu failed with %lu\n", i, Error);
    }

    InitializeProperties(&Query, 0);
    ok_long(ControlTraceW(0, SESSION_NAME, &Query.Properties, EVENT_TRACE_CONTROL_STOP),
            ERROR_SUCCESS);
    ok_long(Query.Properties.RealTimeBuffersLost, 0);

    /* The end of the session also ends the processing */
    ok_long(WaitForSingleObject(Thread, 20000), WAIT_OBJECT_0);
    GetExitCodeThread(Thread, &ExitCode);
    ok_long(ExitCode, ERROR_SUCCESS);
    CloseHandle(Thread);
    ok_long(NumberedEvents, EVENT_COUNT);
    ok_long(CloseTrace(Consumer), ERROR_SUCCESS);

    /* So does closing the handle */
    Error = StartTraceW(&Handle, SESSION_NAME, &Session.Properties);
    ok_long(Error, ERROR_SUCCESS);
    Consumer = OpenTraceW(&Logfile);
    Thread = CreateThread(NULL, 0, ConsumerThread, &Consumer, 0, NULL);
    Sleep(1000);
    ok_long(CloseTrace(Consumer), ERROR_CTX_CLOSE_PENDING);
    ok_long(WaitForSingleObject(Thread, 20000), WAIT_OBJECT_0);
    CloseHandle(Thread);
    StopOldSession(SESSION_NAME);
}

static
VOID
WINAPI
KernelCallback(
    PEVENT_TRACE Event)
{
    UCHAR Type = Event->Header.Class.Type;
    PROCESS_DATA *Process = Event->MofData;
    THREAD_DATA *Thread = Event->MofData;
    IMAGE_DATA *Image = Event->MofData;

    if (IsEqualGUID(&Event->Header.Guid, &ProcessGuid))
    {
        ok(Event->MofLength > sizeof(*Process), "A process has %lu bytes\n", Event->MofLength);
        if ((Process->ProcessId == GetCurrentProcessId()) && (Type == EVENT_TRACE_TYPE_DC_START))
            OwnListed++;
        if (Process->ProcessId != ChildId)
            return;

        ok_long(Process->ParentId, GetCurrentProcessId());

        /* The command line is the last part */
        ok((Event->MofLength > sizeof(*Process) + sizeof(CHILD_COMMAND)) &&
           !memcmp((PUCHAR)Process + Event->MofLength - sizeof(CHILD_COMMAND),
                   CHILD_COMMAND,
                   sizeof(CHILD_COMMAND)),
           "Event type %u has another command line\n", Type);

        if (Type == EVENT_TRACE_TYPE_START)
            ChildStarts++;
        if (Type == EVENT_TRACE_TYPE_END)
        {
            ChildEnds++;
            ok_long(Process->ExitStatus, ChildExitCode);
        }
    }
    else if (IsEqualGUID(&Event->Header.Guid, &ThreadGuid))
    {
        if ((Thread->ProcessId == GetCurrentProcessId()) && (Type == EVENT_TRACE_TYPE_DC_START))
            OwnThreadsListed++;
        if ((Thread->ProcessId == ChildId) && (Thread->ThreadId == ChildThreadId))
        {
            ChildThreadStarts += (Type == EVENT_TRACE_TYPE_START);
            ChildThreadEnds += (Type == EVENT_TRACE_TYPE_END);
        }
    }
    else if (IsEqualGUID(&Event->Header.Guid, &ImageGuid))
    {
        ok(Event->MofLength > sizeof(*Image), "An image has %lu bytes\n", Event->MofLength);
        ok(!((PWCHAR)((PUCHAR)Image + Event->MofLength))[-1], "The file name doesn't end\n");
        if (!Image->ProcessId && (Type == EVENT_TRACE_TYPE_DC_START))
            SystemImages++;
        if ((Image->ProcessId == ChildId) && (Type == EVENT_TRACE_TYPE_LOAD))
            ChildImages++;
        if ((Image->ProcessId == GetCurrentProcessId()) && (Image->ImageBase == LoadedDll))
        {
            DllLoads += (Type == EVENT_TRACE_TYPE_LOAD);
            DllUnloads += (Type == EVENT_TRACE_TYPE_END);
        }
    }
}

static
VOID
Test_Kernel(VOID)
{
    WCHAR CommandLine[] = CHILD_COMMAND;
    STARTUPINFOW StartupInfo = { sizeof(StartupInfo) };
    PROCESS_INFORMATION ProcessInfo;
    SESSION_PROPERTIES Session, Query;
    EVENT_TRACE_LOGFILEW Logfile;
    TRACEHANDLE Handle = 0;
    TEST_EVENT Event;
    ULONG Error;

    InitializeProperties(&Session, EVENT_TRACE_FILE_MODE_SEQUENTIAL);
    Session.Properties.BufferSize = 64;
    Session.Properties.Wnode.Guid = SystemTraceControlGuid;
    Session.Properties.EnableFlags =
        EVENT_TRACE_FLAG_PROCESS | EVENT_TRACE_FLAG_THREAD | EVENT_TRACE_FLAG_IMAGE_LOAD;
    ok_long(StartTraceW(&Handle, SESSION_NAME, &Session.Properties), ERROR_INVALID_PARAMETER);

    Error = StartTraceW(&Handle, KERNEL_LOGGER_NAMEW, &Session.Properties);
    ok_long(Error, ERROR_SUCCESS);
    if (Error != ERROR_SUCCESS)
        return;

    /* Applications can't write to it */
    ZeroMemory(&Event, sizeof(Event));
    Event.Header.Size = sizeof(Event);
    Event.Header.Guid = EventGuid;
    Event.Header.Flags = WNODE_FLAG_TRACED_GUID;
    ok(TraceEvent(Handle, &Event.Header) != ERROR_SUCCESS, "Wrote to the kernel session\n");

    LoadedDll = LoadLibraryW(L"lz32.dll");
    ok(LoadedDll != NULL, "LoadLibrary failed with %lu\n", GetLastError());
    FreeLibrary(LoadedDll);
    ok(!GetModuleHandleW(L"lz32.dll"), "The DLL is still there\n");

    if (!CreateProcessW(NULL, CommandLine, NULL, NULL, FALSE, 0, NULL, NULL,
                        &StartupInfo, &ProcessInfo))
    {
        ok(FALSE, "CreateProcess failed with %lu\n", GetLastError());
        StopOldSession(KERNEL_LOGGER_NAMEW);
        return;
    }
    ChildId = ProcessInfo.dwProcessId;
    ChildThreadId = ProcessInfo.dwThreadId;
    ok_long(WaitForSingleObject(ProcessInfo.hProcess, 60000), WAIT_OBJECT_0);
    GetExitCodeProcess(ProcessInfo.hProcess, &ChildExitCode);
    ok_long(ChildExitCode, 42);
    CloseHandle(ProcessInfo.hThread);
    CloseHandle(ProcessInfo.hProcess);

    InitializeProperties(&Query, 0);
    Query.Properties.Wnode.Guid = SystemTraceControlGuid;
    ok_long(ControlTraceW(Handle, NULL, &Query.Properties, EVENT_TRACE_CONTROL_STOP),
            ERROR_SUCCESS);
    ok_long(Query.Properties.EventsLost, 0);
    ok_wstr(Query.SessionName, KERNEL_LOGGER_NAMEW);

    ResetConsumer();
    Handle = OpenTestFile(&Logfile, KernelCallback);
    ok(Handle != INVALID_PROCESSTRACE_HANDLE, "OpenTrace failed with %lu\n", GetLastError());
    if (Handle == INVALID_PROCESSTRACE_HANDLE)
        return;
    ok_long(Logfile.IsKernelTrace, TRUE);
    ok_long(ProcessTrace(&Handle, 1, NULL, NULL), ERROR_SUCCESS);
    ok_long(CloseTrace(Handle), ERROR_SUCCESS);
    ok(DeleteFileW(FilePath), "DeleteFile failed with %lu\n", GetLastError());

    ok_long(OwnListed, 1);
    ok(OwnThreadsListed >= 1, "The threads of this process are missing\n");
    ok_long(ChildStarts, 1);
    ok_long(ChildEnds, 1);
    ok_long(ChildThreadStarts, 1);
    ok_long(ChildThreadEnds, 1);
    ok(SystemImages > 10, "Got %lu images of the kernel\n", SystemImages);
    ok(ChildImages >= 3, "Got %lu images of the new process\n", ChildImages);
    ok_long(DllLoads, 1);
    ok_long(DllUnloads, 1);
}

static
VOID
Test_Providers(
    _Out_ PTRACEHANDLE Registration,
    _Out_ PHANDLE RegHandle)
{
    TRACE_GUID_REGISTRATION Classes[] = { { &EventGuid, NULL } };
    TRACE_GUID_PROPERTIES *Properties;
    PTRACE_GUID_PROPERTIES *Array;
    ULONG Error, Count = 0, i;
    BOOL IsFound = FALSE;

    ok_long(RegisterTraceGuidsW(NULL, NULL, &ProviderGuid, 1, Classes, NULL, NULL, Registration),
            ERROR_INVALID_PARAMETER);

    Error = RegisterTraceGuidsW(ControlCallback,
                                &ProviderGuid,
                                &ProviderGuid,
                                1,
                                Classes,
                                NULL,
                                NULL,
                                Registration);
    ok_long(Error, ERROR_SUCCESS);
    ok(Classes[0].RegHandle != NULL, "Got no handle for the event class\n");
    *RegHandle = Classes[0].RegHandle;

    Properties = HeapAlloc(GetProcessHeap(), 0, 256 * sizeof(*Properties));
    Array = HeapAlloc(GetProcessHeap(), 0, 256 * sizeof(*Array));
    if (!Properties || !Array)
        return;
    for (i = 0; i < 256; i++)
        Array[i] = &Properties[i];

    ok_long(EnumerateTraceGuids(Array, 0, &Count), ERROR_INVALID_PARAMETER);
    ok_long(EnumerateTraceGuids(Array, 256, &Count), ERROR_SUCCESS);
    for (i = 0; i < Count; i++)
    {
        if (!IsEqualGUID(&Properties[i].Guid, &ProviderGuid))
            continue;

        IsFound = TRUE;
        ok_long(Properties[i].IsEnable, FALSE);
    }
    ok(IsFound, "The provider isn't in the list of %lu\n", Count);

    HeapFree(GetProcessHeap(), 0, Properties);
    HeapFree(GetProcessHeap(), 0, Array);
}

START_TEST(EventTrace)
{
    TRACEHANDLE Registration = 0;
    WCHAR Directory[MAX_PATH];
    HANDLE RegHandle = NULL;
    SESSION_PROPERTIES Query;

    GetTempPathW(_countof(Directory), Directory);
    StringCchPrintfW(FilePath, _countof(FilePath), L"%srostrace.etl", Directory);
    StopOldSession(SESSION_NAME);
    DeleteFileW(FilePath);

    Test_Parameters();
    Test_Providers(&Registration, &RegHandle);
    Test_File(RegHandle);
    Test_RealTime();
    ok_long(UnregisterTraceGuids(Registration), ERROR_SUCCESS);

    /* Somebody else may use the only kernel session */
    InitializeProperties(&Query, 0);
    if (ControlTraceW(0, KERNEL_LOGGER_NAMEW, &Query.Properties, EVENT_TRACE_CONTROL_QUERY) ==
        ERROR_WMI_INSTANCE_NOT_FOUND)
    {
        Test_Kernel();
    }
    else
    {
        skip("The kernel session is in use\n");
    }

    ok_long(EnableTrace(TRUE, 0, 0, &UnknownGuid, 0), ERROR_INVALID_PARAMETER);
}
