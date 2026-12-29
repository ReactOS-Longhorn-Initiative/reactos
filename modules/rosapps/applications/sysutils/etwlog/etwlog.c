/*
 * PROJECT:     ReactOS Event Trace Tool
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Controls event trace sessions and shows their events as text
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include <rpc.h>
#include <initguid.h>
#include <wmistr.h>
#include <evntrace.h>
#include <evntcons.h>

#include <conutils.h>

#define MAX_SESSIONS 64
#define MAX_NAME 1024
#define MAX_RAW_BYTES 32

/* The layouts of the kernel events below belong to this version */
#define KERNEL_EVENT_VERSION 2

DEFINE_GUID(ProcessEventGuid,
            0x3D6FA8D0, 0xFE05, 0x11D0, 0x9D, 0xDA, 0x00, 0xC0, 0x4F, 0xD7, 0xBA, 0x7C);
DEFINE_GUID(ThreadEventGuid,
            0x3D6FA8D1, 0xFE05, 0x11D0, 0x9D, 0xDA, 0x00, 0xC0, 0x4F, 0xD7, 0xBA, 0x7C);
DEFINE_GUID(ImageEventGuid,
            0x2CB15D1D, 0x5FC1, 0x11D2, 0xAB, 0xE1, 0x00, 0xA0, 0xC9, 0x11, 0xF5, 0x18);

typedef struct _SESSION_PROPERTIES
{
    EVENT_TRACE_PROPERTIES Properties;
    WCHAR Name[MAX_NAME];
    WCHAR FileName[MAX_NAME];
} SESSION_PROPERTIES, *PSESSION_PROPERTIES;

/* Reads the data of an event piece by piece, it can end anywhere */
typedef struct _READER
{
    const UCHAR *Data;
    ULONG Left;
    BOOL HasFailed;
} READER, *PREADER;

static ULONG PointerSize;
static ULONG EventCount;
static TRACEHANDLE WatchedTrace;

static
int
Fail(
    _In_ PCWSTR Action,
    _In_ ULONG Error)
{
    ConPrintf(StdErr, L"%s failed with error %lu.\n", Action, Error);
    ConMsgPuts(StdErr, FORMAT_MESSAGE_FROM_SYSTEM, NULL, Error, LANG_USER_DEFAULT);
    return 1;
}

static
int
ShowHelp(VOID)
{
    ConPuts(StdOut,
            L"Controls event trace sessions and shows their events.\n\n"
            L"ETWLOG START session [-o file.etl] [-p guid[:level[:flags]]] ...\n"
            L"ETWLOG STOP session\n"
            L"ETWLOG LIST\n"
            L"ETWLOG SHOW file.etl\n"
            L"ETWLOG WATCH session\n\n"
            L"  START  Starts a session. Without a file it is a real time session.\n"
            L"  STOP   Stops a session and completes its file.\n"
            L"  LIST   Lists all sessions.\n"
            L"  SHOW   Shows the events in a file.\n"
            L"  WATCH  Shows the events of a real time session until it ends, or Ctrl+C.\n"
            L"  -o     The file for the events.\n"
            L"  -p     A provider to turn on, with a level and flags like 5 and 0xFF.\n\n"
            L"The session KERNEL gets the events of processes, threads and images.\n\n"
            L"Example:\n"
            L"  ETWLOG START KERNEL -o C:\\kernel.etl\n"
            L"  ETWLOG STOP KERNEL\n"
            L"  ETWLOG SHOW C:\\kernel.etl\n");
    return 0;
}

/* SESSIONS *******************************************************************/

static
BOOL
IsKernelSession(
    _In_ PCWSTR Name)
{
    return !_wcsicmp(Name, L"KERNEL") || !_wcsicmp(Name, KERNEL_LOGGER_NAMEW);
}

static
PCWSTR
GetSessionName(
    _In_ PCWSTR Name)
{
    return IsKernelSession(Name) ? KERNEL_LOGGER_NAMEW : Name;
}

