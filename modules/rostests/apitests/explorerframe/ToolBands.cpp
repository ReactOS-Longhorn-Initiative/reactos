/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the desk bands, the navigation bar and the internet toolbar
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

typedef struct
{
    EF_CLASS_INDEX Class;
    PCWSTR WindowClass;
    /* What the band answers without a site */
    HRESULT ShowResult;
    HRESULT ClassIdResult;
    HRESULT StreamResult;
    HRESULT DirtyResult;
    HRESULT StatusResult;
    HRESULT ExecResult;
    DWORD ModeFlags;
} BAND_CASE;

static const BAND_CASE Bands[] =
{
    { EfAddressBand, L"Address Band Root", S_FALSE, S_OK, S_OK, S_OK, E_FAIL, E_FAIL,
      DBIMF_FIXEDBMP },
    { EfTravelBand, L"TravelBand", S_OK, E_NOTIMPL, E_NOTIMPL, S_FALSE, OLECMDERR_E_UNKNOWNGROUP,
      OLECMDERR_E_UNKNOWNGROUP,
      DBIMF_FIXED | DBIMF_ADDTOFRONT | DBIMF_NOGRIPPER },
    { EfSearchBand, L"UniversalSearchBand", S_OK, S_OK, E_NOTIMPL, S_FALSE, E_NOTIMPL,
      OLECMDERR_E_UNKNOWNGROUP, DBIMF_NOGRIPPER },
};

static
void
Test_Commands(
    _In_ IUnknown *Object,
    _In_ HRESULT StatusResult,
    _In_ HRESULT ExecResult)
{
    IOleCommandTarget *Target = NULL;
    OLECMD Command = { 1, 0 };

    ok_hr(Object->QueryInterface(EF_ARGS(IOleCommandTarget, &Target)), S_OK);
    if (!Target)
        return;

    /* An unknown group */
    ok_hr(Target->QueryStatus(&IID_IStream, 1, &Command, NULL), StatusResult);
    ok_hr(Target->Exec(&IID_IStream, 1, 0, NULL, NULL), ExecResult);
    Target->Release();
}

static
void
Test_BandStream(
    _In_ IPersistStream *Persist,
    _In_ const BAND_CASE *Case)
{
    IStream *Stream = SHCreateMemStream(NULL, 0);
    LARGE_INTEGER Start = { { 0 } };
    ULARGE_INTEGER Position;
    DWORD Header[4] = { 0 };

    ok_hr(Persist->Save(Stream, TRUE), Case->StreamResult);
    Stream->Seek(Start, STREAM_SEEK_SET, NULL);
    if (Case->StreamResult == S_OK)
    {
        ok_hr(Stream->Read(Header, sizeof(Header), NULL), S_OK);
        ok_int(Header[0], sizeof(Header));
        ok_int(Header[1], 0);
        Stream->Seek(Start, STREAM_SEEK_SET, NULL);
    }
    ok_hr(Persist->Load(Stream), Case->StreamResult);
    Stream->Release();

    if (Case->StreamResult != S_OK)
        return;

    /* Data of somebody else is put back and is not an error */
    static const DWORD Foreign[8] = { 7, 7, 7, 7 };
    Stream = SHCreateMemStream((const BYTE *)Foreign, sizeof(Foreign));
    ok_hr(Persist->Load(Stream), S_OK);
    Stream->Seek(Start, STREAM_SEEK_CUR, &Position);
    trace("The stream is at %lu after foreign data\n", Position.LowPart);
    Stream->Release();
}

