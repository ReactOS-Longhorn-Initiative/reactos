/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Schedule and dispatch shell view frame work
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "viewframe.h"

class CFrameJob;

class CFrameTasks :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IFrameTaskManager,
    public IObjectWithSite
{
    CComPtr<IUnknown> m_Site;
    CComPtr<IShellTaskScheduler> m_Scheduler;
    GUID m_Owner = GUID_NULL;
    HWND m_Window = NULL;
    DWORD m_Thread = GetCurrentThreadId();
    CFrameJob *m_Head = NULL;

public:
    enum { WM_DISPATCH_WORK = WM_APP + 10 };

    BEGIN_COM_MAP(CFrameTasks)
        COM_INTERFACE_ENTRY_IID(IID_IFrameTaskManager, IFrameTaskManager)
        COM_INTERFACE_ENTRY_IID(IID_IObjectWithSite, IObjectWithSite)
    END_COM_MAP()

    HRESULT Initialize(_In_ HWND Window, _In_ IViewFrameHost *Host);
    void Disconnect();
    void Cancel(_In_opt_ const GUID *TaskId);

    STDMETHOD(SetSite)(_In_opt_ IUnknown *Site) override;
    STDMETHOD(GetSite)(_In_ REFIID Iid, _COM_Outptr_ void **Object) override;
    STDMETHOD(StartWorkItem)(
        _In_ IFrameWorkItem *Item,
        _In_ REFCLSID TaskId,
        _In_ int Flags) override;
    STDMETHOD(DispatchCompletedWorkItems)() override;
    STDMETHOD(CancelAllWorkItems)() override;
};
