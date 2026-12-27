/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the folder and search execute commands without opening a window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_Command(
    _In_ EF_CLASS_INDEX Class)
{
    IExecuteCommand *Command;
    IObjectWithSelection *WithSelection = NULL;
    IObjectWithSite *WithSite = NULL;
    IShellItemArray *Selection = NULL, *Found;
    IShellItem *Item = NULL;
    IUnknown *Unknown;
    WCHAR Path[MAX_PATH];
    POINT Point = { 1, 2 };

    if (!EfCreateChecked(Class, EF_ARGS(IExecuteCommand, &Command)))
        return;

    ok_hr(Command->SetKeyState(MK_CONTROL), S_OK);
    ok_hr(Command->SetParameters(L"parameters"), S_OK);
    ok_hr(Command->SetParameters(NULL), S_OK);
    ok_hr(Command->SetPosition(Point), S_OK);
    ok_hr(Command->SetShowWindow(SW_SHOWNORMAL), S_OK);
    ok_hr(Command->SetNoShowUI(TRUE), S_OK);
    ok_hr(Command->SetDirectory(L"C:\\"), S_OK);

    ok_hr(Command->QueryInterface(EF_ARGS(IObjectWithSelection, &WithSelection)), S_OK);
    if (WithSelection)
    {
        Found = (IShellItemArray *)EF_BAD_POINTER;
        ok_hr_ver(WithSelection->GetSelection(EF_ARGS(IShellItemArray, &Found)), E_NOINTERFACE,
                  HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
        ok_ptr(Found, NULL);
        ok_hr(WithSelection->SetSelection(NULL), S_OK);

        GetWindowsDirectoryW(Path, ARRAYSIZE(Path));
        SHCreateItemFromParsingName(Path, NULL, EF_ARGS(IShellItem, &Item));
        SHCreateShellItemArrayFromShellItem(Item, EF_ARGS(IShellItemArray, &Selection));
        ok(Selection != NULL, "Cannot make a selection\n");

        ULONG Refs = EfGetRefs(Selection);
        ok_hr(WithSelection->SetSelection(Selection), S_OK);
        ok_int(EfGetRefs(Selection), Refs + 1);
        ok_hr(WithSelection->GetSelection(EF_ARGS(IShellItemArray, &Found)), S_OK);
        ok_ptr(Found, Selection);
        EfRelease(Found);
        Unknown = EF_BAD_POINTER;
        ok_hr(WithSelection->GetSelection(IID_IDispatch, (void **)&Unknown), E_NOINTERFACE);
        ok_ptr(Unknown, NULL);

        ok_hr(WithSelection->SetSelection(NULL), S_OK);
        ok_int(EfGetRefs(Selection), Refs);
        EfRelease(Selection);
        EfRelease(Item);
        WithSelection->Release();
    }

    ok_hr(Command->QueryInterface(EF_ARGS(IObjectWithSite, &WithSite)), S_OK);
    if (WithSite)
    {
        CEfSite Site(NULL);

        ok_hr(WithSite->SetSite(static_cast<IOleWindow *>(&Site)), S_OK);
        Unknown = NULL;
        ok_hr(WithSite->GetSite(IID_IUnknown, (void **)&Unknown), S_OK);
        ok_ptr(Unknown, static_cast<IOleWindow *>(&Site));
        EfRelease(Unknown);
        ok_hr(WithSite->SetSite(NULL), S_OK);
        ok(Site.Refs == 1, "The site has %ld references left\n", Site.Refs);
        WithSite->Release();
    }

    /* Nothing is selected, so nothing opens. Later versions crash here */
    if (!EfLater)
        ok_hr(Command->Execute(), E_UNEXPECTED);
    ok_int(Command->Release(), 0);
}

START_TEST(ExecuteCommand)
{
    if (!EfStart())
        return;

    winetest_push_context("ExecuteFolder");
    Test_Command(EfExecuteFolder);
    winetest_pop_context();

    winetest_push_context("SearchMSExecute");
    Test_Command(EfSearchExecute);
    winetest_pop_context();
}