static
VOID
InitializeSession(
    _Out_ PSESSION_PROPERTIES Session)
{
    ZeroMemory(Session, sizeof(*Session));
    Session->Properties.Wnode.BufferSize = sizeof(*Session);
    Session->Properties.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    Session->Properties.LoggerNameOffset = FIELD_OFFSET(SESSION_PROPERTIES, Name);
    Session->Properties.LogFileNameOffset = FIELD_OFFSET(SESSION_PROPERTIES, FileName);
}

/* Parses a GUID with an optional level and flags */
static
BOOL
ParseProvider(
    _In_ PCWSTR Text,
    _Out_ GUID *Guid,
    _Out_ PULONG Level,
    _Out_ PULONG Flags)
{
    WCHAR GuidText[37];
    PWSTR End;

    *Level = TRACE_LEVEL_VERBOSE;
    *Flags = ~0UL;

    if (*Text == L'{')
        Text++;
    if (wcslen(Text) < _countof(GuidText) - 1)
        return FALSE;

    CopyMemory(GuidText, Text, sizeof(GuidText) - sizeof(WCHAR));
    GuidText[_countof(GuidText) - 1] = UNICODE_NULL;
    if (UuidFromStringW(GuidText, Guid) != RPC_S_OK)
        return FALSE;

    Text += _countof(GuidText) - 1;
    if (*Text == L'}')
        Text++;
    if (*Text == L':')
    {
        *Level = wcstoul(Text + 1, &End, 0);
        Text = End;
        if (*Text == L':')
        {
            *Flags = wcstoul(Text + 1, &End, 0);
            Text = End;
        }
    }

    return !*Text;
}

static
int
StopSession(
    _In_ PCWSTR Name)
{
    SESSION_PROPERTIES Session;
    ULONG Error;

    InitializeSession(&Session);
    Error = ControlTraceW(0,
                          GetSessionName(Name),
                          &Session.Properties,
                          EVENT_TRACE_CONTROL_STOP);
    if (Error != ERROR_SUCCESS)
        return Fail(L"Stopping the session", Error);

    ConPrintf(StdOut, L"Stopped %s", Session.Name);
    if (Session.FileName[0])
        ConPrintf(StdOut, L", the events are in %s", Session.FileName);
    ConPrintf(StdOut, L".\nEvents lost: %lu\n", Session.Properties.EventsLost);
    return 0;
}

