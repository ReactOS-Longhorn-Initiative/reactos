/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the bands of explorerframe inside its own band site
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static const struct
{
    EF_CLASS_INDEX Class;
    PCWSTR WindowClass;
} Bands[] =
{
    { EfTravelBand, L"TravelBand" },
    { EfAddressBand, L"Address Band Root" },
    { EfSearchBand, L"UniversalSearchBand" },
};

START_TEST(LiveBands)
{
    IUnknown *Objects[ARRAYSIZE(Bands)] = { NULL };
    HWND Windows[ARRAYSIZE(Bands)] = { NULL };
    HRESULT Ids[ARRAYSIZE(Bands)];
    IDeskBarClient *Client = NULL;
    IBandSite *BandSite;
    HWND Host, Rebar = NULL;
    RECT Rect;

    if (!EfStart() || !EfCreateChecked(EfRebarBandSite, EF_ARGS(IBandSite, &BandSite)))
        return;

    Host = EfCreateHost();
    CEfSite Site(Host);
    ok_hr(BandSite->QueryInterface(EF_ARGS(IDeskBarClient, &Client)), S_OK);
    if (!Client)
    {
        BandSite->Release();
        DestroyWindow(Host);
        return;
    }

    ok_hr(Client->SetDeskBarSite(static_cast<IOleWindow *>(&Site)), S_OK);
    ok_hr(Client->GetWindow(&Rebar), S_OK);
    ok_hr(Client->UIActivateDBC(DBC_SHOW), S_OK);

    for (UINT i = 0; i < ARRAYSIZE(Bands); i++)
    {
        winetest_push_context("%s", EfClasses[Bands[i].Class].Name);
        if (EfCreateChecked(Bands[i].Class, IID_IUnknown, (void **)&Objects[i]))
        {
            Ids[i] = BandSite->AddBand(Objects[i]);
            ok_hr(Ids[i], i);
            ok_hr(IUnknown_GetWindow(Objects[i], &Windows[i]), S_OK);
            ok(EfHasClass(Windows[i], Bands[i].WindowClass), "The window has another class\n");
            ok_ptr(GetParent(Windows[i]), Rebar);
            ok(GetWindowLongW(Windows[i], GWL_STYLE) & WS_VISIBLE, "The band is hidden\n");
        }
        winetest_pop_context();
    }

    ok_int(BandSite->EnumBands((UINT)-1, NULL), ARRAYSIZE(Bands));
    ok_int(SendMessageW(Rebar, RB_GETBANDCOUNT, 0, 0), ARRAYSIZE(Bands));
    EfPump(200);

    /* The travel band asks to go to the front */
    DWORD Id = ~0u;
    ok_hr(BandSite->EnumBands(0, &Id), S_OK);
    ok_int(Id, 0);

    SetRect(&Rect, 0, 0, 600, 400);
    ok_hr(Client->GetSize(DBC_GS_IDEAL, &Rect), S_OK);
    ok(Rect.bottom > 0 && Rect.bottom < 200, "The bar wants a height of %ld\n", Rect.bottom);

    for (UINT i = 0; i < ARRAYSIZE(Bands); i++)
    {
        DWORD State = 0;

        winetest_push_context("%s", EfClasses[Bands[i].Class].Name);
        ok_hr(BandSite->SetBandState(i, BSSF_VISIBLE, 0), S_OK);
        ok(!(GetWindowLongW(Windows[i], GWL_STYLE) & WS_VISIBLE), "The band is still shown\n");
        ok_hr(BandSite->SetBandState(i, BSSF_VISIBLE, BSSF_VISIBLE), S_OK);
        ok_hr(BandSite->QueryBand(i, NULL, &State, NULL, 0), S_OK);
        ok(State & BSSF_VISIBLE, "The state is 0x%lx\n", State);

        ok_hr(BandSite->RemoveBand(i), S_OK);
        ok(!IsWindow(Windows[i]), "The window outlived the band\n");
        if (Objects[i])
        {
            EF_WAIT(EfGetRefs(Objects[i]) == 1, 2000);
            ok_int(Objects[i]->Release(), 0);
        }
        winetest_pop_context();
    }

    ok_int(BandSite->EnumBands((UINT)-1, NULL), 0);
    ok_hr(Client->SetDeskBarSite(NULL), S_OK);
    Client->Release();
    ok_int(BandSite->Release(), 0);
    ok(Site.Refs == 1, "The site has %ld references left\n", Site.Refs);
    DestroyWindow(Host);
}
