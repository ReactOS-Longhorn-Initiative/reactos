/*
 * PROJECT:     ReactOS Advapi32
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Reads the events of trace sessions, from log files or in real time
 * COPYRIGHT:   Copyright 2017 Mark Jansen <mark.jansen@reactos.org>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <advapi32.h>
#include <ndk/exfuncs.h>
#include <winioctl.h>
#include <initguid.h>
#include <wmistr.h>
#include <evntrace.h>
#include <wmiioctl.h>
#include <wmitracectl.h>
#include "wmi.h"

WINE_DEFAULT_DEBUG_CHANNEL(advapi);

#define TRACE_MAX_BUFFER_SIZE (1024 * 1024)
#define TRACE_REALTIME_BUFFER_SIZE 0x20000
#define TRACE_MAX_NAME_LENGTH 1024

/* An event record can't have more extended data items than this */
#define TRACE_MAX_EXTENDED_ITEMS 9

/* Logs of newer systems than Windows 2000 mark events with the size of their pointers */
#define TRACE_LAST_BUILD_WITHOUT_POINTER_SIZE 5000

DEFINE_GUID(ProcessEventGuid,
            0x3D6FA8D0, 0xFE05, 0x11D0, 0x9D, 0xDA, 0x00, 0xC0, 0x4F, 0xD7, 0xBA, 0x7C);
DEFINE_GUID(ThreadEventGuid,
            0x3D6FA8D1, 0xFE05, 0x11D0, 0x9D, 0xDA, 0x00, 0xC0, 0x4F, 0xD7, 0xBA, 0x7C);
DEFINE_GUID(ImageEventGuid,
            0x2CB15D1D, 0x5FC1, 0x11D2, 0xAB, 0xE1, 0x00, 0xA0, 0xC9, 0x11, 0xF5, 0x18);

/* QueryTraceW is forwarded to it */
ULONG
NTAPI
EtwQueryTraceW(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ PCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties);

/* An open trace, from OpenTrace to CloseTrace */
typedef struct _TRACE_READER
{
    LIST_ENTRY ListEntry;
    TRACEHANDLE Handle;
    BOOL IsProcessing;
    BOOL IsClosed;
    HANDLE CloseEvent;

    /* What the callbacks get. With an ANSI caller this really is an EVENT_TRACE_LOGFILEA */
    EVENT_TRACE_LOGFILEW Logfile;
    PWSTR FileName;
    PWSTR SessionName;
    PVOID CallerFileName;
    PVOID CallerSessionName;
    BOOL IsRealTime;
    BOOL HasRawTime;
    BOOL WantsRecords;

    /* Relates the clock of the session to the system time */
    ULONG ClockType;
    LONGLONG StartTime;
    LONGLONG StartClock;

    /* The first buffer of a file, the names in the header point to it */
    PWMI_TRACE_BUFFER FirstBuffer;
    HANDLE FileHandle;
} TRACE_READER, *PTRACE_READER;

/* An event record along with the extended data that it points to */
typedef struct _TRACE_RECORD
{
    EVENT_RECORD Record;
    EVENT_HEADER_EXTENDED_DATA_ITEM Items[TRACE_MAX_EXTENDED_ITEMS];
    EVENT_EXTENDED_ITEM_INSTANCE Instance;
} TRACE_RECORD, *PTRACE_RECORD;

/* A buffer of a log file, or one that arrived in real time and has Data */
typedef struct _TRACE_BUFFER_ENTRY
{
    PWMI_TRACE_BUFFER Data;
    ULONG Number;
    ULONG Processor;
    LONGLONG TimeStamp;
} TRACE_BUFFER_ENTRY, *PTRACE_BUFFER_ENTRY;

/* The events of one processor, which are in order */
typedef struct _TRACE_STREAM
{
    PTRACE_READER Reader;
    PTRACE_BUFFER_ENTRY Entries;
    ULONG EntryCount;
    ULONG NextEntry;
    ULONG Processor;

    PWMI_TRACE_BUFFER FileBuffer;
    PWMI_TRACE_BUFFER Buffer;
    ULONG Offset;
    ULONG NextOffset;
    LONGLONG Time;
} TRACE_STREAM, *PTRACE_STREAM;

typedef struct _TRACE_GUID_CALLBACK
{
    LIST_ENTRY ListEntry;
    GUID Guid;
    PEVENT_CALLBACK Callback;
} TRACE_GUID_CALLBACK, *PTRACE_GUID_CALLBACK;

/* Protects both lists and the state of the readers */
static CRITICAL_SECTION ReaderLock = { NULL, -1, 0, 0, 0, 0 };
static LIST_ENTRY ReaderList = { &ReaderList, &ReaderList };
static LIST_ENTRY GuidCallbackList = { &GuidCallbackList, &GuidCallbackList };
static TRACEHANDLE LastReaderHandle;

/* EVENTS *********************************************************************/

/**
 * @brief Turns the time stamp of an event into a system time.
 */
static
LONGLONG
ConvertTimeStamp(
    _In_ PTRACE_READER Reader,
    _In_ LONGLONG TimeStamp)
{
    PTRACE_LOGFILE_HEADER Header = &Reader->Logfile.LogfileHeader;
    LONGLONG Ticks = TimeStamp - Reader->StartClock;
    LONGLONG Frequency = 0;

    if (Reader->ClockType == WMI_TRACE_CLOCK_PERFORMANCE)
        Frequency = Header->PerfFreq.QuadPart;
    else if (Reader->ClockType == WMI_TRACE_CLOCK_CYCLES)
        Frequency = (LONGLONG)Header->CpuSpeedInMHz * 1000 * 1000;

    if (Frequency <= 0)
        return TimeStamp;

    return Reader->StartTime +
           Ticks / Frequency * 10000000 +
           Ticks % Frequency * 10000000 / Frequency;
}

/**
 * @brief Gets the size of the event at an offset, or 0 if there is none.
 */
static
ULONG
GetEventSize(
    _In_ PWMI_TRACE_BUFFER Buffer,
    _In_ ULONG Offset,
    _Out_ PULONG HeaderType)
{
    PWMI_TRACE_SYSTEM_EVENT Event = (PWMI_TRACE_SYSTEM_EVENT)((PUCHAR)Buffer + Offset);
    ULONG Room = Buffer->UsedSize - Offset;
    ULONG Marker, Size, MinimumSize;

    if ((Offset >= Buffer->UsedSize) || (Room < sizeof(WMI_TRACE_MESSAGE)))
        return 0;

    /* The size is in the lower half of the first field, only system events have it later */
    Marker = *(PULONG)Event >> 16;
    Size = (USHORT)*(PULONG)Event;
    *HeaderType = 0;

    if ((Marker & 0xFF00) == WMI_TRACE_IS_MESSAGE)
    {
        MinimumSize = sizeof(WMI_TRACE_MESSAGE);
    }
    else if ((Marker & 0xFF00) == WMI_TRACE_IS_EVENT)
    {
        *HeaderType = Marker & 0xFF;
        switch (*HeaderType)
        {
            case WMI_TRACE_HEADER_SYSTEM32:
            case WMI_TRACE_HEADER_SYSTEM64:
                Size = Event->Size;
                MinimumSize = sizeof(*Event);
                break;

            case WMI_TRACE_HEADER_COMPACT32:
            case WMI_TRACE_HEADER_COMPACT64:
                Size = Event->Size;
                MinimumSize = FIELD_OFFSET(WMI_TRACE_SYSTEM_EVENT, KernelTime);
                break;

            case WMI_TRACE_HEADER_FULL32:
            case WMI_TRACE_HEADER_FULL64:
                MinimumSize = sizeof(EVENT_TRACE_HEADER);
                break;

            case WMI_TRACE_HEADER_INSTANCE32:
            case WMI_TRACE_HEADER_INSTANCE64:
                MinimumSize = sizeof(WMI_TRACE_INSTANCE_EVENT);
                break;

            case WMI_TRACE_HEADER_PROVIDER32:
            case WMI_TRACE_HEADER_PROVIDER64:
                MinimumSize = sizeof(EVENT_HEADER);
                break;

            case WMI_TRACE_HEADER_FAILED:
                MinimumSize = sizeof(WMI_TRACE_MESSAGE);
                break;

            default:
                return 0;
        }
    }
    else
    {
        return 0;
    }

    return ((Size >= MinimumSize) && (Size <= Room)) ? Size : 0;
}

