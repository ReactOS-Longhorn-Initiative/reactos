/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the items view and the popups before they have a window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_ItemsView(void)
{
    IPersistIDList *Persist;
    IEfVisualProperties *Visual = NULL;
    IInputObject *Input = NULL;
    IOleWindow *OleWindow = NULL;
    PIDLIST_ABSOLUTE IdList = NULL;
    LOGFONTW Font = { 0 };
    COLORREF Color = 0;
    CLSID Clsid;
    HWND Window = NULL;
    int Height = 0;

    if (!EfCreateChecked(EfItemsView, EF_ARGS(IPersistIDList, &Persist)))
        return;

    ok_hr(Persist->GetClassID(&Clsid), E_NOTIMPL);
    ok_hr(Persist->GetIDList(&IdList), E_NOTIMPL);
    SHGetSpecialFolderLocation(NULL, CSIDL_WINDOWS, &IdList);
    ok_hr(Persist->SetIDList(IdList), E_FAIL);
    ILFree(IdList);

    ok_hr(Persist->QueryInterface(EF_ARGS(IOleWindow, &OleWindow)), S_OK);
    if (OleWindow)
    {
        ok_hr(OleWindow->GetWindow(&Window), E_FAIL);
        ok_hr(OleWindow->ContextSensitiveHelp(TRUE), E_NOTIMPL);
        OleWindow->Release();
    }

    ok_hr(Persist->QueryInterface(EF_ARGS(IInputObject, &Input)), S_OK);
    if (Input)
    {
        ok_hr(Input->HasFocusIO(), S_FALSE);
        ok_hr(Input->UIActivateIO(TRUE, NULL), E_NOTIMPL);
        Input->Release();
    }

    ok_hr(Persist->QueryInterface(IID_IEfVisualProperties, (void **)&Visual), S_OK);
    if (Visual)
    {
        ok_hr(Visual->SetWatermark(NULL, 0), E_NOTIMPL);
        ok_hr(Visual->SetColor(EF_COLOR_TEXT, RGB(1, 2, 3)), E_FAIL);
        ok_hr(Visual->GetColor(EF_COLOR_TEXT, &Color), E_FAIL);
        ok_hex(Color, CLR_INVALID);
        ok_hr(Visual->SetItemHeight(20), E_NOTIMPL);
        ok_hr(Visual->GetItemHeight(&Height), E_NOTIMPL);
        ok_hr(Visual->SetFont(&Font, FALSE), E_NOTIMPL);
        ok_hr(Visual->SetTheme(L"Explorer", NULL), E_FAIL);
        Visual->Release();
    }

    ok_int(Persist->Release(), 0);
}

static
void
Test_ListViewPopup(void)
{
    IEfVisualProperties *Visual;
    LOGFONTW Font = { 0 };
    COLORREF Color = 0;
    int Height = 0;

    if (!EfCreateChecked(EfListViewPopup, IID_IEfVisualProperties, (void **)&Visual))
        return;

    EfCheckNoWindow(Visual, E_FAIL);
    ok_hr(Visual->SetWatermark(NULL, 0), E_NOTIMPL);
    ok_hr(Visual->SetColor(EF_COLOR_TEXT, RGB(1, 2, 3)), S_OK);
    ok_hr(Visual->SetColor(EF_COLOR_BACKGROUND, RGB(1, 2, 3)), S_OK);
    ok_hr(Visual->SetColor(99, RGB(1, 2, 3)), S_OK);
    ok_hr(Visual->GetColor(EF_COLOR_TEXT, &Color), E_NOTIMPL);
    ok_hr(Visual->SetItemHeight(20), E_NOTIMPL);
    ok_hr(Visual->GetItemHeight(&Height), E_NOTIMPL);
    ok_hr(Visual->SetFont(&Font, FALSE), E_NOTIMPL);
    ok_hr(Visual->GetFont(&Font), E_NOTIMPL);
    ok_hr(Visual->SetTheme(L"Explorer", NULL), E_NOTIMPL);
    ok_int(Visual->Release(), 0);
}

static
void
Test_SuggestPopup(void)
{
    IInputObject *Input;

    if (!EfCreateChecked(EfSuggestPopup, EF_ARGS(IInputObject, &Input)))
        return;

    ok_hr(Input->HasFocusIO(), E_NOTIMPL);
    ok_int(Input->Release(), 0);
}

START_TEST(ItemsView)
{
    if (!EfStart())
        return;

    Test_ItemsView();
    Test_ListViewPopup();
    Test_SuggestPopup();
}
