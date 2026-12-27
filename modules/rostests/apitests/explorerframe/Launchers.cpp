/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the classes explorer uses to start windows, without starting one
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/* These interfaces have no public names */
static const GUID IID_ThreadHandshake =
    { 0x0B84A527, 0x9B63, 0x42C1, { 0x81, 0x7A, 0x83, 0x23, 0xEA, 0xF1, 0xDC, 0x3F } };
static const GUID IID_HostCreator =
    { 0xC4DE032A, 0xD902, 0x450A, { 0xBC, 0x43, 0xD9, 0xDF, 0x6D, 0x0F, 0xD4, 0x8C } };
static const GUID IID_Launcher =
    { 0x578E4660, 0xE403, 0x4E8F, { 0x9F, 0xD4, 0x6D, 0x55, 0x9F, 0x7A, 0x0E, 0xDC } };
static const GUID IID_WindowHost =
    { 0x489E9453, 0x869B, 0x4BCC, { 0xA1, 0xC7, 0x48, 0xB5, 0x28, 0x5F, 0xD9, 0xD8 } };

/* Local name for the interface a new browser thread reports back through */
struct IThreadHandshake : public IUnknown
{
    STDMETHOD(GetEvent)(
        _Out_ HANDLE *Event) PURE;
    STDMETHOD(GetStream)(
        _Outptr_ IStream **Stream) PURE;
    STDMETHOD(PutResult)(
        _In_ HRESULT Result) PURE;
    STDMETHOD(GetResult)(void) PURE;
};

static const struct
{
    EF_CLASS_INDEX Class;
    const IID *Iid;
    /* Later versions gave the interface another ID */
    BOOL LaterChanged;
} Pairs[] =
{
    { EfBrowserHandshake, &IID_ThreadHandshake, TRUE },
    { EfExplorerHost, &IID_WindowHost, TRUE },
    { EfExplorerHostCreator, &IID_HostCreator, FALSE },
    { EfExplorerLauncher, &IID_Launcher, TRUE },
};

/* Each class answers its own interface and none of the others */
static
void
Test_Interfaces(void)
{
    for (UINT i = 0; i < ARRAYSIZE(Pairs); i++)
    {
        IUnknown *Object = NULL;

        winetest_push_context("%s", EfClasses[Pairs[i].Class].Name);
        if (EfCreateChecked(Pairs[i].Class, IID_IUnknown, (void **)&Object))
        {
            for (UINT j = 0; j < ARRAYSIZE(Pairs); j++)
            {
                IUnknown *Found = EF_BAD_POINTER;
                HRESULT Result = Object->QueryInterface(*Pairs[j].Iid, (void **)&Found);

                BOOL Expected = (i == j) && !(EfLater && Pairs[i].LaterChanged);

                ok(Result == (Expected ? S_OK : E_NOINTERFACE), "Interface %u gave 0x%lx\n", j,
                   Result);
                if (SUCCEEDED(Result))
                    Found->Release();
                else
                    ok_ptr(Found, NULL);
            }
            ok_int(Object->Release(), 0);
        }
        winetest_pop_context();
    }
}

static
void
Test_Handshake(void)
{
    IThreadHandshake *Handshake;
    IStream *Stream = NULL, *Again = NULL;
    HANDLE Event = NULL;

    if (EfLater)
    {
        skip("The handshake has another interface in this version\n");
        return;
    }

    if (!EfCreateChecked(EfBrowserHandshake, IID_ThreadHandshake, (void **)&Handshake))
        return;

    /* Nobody has reported a result yet */
    ok_hr(Handshake->GetResult(), E_FAIL);
    ok_hr(Handshake->GetEvent(&Event), S_OK);
    ok_int(WaitForSingleObject(Event, 0), WAIT_TIMEOUT);

    /* Storing the result does not set the event */
    ok_hr(Handshake->PutResult(S_FALSE), S_OK);
    ok_hr(Handshake->GetResult(), S_FALSE);
    ok_int(WaitForSingleObject(Event, 0), WAIT_TIMEOUT);

    ok_hr(Handshake->GetStream(&Stream), S_OK);
    ok_hr(Handshake->GetStream(&Again), S_OK);
    ok(Stream && Stream == Again, "The streams are %p and %p\n", Stream, Again);
    EfRelease(Again);
    EfRelease(Stream);
    ok_int(Handshake->Release(), 0);
}

START_TEST(Launchers)
{
    if (!EfStart())
        return;

    Test_Interfaces();
    Test_Handshake();
}
