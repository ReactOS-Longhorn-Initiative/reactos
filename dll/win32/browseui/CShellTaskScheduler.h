/*
 * PROJECT:     ReactOS browseui
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     IShellTaskScheduler implementation
 * COPYRIGHT:   Copyright 2020 Oleg Dubinskiy (oleg.dubinskij30@gmail.com)
 *             Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

class CShellTaskScheduler :
    public CComCoClass<CShellTaskScheduler, &CLSID_ShellTaskScheduler>,
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IShellTaskScheduler
{
    class Queue;
    Queue *m_Queue = NULL;

public:
    HRESULT FinalConstruct();
    void FinalRelease();

    STDMETHODIMP
    AddTask(
        _In_ IRunnableTask *Task,
        _In_ REFTASKOWNERID Owner,
        _In_ DWORD_PTR Param,
        _In_ DWORD Priority) override;

    STDMETHODIMP
    RemoveTasks(
        _In_ REFTASKOWNERID Owner,
        _In_ DWORD_PTR Param,
        _In_ BOOL Wait) override;

    STDMETHODIMP_(UINT)
    CountTasks(
        _In_ REFTASKOWNERID Owner) override;

    STDMETHODIMP
    Status(
        _In_ DWORD ReleaseStatus,
        _In_ DWORD ThreadTimeout) override;

    DECLARE_REGISTRY_RESOURCEID(IDR_SHELLTASKSCHEDULER)
    DECLARE_NOT_AGGREGATABLE(CShellTaskScheduler)
    DECLARE_PROTECT_FINAL_CONSTRUCT()

    BEGIN_COM_MAP(CShellTaskScheduler)
        COM_INTERFACE_ENTRY_IID(IID_IShellTaskScheduler, IShellTaskScheduler)
    END_COM_MAP()
};

// ATL retains the factory until BrowseUI unloads.
class CSharedSchedulerFactory : public CComClassFactory
{
    CComPtr<IShellTaskScheduler> m_Scheduler;

public:
    HRESULT FinalConstruct();

    STDMETHODIMP
    CreateInstance(
        _In_opt_ IUnknown *Outer,
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override;
};

class CSharedTaskScheduler : public CShellTaskScheduler
{
public:
    DECLARE_REGISTRY_RESOURCEID(IDR_SHAREDTASKSCHEDULER)
    DECLARE_CLASSFACTORY_EX(CSharedSchedulerFactory)
};