static
int
StartSession(
    _In_ PCWSTR Name,
    _In_ int argc,
    _In_reads_(argc) WCHAR **argv)
{
    PCWSTR FileName = NULL;
    TRACEHANDLE Handle;
    ULONG Error, Level, Flags;
    SESSION_PROPERTIES Session;
    DWORD Length;
    GUID Guid;
    int i;

    /* Check everything first, so a typo doesn't leave a session behind */
    for (i = 0; i < argc; i += 2)
    {
        if ((i + 1 < argc) && !_wcsicmp(argv[i], L"-o"))
        {
            FileName = argv[i + 1];
        }
        else if ((i + 1 >= argc) ||
                 _wcsicmp(argv[i], L"-p") ||
                 !ParseProvider(argv[i + 1], &Guid, &Level, &Flags))
        {
            ConPrintf(StdErr, L"Bad argument: %s\n", argv[i]);
            return 1;
        }
        else if (IsKernelSession(Name))
        {
            ConPuts(StdErr, L"The kernel session can't have providers.\n");
            return 1;
        }
    }

    InitializeSession(&Session);
    Session.Properties.BufferSize = 64;
    Session.Properties.MinimumBuffers = 4;
    Session.Properties.MaximumBuffers = 64;
    Session.Properties.FlushTimer = 1;
    if (FileName)
    {
        Session.Properties.LogFileMode = EVENT_TRACE_FILE_MODE_SEQUENTIAL;
        Length = GetFullPathNameW(FileName, _countof(Session.FileName), Session.FileName, NULL);
        if (!Length || (Length >= _countof(Session.FileName)))
            return Fail(L"Finding the path of the file", Length ? ERROR_FILENAME_EXCED_RANGE :
                                                                  GetLastError());
    }
    else
    {
        Session.Properties.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
        Session.Properties.LogFileNameOffset = 0;
    }
    if (IsKernelSession(Name))
    {
        Session.Properties.Wnode.Guid = SystemTraceControlGuid;
        Session.Properties.EnableFlags =
            EVENT_TRACE_FLAG_PROCESS | EVENT_TRACE_FLAG_THREAD | EVENT_TRACE_FLAG_IMAGE_LOAD;
    }

    Error = StartTraceW(&Handle, GetSessionName(Name), &Session.Properties);
    if (Error != ERROR_SUCCESS)
        return Fail(L"Starting the session", Error);
    ConPrintf(StdOut, L"Started %s.\n", GetSessionName(Name));

    for (i = 0; i < argc; i += 2)
    {
        if (_wcsicmp(argv[i], L"-p"))
            continue;

        ParseProvider(argv[i + 1], &Guid, &Level, &Flags);
        Error = EnableTrace(TRUE, Flags, Level, &Guid, Handle);
        if (Error != ERROR_SUCCESS)
        {
            Fail(L"Turning on a provider", Error);
            StopSession(Name);
            return 1;
        }
    }

    return 0;
}

static
int
ListSessions(VOID)
{
    PEVENT_TRACE_PROPERTIES Array[MAX_SESSIONS];
    PSESSION_PROPERTIES Sessions;
    ULONG Error, Count = 0, i;

    Sessions = calloc(MAX_SESSIONS, sizeof(*Sessions));
    if (!Sessions)
        return Fail(L"Listing the sessions", ERROR_OUTOFMEMORY);

    for (i = 0; i < MAX_SESSIONS; i++)
    {
        InitializeSession(&Sessions[i]);
        Array[i] = &Sessions[i].Properties;
    }

    Error = QueryAllTracesW(Array, MAX_SESSIONS, &Count);
    if (Error != ERROR_SUCCESS)
    {
        free(Sessions);
        return Fail(L"Listing the sessions", Error);
    }

    for (i = 0; i < Count; i++)
    {
        ConPrintf(StdOut,
                  L"%s\n    File: %s\n    Buffers written: %lu, events lost: %lu\n",
                  Sessions[i].Name,
                  Sessions[i].FileName[0] ? Sessions[i].FileName : L"(none)",
                  Sessions[i].Properties.BuffersWritten,
                  Sessions[i].Properties.EventsLost);
    }
    ConPrintf(StdOut, L"%lu session(s)\n", Count);

    free(Sessions);
    return 0;
}

/* EVENTS *********************************************************************/

static
const UCHAR *
ReadBytes(
    _Inout_ PREADER Reader,
    _In_ ULONG Size)
{
    const UCHAR *Data = Reader->Data;

    if (Size > Reader->Left)
    {
        Reader->HasFailed = TRUE;
        Reader->Left = 0;
        return NULL;
    }

    Reader->Data += Size;
    Reader->Left -= Size;
    return Data;
}

static
ULONG
ReadUlong(
    _Inout_ PREADER Reader)
{
    const UCHAR *Data = ReadBytes(Reader, sizeof(ULONG));
    ULONG Value = 0;

    if (Data)
        CopyMemory(&Value, Data, sizeof(Value));
    return Value;
}

/* The file can come from a system with other pointers */
static
ULONG64
ReadPointer(
    _Inout_ PREADER Reader)
{
    const UCHAR *Data = ReadBytes(Reader, PointerSize);
    ULONG64 Value = 0;

    if (Data)
        CopyMemory(&Value, Data, PointerSize);
    return Value;
}

