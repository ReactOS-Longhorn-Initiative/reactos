/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Background preview tests for shell view frames
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include <DirectUI.h>
#include <preview.h>
#include "frame.h"
#include "browser.h"

static const GUID TestId = { 0x6fb6f8bd, 0xda41, 0x4bd8, { 0xad, 0x95, 0x38, 0xb8, 0x44, 0x4c, 0xad, 0x85 } };

struct TestProgress
{
    PCSTR Action;
    DWORD Since;
    UINT Cycle;
    UINT Request;
};

static CComAutoCriticalSection ProgressLock;
static TestProgress FrameProgress = { "frame test" };
static CHandle StopEvent, Monitor;
static DWORD FrameThread;
static LONG LastWorker;

void
TestStage(
    _In_z_ PCSTR Action,
    _In_ UINT Cycle,
    _In_ UINT Request)
{
    CComCritSecLock<CComAutoCriticalSection> Lock(ProgressLock);
    FrameProgress = { Action, GetTickCount(), Cycle, Request };
}

// A blocked shell call can prevent the frame from processing its own timers.
static DWORD
WINAPI
WatchFrame(
    _In_ LPVOID Parameter)
{
    HANDLE Log = Parameter;
    while (WaitForSingleObject(StopEvent, 1000) == WAIT_TIMEOUT)
    {
        TestProgress Current;
        {
            CComCritSecLock<CComAutoCriticalSection> Lock(ProgressLock);
            Current = FrameProgress;
        }
        DWORD Elapsed = GetTickCount() - Current.Since;
        if (Elapsed < 30000)
            continue;

        char Text[256];
        DWORD Written;
        StringCchPrintfA(Text, _countof(Text),
                         "Timeout after %lu ms in %s  cycle %u  request %u  frame %lu  last worker %ld\r\nFAIL\r\n",
                         Elapsed, Current.Action, Current.Cycle, Current.Request, FrameThread,
                         InterlockedCompareExchange(&LastWorker, 0, 0));
        WriteFile(Log, Text, lstrlenA(Text), &Written, NULL);
        FlushFileBuffers(Log);
        TerminateProcess(GetCurrentProcess(), ERROR_TIMEOUT);
        break;
    }
    return 0;
}

BOOL
StartFrameMonitor(
    _In_ HANDLE Log)
{
    StopEvent.Attach(CreateEventW(NULL, TRUE, FALSE, NULL));
    if (!StopEvent)
        return FALSE;

    FrameThread = GetCurrentThreadId();
    TestStage("create frame");
    Monitor.Attach(CreateThread(NULL, 0, WatchFrame, Log, 0, NULL));
    return Monitor != NULL;
}

void StopFrameMonitor()
{
    if (Monitor)
    {
        SetEvent(StopEvent);
        WaitForSingleObject(Monitor, INFINITE);
        Monitor.Close();
    }
    StopEvent.Close();
}

class CTestWork :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IFrameWorkItem
{
    LONG m_Ready = -1;
    DWORD m_FrameThread = GetCurrentThreadId();

public:
    CHandle Started, Proceed, Computed;
    DWORD Worker = 0;
    DWORD Caller = 0;
    HRESULT Result = S_OK;

    CTestWork() :
        Started(CreateEventW(NULL, TRUE, FALSE, NULL)),
        Proceed(CreateEventW(NULL, TRUE, TRUE, NULL)),
        Computed(CreateEventW(NULL, TRUE, FALSE, NULL))
    {
    }

    BEGIN_COM_MAP(CTestWork)
        COM_INTERFACE_ENTRY_IID(IID_IFrameWorkItem, IFrameWorkItem)
    END_COM_MAP()

    STDMETHODIMP DoWork() override
    {
        Worker = GetCurrentThreadId();
        InterlockedExchange(&LastWorker, Worker);
        SetEvent(Started);
        return WaitForSingleObject(Proceed, 15000) == WAIT_OBJECT_0 ? Result : E_ABORT;
    }

    STDMETHODIMP
    SetDispatchable(
        _In_ BOOL Dispatchable) override
    {
        InterlockedCompareExchange(&m_Ready, !!Dispatchable, -1);
        if (GetCurrentThreadId() != m_FrameThread)
            SetEvent(Computed);
        return S_OK;
    }