static
void
Test_Band(
    _In_ const BAND_CASE *Case)
{
    IDeskBand *Band;
    IPersistStream *Persist = NULL;
    IInputObject *Input = NULL;
    IObjectWithSite *WithSite = NULL;
    ULARGE_INTEGER Size;
    RECT Border = { 0, 0, 100, 100 };
    CLSID Clsid;
    HWND Host, Window = NULL;

    if (!EfCreateChecked(Case->Class, EF_ARGS(IDeskBand, &Band)))
        return;

    EfCheckNoWindow(Band, E_FAIL);
    ok_hr(Band->ShowDW(TRUE), Case->ShowResult);
    ok_hr(Band->ShowDW(FALSE), Case->ShowResult);
    ok_hr(Band->CloseDW(0), S_OK);
    ok_hr(Band->ResizeBorderDW(&Border, NULL, FALSE), S_OK);
    Test_Commands(Band, Case->StatusResult, Case->ExecResult);

    ok_hr(Band->QueryInterface(EF_ARGS(IPersistStream, &Persist)), S_OK);
    if (Persist)
    {
        ok_hr(Persist->GetClassID(&Clsid), Case->ClassIdResult);
        if (Case->ClassIdResult == S_OK)
            ok(Clsid == EfClasses[Case->Class].Clsid, "Got another class ID\n");
        ok_hr(Persist->IsDirty(), Case->DirtyResult);
        ok_hr(Persist->GetSizeMax(&Size), E_NOTIMPL);
        Test_BandStream(Persist, Case);
        Persist->Release();
    }

    ok_hr(Band->QueryInterface(EF_ARGS(IInputObject, &Input)), S_OK);
    if (Input)
    {
        MSG Message = { NULL, WM_KEYDOWN, VK_F9 };

        ok(Input->HasFocusIO() != S_OK, "A band without a window has the focus\n");
        ok(Input->TranslateAcceleratorIO(&Message) != S_OK, "The key was taken\n");
        Input->Release();
    }

    Host = EfCreateHost();
    CEfSite Site(Host);
    ok_hr(Band->QueryInterface(EF_ARGS(IObjectWithSite, &WithSite)), S_OK);
    if (WithSite)
    {
        ok_hr(WithSite->SetSite(static_cast<IOleWindow *>(&Site)), S_OK);
        ok_hr(Band->GetWindow(&Window), S_OK);
        ok(EfHasClass(Window, Case->WindowClass), "The window is not a %S\n", Case->WindowClass);
        ok(IsChild(Host, Window), "The window is not inside the site\n");

        DESKBANDINFO Info;
        ZeroMemory(&Info, sizeof(Info));
        Info.dwMask = DBIM_MINSIZE | DBIM_MAXSIZE | DBIM_INTEGRAL | DBIM_ACTUAL | DBIM_TITLE |
                      DBIM_MODEFLAGS;
        ok_hr(Band->GetBandInfo(5, DBIF_VIEWMODE_NORMAL, &Info), S_OK);
        ok((Info.dwModeFlags & Case->ModeFlags) == Case->ModeFlags, "Mode flags are 0x%lx\n",
           Info.dwModeFlags);
        ok(Info.ptMinSize.x > 0 && Info.ptMinSize.y > 0, "The minimum size is %ldx%ld\n",
           Info.ptMinSize.x, Info.ptMinSize.y);

        ok_hr(Band->ShowDW(TRUE), S_OK);
        ok_hr(Band->CloseDW(0), S_OK);
        ok_hr(WithSite->SetSite(NULL), S_OK);
        ok(!IsWindow(Window), "The band kept its window\n");
        WithSite->Release();
    }

    ok_int(Band->Release(), 0);
    ok(Site.Refs == 1, "The site has %ld references left\n", Site.Refs);
    DestroyWindow(Host);
}

static
void
Test_NavigationBar(void)
{
    IPersistStreamInit *Persist = NULL;
    IDockingWindow *Bar;
    IDeskBar *DeskBar = NULL;
    ULARGE_INTEGER Size;
    CLSID Clsid;

    if (!EfCreateChecked(EfNavigationBar, EF_ARGS(IDockingWindow, &Bar)))
        return;

    EfCheckNoWindow(Bar, E_FAIL, S_OK);
    ok_hr(Bar->ResizeBorderDW(NULL, NULL, FALSE), S_OK);
    Test_Commands(Bar, OLECMDERR_E_UNKNOWNGROUP, OLECMDERR_E_UNKNOWNGROUP);

    ok_hr(Bar->QueryInterface(EF_ARGS(IPersistStreamInit, &Persist)), S_OK);
    if (Persist)
    {
        ok_hr(Persist->GetClassID(&Clsid), S_OK);
        ok(Clsid == EfClasses[EfNavigationBar].Clsid, "Got another class ID\n");
        ok_hr(Persist->IsDirty(), S_FALSE);
        ok_hr(Persist->GetSizeMax(&Size), E_NOTIMPL);
        ok_hr(Persist->InitNew(), S_OK);
        Persist->Release();
    }

    ok_hr(Bar->QueryInterface(EF_ARGS(IDeskBar, &DeskBar)), S_OK);
    if (DeskBar)
    {
        IUnknown *Client = EF_BAD_POINTER;
        ok_hr(DeskBar->GetClient(&Client), E_FAIL);
        ok_ptr(Client, NULL);
        DeskBar->Release();
    }

    ok_hr(Bar->CloseDW(0), S_OK);
    ok_int(Bar->Release(), 0);
}

static
void
Test_InternetToolbar(void)
{
    IPersistStreamInit *Persist = NULL;
    IDockingWindow *Toolbar;
    ULARGE_INTEGER Size;
    CLSID Clsid;

    if (!EfCreateChecked(EfInternetToolbar, EF_ARGS(IDockingWindow, &Toolbar)))
        return;

    EfCheckNoWindow(Toolbar, E_FAIL);
    ok_hr(Toolbar->QueryInterface(EF_ARGS(IPersistStreamInit, &Persist)), S_OK);
    if (Persist)
    {
        ok_hr(Persist->GetClassID(&Clsid), S_OK);
        ok(Clsid == EfClasses[EfInternetToolbar].Clsid, "Got another class ID\n");
        ok_hr(Persist->IsDirty(), S_FALSE);
        Size.QuadPart = ~0ULL;
        ok_hr(Persist->GetSizeMax(&Size), S_OK);
        ok(Size.HighPart == 0 && Size.LowPart > 0, "The size is 0x%I64x\n", Size.QuadPart);
        Persist->Release();
    }

    ok_int(Toolbar->Release(), 0);
}

START_TEST(ToolBands)
{
    if (!EfStart())
        return;

    for (UINT i = 0; i < ARRAYSIZE(Bands); i++)
    {
        winetest_push_context("%s", EfClasses[Bands[i].Class].Name);
        Test_Band(&Bands[i]);
        winetest_pop_context();
    }

    Test_NavigationBar();
    Test_InternetToolbar();
}