static
const GUID *
GetGroupGuid(
    _In_ PWMI_TRACE_SYSTEM_EVENT Event)
{
    static const GUID NullGuid;

    switch (Event->Group)
    {
        case WMI_TRACE_GROUP_FILE_HEADER:
            return &EventTraceGuid;

        case WMI_TRACE_GROUP_PROCESS:
            /* Images are loaded into processes, so old versions put them here */
            return (Event->Type == EVENT_TRACE_TYPE_LOAD) ? &ImageEventGuid : &ProcessEventGuid;

        case WMI_TRACE_GROUP_THREAD:
            return &ThreadEventGuid;

        case WMI_TRACE_GROUP_IMAGE:
            return &ImageEventGuid;

        default:
            return &NullGuid;
    }
}

static
VOID
ReadSystemEvent(
    _In_ PWMI_TRACE_SYSTEM_EVENT Event,
    _In_ ULONG HeaderType,
    _Out_ PEVENT_TRACE Trace)
{
    ULONG HeaderSize = sizeof(*Event);

    Trace->Header.Size = Event->Size;
    Trace->Header.Class.Type = Event->Type;
    Trace->Header.Class.Version = Event->Version;
    Trace->Header.ThreadId = Event->ThreadId;
    Trace->Header.ProcessId = Event->ProcessId;
    Trace->Header.TimeStamp = Event->TimeStamp;
    Trace->Header.Guid = *GetGroupGuid(Event);

    if ((HeaderType == WMI_TRACE_HEADER_SYSTEM32) || (HeaderType == WMI_TRACE_HEADER_SYSTEM64))
    {
        Trace->Header.KernelTime = Event->KernelTime;
        Trace->Header.UserTime = Event->UserTime;
    }
    else
    {
        Trace->Header.FieldTypeFlags = EVENT_TRACE_USE_NOCPUTIME;
        HeaderSize = FIELD_OFFSET(WMI_TRACE_SYSTEM_EVENT, KernelTime);
    }

    if (Event->Size > HeaderSize)
    {
        Trace->MofData = (PUCHAR)Event + HeaderSize;
        Trace->MofLength = Event->Size - HeaderSize;
    }
}

/**
 * @brief Reads the fields of a message that the flags announce. The data starts with them.
 * @return The size of the fields.
 */
static
ULONG
ReadMessage(
    _In_ PWMI_TRACE_MESSAGE Message,
    _Out_ PEVENT_TRACE Trace)
{
    PUCHAR Field = (PUCHAR)(Message + 1);
    ULONG Left = Message->Size - sizeof(*Message);
    ULONG Flags = Message->Flags;
    struct
    {
        ULONG Flag;
        PVOID Output;
        ULONG Size;
    } Fields[] =
    {
        { TRACE_MESSAGE_SEQUENCE, &Trace->InstanceId, sizeof(ULONG) },
        { TRACE_MESSAGE_COMPONENTID, &Trace->Header.Guid.Data1, sizeof(ULONG) },
        { TRACE_MESSAGE_GUID, &Trace->Header.Guid, sizeof(GUID) },
        { TRACE_MESSAGE_TIMESTAMP, &Trace->Header.TimeStamp, sizeof(LARGE_INTEGER) },
        { TRACE_MESSAGE_SYSTEMINFO, &Trace->Header.ThreadId, 2 * sizeof(ULONG) },
    };
    ULONG i;

    Trace->Header.Size = Message->Size;
    Trace->Header.Version = Message->Number | (Flags << 16);
    Trace->MofData = Field;
    Trace->MofLength = Left;

    if (Flags & TRACE_MESSAGE_COMPONENTID)
        Flags &= ~TRACE_MESSAGE_GUID;
    if (Flags & TRACE_MESSAGE_PERFORMANCE_TIMESTAMP)
        Flags |= TRACE_MESSAGE_TIMESTAMP;

    for (i = 0; i < RTL_NUMBER_OF(Fields); i++)
    {
        if (!(Flags & Fields[i].Flag))
            continue;
        if (Left < Fields[i].Size)
            break;

        CopyMemory(Fields[i].Output, Field, Fields[i].Size);
        Field += Fields[i].Size;
        Left -= Fields[i].Size;
    }

    return Trace->MofLength - Left;
}

/**
 * @brief Reads an event with a descriptor. The data starts with the extended items.
 */
static
VOID
ReadProviderEvent(
    _In_ PEVENT_HEADER Event,
    _Out_ PEVENT_TRACE Trace)
{
    Trace->Header.Size = Event->Size;
    Trace->Header.Class.Type = Event->EventDescriptor.Opcode;
    Trace->Header.Class.Level = Event->EventDescriptor.Level;
    Trace->Header.Class.Version = Event->EventDescriptor.Version;
    Trace->Header.ThreadId = Event->ThreadId;
    Trace->Header.ProcessId = Event->ProcessId;
    Trace->Header.TimeStamp = Event->TimeStamp;
    Trace->Header.Guid = Event->ProviderId;
    Trace->Header.KernelTime = Event->KernelTime;
    Trace->Header.UserTime = Event->UserTime;

    if (Event->Size > sizeof(*Event))
    {
        Trace->MofData = Event + 1;
        Trace->MofLength = Event->Size - sizeof(*Event);
    }
}

/**
 * @brief Turns an event in a buffer into the form that callbacks get. The time isn't converted.
 */
static
VOID
ReadEvent(
    _In_ PWMI_TRACE_BUFFER Buffer,
    _In_ ULONG Offset,
    _Out_ PEVENT_TRACE Trace)
{
    PVOID Event = (PUCHAR)Buffer + Offset;
    PWMI_TRACE_INSTANCE_EVENT Instance = Event;
    ULONG HeaderType, HeaderSize, Size;

    ZeroMemory(Trace, sizeof(*Trace));
    Trace->ClientContext = Buffer->Wnode.ClientContext;

    Size = GetEventSize(Buffer, Offset, &HeaderType);
    if (!HeaderType)
    {
        ReadMessage(Event, Trace);
        return;
    }

    if (HeaderType < WMI_TRACE_HEADER_FULL32)
    {
        ReadSystemEvent(Event, HeaderType, Trace);
        return;
    }

    if ((HeaderType == WMI_TRACE_HEADER_PROVIDER32) || (HeaderType == WMI_TRACE_HEADER_PROVIDER64))
    {
        ReadProviderEvent(Event, Trace);
        return;
    }

    HeaderSize = sizeof(EVENT_TRACE_HEADER);
    CopyMemory(&Trace->Header, Event, HeaderSize);
    Trace->Header.FieldTypeFlags = 0;
    if ((HeaderType == WMI_TRACE_HEADER_INSTANCE32) || (HeaderType == WMI_TRACE_HEADER_INSTANCE64))
    {
        HeaderSize = sizeof(*Instance);
        Trace->InstanceId = Instance->InstanceId;
        Trace->ParentInstanceId = Instance->ParentInstanceId;
        Trace->ParentGuid = Instance->ParentGuid;
    }

    if (Size > HeaderSize)
    {
        Trace->MofData = (PUCHAR)Event + HeaderSize;
        Trace->MofLength = Size - HeaderSize;
    }
}

/* EVENT RECORDS **************************************************************/

static
VOID
AddExtendedItem(
    _Inout_ PTRACE_RECORD Record,
    _In_ USHORT Type,
    _In_ PVOID Data,
    _In_ USHORT DataSize)
{
    PEVENT_HEADER_EXTENDED_DATA_ITEM Item = &Record->Items[Record->Record.ExtendedDataCount++];

    Item->ExtType = Type;
    Item->DataSize = DataSize;
    Item->DataPtr = (ULONG_PTR)Data;
    Record->Record.ExtendedData = Record->Items;
    Record->Record.EventHeader.Flags |= EVENT_HEADER_FLAG_EXTENDED_INFO;
}

static
VOID
SetRecordData(
    _Inout_ PEVENT_RECORD Record,
    _In_ PVOID Event,
    _In_ ULONG Offset)
{
    /* The extra data isn't part of it, even if there is nothing else */
    Record->UserData = NULL;
    Record->UserDataLength = 0;
    if (Record->EventHeader.Size <= Offset)
        return;

    Record->UserData = (PUCHAR)Event + Offset;
    Record->UserDataLength = (USHORT)(Record->EventHeader.Size - Offset);
}

/**
 * @brief Reads the extended items and the data of an event with a descriptor.
 */