    STDMETHODIMP
    GetDispatchable(
        _Out_ BOOL *Dispatchable) override
    {
        LONG Ready = InterlockedCompareExchange(&m_Ready, -1, -1);
        if (Ready < 0)
            return E_FAIL;
        *Dispatchable = Ready;
        return S_OK;
    }

    STDMETHODIMP Dispatch() override
    {
        Caller = GetCurrentThreadId();
        return S_OK;
    }
};

static HRESULT
GetFrameTasks(
    _In_ CBrowser *Browser,
    _COM_Outptr_ IFrameTaskManager **Tasks)
{
    CComPtr<IObjectProvider> Provider;
    HRESULT hr = Browser->QueryService(IID_IFrameManager, IID_IObjectProvider,
                                       reinterpret_cast<void **>(&Provider));
    if (FAILED(hr))
        return hr;
    return Provider->QueryObject(OID_FrameTaskManager, IID_IFrameTaskManager,
                                 reinterpret_cast<void **>(Tasks));
}

static BOOL
WaitForSignal(
    _In_ HANDLE Signal,
    _In_z_ PCWSTR Action)
{
    DWORD Result = WaitForSingleObject(Signal, 5000);
    if (Result == WAIT_OBJECT_0)
        return TRUE;

    LogEvent(L"%s  wait 0x%08lX in %S  cycle %u  request %u  frame %lu  last worker %ld",
             Action, Result, FrameProgress.Action, FrameProgress.Cycle, FrameProgress.Request,
             GetCurrentThreadId(), InterlockedCompareExchange(&LastWorker, 0, 0));
    return FALSE;
}

static BOOL
StartBlockedWork(
    _In_ IFrameTaskManager *Tasks,
    _In_ CTestWork *Work)
{
    ResetEvent(Work->Proceed);
    HRESULT hr = Tasks->StartWorkItem(Work, TestId, 0);
    if (FAILED(hr))
    {
        LogEvent(L"Start blocked work  0x%08lX", hr);
        return FALSE;
    }
    return WaitForSignal(Work->Started, L"Start blocked work");
}

// Only pump the frame and its children. Navigation can reenter the inspector.
static BOOL
PumpFrame(
    _In_ HWND Window)
{
    MSG Message;
    if (PeekMessageW(&Message, Window, 0, 0, PM_REMOVE))
    {
        if (Message.message == WM_QUIT)
        {
            PostQuitMessage((int)Message.wParam);
            return FALSE;
        }
        DispatchMessageW(&Message);
        return TRUE;
    }

    DWORD Result = MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_POSTMESSAGE | QS_SENDMESSAGE);
    if (Result != WAIT_FAILED)
        return TRUE;

    LogEvent(L"Frame message wait failed  %lu", GetLastError());
    return FALSE;
}

BOOL
WaitForFrameWork(
    _In_ CBrowser *Browser)
{
    CComPtr<IFrameTaskManager> Tasks;
    CComPtr<CTestWork> Last = new CComObjectNoLock<CTestWork>;
    HRESULT hr = GetFrameTasks(Browser, &Tasks);
    if (SUCCEEDED(hr))
        hr = Tasks->StartWorkItem(Last, TestId, 0);
    if (FAILED(hr))
    {
        LogEvent(L"Queue frame work 0x%08lX", hr);
        return FALSE;
    }

    DWORD Start = GetTickCount();
    while (!Last->Caller)
    {
        if (GetTickCount() - Start >= 15000)
        {
            BOOL Started = WaitForSingleObject(Last->Started, 0) == WAIT_OBJECT_0;
            BOOL Done = WaitForSingleObject(Last->Computed, 0) == WAIT_OBJECT_0;
            LogEvent(L"Frame dispatch timed out in %S  cycle %u  request %u  "
                     L"frame %lu  worker %lu  started %d  completed %d",
                     FrameProgress.Action, FrameProgress.Cycle, FrameProgress.Request, GetCurrentThreadId(),
                     Started ? Last->Worker : 0, Started, Done);
            return FALSE;
        }
        if (!PumpFrame(Browser->FrameWindow()))
            return FALSE;
    }
    return Last->Caller == GetCurrentThreadId() && Last->Worker && Last->Worker != Last->Caller;
}

