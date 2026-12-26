/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     IShellTaskScheduler tests
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <apitest.h>
#include <shlobj.h>
#include <shlguid_undoc.h>
#include <atlbase.h>
#include <atlcom.h>
#include <shellutils.h>

static const GUID OwnerA = {0x0cf80c4a, 0x879a, 0x4669, {0xb1, 0x40, 0xb5, 0x16, 0x67, 0x64, 0x29, 0x03}};
static const GUID OwnerB = {0xe885c83c, 0x3291, 0x4691, {0xb4, 0xfe, 0x08, 0x2d, 0x16, 0x60, 0x64, 0x9a}};
static LONG Sequence;

class CTestTask :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IRunnableTask
{
public:
    CHandle Started, Proceed, Finished;
    DWORD ThreadId = 0;
    LONG Order = 0, ResumeOrder = 0, Suspends = 0, Kills = 0;
    BOOL Wait = TRUE;
    HRESULT Apartment = E_FAIL;
    bool CanSuspend = false;
    CHandle Destroyed;
    CComPtr<IShellTaskScheduler> RemoveSelf;
    HRESULT Removal = E_FAIL;

    CTestTask() :
        Started(CreateEventW(NULL, TRUE, FALSE, NULL)),
        Proceed(CreateEventW(NULL, TRUE, TRUE, NULL)),
        Finished(CreateEventW(NULL, TRUE, FALSE, NULL))
    {
    }

    ~CTestTask()
    {
        if (Destroyed)
            SetEvent(Destroyed);
    }

    STDMETHODIMP Run() override
    {
        ThreadId = GetCurrentThreadId();
        Apartment = CoInitialize(NULL);
        if (SUCCEEDED(Apartment))
            CoUninitialize();

        Order = InterlockedIncrement(&Sequence);
        SetEvent(Started);
        if (RemoveSelf)
            Removal = RemoveSelf->RemoveTasks(OwnerA, ITSAT_DEFAULT_LPARAM, TRUE);
        DWORD Result = WaitForSingleObject(Proceed, 10000);
        if (CanSuspend && Suspends)
            return E_PENDING;

        SetEvent(Finished);
        return Result == WAIT_OBJECT_0 ? S_OK : E_FAIL;
    }

    STDMETHODIMP
    Kill(
        _In_ BOOL WaitForCompletion) override
    {
        Wait = WaitForCompletion;
        InterlockedIncrement(&Kills);
        SetEvent(Proceed);
        return S_OK;
    }

    STDMETHODIMP Suspend() override
    {
        InterlockedIncrement(&Suspends);
        if (!CanSuspend)
            return E_NOTIMPL;

        SetEvent(Proceed);
        return S_OK;
    }

    STDMETHODIMP Resume() override
    {
        ResumeOrder = InterlockedIncrement(&Sequence);
        SetEvent(Finished);
        return S_OK;
    }

    STDMETHODIMP_(ULONG) IsRunning() override
    {
        if (!ThreadId)
            return IRTIR_TASK_NOT_RUNNING;
        if (WaitForSingleObject(Finished, 0) == WAIT_OBJECT_0)
            return IRTIR_TASK_FINISHED;
        return IRTIR_TASK_RUNNING;
    }

    BEGIN_COM_MAP(CTestTask)
        COM_INTERFACE_ENTRY_IID(IID_IRunnableTask, IRunnableTask)
    END_COM_MAP()
};

static CComPtr<CTestTask>
CreateTask(
    _In_ BOOL Block = FALSE)
{
    CComPtr<CTestTask> Task = new CComObjectNoLock<CTestTask>;
    if (Block)
        ResetEvent(Task->Proceed);
    return Task;
}