static
BOOL
RecordProviderEvent(
    _In_ PEVENT_HEADER Event,
    _Inout_ PTRACE_RECORD Record)
{
    PWMI_TRACE_EVENT_EXTENSION Extension;
    ULONG Offset = sizeof(*Event);
    BOOL HasNext = !!(Event->Flags & EVENT_HEADER_FLAG_EXTENDED_INFO);

    Record->Record.EventHeader = *Event;
    Record->Record.EventHeader.HeaderType = 0;

    while (HasNext)
    {
        if ((Offset + sizeof(*Extension) > Event->Size) ||
            (Record->Record.ExtendedDataCount >= TRACE_MAX_EXTENDED_ITEMS))
        {
            return FALSE;
        }

        Extension = (PWMI_TRACE_EVENT_EXTENSION)((PUCHAR)Event + Offset);
        if ((Extension->Size < sizeof(*Extension)) ||
            (Extension->Size % WMI_TRACE_ALIGNMENT) ||
            (Extension->Size > Event->Size - Offset) ||
            (Extension->DataSize > Extension->Size - sizeof(*Extension)))
        {
            return FALSE;
        }

        AddExtendedItem(Record, Extension->Type, Extension + 1, Extension->DataSize);
        Offset += Extension->Size;
        HasNext = Extension->HasNext & 1;
    }

    SetRecordData(&Record->Record, Event, Offset);
    return TRUE;
}

static
VOID
RecordMessage(
    _In_ PTRACE_READER Reader,
    _In_ PWMI_TRACE_MESSAGE Message,
    _Inout_ PEVENT_RECORD Record)
{
    PEVENT_HEADER Header = &Record->EventHeader;
    EVENT_TRACE Trace = { { 0 } };
    ULONG FieldsSize;

    FieldsSize = ReadMessage(Message, &Trace);
    Header->EventDescriptor.Id = Message->Number;
    Header->EventProperty = Message->Flags;
    Header->Flags |= EVENT_HEADER_FLAG_TRACE_MESSAGE;
    if (Message->Flags & TRACE_MESSAGE_POINTER32)
        Header->Flags |= EVENT_HEADER_FLAG_32_BIT_HEADER;
    else if (Message->Flags & TRACE_MESSAGE_POINTER64)
        Header->Flags |= EVENT_HEADER_FLAG_64_BIT_HEADER;

    /* Without a sequence in the session, the number means nothing */
    if (Reader->Logfile.LogfileHeader.LogFileMode &
        (EVENT_TRACE_USE_GLOBAL_SEQUENCE | EVENT_TRACE_USE_LOCAL_SEQUENCE))
    {
        Header->ActivityId.Data1 = Trace.InstanceId;
    }

    SetRecordData(Record, Message, sizeof(*Message) + FieldsSize);
}

/**
 * @brief Turns the current event into a record. Fails if the event is damaged.
 */
static
BOOL
ReadRecord(
    _In_ PTRACE_STREAM Stream,
    _In_ PEVENT_TRACE Trace,
    _Out_ PTRACE_RECORD Record)
{
    PTRACE_READER Reader = Stream->Reader;
    PVOID Event = (PUCHAR)Stream->Buffer + Stream->Offset;
    PEVENT_HEADER Header = &Record->Record.EventHeader;
    BOOL HasPointerSize = (Reader->Logfile.LogfileHeader.ProviderVersion >
                           TRACE_LAST_BUILD_WITHOUT_POINTER_SIZE);
    ULONG HeaderType;

    ZeroMemory(Record, sizeof(*Record));
    GetEventSize(Stream->Buffer, Stream->Offset, &HeaderType);

    Record->Record.UserContext = Reader->Logfile.Context;
    CopyMemory(&Record->Record.BufferContext,
               &Stream->Buffer->Wnode.ClientContext,
               sizeof(Record->Record.BufferContext));

    Header->Size = Trace->Header.Size;
    Header->Flags = EVENT_HEADER_FLAG_CLASSIC_HEADER;
    Header->ThreadId = Trace->Header.ThreadId;
    Header->ProcessId = Trace->Header.ProcessId;
    Header->ProviderId = Trace->Header.Guid;
    Header->EventDescriptor.Version = (UCHAR)Trace->Header.Class.Version;
    Header->EventDescriptor.Opcode = Trace->Header.Class.Type;
    Header->EventDescriptor.Level = Trace->Header.Class.Level;
    Header->KernelTime = Trace->Header.KernelTime;
    Header->UserTime = Trace->Header.UserTime;
    Record->Record.UserData = Trace->MofData;
    Record->Record.UserDataLength = (USHORT)Trace->MofLength;

    switch (HeaderType)
    {
        case 0:
            Header->EventDescriptor.Version = 0;
            Header->EventDescriptor.Opcode = 0;
            Header->EventDescriptor.Level = 0;
            RecordMessage(Reader, Event, &Record->Record);
            break;

        case WMI_TRACE_HEADER_COMPACT32:
        case WMI_TRACE_HEADER_COMPACT64:
            Header->Flags |= EVENT_HEADER_FLAG_NO_CPUTIME;
            break;

        case WMI_TRACE_HEADER_INSTANCE32:
        case WMI_TRACE_HEADER_INSTANCE64:
            Record->Instance.InstanceId = Trace->InstanceId;
            Record->Instance.ParentInstanceId = Trace->ParentInstanceId;
            Record->Instance.ParentGuid = Trace->ParentGuid;
            AddExtendedItem(Record,
                            EVENT_HEADER_EXT_TYPE_INSTANCE_INFO,
                            &Record->Instance,
                            sizeof(Record->Instance));
            break;

        case WMI_TRACE_HEADER_PROVIDER32:
        case WMI_TRACE_HEADER_PROVIDER64:
            if (!RecordProviderEvent(Event, Record))
                return FALSE;
            HasPointerSize = TRUE;
            break;
    }

    Header->TimeStamp = Trace->Header.TimeStamp;
    if (Reader->Logfile.LogfileHeader.LogFileMode & EVENT_TRACE_PRIVATE_LOGGER_MODE)
        Header->Flags |= EVENT_HEADER_FLAG_PRIVATE_SESSION;

    if (!HeaderType || !HasPointerSize)
        return TRUE;

    if ((HeaderType == WMI_TRACE_HEADER_SYSTEM64) || (HeaderType == WMI_TRACE_HEADER_COMPACT64) ||
        (HeaderType == WMI_TRACE_HEADER_FULL64) || (HeaderType == WMI_TRACE_HEADER_INSTANCE64) ||
        (HeaderType == WMI_TRACE_HEADER_PROVIDER64))
    {
        Header->Flags |= EVENT_HEADER_FLAG_64_BIT_HEADER;
    }
    else
    {
        Header->Flags |= EVENT_HEADER_FLAG_32_BIT_HEADER;
    }

    return TRUE;
}

/* CALLBACKS ******************************************************************/

static
PEVENT_CALLBACK
FindGuidCallback(
    _In_ const GUID *Guid)
{
    PEVENT_CALLBACK Callback = NULL;
    PTRACE_GUID_CALLBACK Entry;
    PLIST_ENTRY ListEntry;

    EnterCriticalSection(&ReaderLock);
    for (ListEntry = GuidCallbackList.Flink;
         ListEntry != &GuidCallbackList;
         ListEntry = ListEntry->Flink)
    {
        Entry = CONTAINING_RECORD(ListEntry, TRACE_GUID_CALLBACK, ListEntry);
        if (IsEqualGUID(&Entry->Guid, Guid))
        {
            Callback = Entry->Callback;
            break;
        }
    }
    LeaveCriticalSection(&ReaderLock);

    return Callback;
}

/* STREAMS ********************************************************************/

static
ULONG
ReadTraceBuffer(
    _In_ HANDLE FileHandle,
    _In_ ULONGLONG Offset,
    _Out_writes_bytes_(Size) PVOID Buffer,
    _In_ ULONG Size)
{
    OVERLAPPED Overlapped = { 0 };
    DWORD Read;

    Overlapped.Offset = (ULONG)Offset;
    Overlapped.OffsetHigh = (ULONG)(Offset >> 32);
    if (!ReadFile(FileHandle, Buffer, Size, &Read, &Overlapped))
        return GetLastError();

    return (Read == Size) ? ERROR_SUCCESS : ERROR_HANDLE_EOF;
}