/* Reads the rest of a string that may lack its end */
static
VOID
ReadString(
    _Inout_ PREADER Reader,
    _Out_writes_z_(MAX_NAME) PWSTR String,
    _In_ BOOL IsAnsi)
{
    ULONG Size = IsAnsi ? sizeof(CHAR) : sizeof(WCHAR), Length = 0;
    const UCHAR *Data;
    WCHAR Char;

    while (Reader->Left >= Size)
    {
        Char = 0;
        Data = ReadBytes(Reader, Size);
        CopyMemory(&Char, Data, Size);
        if (!Char)
            break;
        if (Length < MAX_NAME - 1)
            String[Length++] = Char;
    }
    String[Length] = UNICODE_NULL;
}

static
PCWSTR
GetTypeName(
    _In_ UCHAR Type)
{
    switch (Type)
    {
        case EVENT_TRACE_TYPE_START:
            return L"start";
        case EVENT_TRACE_TYPE_END:
            return L"end";
        case EVENT_TRACE_TYPE_DC_START:
            return L"running at start";
        case EVENT_TRACE_TYPE_DC_END:
            return L"running at end";
        case EVENT_TRACE_TYPE_LOAD:
            return L"load";
        case 39:
            return L"defunct";
        default:
            return L"other";
    }
}

static
BOOL
ShowProcess(
    _In_ UCHAR Type,
    _Inout_ PREADER Reader)
{
    WCHAR Name[MAX_NAME], CommandLine[MAX_NAME];
    ULONG ProcessId, ParentId, SessionId, ExitStatus;
    const UCHAR *Sid;

    ReadPointer(Reader);
    ProcessId = ReadUlong(Reader);
    ParentId = ReadUlong(Reader);
    SessionId = ReadUlong(Reader);
    ExitStatus = ReadUlong(Reader);

    /* Either a 0, or a TOKEN_USER and its SID, which has the number of parts in its second byte */
    if ((Reader->Left >= sizeof(ULONG)) && !*(UNALIGNED const ULONG *)Reader->Data)
    {
        ReadUlong(Reader);
    }
    else
    {
        ReadBytes(Reader, 2 * PointerSize);
        Sid = ReadBytes(Reader, 8);
        if (Sid)
            ReadBytes(Reader, Sid[1] * sizeof(ULONG));
    }
    if (Reader->HasFailed)
        return FALSE;

    ReadString(Reader, Name, TRUE);
    ReadString(Reader, CommandLine, FALSE);
    ConPrintf(StdOut,
              L"Process %s: %s, id %lu, parent %lu, session %lu",
              GetTypeName(Type),
              Name,
              ProcessId,
              ParentId,
              SessionId);
    if (Type == EVENT_TRACE_TYPE_END)
        ConPrintf(StdOut, L", exit code 0x%lx", ExitStatus);
    if (CommandLine[0])
        ConPrintf(StdOut, L", command line: %s", CommandLine);
    ConPuts(StdOut, L"\n");
    return TRUE;
}

static
BOOL
ShowThread(
    _In_ UCHAR Type,
    _Inout_ PREADER Reader)
{
    ULONG ProcessId, ThreadId;
    ULONG64 StartAddress;

    ProcessId = ReadUlong(Reader);
    ThreadId = ReadUlong(Reader);

    /* Both stacks and the start address in ntdll or the kernel */
    ReadBytes(Reader, 5 * PointerSize);
    StartAddress = ReadPointer(Reader);
    if (Reader->HasFailed)
        return FALSE;

    ConPrintf(StdOut,
              L"Thread %s: id %lu, process %lu, start address 0x%I64x\n",
              GetTypeName(Type),
              ThreadId,
              ProcessId,
              StartAddress);
    return TRUE;
}