BOOL
TestFrameTasks(
    _In_ CBrowser *Browser)
{
    CComPtr<IFrameTaskManager> Tasks;
    if (FAILED(GetFrameTasks(Browser, &Tasks)))
        return FALSE;

    CComPtr<IObjectWithSite> Site;
    CComPtr<IViewFrameHost> Host;
    if (FAILED(Tasks->QueryInterface(IID_IObjectWithSite, reinterpret_cast<void **>(&Site))) ||
        FAILED(Site->GetSite(IID_IViewFrameHost, reinterpret_cast<void **>(&Host))) ||
        Host.p != static_cast<IViewFrameHost *>(Browser))
    {
        LogEvent(L"Unexpected frame task site");
        return FALSE;
    }

    CComPtr<CTestWork> Preview = new CComObjectNoLock<CTestWork>;
    if (!TestThumbnailProviders(Preview))
        return FALSE;

    CComPtr<CTestWork> Running = new CComObjectNoLock<CTestWork>;
    CComPtr<CTestWork> Pending = new CComObjectNoLock<CTestWork>;
    CComPtr<CTestWork> Ready = new CComObjectNoLock<CTestWork>;
    CComPtr<CTestWork> Failed = new CComObjectNoLock<CTestWork>;
    BOOL Pass = StartBlockedWork(Tasks, Running) &&
                SUCCEEDED(Tasks->StartWorkItem(Pending, TestId, 0)) &&
                SUCCEEDED(Tasks->StartWorkItem(Ready, TestId, FRAME_WORK_REPLACE));
    SetEvent(Running->Proceed);
    Failed->Result = E_FAIL;
    Pass = Pass && WaitForSignal(Ready->Computed, L"Finish replacement work") &&
           SUCCEEDED(Tasks->StartWorkItem(Failed, TestId, FRAME_WORK_REPLACE)) &&
           WaitForFrameWork(Browser) && !Running->Caller && !Pending->Worker &&
           !Ready->Caller && Failed->Worker && !Failed->Caller;
    LogEvent(L"Replace running, queued and completed work  %s", Pass ? L"PASS" : L"FAIL");

    CComPtr<CTestWork> Cancelled = new CComObjectNoLock<CTestWork>;
    Pass = Pass && SUCCEEDED(Tasks->StartWorkItem(Cancelled, TestId, 0)) &&
           SUCCEEDED(Tasks->CancelAllWorkItems()) && WaitForFrameWork(Browser) && !Cancelled->Caller;
    LogEvent(L"Cancel all and dispatch on the frame thread  %s", Pass ? L"PASS" : L"FAIL");
    return Pass;
}

struct Usage
{
    SIZE_T PrivateKB;
    DWORD Handles;
    DWORD Gdi;
    DWORD User;
};

static BOOL
MeasureUsage(
    _In_ PCWSTR Stage,
    _Out_ Usage *Sample)
{
    HANDLE Process = GetCurrentProcess();
    SYSTEM_INFO System;
    GetSystemInfo(&System);
    ULONG_PTR Address = reinterpret_cast<ULONG_PTR>(System.lpMinimumApplicationAddress);
    ULONG_PTR Limit = reinterpret_cast<ULONG_PTR>(System.lpMaximumApplicationAddress);
    SIZE_T Bytes = 0;
    while (Address < Limit)
    {
        MEMORY_BASIC_INFORMATION Region;
        if (!VirtualQuery(reinterpret_cast<LPCVOID>(Address), &Region, sizeof(Region)))
        {
            LogEvent(L"VirtualQuery failed at %p  %lu", reinterpret_cast<PVOID>(Address), GetLastError());
            return FALSE;
        }
        if (Region.Type == MEM_PRIVATE && Region.State == MEM_COMMIT)
            Bytes += Region.RegionSize;
        ULONG_PTR Next = reinterpret_cast<ULONG_PTR>(Region.BaseAddress) + Region.RegionSize;
        if (Next <= Address)
            break;
        Address = Next;
    }

    if (!Bytes || !GetProcessHandleCount(Process, &Sample->Handles))
        return FALSE;
    Sample->PrivateKB = Bytes / 1024;
    Sample->Gdi = GetGuiResources(Process, GR_GDIOBJECTS);
    Sample->User = GetGuiResources(Process, GR_USEROBJECTS);
    LogEvent(L"%s  private commit %Iu KiB  handles %lu  GDI %lu  USER %lu",
             Stage, Sample->PrivateKB, Sample->Handles, Sample->Gdi, Sample->User);
    return TRUE;
}

