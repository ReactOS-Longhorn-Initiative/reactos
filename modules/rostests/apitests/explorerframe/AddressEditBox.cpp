/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the address edit box before it has a window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

START_TEST(AddressEditBox)
{
    static const DWORD Supported[] =
        { OLECMDID_CUT, OLECMDID_COPY, OLECMDID_PASTE, OLECMDID_SELECTALL };
    IPersistStream *Persist;
    IOleCommandTarget *Target = NULL;
    IShellService *Service = NULL;
    IWinEventHandler *Events = NULL;
    OLECMD Commands[] = { { OLECMDID_COPY, 0xCC }, { OLECMDID_SELECTALL, 0xCC }, { 999, 0xCC } };
    ULARGE_INTEGER Size;
    CLSID Clsid;

    if (!EfStart() || !EfCreateChecked(EfAddressEditBox, EF_ARGS(IPersistStream, &Persist)))
        return;

    ok_hr(Persist->GetClassID(&Clsid), S_OK);
    ok(Clsid == EfClasses[EfAddressEditBox].Clsid, "Got another class ID\n");
    ok_hr(Persist->IsDirty(), S_OK);
    ok_hr(Persist->GetSizeMax(&Size), E_NOTIMPL);
    IStream *Stream = SHCreateMemStream(NULL, 0);
    ok_hr(Persist->Load(Stream), S_OK);
    Stream->Release();

    ok_hr(Persist->QueryInterface(EF_ARGS(IOleCommandTarget, &Target)), S_OK);
    if (Target)
    {
        for (UINT i = 0; i < ARRAYSIZE(Supported); i++)
            ok_hr(Target->Exec(NULL, Supported[i], 0, NULL, NULL), S_OK);
        ok_hr(Target->Exec(NULL, OLECMDID_PRINT, 0, NULL, NULL), OLECMDERR_E_NOTSUPPORTED);
        ok_hr(Target->Exec(&IID_IStream, 1, 0, NULL, NULL), OLECMDERR_E_UNKNOWNGROUP);

        ok_hr(Target->QueryStatus(NULL, 1, NULL, NULL), E_INVALIDARG);
        ok_hr(Target->QueryStatus(&IID_IStream, 1, Commands, NULL), OLECMDERR_E_UNKNOWNGROUP);
        ok_hr(Target->QueryStatus(NULL, ARRAYSIZE(Commands), Commands, NULL), S_OK);
        for (UINT i = 0; i < ARRAYSIZE(Commands); i++)
            ok_hex(Commands[i].cmdf, 0);
        Target->Release();
    }

    ok_hr(Persist->QueryInterface(IID_IShellService, (void **)&Service), S_OK);
    if (Service)
    {
        CEfSite Owner(NULL);

        ok_hr(Service->SetOwner(static_cast<IOleWindow *>(&Owner)), S_OK);
        ok_hr(Service->SetOwner(NULL), S_OK);
        ok(Owner.Refs == 1, "The owner has %ld references left\n", Owner.Refs);
        Service->Release();
    }

    ok_hr(Persist->QueryInterface(EF_ARGS(IWinEventHandler, &Events)), S_OK);
    if (Events)
    {
        ok(Events->IsWindowOwner(GetDesktopWindow()) != S_OK, "It owns the desktop\n");
        Events->Release();
    }

    ok_int(Persist->Release(), 0);
}