static
BOOL
ShowImage(
    _In_ UCHAR Type,
    _Inout_ PREADER Reader)
{
    WCHAR Name[MAX_NAME];
    ULONG64 Base, Size;
    ULONG ProcessId;

    Base = ReadPointer(Reader);
    Size = ReadPointer(Reader);
    ProcessId = ReadUlong(Reader);

    /* The checksum, the time, the default base and reserved fields */
    ReadBytes(Reader, 3 * sizeof(ULONG) + PointerSize + 4 * sizeof(ULONG));
    if (Reader->HasFailed)
        return FALSE;

    ReadString(Reader, Name, FALSE);
    ConPrintf(StdOut,
              L"Image %s: %s, process %lu, base 0x%I64x, size 0x%I64x\n",
              (Type == EVENT_TRACE_TYPE_END) ? L"unload" : GetTypeName(Type),
              Name,
              ProcessId,
              Base,
              Size);
    return TRUE;
}

/* Shows an event that this tool doesn't know */
static
VOID
ShowRawEvent(
    _In_ PEVENT_RECORD Event)
{
    PEVENT_DESCRIPTOR Descriptor = &Event->EventHeader.EventDescriptor;
    const GUID *Guid = &Event->EventHeader.ProviderId;
    USHORT Flags = Event->EventHeader.Flags;
    READER Reader = { Event->UserData, Event->UserDataLength, FALSE };
    const UCHAR *Data = Event->UserData;
    WCHAR Text[MAX_NAME];
    ULONG i;

    ConPrintf(StdOut,
              L"{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x} ",
              Guid->Data1, Guid->Data2, Guid->Data3,
              Guid->Data4[0], Guid->Data4[1], Guid->Data4[2], Guid->Data4[3],
              Guid->Data4[4], Guid->Data4[5], Guid->Data4[6], Guid->Data4[7]);

    if (Flags & EVENT_HEADER_FLAG_STRING_ONLY)
    {
        ReadString(&Reader, Text, FALSE);
        ConPrintf(StdOut, L"level %u: %s\n", Descriptor->Level, Text);
        return;
    }

    /* The type of a classic event is its opcode */
    if (Flags & EVENT_HEADER_FLAG_TRACE_MESSAGE)
        ConPrintf(StdOut, L"message %u", Descriptor->Id);
    else if (Flags & EVENT_HEADER_FLAG_CLASSIC_HEADER)
        ConPrintf(StdOut, L"type %u, level %u", Descriptor->Opcode, Descriptor->Level);
    else
        ConPrintf(StdOut, L"event %u, level %u", Descriptor->Id, Descriptor->Level);

    ConPrintf(StdOut, L", %u bytes", Event->UserDataLength);
    for (i = 0; i < min(Event->UserDataLength, MAX_RAW_BYTES); i++)
        ConPrintf(StdOut, i ? L" %02x" : L": %02x", Data[i]);
    ConPuts(StdOut, (Event->UserDataLength > MAX_RAW_BYTES) ? L" ...\n" : L"\n");
}

static
VOID
WINAPI
ShowEvent(
    _In_ PEVENT_RECORD Event)
{
    READER Reader = { Event->UserData, Event->UserDataLength, FALSE };
    PEVENT_HEADER Header = &Event->EventHeader;
    UCHAR Type = Header->EventDescriptor.Opcode;
    BOOL IsShown = FALSE;
    FILETIME LocalTime;
    SYSTEMTIME Time;

    /* The header of a file is shown before the events */
    if (IsEqualGUID(&Header->ProviderId, &EventTraceGuid) && (Type == EVENT_TRACE_TYPE_INFO))
        return;

    EventCount++;
    FileTimeToLocalFileTime((LPFILETIME)&Header->TimeStamp, &LocalTime);
    FileTimeToSystemTime(&LocalTime, &Time);
    ConPrintf(StdOut,
              L"%02u:%02u:%02u.%03u [%lu.%lu] ",
              Time.wHour,
              Time.wMinute,
              Time.wSecond,
              Time.wMilliseconds,
              Header->ProcessId,
              Header->ThreadId);

    if (Header->EventDescriptor.Version == KERNEL_EVENT_VERSION)
    {
        if (IsEqualGUID(&Header->ProviderId, &ProcessEventGuid))
            IsShown = ShowProcess(Type, &Reader);
        else if (IsEqualGUID(&Header->ProviderId, &ThreadEventGuid))
            IsShown = ShowThread(Type, &Reader);
        else if (IsEqualGUID(&Header->ProviderId, &ImageEventGuid))
            IsShown = ShowImage(Type, &Reader);
    }

    if (!IsShown)
        ShowRawEvent(Event);
}