/**
 * @brief Goes to the next event of a stream if the current buffer has one more.
 */
static
BOOL
SelectEvent(
    _Inout_ PTRACE_STREAM Stream,
    _In_ ULONG Offset)
{
    ULONG Size, HeaderType;
    EVENT_TRACE Trace;

    /* The kernel leaves a mark where it couldn't finish an event */
    for (;;)
    {
        Size = GetEventSize(Stream->Buffer, Offset, &HeaderType);
        if (!Size)
            return FALSE;
        if (HeaderType != WMI_TRACE_HEADER_FAILED)
            break;

        Offset += ALIGN_UP_BY(Size, WMI_TRACE_ALIGNMENT);
    }

    /* Not every message has a time, those come right after the event before them */
    ReadEvent(Stream->Buffer, Offset, &Trace);
    if (Trace.Header.TimeStamp.QuadPart)
        Stream->Time = ConvertTimeStamp(Stream->Reader, Trace.Header.TimeStamp.QuadPart);

    Stream->Offset = Offset;
    Stream->NextOffset = Offset + ALIGN_UP_BY(Size, WMI_TRACE_ALIGNMENT);
    return TRUE;
}

/**
 * @brief Tells the application that it got all events of a buffer. It can stop the processing.
 */
static
ULONG
FinishBuffer(
    _Inout_ PTRACE_STREAM Stream)
{
    PEVENT_TRACE_LOGFILEW Logfile = &Stream->Reader->Logfile;
    PWMI_TRACE_BUFFER Buffer = Stream->Buffer;

    Stream->Buffer = NULL;
    Logfile->BuffersRead++;
    Logfile->Filled = Buffer->UsedSize;

    if (Logfile->BufferCallback && !Logfile->BufferCallback(Logfile))
        return ERROR_CANCELLED;

    return Stream->Reader->IsClosed ? ERROR_CANCELLED : ERROR_SUCCESS;
}

/**
 * @brief Goes to the first event of the next buffers that has one. Without one Buffer is NULL.
 */
static
ULONG
SelectNextBuffer(
    _Inout_ PTRACE_STREAM Stream)
{
    ULONG BufferSize = Stream->Reader->Logfile.LogfileHeader.BufferSize;
    PTRACE_BUFFER_ENTRY Entry;
    ULONG Error;

    while (Stream->NextEntry < Stream->EntryCount)
    {
        Entry = &Stream->Entries[Stream->NextEntry++];
        if (Entry->Processor != Stream->Processor)
            continue;

        Stream->Buffer = Entry->Data;
        if (!Stream->Buffer)
        {
            Error = ReadTraceBuffer(Stream->Reader->FileHandle,
                                    (ULONGLONG)Entry->Number * BufferSize,
                                    Stream->FileBuffer,
                                    BufferSize);
            if (Error != ERROR_SUCCESS)
                return Error;

            Stream->Buffer = Stream->FileBuffer;
            if (Stream->Buffer->UsedSize > BufferSize)
                Stream->Buffer->UsedSize = BufferSize;
        }

        if (SelectEvent(Stream, sizeof(WMI_TRACE_BUFFER)))
            return ERROR_SUCCESS;

        Error = FinishBuffer(Stream);
        if (Error != ERROR_SUCCESS)
            return Error;
    }

    return ERROR_SUCCESS;
}

static
VOID
DeliverEvent(
    _In_ PTRACE_STREAM Stream)
{
    PTRACE_READER Reader = Stream->Reader;
    PEVENT_TRACE_LOGFILEW Logfile = &Reader->Logfile;
    PEVENT_TRACE Trace = &Logfile->CurrentEvent;
    PEVENT_CALLBACK GuidCallback;
    TRACE_RECORD Record;

    ReadEvent(Stream->Buffer, Stream->Offset, Trace);
    if (!Reader->HasRawTime && Trace->Header.TimeStamp.QuadPart)
        Trace->Header.TimeStamp.QuadPart = Stream->Time;
    Logfile->CurrentTime = Stream->Time;

    if (Reader->WantsRecords)
    {
        if (ReadRecord(Stream, Trace, &Record) && Logfile->EventRecordCallback)
            Logfile->EventRecordCallback(&Record.Record);
        return;
    }

    GuidCallback = FindGuidCallback(&Trace->Header.Guid);
    if (Logfile->EventCallback)
        Logfile->EventCallback(Trace);
    if (GuidCallback)
        GuidCallback(Trace);
}

/**
 * @brief Delivers the events of all streams in the order in which they happened.
 */
static
ULONG
ProcessStreams(
    _Inout_updates_(StreamCount) PTRACE_STREAM Streams,
    _In_ ULONG StreamCount,
    _In_ LONGLONG StartTime,
    _In_ LONGLONG EndTime)
{
    PTRACE_STREAM Stream;
    ULONG Error, i;

    for (i = 0; i < StreamCount; i++)
    {
        Error = SelectNextBuffer(&Streams[i]);
        if (Error != ERROR_SUCCESS)
            return Error;
    }

    for (;;)
    {
        Stream = NULL;
        for (i = 0; i < StreamCount; i++)
        {
            if (Streams[i].Buffer && (!Stream || (Streams[i].Time < Stream->Time)))
                Stream = &Streams[i];
        }

        if (!Stream)
            return ERROR_SUCCESS;

        if ((Stream->Time >= StartTime) && (Stream->Time <= EndTime))
            DeliverEvent(Stream);

        if (SelectEvent(Stream, Stream->NextOffset))
            continue;

        Error = FinishBuffer(Stream);
        if (Error == ERROR_SUCCESS)
            Error = SelectNextBuffer(Stream);
        if (Error != ERROR_SUCCESS)
            return Error;
    }
}

/**
 * @brief Adds a stream for each processor that filled at least one of the buffers.
 */
static
ULONG
AddStreams(
    _In_ PTRACE_READER Reader,
    _In_reads_(EntryCount) PTRACE_BUFFER_ENTRY Entries,
    _In_ ULONG EntryCount,
    _Inout_ PTRACE_STREAM *Streams,
    _Inout_ PULONG StreamCount)
{
    ULONG BufferSize = Reader->Logfile.LogfileHeader.BufferSize;
    ULONG FirstStream = *StreamCount;
    PTRACE_STREAM NewStreams, Stream;
    ULONG i, j;

    for (i = 0; i < EntryCount; i++)
    {
        for (j = FirstStream; j < *StreamCount; j++)
        {
            if ((*Streams)[j].Processor == Entries[i].Processor)
                break;
        }
        if (j < *StreamCount)
            continue;

        if (*Streams)
        {
            NewStreams = HeapReAlloc(GetProcessHeap(),
                                     HEAP_ZERO_MEMORY,
                                     *Streams,
                                     (*StreamCount + 1) * sizeof(*Stream));
        }
        else
        {
            NewStreams = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*Stream));
        }
        if (!NewStreams)
            return ERROR_OUTOFMEMORY;

        *Streams = NewStreams;
        Stream = &NewStreams[(*StreamCount)++];
        Stream->Reader = Reader;
        Stream->Entries = Entries;
        Stream->EntryCount = EntryCount;
        Stream->Processor = Entries[i].Processor;
        if (Reader->IsRealTime)
            continue;

        Stream->FileBuffer = HeapAlloc(GetProcessHeap(), 0, BufferSize);
        if (!Stream->FileBuffer)
            return ERROR_OUTOFMEMORY;
    }

    return ERROR_SUCCESS;
}

static
VOID
FreeStreams(
    _In_opt_ PTRACE_STREAM Streams,
    _In_ ULONG StreamCount)
{
    ULONG i;

    for (i = 0; i < StreamCount; i++)
    {
        if (Streams[i].FileBuffer)
            HeapFree(GetProcessHeap(), 0, Streams[i].FileBuffer);
    }

    if (Streams)
        HeapFree(GetProcessHeap(), 0, Streams);
}

/* LOG FILES ******************************************************************/

/**
 * @brief Gets the length of a string, or MaximumLength if it doesn't end before that.
 */
static
ULONG
GetBoundedLength(
    _In_reads_(MaximumLength) PCWSTR String,
    _In_ ULONG MaximumLength)
{
    ULONG Length = 0;

    while ((Length < MaximumLength) && String[Length])
        Length++;

    return Length;
}

/**
 * @brief Copies the header of a log file, which can come from a system with other pointers.
 */
