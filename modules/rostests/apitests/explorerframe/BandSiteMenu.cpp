/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the band site menu with and without an owner
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

START_TEST(BandSiteMenu)
{
    IShellService *Service = NULL;
    IBandSite *BandSite = NULL;
    IContextMenu3 *Menu;
    CMINVOKECOMMANDINFO Invoke = { sizeof(Invoke) };
    CHAR Text[64];
    HMENU Popup;

    if (!EfStart() || !EfCreateChecked(EfBandSiteMenu, EF_ARGS(IContextMenu3, &Menu)))
        return;

    Popup = CreatePopupMenu();
    Invoke.lpVerb = MAKEINTRESOURCEA(1);
    ok_hr(Menu->QueryContextMenu(Popup, 0, 1, 0x7FFF, CMF_NORMAL), E_FAIL);
    ok_int(GetMenuItemCount(Popup), 0);
    ok_hr(Menu->InvokeCommand(&Invoke), E_FAIL);
    ok_hr(Menu->GetCommandString(0, GCS_VERBA, NULL, Text, ARRAYSIZE(Text)), E_NOTIMPL);

    ok_hr(Menu->QueryInterface(IID_IShellService, (void **)&Service), S_OK);
    if (Service && EfCreateChecked(EfRebarBandSite, EF_ARGS(IBandSite, &BandSite)))
    {
        ULONG Refs = EfGetRefs(BandSite);

        ok_hr(Service->SetOwner(BandSite), S_OK);
        ok(EfGetRefs(BandSite) > Refs, "The owner is not referenced\n");

        HRESULT Result = Menu->QueryContextMenu(Popup, 0, 1, 0x7FFF, CMF_NORMAL);
        ok(SUCCEEDED(Result), "The menu gave 0x%lx\n", Result);
        ok(GetMenuItemCount(Popup) > 0, "The menu is empty\n");

        ok_hr(Service->SetOwner(NULL), S_OK);
        ok_int(EfGetRefs(BandSite), Refs);
        BandSite->Release();
    }

    EfRelease(Service);
    DestroyMenu(Popup);
    ok_int(Menu->Release(), 0);
}
