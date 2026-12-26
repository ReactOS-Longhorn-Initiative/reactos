/*
 * PROJECT:     ReactOS browseui
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     IShellTaskScheduler implementation
 * COPYRIGHT:   Copyright 2020 Oleg Dubinskiy (oleg.dubinskij30@gmail.com)
 *             Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace
{
struct TaskEntry
{
    CComPtr<IRunnableTask> Task;
    TASKOWNERID Owner;
    DWORD_PTR Param;
    DWORD Priority;
    CHandle Done;
    LONG References = 1;
    DWORD ThreadId = 0;
    bool Resuming = false;
    bool Cancelled = false;
    TaskEntry *Next = NULL;
    TaskEntry *NextKill = NULL;

    TaskEntry(
        _In_ IRunnableTask *Task,
        _In_ REFTASKOWNERID Owner,
        _In_ DWORD_PTR Param,
        _In_ DWORD Priority) :
        Task(Task), Owner(Owner), Param(Param), Priority(Priority),
        Done(CreateEventW(NULL, TRUE, FALSE, NULL))
    {
    }

    bool
    Matches(
        _In_ REFTASKOWNERID Id,
        _In_ DWORD_PTR Value) const
    {
        return (IsEqualGUID(Id, TOID_NULL) || IsEqualGUID(Id, Owner)) &&
               (Value == ITSAT_DEFAULT_LPARAM || Value == Param);
    }

    void AddRef()
    {
        InterlockedIncrement(&References);
    }

    void Release()
    {
        if (!InterlockedDecrement(&References))
            delete this;
    }
};
}

// Workers can outlive the last public scheduler reference.
class CShellTaskScheduler::Queue
{
    typedef CComCritSecLock<CComAutoCriticalSection> Lock;

    CComAutoCriticalSection m_Lock;
    CHandle m_Wake;
    HMODULE m_Module = NULL;
    LONG m_References = 1;
    TaskEntry *m_Pending = NULL;
    TaskEntry *m_Running = NULL;
    UINT m_Count = 0;
    UINT m_Workers = 0;
    DWORD m_Timeout = ITSS_THREAD_DESTROY_DEFAULT_TIMEOUT;
    DWORD m_Status = ITSSFLAG_COMPLETE_ON_DESTROY;
    bool m_Closing = false;

    void
    Insert(
        _In_ TaskEntry *Entry)
    {
        TaskEntry **Link = &m_Pending;
        while (*Link && ((*Link)->Priority > Entry->Priority ||
                        ((*Link)->Priority == Entry->Priority && !Entry->Resuming)))
        {
            Link = &(*Link)->Next;
        }

        Entry->Next = *Link;
        *Link = Entry;
        SetEvent(m_Wake);
    }

    TaskEntry *
    TakeTask(
        _In_ bool First)
    {
        Lock Guard(m_Lock);
        for (;;)
        {
            if (m_Closing || (m_Workers > 1 && (!First || !m_Pending)))
                break;

            if (m_Pending)
            {
                TaskEntry *Entry = m_Pending;
                m_Pending = Entry->Next;
                Entry->Next = m_Running;
                m_Running = Entry;
                Entry->ThreadId = GetCurrentThreadId();
                return Entry;
            }

            ResetEvent(m_Wake);
            DWORD Timeout = m_Timeout;
            Guard.Unlock();
            DWORD Result = SHWaitForSendMessageThread(m_Wake, Timeout);
            Guard.Lock();
            if (Result != WAIT_OBJECT_0 && !m_Pending)
                break;
        }

        m_Workers -= 1;
        return NULL;
    }

    void
    Finish(
        _In_ TaskEntry *Entry,
        _In_ HRESULT Result)
    {
        Lock Guard(m_Lock);
        TaskEntry **Link = &m_Running;
        while (*Link != Entry)
            Link = &(*Link)->Next;
        *Link = Entry->Next;

        if (Result == E_PENDING && !Entry->Cancelled && !m_Closing)
        {
            Entry->Resuming = true;
            Insert(Entry);
            return;
        }

        m_Count -= 1;
        bool Kill = Result == E_PENDING && !Entry->Cancelled;
        Guard.Unlock();
        if (Kill)
            Entry->Task->Kill(FALSE);
        SetEvent(Entry->Done);
        Entry->Release();
    }

    static DWORD
    WINAPI
    WorkerProc(
        _In_ LPVOID Context)
    {
        Queue *Self = static_cast<Queue *>(Context);
        HMODULE Module = Self->m_Module;
        HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        bool First = true;
        while (TaskEntry *Entry = Self->TakeTask(First))
        {
            HRESULT Result = Entry->Resuming ? Entry->Task->Resume() : Entry->Task->Run();
            Self->Finish(Entry, Result);
            First = false;
        }

        if (SUCCEEDED(hr))
            CoUninitialize();
        Self->Release();
        FreeLibraryAndExitThread(Module, 0);
    }

    HRESULT StartWorker()
    {
        HMODULE Module;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                               reinterpret_cast<PCWSTR>(&WorkerProc), &Module))
        {
            return HRESULT_FROM_WIN32(GetLastError());
        }

        if (!m_Module)
            m_Module = Module;
        CHandle Thread(CreateThread(NULL, 0, WorkerProc, this, 0, NULL));
        if (!Thread)
        {
            HRESULT hr = HRESULT_FROM_WIN32(GetLastError());
            FreeLibrary(Module);
            return hr;
        }

        InterlockedIncrement(&m_References);
        ++m_Workers;
        return S_OK;
    }

    void
    WaitForTasks(
        _In_ REFTASKOWNERID Owner,
        _In_ DWORD_PTR Param)
    {
        Lock Guard(m_Lock);
        for (;;)
        {
            TaskEntry *Entry = m_Running;
            while (Entry && (Entry->ThreadId == GetCurrentThreadId() || !Entry->Matches(Owner, Param)))
                Entry = Entry->Next;
            if (!Entry)
                return;

            Entry->AddRef();
            Guard.Unlock();
            SHWaitForSendMessageThread(Entry->Done, INFINITE);
            Entry->Release();
            Guard.Lock();
        }
    }

public:
    HRESULT Initialize()
    {
        m_Wake.Attach(CreateEventW(NULL, TRUE, FALSE, NULL));
        return m_Wake ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    }

    void Release()
    {
        if (!InterlockedDecrement(&m_References))
            delete this;
    }

    void Close()
    {
        {
            Lock Guard(m_Lock);
            m_Closing = true;
            if (m_Wake)
                SetEvent(m_Wake);
        }
        Remove(TOID_NULL, ITSAT_DEFAULT_LPARAM, FALSE);
        Release();
    }

    HRESULT
    Submit(
        _In_ TaskEntry *Entry)
    {
        Lock Guard(m_Lock);
        if (m_Closing)
            return E_FAIL;

        TaskEntry *Lower = NULL;
        for (TaskEntry *Current = m_Running; Current; Current = Current->Next)
        {
            if (Current->Cancelled && Current->ThreadId == GetCurrentThreadId())
                return E_FAIL;
            if (!Current->Cancelled && Current->Priority < Entry->Priority &&
                (!Lower || Lower->Priority > Current->Priority))
            {
                Lower = Current;
            }
        }

        if (!m_Workers || (Entry->Priority == ITSAT_MAX_PRIORITY && m_Count >= m_Workers))
        {
            HRESULT hr = StartWorker();
            if (FAILED(hr))
                return hr;
        }

        ++m_Count;
        Insert(Entry);
        if (Lower)
        {
            Lower->AddRef();
            Guard.Unlock();
            Lower->Task->Suspend();
            Lower->Release();
        }
        return S_OK;
    }

    void
    Remove(
        _In_ REFTASKOWNERID Owner,
        _In_ DWORD_PTR Param,
        _In_ BOOL Wait)
    {
        TaskEntry *Dropped = NULL;
        TaskEntry *Kill = NULL;
        {
            Lock Guard(m_Lock);
            TaskEntry **Link = &m_Pending;
            while (*Link)
            {
                TaskEntry *Entry = *Link;
                if (Entry->Matches(Owner, Param))
                {
                    *Link = Entry->Next;
                    Entry->Next = Dropped;
                    Dropped = Entry;
                    m_Count -= 1;
                }
                else
                    Link = &Entry->Next;
            }

            if (m_Status == ITSSFLAG_KILL_ON_DESTROY)
            {
                for (TaskEntry *Entry = m_Running; Entry; Entry = Entry->Next)
                {
                    if (!Entry->Cancelled && Entry->ThreadId != GetCurrentThreadId() &&
                        Entry->Matches(Owner, Param))
                    {
                        Entry->Cancelled = true;
                        Entry->AddRef();
                        Entry->NextKill = Kill;
                        Kill = Entry;
                    }
                }
            }
        }

        // Task callbacks can reenter the scheduler.
        while (Kill)
        {
            TaskEntry *Entry = Kill;
            Kill = Entry->NextKill;
            Entry->Task->Kill(FALSE);
            Entry->Release();
        }

        while (Dropped)
        {
            TaskEntry *Entry = Dropped;
            Dropped = Entry->Next;
            if (Entry->Resuming)
            {
                Entry->Task->Kill(FALSE);
                SetEvent(Entry->Done);
            }
            Entry->Release();
        }

        if (Wait)
            WaitForTasks(Owner, Param);
    }

    UINT
    Count(
        _In_ REFTASKOWNERID Owner)
    {
        Lock Guard(m_Lock);
        if (IsEqualGUID(Owner, TOID_NULL))
            return m_Count;

        UINT Count = 0;
        for (TaskEntry *Entry = m_Pending; Entry; Entry = Entry->Next)
        {
            if (IsEqualGUID(Entry->Owner, Owner))
                ++Count;
        }
        for (TaskEntry *Entry = m_Running; Entry; Entry = Entry->Next)
        {
            if (IsEqualGUID(Entry->Owner, Owner))
                ++Count;
        }
        return Count;
    }

    void
    Configure(
        _In_ DWORD ReleaseStatus,
        _In_ DWORD ThreadTimeout)
    {
        Lock Guard(m_Lock);
        m_Status = ReleaseStatus & ITSSFLAG_FLAGS_MASK;
        if (ThreadTimeout != ITSS_THREAD_TIMEOUT_NO_CHANGE)
            m_Timeout = ThreadTimeout;
    }
};

HRESULT
CShellTaskScheduler::FinalConstruct()
{
    m_Queue = new Queue;
    if (!m_Queue)
        return E_OUTOFMEMORY;

    return m_Queue->Initialize();
}

void
CShellTaskScheduler::FinalRelease()
{
    if (m_Queue)
        m_Queue->Close();
}

STDMETHODIMP
CShellTaskScheduler::AddTask(
    _In_ IRunnableTask *Task,
    _In_ REFTASKOWNERID Owner,
    _In_ DWORD_PTR Param,
    _In_ DWORD Priority)
{
    if (!Task || IsEqualGUID(Owner, TOID_NULL))
        return E_INVALIDARG;

    TaskEntry *Entry = new TaskEntry(Task, Owner, Param, Priority);
    if (!Entry)
        return E_OUTOFMEMORY;

    HRESULT hr = Entry->Done ? m_Queue->Submit(Entry) : HRESULT_FROM_WIN32(GetLastError());
    if (FAILED(hr))
        Entry->Release();
    return hr;
}

STDMETHODIMP
CShellTaskScheduler::RemoveTasks(
    _In_ REFTASKOWNERID Owner,
    _In_ DWORD_PTR Param,
    _In_ BOOL Wait)
{
    m_Queue->Remove(Owner, Param, Wait);
    return S_OK;
}

STDMETHODIMP_(UINT)
CShellTaskScheduler::CountTasks(
    _In_ REFTASKOWNERID Owner)
{
    return m_Queue->Count(Owner);
}

STDMETHODIMP
CShellTaskScheduler::Status(
    _In_ DWORD ReleaseStatus,
    _In_ DWORD ThreadTimeout)
{
    m_Queue->Configure(ReleaseStatus, ThreadTimeout);
    return S_OK;
}

HRESULT
CSharedSchedulerFactory::FinalConstruct()
{
    CComObjectCached<CShellTaskScheduler> *Scheduler;
    HRESULT hr = CComObjectCached<CShellTaskScheduler>::CreateInstance(&Scheduler);
    if (FAILED(hr))
        return hr;

    m_Scheduler = Scheduler;
    return m_Scheduler->Status(ITSSFLAG_KILL_ON_DESTROY, 60000);
}

STDMETHODIMP
CSharedSchedulerFactory::CreateInstance(
    _In_opt_ IUnknown *Outer,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!Object)
        return E_POINTER;

    *Object = NULL;
    if (Outer)
        return CLASS_E_NOAGGREGATION;

    return m_Scheduler->QueryInterface(Iid, Object);
}