static
VOID
ReadLogHeader(
    _In_ PVOID FileHeader,
    _In_ ULONG Size,
    _Out_ PTRACE_LOGFILE_HEADER Header)
{
    PTRACE_LOGFILE_HEADER32 Header32 = FileHeader;
    PTRACE_LOGFILE_HEADER64 Header64 = FileHeader;
    BOOL Is64Bit = (Header64->PointerSize == sizeof(ULONG64));
    ULONG HeaderSize = Is64Bit ? sizeof(*Header64) : sizeof(*Header32);
    PWCHAR Names = (PWCHAR)((PUCHAR)FileHeader + HeaderSize);
    ULONG MaximumLength = (Size - HeaderSize) / sizeof(WCHAR);
    ULONG NameLength;

    ZeroMemory(Header, sizeof(*Header));
    CopyMemory(Header, FileHeader, FIELD_OFFSET(TRACE_LOGFILE_HEADER, LoggerName));
    CopyMemory(&Header->TimeZone,
               Is64Bit ? (PVOID)&Header64->TimeZone : (PVOID)&Header32->TimeZone,
               sizeof(Header->TimeZone));
    Header->BootTime = Is64Bit ? Header64->BootTime : Header32->BootTime;
    Header->PerfFreq = Is64Bit ? Header64->PerfFreq : Header32->PerfFreq;
    Header->StartTime = Is64Bit ? Header64->StartTime : Header32->StartTime;
    Header->ReservedFlags = Is64Bit ? Header64->ReservedFlags : Header32->ReservedFlags;
    Header->BuffersLost = Is64Bit ? Header64->BuffersLost : Header32->BuffersLost;

    /* Both names follow the header */
    NameLength = GetBoundedLength(Names, MaximumLength);
    if (NameLength == MaximumLength)
        return;
    Header->LoggerName = Names;

    Names += NameLength + 1;
    MaximumLength -= NameLength + 1;
    if (GetBoundedLength(Names, MaximumLength) < MaximumLength)
        Header->LogFileName = Names;
}

/**
 * @brief Reads the first buffer of a log file, and everything that the other ones depend on.
 */
static
ULONG
OpenLogFile(
    _Inout_ PTRACE_READER Reader)
{
    const ULONG HeaderOffset = sizeof(WMI_TRACE_BUFFER) + sizeof(WMI_TRACE_SYSTEM_EVENT);
    PTRACE_LOGFILE_HEADER Header = &Reader->Logfile.LogfileHeader;
    WMI_TRACE_BUFFER Start;
    PWMI_TRACE_SYSTEM_EVENT Event;
    ULONG Error, HeaderType, Size;

    if (!Reader->FileName || !*Reader->FileName)
        return ERROR_BAD_PATHNAME;

    if (!Reader->FileHandle)
    {
        Reader->FileHandle = CreateFileW(Reader->FileName,
                                         GENERIC_READ,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         NULL,
                                         OPEN_EXISTING,
                                         FILE_ATTRIBUTE_NORMAL,
                                         NULL);
        if (Reader->FileHandle == INVALID_HANDLE_VALUE)
        {
            Reader->FileHandle = NULL;
            return GetLastError();
        }
    }

    /* A second look at the file only picks up its size, the session may be over by now */
    if (Reader->FirstBuffer)
        HeapFree(GetProcessHeap(), 0, Reader->FirstBuffer);
    Reader->FirstBuffer = NULL;

    Error = ReadTraceBuffer(Reader->FileHandle, 0, &Start, sizeof(Start));
    if (Error != ERROR_SUCCESS)
        return (Error == ERROR_HANDLE_EOF) ? ERROR_FILE_CORRUPT : Error;

    Size = Start.Wnode.BufferSize;
    if ((Size < 1024) || (Size > TRACE_MAX_BUFFER_SIZE) ||
        (Start.UsedSize > Size) ||
        (Start.UsedSize < HeaderOffset + sizeof(TRACE_LOGFILE_HEADER64)))
    {
        return ERROR_FILE_CORRUPT;
    }

    Reader->FirstBuffer = HeapAlloc(GetProcessHeap(), 0, Size);
    if (!Reader->FirstBuffer)
        return ERROR_OUTOFMEMORY;

    Error = ReadTraceBuffer(Reader->FileHandle, 0, Reader->FirstBuffer, Size);
    if (Error != ERROR_SUCCESS)
        return (Error == ERROR_HANDLE_EOF) ? ERROR_FILE_CORRUPT : Error;
    Reader->FirstBuffer->UsedSize = Start.UsedSize;

    Event = (PWMI_TRACE_SYSTEM_EVENT)(Reader->FirstBuffer + 1);
    if (!GetEventSize(Reader->FirstBuffer, sizeof(WMI_TRACE_BUFFER), &HeaderType) ||
        ((HeaderType != WMI_TRACE_HEADER_SYSTEM32) && (HeaderType != WMI_TRACE_HEADER_SYSTEM64)) ||
        (Event->Group != WMI_TRACE_GROUP_FILE_HEADER) ||
        (Event->Type != EVENT_TRACE_TYPE_INFO))
    {
        return ERROR_FILE_CORRUPT;
    }

    ReadLogHeader(Event + 1, Start.UsedSize - HeaderOffset, Header);
    if (Header->BufferSize != Size)
        return ERROR_FILE_CORRUPT;

    Reader->ClockType = Header->ReservedFlags;
    Reader->StartTime = Header->StartTime.QuadPart;
    Reader->StartClock = Event->TimeStamp.QuadPart;
    Reader->Logfile.BufferSize = Size;
    Reader->Logfile.EventsLost = Header->EventsLost;
    Reader->Logfile.IsKernelTrace =
        ((Start.Wnode.ClientContext >> 16) == WMI_KERNEL_SESSION_HANDLE);
    return ERROR_SUCCESS;
}

static
int
__cdecl
CompareBufferEntries(
    const void *First,
    const void *Second)
{
    const TRACE_BUFFER_ENTRY *FirstEntry = First, *SecondEntry = Second;

    if (FirstEntry->TimeStamp != SecondEntry->TimeStamp)
        return (FirstEntry->TimeStamp < SecondEntry->TimeStamp) ? -1 : 1;

    return (FirstEntry->Number < SecondEntry->Number) ? -1 : 1;
}

/**
 * @brief Finds out which processor filled each of the buffers in a log file.
 */
static
ULONG
ListFileBuffers(
    _In_ PTRACE_READER Reader,
    _Outptr_ PTRACE_BUFFER_ENTRY *Entries,
    _Out_ PULONG EntryCount)
{
    PTRACE_LOGFILE_HEADER Header = &Reader->Logfile.LogfileHeader;
    PTRACE_BUFFER_ENTRY NewEntries;
    WMI_TRACE_BUFFER Buffer;
    LARGE_INTEGER FileSize;
    ULONGLONG BufferCount;
    ULONG Count = 0, i;

    if (!GetFileSizeEx(Reader->FileHandle, &FileSize))
        return GetLastError();

    BufferCount = FileSize.QuadPart / Header->BufferSize;

    /* A circular file has all its buffers in use, even if more were written */
    if (Header->EndTime.QuadPart && (Header->BuffersWritten < BufferCount))
        BufferCount = Header->BuffersWritten;
    if (BufferCount > MAXLONG / sizeof(*NewEntries))
        return ERROR_FILE_CORRUPT;

    NewEntries = HeapAlloc(GetProcessHeap(), 0, max((ULONG)BufferCount, 1) * sizeof(*NewEntries));
    if (!NewEntries)
        return ERROR_OUTOFMEMORY;

    for (i = 0; i < BufferCount; i++)
    {
        if (ReadTraceBuffer(Reader->FileHandle,
                            (ULONGLONG)i * Header->BufferSize,
                            &Buffer,
                            sizeof(Buffer)) != ERROR_SUCCESS)
        {
            break;
        }

        /* Files can end with room that was reserved but not used */
        if ((Buffer.Wnode.BufferSize != Header->BufferSize) ||
            (Buffer.UsedSize < sizeof(Buffer)) ||
            (Buffer.UsedSize > Header->BufferSize))
        {
            continue;
        }

        NewEntries[Count].Data = NULL;
        NewEntries[Count].Number = i;
        NewEntries[Count].Processor = Buffer.Wnode.ClientContext & 0xFF;
        NewEntries[Count].TimeStamp = i ? Buffer.Wnode.TimeStamp.QuadPart : 0;
        Count++;
    }

    /* Everywhere else the buffers already are in order */
    if (Header->LogFileMode & EVENT_TRACE_FILE_MODE_CIRCULAR)
        qsort(NewEntries, Count, sizeof(*NewEntries), CompareBufferEntries);

    *Entries = NewEntries;
    *EntryCount = Count;
    return ERROR_SUCCESS;
}