static BOOL
CheckLargePreview(
    _In_ CBrowser *Browser)
{
    DETAILS Data;
    if (FAILED(Browser->ReadSelection(&Data, FALSE)) || Data.Count != 1)
        return FALSE;

    PCWSTR Name = PathFindFileNameW(Data.Location);
    int Index = !lstrcmpiW(Name, L"Alpha.bmp") ? 0 : !lstrcmpiW(Name, L"Bravo.bmp") ? 1 : -1;
    return Index >= 0 && WaitForFrameWork(Browser) &&
           CheckPreviewSelection(&Data, TRUE, &StressSizes[Index]);
}

static BOOL
TestRapidSelection(
    _In_ CBrowser *Browser,
    _In_ UINT Cycle,
    _In_ int First,
    _In_ BOOL Block)
{
    CComPtr<IFrameTaskManager> Tasks;
    CComPtr<CTestWork> Gate = new CComObjectNoLock<CTestWork>;
    BOOL Pass = TRUE;
    if (Block)
    {
        TestStage("block preview worker", Cycle);
        Pass = SUCCEEDED(GetFrameTasks(Browser, &Tasks)) && StartBlockedWork(Tasks, Gate);
    }
    for (int i = 0; Pass && i < 32; ++i)
    {
        TestStage(Block ? "select while blocked" : "rapid selection", Cycle, i + 1);
        Pass = SUCCEEDED(Browser->SelectIndex((i + First) % 2));
        if (Pass)
        {
            TestStage(Block ? "queue while blocked" : "replace preview", Cycle, i + 1);
            Browser->UpdatePreview();
        }
    }
    DETAILS Data;
    if (Block)
    {
        TestStage("check pending preview", Cycle);
        Pass = Pass && SUCCEEDED(Browser->ReadSelection(&Data, FALSE)) && CheckPendingPreview(Data.Title);
    }
    SetEvent(Gate->Proceed);
    TestStage(Block ? "dispatch queued preview" : "dispatch latest preview", Cycle);
    return Pass && CheckLargePreview(Browser);
}

BOOL
TestLargePreviews(
    _In_ CBrowser *Browser)
{
    Usage Before, Warm, Current;
    if (!MeasureUsage(L"Before large previews", &Before))
        return FALSE;

    for (int Cycle = 0; Cycle < 5; ++Cycle)
    {
        for (int i = 0; i < 4; ++i)
        {
            TestStage("select large image", Cycle + 1, i + 1);
            if (FAILED(Browser->SelectIndex(i % 2)))
                return FALSE;
            TestStage("queue large preview", Cycle + 1, i + 1);
            Browser->UpdatePreview();
            TestStage("dispatch large preview", Cycle + 1, i + 1);
            if (!CheckLargePreview(Browser))
                return FALSE;
        }

        if (!TestRapidSelection(Browser, Cycle + 1, Cycle % 2, TRUE) ||
            !TestRapidSelection(Browser, Cycle + 1, (Cycle + 1) % 2, FALSE))
            return FALSE;

        TestStage("measure resources", Cycle + 1);
        if (!MeasureUsage(Cycle ? L"After cycle" : L"After warm-up", &Current))
            return FALSE;
        if (!Cycle)
            Warm = Current;
    }

    BOOL Pass = Current.PrivateKB <= Warm.PrivateKB + 8192 && Current.Handles <= Warm.Handles + 8 &&
                Current.Gdi <= Warm.Gdi + 2 && Current.User <= Warm.User + 2;
    LogEvent(L"20 large previews and 320 rapid selections  %s", Pass ? L"PASS" : L"FAIL");
    return Pass;
}

