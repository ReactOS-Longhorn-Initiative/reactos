/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the desk bar with and without a band site
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_Empty(
    _In_ IDeskBar *Bar)
{
    IPersistStreamInit *Persist = NULL;
    IObjectWithSite *WithSite = NULL;
    IDockingWindow *Docking = NULL;
    IUnknown *Client = EF_BAD_POINTER;

    ok_hr(Bar->GetClient(&Client), E_FAIL);
    ok_ptr(Client, NULL);
    ok_hr(Bar->SetClient(NULL), S_OK);

    ok_hr(Bar->QueryInterface(EF_ARGS(IPersistStreamInit, &Persist)), S_OK);
    if (Persist)
    {
        static const DWORD Bad[32] = { 4, 4 };
        IStream *Stream = SHCreateMemStream((const BYTE *)Bad, sizeof(Bad));

        ok_hr(Persist->IsDirty(), S_FALSE);
        ok_hr(Persist->Load(Stream), E_FAIL);
        Stream->Release();
        Persist->Release();
    }

    ok_hr(Bar->QueryInterface(EF_ARGS(IObjectWithSite, &WithSite)), S_OK);
    if (WithSite)
    {
        Client = EF_BAD_POINTER;
        ok_hr(WithSite->GetSite(IID_IUnknown, (void **)&Client), E_NOTIMPL);
        ok_ptr(Client, NULL);
        WithSite->Release();
    }

    ok_hr(Bar->QueryInterface(EF_ARGS(IDockingWindow, &Docking)), S_OK);
    if (Docking)
    {
        ok_hr(Docking->ContextSensitiveHelp(TRUE), E_NOTIMPL);
        Docking->Release();
    }
}

static
void
Test_BandSiteClient(
    _In_ IDeskBar *Bar)
{
    IBandSite *BandSite;
    IUnknown *Client = NULL;
    HWND Window = NULL, Rebar = NULL;

    if (!EfCreateChecked(EfRebarBandSite, EF_ARGS(IBandSite, &BandSite)))
        return;

    ULONG Refs = EfGetRefs(BandSite);
    ok_hr(Bar->SetClient(BandSite), S_OK);
    ok_hr(Bar->GetWindow(&Window), S_OK);
    ok(IsWindow(Window), "The bar has no window\n");
    ok_hr(IUnknown_GetWindow(BandSite, &Rebar), S_OK);
    ok(IsChild(Window, Rebar), "The band site is not inside the bar\n");

    ok_hr(Bar->GetClient(&Client), S_OK);
    ok_ptr(Client, BandSite);
    EfRelease(Client);

    /* Setting it to nothing takes the band site apart again */
    ok_hr(Bar->SetClient(NULL), S_OK);
    ok(!IsWindow(Rebar), "The band site kept its window\n");
    ok_hr(Bar->GetClient(&Client), E_FAIL);
    ok_int(EfGetRefs(BandSite), Refs);
    ok_int(BandSite->Release(), 0);
}

START_TEST(DeskBar)
{
    IDockingWindow *Docking = NULL;
    IDeskBar *Bar;

    if (!EfStart() || !EfCreateChecked(EfDeskBarApp, EF_ARGS(IDeskBar, &Bar)))
        return;

    /* The class starts with a band site of its own */
    IUnknown *Client = NULL;
    IBandSite *BandSite = NULL;
    ok_hr(Bar->GetClient(&Client), S_OK);
    if (Client)
    {
        ok_hr(Client->QueryInterface(EF_ARGS(IBandSite, &BandSite)), S_OK);
        EfRelease(BandSite);
        EfRelease(Client);
    }

    ok_hr(Bar->SetClient(NULL), S_OK);
    Test_Empty(Bar);
    Test_BandSiteClient(Bar);

    ok_hr(Bar->QueryInterface(EF_ARGS(IDockingWindow, &Docking)), S_OK);
    if (Docking)
    {
        ok_hr(Docking->CloseDW(0), S_OK);
        Docking->Release();
    }

    Bar->Release();
}