static
ULONG
ProcessLogFiles(
    _In_reads_(ReaderCount) PTRACE_READER *Readers,
    _In_ ULONG ReaderCount,
    _In_ LONGLONG StartTime,
    _In_ LONGLONG EndTime)
{
    PTRACE_BUFFER_ENTRY *Entries;
    PTRACE_STREAM Streams = NULL;
    ULONG StreamCount = 0, EntryCount;
    ULONG Error = ERROR_SUCCESS, i;

    Entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ReaderCount * sizeof(*Entries));
    if (!Entries)
        return ERROR_OUTOFMEMORY;

    for (i = 0; (i < ReaderCount) && (Error == ERROR_SUCCESS); i++)
    {
        Error = OpenLogFile(Readers[i]);
        if (Error == ERROR_SUCCESS)
            Error = ListFileBuffers(Readers[i], &Entries[i], &EntryCount);
        if (Error == ERROR_SUCCESS)
            Error = AddStreams(Readers[i], Entries[i], EntryCount, &Streams, &StreamCount);
    }

    if (Error == ERROR_SUCCESS)
        Error = ProcessStreams(Streams, StreamCount, StartTime, EndTime);

    FreeStreams(Streams, StreamCount);
    for (i = 0; i < ReaderCount; i++)
    {
        if (Entries[i])
            HeapFree(GetProcessHeap(), 0, Entries[i]);

        if (Readers[i]->FileHandle)
            CloseHandle(Readers[i]->FileHandle);
        Readers[i]->FileHandle = NULL;
    }
    HeapFree(GetProcessHeap(), 0, Entries);

    return Error;
}

/* REAL TIME ******************************************************************/

/**
 * @brief Finds a running session, and describes it the way a log file describes itself.
 */
static
ULONG
QuerySession(
    _Inout_ PTRACE_READER Reader,
    _Out_ GUID *SessionGuid)
{
    struct
    {
        EVENT_TRACE_PROPERTIES Properties;
        WCHAR Names[2 * TRACE_MAX_NAME_LENGTH];
    } *Session;
    PTRACE_LOGFILE_HEADER Header = &Reader->Logfile.LogfileHeader;
    SYSTEM_TIMEOFDAY_INFORMATION TimeInfo;
    SYSTEM_BASIC_INFORMATION BasicInfo;
    OSVERSIONINFOW Version;
    ULONG Error;

    Session = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*Session));
    if (!Session)
        return ERROR_OUTOFMEMORY;

    Session->Properties.Wnode.BufferSize = sizeof(*Session);
    Session->Properties.LoggerNameOffset = sizeof(Session->Properties);
    Error = EtwQueryTraceW(0, Reader->SessionName, &Session->Properties);
    if (Error != ERROR_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, Session);
        return Error;
    }

    ZeroMemory(Header, sizeof(*Header));
    Header->BufferSize = Session->Properties.BufferSize * 1024;
    Header->MaximumFileSize = Session->Properties.MaximumFileSize;
    Header->LogFileMode = Session->Properties.LogFileMode;
    Header->ReservedFlags = Session->Properties.Wnode.ClientContext;
    Header->PointerSize = sizeof(PVOID);
    *SessionGuid = Session->Properties.Wnode.Guid;
    HeapFree(GetProcessHeap(), 0, Session);

    Version.dwOSVersionInfoSize = sizeof(Version);
    GetVersionExW(&Version);
    Header->VersionDetail.MajorVersion = (UCHAR)Version.dwMajorVersion;
    Header->VersionDetail.MinorVersion = (UCHAR)Version.dwMinorVersion;
    Header->VersionDetail.SubVersion = 1;
    Header->VersionDetail.SubMinorVersion = 5;
    Header->ProviderVersion = Version.dwBuildNumber;

    if (NT_SUCCESS(NtQuerySystemInformation(SystemBasicInformation,
                                            &BasicInfo,
                                            sizeof(BasicInfo),
                                            NULL)))
    {
        Header->NumberOfProcessors = BasicInfo.NumberOfProcessors;
        Header->TimerResolution = BasicInfo.TimerResolution;
    }

    if (NT_SUCCESS(NtQuerySystemInformation(SystemTimeOfDayInformation,
                                            &TimeInfo,
                                            sizeof(TimeInfo),
                                            NULL)))
    {
        Header->BootTime = TimeInfo.BootTime;
    }

    GetTimeZoneInformation(&Header->TimeZone);
    QueryPerformanceFrequency(&Header->PerfFreq);

    Reader->ClockType = Header->ReservedFlags;
    Reader->Logfile.BufferSize = Header->BufferSize;
    Reader->Logfile.IsKernelTrace = IsEqualGUID(SessionGuid, &SystemTraceControlGuid);
    return ERROR_SUCCESS;
}

/**
 * @brief Delivers the events of the buffers that arrived together.
 */
static
ULONG
ProcessArrivedBuffers(
    _In_ PTRACE_READER Reader,
    _In_reads_bytes_(Size) PVOID Buffers,
    _In_ ULONG Size,
    _In_ LONGLONG StartTime,
    _In_ LONGLONG EndTime,
    _Out_ PBOOL IsLast)
{
    ULONG MaximumCount = Size / sizeof(WMI_TRACE_BUFFER), Count = 0;
    ULONG Error, StreamCount = 0, Offset = 0;
    PTRACE_BUFFER_ENTRY Entries;
    PTRACE_STREAM Streams = NULL;
    PWMI_TRACE_BUFFER Buffer;

    *IsLast = FALSE;
    if (!MaximumCount)
        return ERROR_SUCCESS;

    Entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, MaximumCount * sizeof(*Entries));
    if (!Entries)
        return ERROR_OUTOFMEMORY;

    while ((Count < MaximumCount) && (Size - Offset >= sizeof(*Buffer)))
    {
        Buffer = (PWMI_TRACE_BUFFER)((PUCHAR)Buffers + Offset);

        /* The upper half of the version counts the buffers that got lost before this one */
        if (Buffer->UsedSize <= sizeof(*Buffer))
        {
            *IsLast = TRUE;
        }
        else if (Buffer->UsedSize <= Size - Offset)
        {
            Reader->StartTime = Buffer->StartTime.QuadPart;
            Reader->StartClock = Buffer->StartClock.QuadPart;
            Entries[Count].Data = Buffer;
            Entries[Count].Number = Count;
            Entries[Count].Processor = Buffer->Wnode.ClientContext & 0xFF;
            Count++;
        }

        if (!Buffer->Wnode.Linkage || (Buffer->Wnode.Linkage > Size - Offset))
            break;
        Offset += Buffer->Wnode.Linkage;
    }

    Error = AddStreams(Reader, Entries, Count, &Streams, &StreamCount);
    if (Error == ERROR_SUCCESS)
        Error = ProcessStreams(Streams, StreamCount, StartTime, EndTime);

    FreeStreams(Streams, StreamCount);
    HeapFree(GetProcessHeap(), 0, Entries);
    return Error;
}

/**
 * @brief Waits for full buffers of a session. Fails with ERROR_CANCELLED if the trace is closed.
 */