static BOOL
QueuePreview(
    _In_ CBrowser *Browser,
    _In_ int Index,
    _Out_ DETAILS *Data)
{
    if (FAILED(Browser->SelectIndex(Index)))
        return FALSE;
    Browser->UpdatePreview();
    return SUCCEEDED(Browser->ReadSelection(Data, FALSE)) && Data->Count == 1 &&
           CheckPendingPreview(Data->Title);
}

BOOL
TestPreviewNavigation(
    _In_ CBrowser *Browser,
    _In_ PCWSTR Parent,
    _In_ UINT Cycle)
{
    TestStage("cancel pending preview", Cycle);
    CComPtr<IFrameTaskManager> Tasks;
    if (FAILED(GetFrameTasks(Browser, &Tasks)))
        return FALSE;

    DETAILS Data;
    CComPtr<CTestWork> Cancelled = new CComObjectNoLock<CTestWork>;
    BOOL Pass = StartBlockedWork(Tasks, Cancelled) && QueuePreview(Browser, Cycle % 2, &Data) &&
                SUCCEEDED(Tasks->CancelAllWorkItems());
    SetEvent(Cancelled->Proceed);
    Pass = Pass && WaitForFrameWork(Browser) && !Cancelled->Caller && CheckPendingPreview(Data.Title);
    LogEvent(L"Cancel preview %u  %s", Cycle, Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    // Changing views cancels the preview but must preserve unrelated work.
    TestStage("navigate with pending preview", Cycle);
    CComPtr<CTestWork> Gate = new CComObjectNoLock<CTestWork>;
    CComPtr<CTestWork> Stale = new CComObjectNoLock<CTestWork>;
    Pass = StartBlockedWork(Tasks, Gate) && QueuePreview(Browser, (Cycle + 1) % 2, &Data) &&
           SUCCEEDED(Tasks->StartWorkItem(Stale, PreviewTaskId, 0)) && SUCCEEDED(Browser->Open(Parent));
    SetEvent(Gate->Proceed);
    Pass = Pass && WaitForFrameWork(Browser) && Gate->Caller == GetCurrentThreadId() &&
           !Stale->Caller && WaitForSingleObject(Stale->Started, 0) == WAIT_TIMEOUT &&
           Browser->CheckLayout(LAYOUTTYPE_NORMAL) && !InspectPreview(Browser->FrameWindow());
    LogEvent(L"Navigate with pending preview %u  %s", Cycle, Pass ? L"PASS" : L"FAIL");
    return Pass;
}

BOOL
TestFrameShutdown(
    _In_ CBrowser *Browser,
    _In_ UINT Cycle)
{
    if (Cycle)
    {
        TestStage("check preview after navigation", Cycle);
        if (FAILED(Browser->SelectIndex(Cycle % 2)))
            return FALSE;
        Browser->UpdatePreview();
        if (!CheckLargePreview(Browser))
            return FALSE;
    }

    TestStage("queue work before shutdown", Cycle);
    CComPtr<IFrameTaskManager> Tasks;
    CComPtr<CTestWork> Work = new CComObjectNoLock<CTestWork>;
    CComPtr<CTestWork> Pending = new CComObjectNoLock<CTestWork>;
    DETAILS Data;
    BOOL Pass = SUCCEEDED(GetFrameTasks(Browser, &Tasks)) && StartBlockedWork(Tasks, Work) &&
                SUCCEEDED(Tasks->StartWorkItem(Pending, TestId, 0)) &&
                (!Cycle || QueuePreview(Browser, (Cycle + 1) % 2, &Data));

    TestStage("close frame during work", Cycle);
    ClosePane();
    Browser->Close();
    SetEvent(Work->Proceed);
    Pass = Pass && WaitForSignal(Work->Computed, L"Finish work after shutdown") &&
           Tasks->StartWorkItem(Work, TestId, 0) == RPC_E_DISCONNECTED &&
           SUCCEEDED(Tasks->DispatchCompletedWorkItems()) && !Work->Caller && !Pending->Caller &&
           WaitForSingleObject(Pending->Started, 0) == WAIT_TIMEOUT;
    LogEvent(L"Close frame during work  %s", Pass ? L"PASS" : L"FAIL");
    return Pass;
}
