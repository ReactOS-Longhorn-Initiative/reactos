/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Live kernel events from the kernel logger session
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <initguid.h>
#include <wmistr.h>
#include <evntrace.h>
#include <evntcons.h>

#include "kevents.h"

/* The payloads below belong to this version of the kernel events */
#define PAYLOAD_VERSION     2
#define MAX_WAITING_EVENTS  16384
#define STOP_TIMEOUT        5000

DEFINE_GUID(ProcessClassGuid,
            0x3D6FA8D0, 0xFE05, 0x11D0, 0x9D, 0xDA, 0x00, 0xC0, 0x4F, 0xD7, 0xBA, 0x7C);
DEFINE_GUID(ThreadClassGuid,
            0x3D6FA8D1, 0xFE05, 0x11D0, 0x9D, 0xDA, 0x00, 0xC0, 0x4F, 0xD7, 0xBA, 0x7C);
DEFINE_GUID(ImageClassGuid,
            0x2CB15D1D, 0x5FC1, 0x11D2, 0xAB, 0xE1, 0x00, 0xA0, 0xC9, 0x11, 0xF5, 0x18);

typedef struct _KERNEL_SESSION
{
    EVENT_TRACE_PROPERTIES Properties;
    WCHAR Name[256];
} KERNEL_SESSION, *PKERNEL_SESSION;

/* PAYLOADS *******************************************************************/

/** Walks over an event payload, all reads after its end give zeros. */
class PayloadCursor
{
public:
    PayloadCursor(
        _In_ PEVENT_RECORD Record)
        : m_Current((const UCHAR*)Record->UserData),
          m_End((const UCHAR*)Record->UserData + Record->UserDataLength),
          m_PointerSize((Record->EventHeader.Flags & EVENT_HEADER_FLAG_64_BIT_HEADER) ? 8 : 4),
          m_IsValid(true)
    {
    }

    bool
    Skip(
        _In_ size_t Size)
    {
        if ((size_t)(m_End - m_Current) < Size)
        {
            m_Current = m_End;
            m_IsValid = false;
        }
        else
        {
            m_Current += Size;
        }
        return m_IsValid;
    }

    void SkipPointers(_In_ size_t Count) { Skip(Count * m_PointerSize); }
    ULONG Number() { return (ULONG)Integer(sizeof(ULONG)); }
    ULONG64 Pointer() { return Integer(m_PointerSize); }
    bool IsValid() const { return m_IsValid; }

    /** The owner of a process: a zero, or a TOKEN_USER followed by its SID. */
    void
    SkipOwner()
    {
        const UCHAR* Start = m_Current;
        const UCHAR* Sid;

        if (!Number())
            return;

        m_Current = Start;
        SkipPointers(2);
        Sid = m_Current;
        if (Skip(FIELD_OFFSET(SID, SubAuthority)))
            Skip(((const SID*)Sid)->SubAuthorityCount * sizeof(ULONG));
    }

    template <class T>
    std::wstring
    String()
    {
        std::wstring Text;

        while ((size_t)(m_End - m_Current) >= sizeof(T))
        {
            T Letter;

            CopyMemory(&Letter, m_Current, sizeof(Letter));
            m_Current += sizeof(Letter);
            if (!Letter)
                break;
            Text += (WCHAR)Letter;
        }
        return Text;
    }

private:
    ULONG64
    Integer(
        _In_ size_t Size)
    {
        const UCHAR* Start = m_Current;
        ULONG64 Value = 0;

        if (Skip(Size))
            CopyMemory(&Value, Start, Size);
        return Value;
    }

    const UCHAR* m_Current;
    const UCHAR* m_End;
    size_t m_PointerSize;
    bool m_IsValid;
};