static
ULONG
WaitForBuffers(
    _In_ PTRACE_READER Reader,
    _In_ HANDLE DataBlock,
    _In_ HANDLE WaitEvent,
    _Inout_ PVOID *Buffer,
    _Inout_ PULONG BufferSize,
    _Out_ PULONG ReturnSize)
{
    HANDLE Handles[2] = { WaitEvent, Reader->CloseEvent };
    OVERLAPPED Overlapped = { 0 };
    WMI_DATA_BLOCK_LIST Request = { 0 };
    PWNODE_TOO_SMALL TooSmall;
    ULONG Error, SizeNeeded;
    HANDLE Device;

    *ReturnSize = 0;
    Error = GetWmiDevice(&Device);
    if (Error != ERROR_SUCCESS)
        return Error;

    Request.HandleCount = 1;
    Request.Blocks[0].Handle = DataBlock;
    Overlapped.hEvent = WaitEvent;
    if (!DeviceIoControl(Device,
                         IOCTL_WMI_WAIT_FOR_EVENTS,
                         &Request,
                         sizeof(Request),
                         *Buffer,
                         *BufferSize,
                         ReturnSize,
                         &Overlapped))
    {
        if (GetLastError() != ERROR_IO_PENDING)
            return GetLastError();

        if (WaitForMultipleObjects(RTL_NUMBER_OF(Handles), Handles, FALSE, INFINITE) !=
            WAIT_OBJECT_0)
        {
            CancelIo(Device);
        }
        if (!GetOverlappedResult(Device, &Overlapped, ReturnSize, TRUE))
        {
            Error = GetLastError();
            return (Error == ERROR_OPERATION_ABORTED) ? ERROR_CANCELLED : Error;
        }
    }

    TooSmall = *Buffer;
    if ((*ReturnSize != sizeof(*TooSmall)) ||
        !(TooSmall->WnodeHeader.Flags & WNODE_FLAG_TOO_SMALL))
    {
        return ERROR_SUCCESS;
    }

    *ReturnSize = 0;
    SizeNeeded = TooSmall->SizeNeeded;
    HeapFree(GetProcessHeap(), 0, *Buffer);
    *Buffer = HeapAlloc(GetProcessHeap(), 0, SizeNeeded);
    *BufferSize = SizeNeeded;
    return *Buffer ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

static
ULONG
ProcessRealTimeSession(
    _Inout_ PTRACE_READER Reader,
    _In_ LONGLONG StartTime,
    _In_ LONGLONG EndTime)
{
    ULONG BufferSize = TRACE_REALTIME_BUFFER_SIZE, ReturnSize, Error;
    HANDLE DataBlock = NULL, WaitEvent = NULL;
    PVOID Buffer = NULL;
    BOOL IsLast = FALSE;
    GUID SessionGuid;

    if (!Reader->SessionName)
        return ERROR_INVALID_NAME;

    Error = QuerySession(Reader, &SessionGuid);
    if (Error != ERROR_SUCCESS)
        return Error;

    Error = OpenDataBlock(IOCTL_WMI_OPEN_DATA_BLOCK_FOR_EVENTS,
                          &SessionGuid,
                          WMIGUID_NOTIFICATION | TRACELOG_ACCESS_REALTIME,
                          &DataBlock);
    if (Error != ERROR_SUCCESS)
        return Error;

    /* If it ended in the meantime, nobody would tell */
    Error = QuerySession(Reader, &SessionGuid);
    if (Error != ERROR_SUCCESS)
        goto Exit;

    WaitEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    Buffer = HeapAlloc(GetProcessHeap(), 0, BufferSize);
    if (!WaitEvent || !Buffer)
    {
        Error = ERROR_OUTOFMEMORY;
        goto Exit;
    }

    while (!IsLast && (Error == ERROR_SUCCESS))
    {
        Error = WaitForBuffers(Reader, DataBlock, WaitEvent, &Buffer, &BufferSize, &ReturnSize);
        if (Error == ERROR_SUCCESS)
        {
            Error = ProcessArrivedBuffers(Reader,
                                          Buffer,
                                          ReturnSize,
                                          StartTime,
                                          EndTime,
                                          &IsLast);
        }
    }

Exit:
    if (Buffer)
        HeapFree(GetProcessHeap(), 0, Buffer);
    if (WaitEvent)
        CloseHandle(WaitEvent);
    CloseHandle(DataBlock);
    return Error;
}

/* READERS ********************************************************************/

static
VOID
FreeReader(
    _In_ PTRACE_READER Reader)
{
    if (Reader->FileHandle)
        CloseHandle(Reader->FileHandle);
    if (Reader->CloseEvent)
        CloseHandle(Reader->CloseEvent);
    if (Reader->FirstBuffer)
        HeapFree(GetProcessHeap(), 0, Reader->FirstBuffer);
    if (Reader->FileName)
        HeapFree(GetProcessHeap(), 0, Reader->FileName);
    if (Reader->SessionName)
        HeapFree(GetProcessHeap(), 0, Reader->SessionName);
    if (Reader->CallerFileName)
        HeapFree(GetProcessHeap(), 0, Reader->CallerFileName);
    if (Reader->CallerSessionName)
        HeapFree(GetProcessHeap(), 0, Reader->CallerSessionName);

    HeapFree(GetProcessHeap(), 0, Reader);
}

_Requires_lock_held_(ReaderLock)
static
PTRACE_READER
FindReader(
    _In_ TRACEHANDLE Handle)
{
    PTRACE_READER Reader;
    PLIST_ENTRY Entry;

    for (Entry = ReaderList.Flink; Entry != &ReaderList; Entry = Entry->Flink)
    {
        Reader = CONTAINING_RECORD(Entry, TRACE_READER, ListEntry);
        if (Reader->Handle == Handle)
            return Reader;
    }

    return NULL;
}

/**
 * @brief Copies a name, once for this code and once the way the callbacks of the caller expect it.
 */
static
BOOL
CopyName(
    _In_opt_ const VOID *Name,
    _In_ BOOL IsAnsi,
    _Out_ PWSTR *WideName,
    _Out_ PVOID *CallerName)
{
    ULONG Length, Size;

    if (!Name)
        return TRUE;

    Length = (IsAnsi ? lstrlenA(Name) : lstrlenW(Name)) + 1;
    Size = Length * (IsAnsi ? sizeof(CHAR) : sizeof(WCHAR));

    *WideName = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Length * sizeof(WCHAR));
    *CallerName = HeapAlloc(GetProcessHeap(), 0, Size);
    if (!*WideName || !*CallerName)
        return FALSE;

    CopyMemory(*CallerName, Name, Size);
    if (IsAnsi)
        MultiByteToWideChar(CP_ACP, 0, Name, Length, *WideName, Length);
    else
        CopyMemory(*WideName, Name, Size);

    return TRUE;
}

static
ULONG
SetUpReader(
    _Inout_ PTRACE_READER Reader,
    _Inout_ PEVENT_TRACE_LOGFILEW Logfile,
    _In_ BOOL IsAnsi)
{
    GUID SessionGuid;
    ULONG Error;

    Reader->IsRealTime = !!(Logfile->LogFileMode & EVENT_TRACE_REAL_TIME_MODE);
    if (Reader->IsRealTime && !Logfile->LoggerName)
        return ERROR_INVALID_NAME;

    Reader->Logfile = *Logfile;
    Reader->Logfile.BuffersRead = 0;
    Reader->Logfile.CurrentTime = 0;
    Reader->HasRawTime = !!(Logfile->ProcessTraceMode & PROCESS_TRACE_MODE_RAW_TIMESTAMP);
    Reader->WantsRecords = !!(Logfile->ProcessTraceMode & PROCESS_TRACE_MODE_EVENT_RECORD);
    if (!CopyName(Logfile->LogFileName, IsAnsi, &Reader->FileName, &Reader->CallerFileName) ||
        !CopyName(Logfile->LoggerName, IsAnsi, &Reader->SessionName, &Reader->CallerSessionName))
    {
        return ERROR_OUTOFMEMORY;
    }
    Reader->Logfile.LogFileName = Reader->CallerFileName;
    Reader->Logfile.LoggerName = Reader->CallerSessionName;

    Reader->CloseEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!Reader->CloseEvent)
        return GetLastError();

    if (Reader->IsRealTime)
    {
        /* The session may start later, ProcessTrace fails if it still isn't there */
        QuerySession(Reader, &SessionGuid);
    }
    else
    {
        Error = OpenLogFile(Reader);
        if (Reader->FileHandle)
            CloseHandle(Reader->FileHandle);
        Reader->FileHandle = NULL;
        if (Error != ERROR_SUCCESS)
            return Error;

        Reader->Logfile.LogFileMode = Reader->Logfile.LogfileHeader.LogFileMode;
        Logfile->LogFileMode = Reader->Logfile.LogFileMode;
    }

    Logfile->IsKernelTrace = Reader->Logfile.IsKernelTrace;
    Logfile->LogfileHeader = Reader->Logfile.LogfileHeader;
    return ERROR_SUCCESS;
}