static
BOOL
WINAPI
StopWatching(
    _In_ DWORD Event)
{
    UNREFERENCED_PARAMETER(Event);

    CloseTrace(WatchedTrace);
    return TRUE;
}

static
int
ShowEvents(
    _In_opt_ PWSTR FileName,
    _In_opt_ PWSTR SessionName)
{
    EVENT_TRACE_LOGFILEW Logfile;
    ULONG Error;

    ZeroMemory(&Logfile, sizeof(Logfile));
    Logfile.LogFileName = FileName;
    Logfile.LoggerName = SessionName;
    Logfile.EventRecordCallback = ShowEvent;
    Logfile.ProcessTraceMode = PROCESS_TRACE_MODE_EVENT_RECORD;
    if (SessionName)
        Logfile.ProcessTraceMode |= PROCESS_TRACE_MODE_REAL_TIME;

    WatchedTrace = OpenTraceW(&Logfile);
    if (WatchedTrace == INVALID_PROCESSTRACE_HANDLE)
        return Fail(L"Opening the trace", GetLastError());

    PointerSize = (Logfile.LogfileHeader.PointerSize == sizeof(ULONG64)) ? sizeof(ULONG64) :
                                                                           sizeof(ULONG);
    if (SessionName)
    {
        /* An application only gets events from its own system */
        PointerSize = sizeof(PVOID);
        SetConsoleCtrlHandler(StopWatching, TRUE);
    }
    else
    {
        ConPrintf(StdOut,
                  L"Windows %u.%u build %lu, %lu processor(s), %lu-bit, events lost: %lu\n\n",
                  Logfile.LogfileHeader.VersionDetail.MajorVersion,
                  Logfile.LogfileHeader.VersionDetail.MinorVersion,
                  Logfile.LogfileHeader.ProviderVersion,
                  Logfile.LogfileHeader.NumberOfProcessors,
                  PointerSize * 8,
                  Logfile.LogfileHeader.EventsLost);
    }

    Error = ProcessTrace(&WatchedTrace, 1, NULL, NULL);
    CloseTrace(WatchedTrace);

    /* That is Ctrl+C */
    if (SessionName && (Error == ERROR_CANCELLED))
        Error = ERROR_SUCCESS;
    if (Error != ERROR_SUCCESS)
        return Fail(L"Reading the events", Error);

    ConPrintf(StdOut, L"\n%lu event(s)\n", EventCount);
    return 0;
}

int
wmain(
    int argc,
    WCHAR **argv)
{
    ConInitStdStreams();

    if ((argc >= 3) && !_wcsicmp(argv[1], L"START"))
        return StartSession(argv[2], argc - 3, argv + 3);
    if ((argc == 3) && !_wcsicmp(argv[1], L"STOP"))
        return StopSession(argv[2]);
    if ((argc == 2) && !_wcsicmp(argv[1], L"LIST"))
        return ListSessions();
    if ((argc == 3) && !_wcsicmp(argv[1], L"SHOW"))
        return ShowEvents(argv[2], NULL);
    if ((argc == 3) && !_wcsicmp(argv[1], L"WATCH"))
        return ShowEvents(NULL, (PWSTR)GetSessionName(argv[2]));

    ShowHelp();
    return ((argc == 2) && !wcscmp(argv[1], L"/?")) ? 0 : 1;
}