static void
TestQueue(
    _In_ IShellTaskScheduler *Scheduler)
{
    CComPtr<CTestTask> First = CreateTask(TRUE);
    CComPtr<CTestTask> Low = CreateTask();
    CComPtr<CTestTask> High = CreateTask();
    CComPtr<CTestTask> Equal = CreateTask();
    CComPtr<CTestTask> Removed = CreateTask();

    ok_int(Scheduler->CountTasks(TOID_NULL), 0);
    ok_hex(Scheduler->AddTask(NULL, OwnerA, 0, ITSAT_DEFAULT_PRIORITY), E_INVALIDARG);
    ok_hex(Scheduler->AddTask(First, TOID_NULL, 0, ITSAT_DEFAULT_PRIORITY), E_INVALIDARG);
    ok_hex(Scheduler->RemoveTasks(OwnerA, ITSAT_DEFAULT_LPARAM, TRUE), S_OK);

    ok_hex(Scheduler->AddTask(First, OwnerA, 1, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(First->Started, 5000), WAIT_OBJECT_0);
    ok(First->ThreadId != GetCurrentThreadId(), "Task ran on the caller thread\n");
    ok_hex(First->Apartment, S_FALSE);
    ok_hex(Scheduler->AddTask(Low, OwnerA, 2, ITSAT_MIN_PRIORITY), S_OK);
    ok_hex(Scheduler->AddTask(High, OwnerB, 2, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_hex(Scheduler->AddTask(Equal, OwnerB, 3, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_hex(Scheduler->AddTask(Removed, OwnerA, 3, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(Scheduler->CountTasks(OwnerA), 3);
    ok_int(Scheduler->CountTasks(OwnerB), 2);
    ok_int(Scheduler->CountTasks(TOID_NULL), 5);

    ok_hex(Scheduler->RemoveTasks(OwnerA, 3, TRUE), S_OK);
    ok_int(Scheduler->CountTasks(OwnerA), 2);
    ok_int(Scheduler->CountTasks(TOID_NULL), 4);
    ok_hex(Scheduler->RemoveTasks(OwnerA, 1, FALSE), S_OK);
    ok_int(First->Kills, 0);
    ok_int(Scheduler->CountTasks(OwnerA), 2);
    SetEvent(First->Proceed);
    ok_int(WaitForSingleObject(Low->Finished, 5000), WAIT_OBJECT_0);
    ok_hex(Scheduler->RemoveTasks(TOID_NULL, ITSAT_DEFAULT_LPARAM, TRUE), S_OK);
    ok_int(Scheduler->CountTasks(TOID_NULL), 0);
    ok_int(High->Order, First->Order + 1);
    ok_int(Equal->Order, High->Order + 1);
    ok_int(Low->Order, Equal->Order + 1);
    ok_int(Removed->Order, 0);
    ok_int(Removed->Kills, 0);
}

static void
TestPriority(
    _In_ IShellTaskScheduler *Scheduler)
{
    CComPtr<CTestTask> Low = CreateTask(TRUE);
    CComPtr<CTestTask> High = CreateTask();
    Low->CanSuspend = true;
    ok_hex(Scheduler->AddTask(Low, OwnerA, 0, ITSAT_MIN_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Low->Started, 5000), WAIT_OBJECT_0);
    ok_hex(Scheduler->AddTask(High, OwnerB, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Low->Finished, 5000), WAIT_OBJECT_0);
    ok_int(Low->Suspends, 1);
    ok_int(High->Order, Low->Order + 1);
    ok_int(Low->ResumeOrder, High->Order + 1);

    CComPtr<CTestTask> Blocked = CreateTask(TRUE);
    CComPtr<CTestTask> Urgent = CreateTask();
    ok_hex(Scheduler->AddTask(Blocked, OwnerA, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Blocked->Started, 5000), WAIT_OBJECT_0);
    ok_hex(Scheduler->AddTask(Urgent, OwnerB, 0, ITSAT_MAX_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Urgent->Finished, 5000), WAIT_OBJECT_0);
    ok(Urgent->ThreadId != Blocked->ThreadId, "Expected another worker\n");
    SetEvent(Blocked->Proceed);
    ok_hex(Scheduler->RemoveTasks(TOID_NULL, ITSAT_DEFAULT_LPARAM, TRUE), S_OK);
}

static void
TestSuspendedRemoval(
    _In_ IShellTaskScheduler *Scheduler)
{
    CComPtr<CTestTask> Low = CreateTask(TRUE);
    CComPtr<CTestTask> High = CreateTask(TRUE);
    Low->CanSuspend = true;
    ok_hex(Scheduler->AddTask(Low, OwnerA, 0, ITSAT_MIN_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Low->Started, 5000), WAIT_OBJECT_0);
    ok_hex(Scheduler->AddTask(High, OwnerB, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(High->Started, 5000), WAIT_OBJECT_0);
    ok_int(Scheduler->CountTasks(OwnerA), 1);
    ok_hex(Scheduler->RemoveTasks(OwnerA, ITSAT_DEFAULT_LPARAM, TRUE), S_OK);
    ok_int(Low->Kills, 1);
    ok_int(Low->Wait, FALSE);
    SetEvent(High->Proceed);
    ok_hex(Scheduler->RemoveTasks(OwnerB, ITSAT_DEFAULT_LPARAM, TRUE), S_OK);
    ok_int(Low->ResumeOrder, 0);
}

static void
TestRemoval(
    _In_ IShellTaskScheduler *Scheduler)
{
    CComPtr<CTestTask> Active = CreateTask(TRUE);
    CComPtr<CTestTask> Pending = CreateTask();
    ok_hex(Scheduler->Status(ITSSFLAG_KILL_ON_DESTROY, ITSS_THREAD_TIMEOUT_NO_CHANGE), S_OK);
    ok_hex(Scheduler->AddTask(Active, OwnerA, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Active->Started, 5000), WAIT_OBJECT_0);
    ok_hex(Scheduler->AddTask(Pending, OwnerB, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_hex(Scheduler->RemoveTasks(TOID_NULL, 1, FALSE), S_OK);
    ok_int(Scheduler->CountTasks(TOID_NULL), 2);
    ok_hex(Scheduler->RemoveTasks(TOID_NULL, 0, TRUE), S_OK);
    ok_int(Scheduler->CountTasks(TOID_NULL), 0);
    ok_int(Active->Kills, 1);
    ok_int(Active->Wait, FALSE);
    ok_int(WaitForSingleObject(Active->Finished, 0), WAIT_OBJECT_0);
    ok_int(Pending->Kills, 0);
    ok_int(Pending->Order, 0);

    CComPtr<CTestTask> Self = CreateTask();
    Self->RemoveSelf = Scheduler;
    ok_hex(Scheduler->AddTask(Self, OwnerA, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Self->Finished, 5000), WAIT_OBJECT_0);
    ok_hex(Self->Removal, S_OK);
    ok_int(Self->Kills, 0);
}

static void
TestShutdown(
    _In_ DWORD Flags)
{
    CComPtr<IShellTaskScheduler> Scheduler;
    HRESULT hr = Scheduler.CoCreateInstance(CLSID_ShellTaskScheduler, IID_IShellTaskScheduler);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    CComPtr<CTestTask> Active = CreateTask(TRUE);
    CComPtr<CTestTask> Pending = CreateTask();
    CHandle Destroyed(CreateEventW(NULL, TRUE, FALSE, NULL));
    HANDLE Copy = NULL;
    BOOL Ret = DuplicateHandle(GetCurrentProcess(), Destroyed, GetCurrentProcess(),
                               &Copy, 0, FALSE, DUPLICATE_SAME_ACCESS);
    ok_int(Ret, TRUE);
    Pending->Destroyed.Attach(Copy);

    ok_hex(Scheduler->Status(Flags, ITSS_THREAD_TERMINATE_TIMEOUT), S_OK);
    ok_hex(Scheduler->AddTask(Active, OwnerA, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Active->Started, 5000), WAIT_OBJECT_0);
    ok_hex(Scheduler->AddTask(Pending, OwnerB, 0, ITSAT_DEFAULT_PRIORITY), S_OK);
    Pending.Release();
    ok_int(WaitForSingleObject(Destroyed, 0), WAIT_TIMEOUT);
    LONG Order = Active->Order;
    Scheduler.Release();
    ok_int(Active->Kills, Flags == ITSSFLAG_KILL_ON_DESTROY);
    SetEvent(Active->Proceed);
    ok_int(WaitForSingleObject(Active->Finished, 5000), WAIT_OBJECT_0);
    ok_int(WaitForSingleObject(Destroyed, 5000), WAIT_OBJECT_0);
    ok_int(Sequence, Order);
}

static void
TestIdleTimeout(
    _In_ IShellTaskScheduler *Scheduler)
{
    ok_hex(Scheduler->Status(ITSSFLAG_COMPLETE_ON_DESTROY, 0), S_OK);
    ok_hex(Scheduler->Status(ITSSFLAG_COMPLETE_ON_DESTROY, ITSS_THREAD_TIMEOUT_NO_CHANGE), S_OK);
    for (UINT i = 0; i < 8; ++i)
    {
        CComPtr<CTestTask> Task = CreateTask();
        ok_hex(Scheduler->AddTask(Task, OwnerA, i, ITSAT_DEFAULT_PRIORITY), S_OK);
        ok_int(WaitForSingleObject(Task->Finished, 5000), WAIT_OBJECT_0);
        ok_hex(Scheduler->RemoveTasks(OwnerA, i, TRUE), S_OK);
        ok_int(Scheduler->CountTasks(TOID_NULL), 0);
    }
}

static void
TestSharedScheduler(
    _In_ IShellTaskScheduler *Private)
{
    CComPtr<IShellTaskScheduler> First, Second;
    HRESULT hr = First.CoCreateInstance(CLSID_SharedTaskScheduler, IID_IShellTaskScheduler);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    hr = Second.CoCreateInstance(CLSID_SharedTaskScheduler, IID_IShellTaskScheduler);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    ok(First.p == Second.p, "Expected a shared scheduler\n");
    CComPtr<CTestTask> Active = CreateTask(TRUE);
    ok_hex(First->AddTask(Active, OwnerA, 1, ITSAT_DEFAULT_PRIORITY), S_OK);
    ok_int(WaitForSingleObject(Active->Started, 5000), WAIT_OBJECT_0);
    First.Release();
    ok_int(Second->CountTasks(OwnerA), 1);
    ok_int(Private->CountTasks(OwnerA), 0);
    ok_hex(Second->RemoveTasks(OwnerA, 1, TRUE), S_OK);
    ok_int(Active->Kills, 1);
    ok_int(Second->CountTasks(OwnerA), 0);
}

START_TEST(IShellTaskScheduler)
{
    CCoInit Init;
    ok_hex(Init.hr, S_OK);
    if (FAILED(Init.hr))
        return;

    CComPtr<IShellTaskScheduler> Scheduler;
    HRESULT hr = Scheduler.CoCreateInstance(CLSID_ShellTaskScheduler, IID_IShellTaskScheduler);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    TestQueue(Scheduler);
    TestSuspendedRemoval(Scheduler);
    TestPriority(Scheduler);
    TestRemoval(Scheduler);
    TestIdleTimeout(Scheduler);
    TestShutdown(ITSSFLAG_COMPLETE_ON_DESTROY);
    TestShutdown(ITSSFLAG_KILL_ON_DESTROY);
    TestSharedScheduler(Scheduler);
}
