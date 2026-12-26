/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Schedule and dispatch shell view frame work
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlguid_undoc.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include "tasks.h"

// Only the frame thread walks the list. The worker never dereferences the frame.
class CFrameJob :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IRunnableTask
{
    LONG m_State = IRTIR_TASK_NOT_RUNNING;

public:
    CComPtr<IFrameWorkItem> Item;
    GUID Id;
    HWND Window;
    CFrameJob *Next;

    BEGIN_COM_MAP(CFrameJob)
        COM_INTERFACE_ENTRY_IID(IID_IRunnableTask, IRunnableTask)
    END_COM_MAP()

    STDMETHODIMP Run() override
    {
        if (InterlockedCompareExchange(&m_State, IRTIR_TASK_RUNNING,
                                       IRTIR_TASK_NOT_RUNNING) != IRTIR_TASK_NOT_RUNNING)
            return S_FALSE;

        HRESULT hr = Item->DoWork();
        Item->SetDispatchable(SUCCEEDED(hr));
        if (InterlockedExchange(&m_State, IRTIR_TASK_FINISHED) == IRTIR_TASK_RUNNING)
            PostMessageW(Window, CFrameTasks::WM_DISPATCH_WORK, 0, 0);
        return S_OK;
    }

    STDMETHODIMP
    Kill(
        _In_ BOOL Wait) override
    {
        if (InterlockedExchange(&m_State, IRTIR_TASK_FINISHED) != IRTIR_TASK_FINISHED)
            Item->SetDispatchable(FALSE);
        return S_OK;
    }

    STDMETHODIMP Suspend() override { return E_NOTIMPL; }
    STDMETHODIMP Resume() override { return E_NOTIMPL; }

    STDMETHODIMP_(ULONG) IsRunning() override
    {
        return InterlockedCompareExchange(&m_State, 0, 0);
    }
};

HRESULT
CFrameTasks::Initialize(
    _In_ HWND Window,
    _In_ IViewFrameHost *Host)
{
    HRESULT hr = CoCreateGuid(&m_Owner);
    if (FAILED(hr))
        return hr;

    m_Window = Window;
    return SetSite(Host);
}

void CFrameTasks::Disconnect()
{
    m_Window = NULL;
    Cancel(NULL);
    m_Scheduler.Release();
    m_Site.Release();
}

STDMETHODIMP
CFrameTasks::SetSite(
    _In_opt_ IUnknown *Site)
{
    m_Site = Site;
    return S_OK;
}

STDMETHODIMP
CFrameTasks::GetSite(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!Object)
        return E_POINTER;
    *Object = NULL;
    return m_Site ? m_Site->QueryInterface(Iid, Object) : E_FAIL;
}

void
CFrameTasks::Cancel(
    _In_opt_ const GUID *TaskId)
{
    CFrameJob **Link = &m_Head;
    CFrameJob *Removed = NULL;
    while (*Link)
    {
        CFrameJob *Job = *Link;
        if (!TaskId || IsEqualGUID(Job->Id, *TaskId))
        {
            *Link = Job->Next;
            Job->Next = Removed;
            Removed = Job;
        }
        else
            Link = &Job->Next;
    }

    CComPtr<IShellTaskScheduler> Scheduler = m_Scheduler;
    while (Removed)
    {
        CFrameJob *Job = Removed;
        Removed = Job->Next;
        Job->Item->SetDispatchable(FALSE);
        Scheduler->RemoveTasks(m_Owner, reinterpret_cast<DWORD_PTR>(Job), FALSE);
        Job->Release();
    }
}

STDMETHODIMP
CFrameTasks::StartWorkItem(
    _In_ IFrameWorkItem *Item,
    _In_ REFCLSID TaskId,
    _In_ int Flags)
{
    if (!Item)
        return E_INVALIDARG;
    if (GetCurrentThreadId() != m_Thread)
        return RPC_E_WRONG_THREAD;
    if (!m_Window)
        return RPC_E_DISCONNECTED;

    if (m_Site && !m_Scheduler)
    {
        IUnknown_QueryService(m_Site, IID_IShellTaskScheduler, IID_IShellTaskScheduler,
                              reinterpret_cast<void **>(&m_Scheduler));
    }
    if (!m_Scheduler)
    {
        HRESULT hr = m_Scheduler.CoCreateInstance(CLSID_SharedTaskScheduler, IID_IShellTaskScheduler,
                                                   NULL, CLSCTX_INPROC_SERVER);
        if (FAILED(hr))
            return hr;
    }

    CComObject<CFrameJob> *Job;
    HRESULT hr = CComObject<CFrameJob>::CreateInstance(&Job);
    if (FAILED(hr))
        return hr;

    Job->AddRef();
    Job->Item = Item;
    Job->Id = TaskId;
    if (Flags & FRAME_WORK_REPLACE)
        Cancel(&TaskId);

    Job->Window = m_Window;
    hr = m_Window ? m_Scheduler->AddTask(Job, m_Owner, reinterpret_cast<DWORD_PTR>(Job),
                                          ITSAT_DEFAULT_PRIORITY) : RPC_E_DISCONNECTED;
    if (SUCCEEDED(hr) && m_Window)
    {
        Job->Next = m_Head;
        m_Head = Job;
    }
    else
        Job->Release();
    return hr;
}

STDMETHODIMP CFrameTasks::DispatchCompletedWorkItems()
{
    if (GetCurrentThreadId() != m_Thread)
        return RPC_E_WRONG_THREAD;

    CFrameJob **Link = &m_Head;
    while (*Link)
    {
        CFrameJob *Job = *Link;
        if (Job->IsRunning() != IRTIR_TASK_FINISHED)
        {
            Link = &Job->Next;
            continue;
        }

        *Link = Job->Next;
        BOOL Ready;
        if (SUCCEEDED(Job->Item->GetDispatchable(&Ready)) && Ready && m_Window)
            Job->Item->Dispatch();
        Job->Release();

        // Dispatch may have changed the selection or closed the window.
        Link = &m_Head;
    }
    return S_OK;
}

STDMETHODIMP CFrameTasks::CancelAllWorkItems()
{
    if (GetCurrentThreadId() != m_Thread)
        return RPC_E_WRONG_THREAD;

    Cancel(NULL);
    return S_OK;
}