static
BOOL
DecodeRecord(
    _In_ PEVENT_RECORD Record,
    _Out_ PKERNEL_EVENT Event)
{
    const EVENT_HEADER& Header = Record->EventHeader;
    PayloadCursor Cursor(Record);

    switch (Header.EventDescriptor.Opcode)
    {
        case EVENT_TRACE_TYPE_START:
        case EVENT_TRACE_TYPE_LOAD:
            Event->Action = StartAction;
            break;

        case EVENT_TRACE_TYPE_END:
            Event->Action = EndAction;
            break;

        case EVENT_TRACE_TYPE_DC_START:
            Event->Action = RunningAction;
            break;

        default:
            return FALSE;
    }

    if (Header.EventDescriptor.Version != PAYLOAD_VERSION)
        return FALSE;

    Event->Processor = Record->BufferContext.ProcessorNumber;
    Event->Time = Header.TimeStamp;

    if (IsEqualGUID(Header.ProviderId, ProcessClassGuid))
    {
        Event->Source = ProcessSource;
        Cursor.SkipPointers(1);
        Event->ProcessId = Cursor.Number();
        Event->ParentId = Cursor.Number();
        Cursor.Number();
        Event->ExitStatus = Cursor.Number();
        Cursor.SkipOwner();
        Event->Name = Cursor.String<UCHAR>();
        Event->CommandLine = Cursor.String<WCHAR>();
    }
    else if (IsEqualGUID(Header.ProviderId, ThreadClassGuid))
    {
        Event->Source = ThreadSource;
        Event->ProcessId = Cursor.Number();
        Event->ThreadId = Cursor.Number();
        Cursor.SkipPointers(5);
        Event->Address = Cursor.Pointer();
    }
    else if (IsEqualGUID(Header.ProviderId, ImageClassGuid))
    {
        Event->Source = ImageSource;
        Event->Address = Cursor.Pointer();
        Cursor.SkipPointers(1);
        Event->ProcessId = Cursor.Number();
        Cursor.Skip(3 * sizeof(ULONG));
        Cursor.SkipPointers(1);
        Cursor.Skip(4 * sizeof(ULONG));
        Event->Name = Cursor.String<WCHAR>();
    }
    else
    {
        return FALSE;
    }

    return Cursor.IsValid();
}

/* SESSION ********************************************************************/

static
void
PrepareSession(
    _Out_ PKERNEL_SESSION Session)
{
    ZeroMemory(Session, sizeof(*Session));
    Session->Properties.Wnode.BufferSize = sizeof(*Session);
    Session->Properties.Wnode.Guid = SystemTraceControlGuid;
    Session->Properties.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    Session->Properties.LoggerNameOffset = FIELD_OFFSET(KERNEL_SESSION, Name);
    Session->Properties.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    Session->Properties.BufferSize = 64;
    Session->Properties.MinimumBuffers = 4;
    Session->Properties.MaximumBuffers = 64;
    Session->Properties.FlushTimer = 1;
    Session->Properties.EnableFlags =
        EVENT_TRACE_FLAG_PROCESS | EVENT_TRACE_FLAG_THREAD | EVENT_TRACE_FLAG_IMAGE_LOAD;
}

KernelEvents::KernelEvents()
    : m_Thread(NULL), m_Window(NULL), m_Message(0),
      m_Trace((ULONG64)INVALID_PROCESSTRACE_HANDLE), m_Error(ERROR_SUCCESS), m_Dropped(0),
      m_IsActive(FALSE), m_IsOwner(FALSE), m_IsStopping(FALSE), m_IsNotified(FALSE)
{
    InitializeCriticalSection(&m_Lock);
}

KernelEvents::~KernelEvents()
{
    Stop();
    DeleteCriticalSection(&m_Lock);
}

BOOL
KernelEvents::Start(
    _In_ HWND Window,
    _In_ UINT Message)
{
    m_Window = Window;
    m_Message = Message;
    m_Thread = CreateThread(NULL, 0, ThreadProc, this, 0, NULL);
    return m_Thread != NULL;
}

