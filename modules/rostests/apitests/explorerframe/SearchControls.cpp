/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the search controls and breadcrumb bar before they have a window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_Search(
    _In_ EF_CLASS_INDEX Class,
    _In_ HRESULT FocusResult)
{
    IInputObject *Input;
    IWinEventHandler *Events = NULL;

    if (!EfCreateChecked(Class, EF_ARGS(IInputObject, &Input)))
        return;

    EfCheckNoWindow(Input, S_FALSE);
    ok_ptr(GetFocus(), NULL);
    ok_hr(Input->HasFocusIO(), FocusResult);

    ok_hr(Input->QueryInterface(EF_ARGS(IWinEventHandler, &Events)), S_OK);
    if (Events)
    {
        ok_hr(Events->IsWindowOwner(GetDesktopWindow()), S_FALSE);
        Events->Release();
    }

    ok_int(Input->Release(), 0);
}

static
void
Test_Breadcrumb(void)
{
    IPersistIDList *Persist;
    PIDLIST_ABSOLUTE IdList = NULL;
    CLSID Clsid;

    if (!EfCreateChecked(EfBreadcrumbBar, EF_ARGS(IPersistIDList, &Persist)))
        return;

    EfCheckNoWindow(Persist, E_FAIL);
    ok_hr(Persist->GetClassID(&Clsid), S_OK);
    ok(Clsid == EfClasses[EfBreadcrumbBar].Clsid, "Got another class ID\n");
    ok_hr(Persist->GetIDList(&IdList), E_FAIL);
    SHGetSpecialFolderLocation(NULL, CSIDL_WINDOWS, &IdList);
    ok_hr(Persist->SetIDList(IdList), E_NOTIMPL);
    ILFree(IdList);
    ok_int(Persist->Release(), 0);
}

START_TEST(SearchControls)
{
    if (!EfStart())
        return;

    winetest_push_context("SearchBox");
    Test_Search(EfSearchBox, S_FALSE);
    winetest_pop_context();

    winetest_push_context("SearchControl");
    /* Its missing windows compare equal to a missing focus */
    Test_Search(EfSearchControl, S_OK);
    winetest_pop_context();

    Test_Breadcrumb();
}
