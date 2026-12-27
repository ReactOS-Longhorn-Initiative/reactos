/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the order list export and the category cache task without running them
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_OrderList(void)
{
    IPersistFolder *Persist;
    PIDLIST_ABSOLUTE IdList = NULL;
    CLSID Clsid;

    if (!EfCreateChecked(EfOrderList, EF_ARGS(IPersistFolder, &Persist)))
        return;

    ok_hr(Persist->GetClassID(&Clsid), S_OK);
    ok(Clsid == EfClasses[EfOrderList].Clsid, "Got another class ID\n");

    /* Only folders inside the favorites are accepted */
    ok_hr(Persist->Initialize(NULL), E_INVALIDARG);
    SHGetSpecialFolderLocation(NULL, CSIDL_WINDOWS, &IdList);
    ok_hr(Persist->Initialize(IdList), E_INVALIDARG);
    ILFree(IdList);
    ok_int(Persist->Release(), 0);
}

static
void
Test_CacheTask(void)
{
    IServiceProvider *Provider = NULL;
    IQueryContinue *Continue = NULL;
    IRunnableTask *Task;
    IUnknown *Service;

    if (!EfCreateChecked(EfComCatCacheTask, EF_ARGS(IRunnableTask, &Task)))
        return;

    ok_int(Task->IsRunning(), IRTIR_TASK_NOT_RUNNING);
    ok_hr(Task->Resume(), E_FAIL);
    ok_hr(Task->Suspend(), E_NOTIMPL);
    ok_hr(Task->Kill(FALSE), E_NOTIMPL);
    ok_int(Task->IsRunning(), IRTIR_TASK_NOT_RUNNING);

    /* The task can be asked if it should go on, directly and as a service */
    ok_hr(Task->QueryInterface(EF_ARGS(IQueryContinue, &Continue)), S_OK);
    if (Continue)
        ok_hr(Continue->QueryContinue(), S_OK);
    ok_hr(Task->QueryInterface(EF_ARGS(IServiceProvider, &Provider)), S_OK);
    if (Provider)
    {
        Service = NULL;
        ok_hr(Provider->QueryService(IID_IQueryContinue, IID_IQueryContinue, (void **)&Service),
              S_OK);
        ok_ptr(Service, Continue);
        EfRelease(Service);

        Service = EF_BAD_POINTER;
        ok_hr(Provider->QueryService(IID_IStream, IID_IUnknown, (void **)&Service), E_FAIL);
        ok_ptr(Service, NULL);
        Provider->Release();
    }
    EfRelease(Continue);
    ok_int(Task->Release(), 0);
}

START_TEST(OrderList)
{
    if (!EfStart())
        return;

    Test_OrderList();
    Test_CacheTask();
}