void
KernelEvents::Stop()
{
    KERNEL_SESSION Session;
    ULONG64 Trace;
    BOOL IsOwner;

    if (!m_Thread)
        return;

    EnterCriticalSection(&m_Lock);
    m_IsStopping = TRUE;
    Trace = m_Trace;
    IsOwner = m_IsOwner;
    m_IsOwner = FALSE;
    LeaveCriticalSection(&m_Lock);

    /* A session of another program keeps running */
    if (IsOwner)
    {
        PrepareSession(&Session);
        ControlTraceW(0, KERNEL_LOGGER_NAMEW, &Session.Properties, EVENT_TRACE_CONTROL_STOP);
    }
    if (Trace != (ULONG64)INVALID_PROCESSTRACE_HANDLE)
        CloseTrace(Trace);

    WaitForSingleObject(m_Thread, STOP_TIMEOUT);
    CloseHandle(m_Thread);
    m_Thread = NULL;
}

DWORD
WINAPI
KernelEvents::ThreadProc(
    _In_ PVOID Context)
{
    KernelEvents* Self = (KernelEvents*)Context;

    Self->m_Error = Self->Listen();
    Self->m_IsActive = FALSE;
    Self->Notify();
    return 0;
}

ULONG
KernelEvents::Listen()
{
    EVENT_TRACE_LOGFILEW LogFile = {};
    TRACEHANDLE Session = 0, Trace;
    KERNEL_SESSION Properties;
    BOOL IsStopping;
    ULONG Error;

    PrepareSession(&Properties);
    Error = StartTraceW(&Session, KERNEL_LOGGER_NAMEW, &Properties.Properties);
    if (Error != ERROR_SUCCESS && Error != ERROR_ALREADY_EXISTS)
        return Error;

    LogFile.LoggerName = (LPWSTR)KERNEL_LOGGER_NAMEW;
    LogFile.EventRecordCallback = RecordCallback;
    LogFile.ProcessTraceMode = PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_REAL_TIME;
    LogFile.Context = this;

    Trace = OpenTraceW(&LogFile);
    if (Trace == INVALID_PROCESSTRACE_HANDLE)
    {
        ULONG OpenError = GetLastError();

        if (Error == ERROR_SUCCESS)
            ControlTraceW(Session, NULL, &Properties.Properties, EVENT_TRACE_CONTROL_STOP);
        return OpenError;
    }

    EnterCriticalSection(&m_Lock);
    m_Trace = Trace;
    m_IsOwner = (Error == ERROR_SUCCESS);
    IsStopping = m_IsStopping;
    LeaveCriticalSection(&m_Lock);

    /* Stop came before the handle was published, so the cleanup is ours */
    if (IsStopping)
    {
        if (Error == ERROR_SUCCESS)
            ControlTraceW(Session, NULL, &Properties.Properties, EVENT_TRACE_CONTROL_STOP);
        CloseTrace(Trace);
        return ERROR_CANCELLED;
    }

    m_IsActive = TRUE;
    Notify();
    return ProcessTrace(&Trace, 1, NULL, NULL);
}

VOID
WINAPI
KernelEvents::RecordCallback(
    _In_ PEVENT_RECORD Record)
{
    KernelEvents* Self = (KernelEvents*)Record->UserContext;
    KERNEL_EVENT Event = KERNEL_EVENT();

    if (Self && DecodeRecord(Record, &Event))
        Self->Queue(Event);
}

void
KernelEvents::Queue(
    _In_ const KERNEL_EVENT& Event)
{
    BOOL IsFull;

    EnterCriticalSection(&m_Lock);
    IsFull = (m_Events.size() >= MAX_WAITING_EVENTS);
    if (IsFull)
        m_Dropped++;
    else
        m_Events.push_back(Event);
    LeaveCriticalSection(&m_Lock);

    Notify();
}

/** Posts one message until the window takes the events. */
void
KernelEvents::Notify()
{
    BOOL WasNotified;

    EnterCriticalSection(&m_Lock);
    WasNotified = m_IsNotified;
    m_IsNotified = TRUE;
    LeaveCriticalSection(&m_Lock);

    if (!WasNotified)
        PostMessageW(m_Window, m_Message, 0, 0);
}

void
KernelEvents::Take(
    _Out_ std::vector<KERNEL_EVENT>& Events)
{
    Events.clear();
    EnterCriticalSection(&m_Lock);
    Events.swap(m_Events);
    m_IsNotified = FALSE;
    LeaveCriticalSection(&m_Lock);
}