static
TRACEHANDLE
OpenTraceReader(
    _Inout_opt_ PEVENT_TRACE_LOGFILEW Logfile,
    _In_ BOOL IsAnsi)
{
    PTRACE_READER Reader;
    TRACEHANDLE Handle;
    ULONG Error;

    if (!Logfile)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_PROCESSTRACE_HANDLE;
    }

    Reader = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*Reader));
    if (!Reader)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return INVALID_PROCESSTRACE_HANDLE;
    }

    Error = SetUpReader(Reader, Logfile, IsAnsi);
    SetLastError(Error);
    if (Error != ERROR_SUCCESS)
    {
        FreeReader(Reader);
        return INVALID_PROCESSTRACE_HANDLE;
    }

    EnterCriticalSection(&ReaderLock);
    Handle = ++LastReaderHandle;
    Reader->Handle = Handle;
    InsertTailList(&ReaderList, &Reader->ListEntry);
    LeaveCriticalSection(&ReaderLock);

    return Handle;
}

/**
 * @brief Marks the traces as being processed, which only one thread may do at a time.
 */
static
ULONG
AcquireReaders(
    _In_reads_(HandleCount) PTRACEHANDLE HandleArray,
    _In_ ULONG HandleCount,
    _Out_writes_to_(HandleCount, *ReaderCount) PTRACE_READER *Readers,
    _Out_ PULONG ReaderCount)
{
    PTRACE_READER Reader;
    ULONG i;

    *ReaderCount = 0;
    EnterCriticalSection(&ReaderLock);
    for (i = 0; i < HandleCount; i++)
    {
        Reader = FindReader(HandleArray[i]);
        if (!Reader || Reader->IsProcessing)
            break;

        Reader->IsProcessing = TRUE;
        Readers[(*ReaderCount)++] = Reader;
    }
    LeaveCriticalSection(&ReaderLock);

    return (i == HandleCount) ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

static
VOID
ReleaseReaders(
    _In_reads_(ReaderCount) PTRACE_READER *Readers,
    _In_ ULONG ReaderCount)
{
    ULONG i;

    EnterCriticalSection(&ReaderLock);
    for (i = 0; i < ReaderCount; i++)
    {
        Readers[i]->IsProcessing = FALSE;
        if (Readers[i]->IsClosed)
            FreeReader(Readers[i]);
    }
    LeaveCriticalSection(&ReaderLock);
}

/* EXPORTS ********************************************************************/

/*
 * @implemented
 */
TRACEHANDLE
WINAPI
OpenTraceA(
    _Inout_ PEVENT_TRACE_LOGFILEA Logfile)
{
    /* The structures only differ in the kind of strings that they point to */
    C_ASSERT(sizeof(EVENT_TRACE_LOGFILEA) == sizeof(EVENT_TRACE_LOGFILEW));

    return OpenTraceReader((PEVENT_TRACE_LOGFILEW)Logfile, TRUE);
}

/*
 * @implemented
 */
TRACEHANDLE
WINAPI
OpenTraceW(
    _Inout_ PEVENT_TRACE_LOGFILEW Logfile)
{
    return OpenTraceReader(Logfile, FALSE);
}

/*
 * @implemented
 */
ULONG
WINAPI
ProcessTrace(
    _In_reads_(HandleCount) PTRACEHANDLE HandleArray,
    _In_ ULONG HandleCount,
    _In_opt_ LPFILETIME StartTime,
    _In_opt_ LPFILETIME EndTime)
{
    ULARGE_INTEGER Start = { { 0 } }, End = { { 0 } };
    ULONG Error, ReaderCount, i;
    PTRACE_READER *Readers;

    if (!HandleCount)
        return ERROR_BAD_LENGTH;
    if (!HandleArray)
        return ERROR_INVALID_PARAMETER;

    if (StartTime)
    {
        Start.LowPart = StartTime->dwLowDateTime;
        Start.HighPart = StartTime->dwHighDateTime;
    }
    if (EndTime)
    {
        End.LowPart = EndTime->dwLowDateTime;
        End.HighPart = EndTime->dwHighDateTime;
    }
    if (!End.QuadPart || (End.QuadPart > MAXLONGLONG))
        End.QuadPart = MAXLONGLONG;
    if (End.QuadPart < Start.QuadPart)
        return ERROR_INVALID_TIME;

    if (HandleCount > MAXLONG / sizeof(*Readers))
        return ERROR_OUTOFMEMORY;
    Readers = HeapAlloc(GetProcessHeap(), 0, HandleCount * sizeof(*Readers));
    if (!Readers)
        return ERROR_OUTOFMEMORY;

    Error = AcquireReaders(HandleArray, HandleCount, Readers, &ReaderCount);

    /* Real time sessions can only be processed alone */
    for (i = 0; (i < ReaderCount) && (Error == ERROR_SUCCESS); i++)
    {
        if (Readers[i]->IsRealTime && (HandleCount > 1))
            Error = ERROR_INVALID_PARAMETER;
    }

    if (Error == ERROR_SUCCESS)
    {
        if (Readers[0]->IsRealTime)
            Error = ProcessRealTimeSession(Readers[0], Start.QuadPart, End.QuadPart);
        else
            Error = ProcessLogFiles(Readers, ReaderCount, Start.QuadPart, End.QuadPart);
    }

    ReleaseReaders(Readers, ReaderCount);
    HeapFree(GetProcessHeap(), 0, Readers);

    if (Error != ERROR_SUCCESS)
        SetLastError(Error);
    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
CloseTrace(
    _In_ TRACEHANDLE TraceHandle)
{
    ULONG Error = ERROR_SUCCESS;
    PTRACE_READER Reader;

    EnterCriticalSection(&ReaderLock);
    Reader = FindReader(TraceHandle);
    if (!Reader)
    {
        Error = ERROR_INVALID_HANDLE;
    }
    else
    {
        RemoveEntryList(&Reader->ListEntry);
        if (Reader->IsProcessing)
        {
            /* ProcessTrace frees it as soon as the current buffer is done */
            Reader->IsClosed = TRUE;
            SetEvent(Reader->CloseEvent);
            Error = ERROR_CTX_CLOSE_PENDING;
        }
        else
        {
            FreeReader(Reader);
        }
    }
    LeaveCriticalSection(&ReaderLock);

    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
SetTraceCallback(
    _In_ LPCGUID Guid,
    _In_ PEVENT_CALLBACK EventCallback)
{
    PTRACE_GUID_CALLBACK Entry = NULL;
    PLIST_ENTRY ListEntry;
    ULONG Error = ERROR_SUCCESS;

    if (!Guid || !EventCallback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return ERROR_INVALID_PARAMETER;
    }

    EnterCriticalSection(&ReaderLock);
    for (ListEntry = GuidCallbackList.Flink;
         ListEntry != &GuidCallbackList;
         ListEntry = ListEntry->Flink)
    {
        Entry = CONTAINING_RECORD(ListEntry, TRACE_GUID_CALLBACK, ListEntry);
        if (IsEqualGUID(&Entry->Guid, Guid))
            break;
        Entry = NULL;
    }

    if (!Entry)
    {
        Entry = HeapAlloc(GetProcessHeap(), 0, sizeof(*Entry));
        if (Entry)
        {
            Entry->Guid = *Guid;
            InsertTailList(&GuidCallbackList, &Entry->ListEntry);
        }
    }

    if (Entry)
        Entry->Callback = EventCallback;
    else
        Error = ERROR_OUTOFMEMORY;
    LeaveCriticalSection(&ReaderLock);

    if (Error != ERROR_SUCCESS)
        SetLastError(Error);
    return Error;
}

/*
 * @implemented
 */
ULONG
WINAPI
RemoveTraceCallback(
    _In_ LPCGUID Guid)
{
    ULONG Error = ERROR_WMI_GUID_NOT_FOUND;
    PTRACE_GUID_CALLBACK Entry;
    PLIST_ENTRY ListEntry;

    if (!Guid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return ERROR_INVALID_PARAMETER;
    }

    EnterCriticalSection(&ReaderLock);
    for (ListEntry = GuidCallbackList.Flink;
         ListEntry != &GuidCallbackList;
         ListEntry = ListEntry->Flink)
    {
        Entry = CONTAINING_RECORD(ListEntry, TRACE_GUID_CALLBACK, ListEntry);
        if (!IsEqualGUID(&Entry->Guid, Guid))
            continue;

        RemoveEntryList(&Entry->ListEntry);
        HeapFree(GetProcessHeap(), 0, Entry);
        Error = ERROR_SUCCESS;
        break;
    }
    LeaveCriticalSection(&ReaderLock);

    if (Error != ERROR_SUCCESS)
        SetLastError(Error);
    return Error;
}
