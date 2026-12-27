/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the browser automation object while it is not part of a frame
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_Objects(
    _In_ IWebBrowser2 *Browser)
{
    IDispatch *Object;
    IUnknown *Identity = NULL, *Other = NULL;

    ok_hr(Browser->QueryInterface(IID_IUnknown, (void **)&Identity), S_OK);
    Object = NULL;
    ok_hr(Browser->get_Application(&Object), S_OK);
    if (Object)
    {
        Object->QueryInterface(IID_IUnknown, (void **)&Other);
        ok_ptr(Other, Identity);
        EfRelease(Other);
        EfRelease(Object);
    }

    ok_hr(Browser->get_Parent(&Object), S_OK);
    if (Object)
    {
        Object->QueryInterface(IID_IUnknown, (void **)&Other);
        ok_ptr(Other, Identity);
        EfRelease(Other);
        EfRelease(Object);
    }

    Object = (IDispatch *)EF_BAD_POINTER;
    ok_hr(Browser->get_Container(&Object), S_OK);
    ok_ptr(Object, NULL);
    Object = (IDispatch *)EF_BAD_POINTER;
    ok_hr(Browser->get_Document(&Object), E_FAIL);
    ok_ptr(Object, NULL);
    EfRelease(Identity);
}

static
void
Test_Names(
    _In_ IWebBrowser2 *Browser)
{
    WCHAR Module[MAX_PATH];
    BSTR Text = NULL;

    GetModuleFileNameW(NULL, Module, ARRAYSIZE(Module));
    ok_hr(Browser->get_FullName(&Text), S_OK);
    ok(Text && !_wcsicmp(Text, Module), "FullName is %S\n", Text);
    SysFreeString(Text);

    Text = NULL;
    PathRemoveFileSpecW(Module);
    PathAddBackslashW(Module);
    ok_hr(Browser->get_Path(&Text), S_OK);
    ok(Text && !_wcsicmp(Text, Module), "Path is %S\n", Text);
    SysFreeString(Text);

    Text = (BSTR)EF_BAD_POINTER;
    ok_hr(Browser->get_Type(&Text), E_FAIL);
    ok_ptr(Text, NULL);
}

static
void
Test_Properties(
    _In_ IWebBrowser2 *Browser)
{
    VARIANT_BOOL Flag;
    READYSTATE Ready = READYSTATE_COMPLETE;
    SHANDLE_PTR Window = 1;
    long Position = 77;
    int Tool = 77;

    Flag = VARIANT_FALSE;
    ok_hr(Browser->get_TopLevelContainer(&Flag), S_OK);
    ok_int(Flag, VARIANT_TRUE);
    Flag = VARIANT_TRUE;
    ok_hr(Browser->get_Visible(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->get_Busy(&Flag), E_FAIL);
    ok_hr(Browser->get_HWND(&Window), E_FAIL);
    ok(Window == 0, "The window is 0x%Ix\n", (ULONG_PTR)Window);
    ok_hr(Browser->get_ReadyState(&Ready), S_OK);
    ok_int(Ready, READYSTATE_UNINITIALIZED);

    ok_hr(Browser->get_Offline(NULL), E_INVALIDARG);
    ok_hr(Browser->get_Offline(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->get_Silent(NULL), E_INVALIDARG);
    ok_hr(Browser->get_Silent(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->get_RegisterAsBrowser(NULL), E_INVALIDARG);
    ok_hr(Browser->get_RegisterAsBrowser(&Flag), S_OK);
    ok_hr(Browser->get_TheaterMode(NULL), E_INVALIDARG);
    ok_hr(Browser->get_TheaterMode(&Flag), S_OK);
    ok_hr(Browser->get_FullScreen(NULL), E_INVALIDARG);
    ok_hr(Browser->get_FullScreen(&Flag), S_OK);

    Flag = VARIANT_TRUE;
    ok_hr(Browser->get_AddressBar(&Flag), S_FALSE);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->get_ToolBar(&Tool), S_FALSE);
    ok_int(Tool, 0);
    ok_hr(Browser->get_StatusBar(&Flag), E_FAIL);
    ok_hr(Browser->get_MenuBar(&Flag), E_FAIL);

    ok_hr(Browser->get_Left(NULL), E_POINTER);
    ok_hr(Browser->get_Left(&Position), S_FALSE);
    ok_int(Position, 0);
}

START_TEST(BrowserAutomation)
{
    IConnectionPointContainer *Container = NULL;
    IServiceProvider *Provider = NULL;
    IWebBrowser2 *Browser;

    if (!EfStart() || !EfCreateChecked(EfFrameAutomation, EF_ARGS(IWebBrowser2, &Browser)))
        return;

    Test_Objects(Browser);
    Test_Names(Browser);
    Test_Properties(Browser);
    ok_hr(Browser->Stop(), E_UNEXPECTED);

    ok_hr(Browser->QueryInterface(EF_ARGS(IConnectionPointContainer, &Container)), S_OK);
    if (Container)
    {
        static const IID * const Sources[] = { &DIID_DWebBrowserEvents, &DIID_DWebBrowserEvents2 };
        IConnectionPoint *Point;

        for (UINT i = 0; i < ARRAYSIZE(Sources); i++)
        {
            IID Source = GUID_NULL;

            Point = NULL;
            ok_hr(Container->FindConnectionPoint(*Sources[i], &Point), S_OK);
            if (!Point)
                continue;

            ok_hr(Point->GetConnectionInterface(&Source), S_OK);
            ok(Source == *Sources[i], "Connection point %u has another interface\n", i);
            Point->Release();
        }

        ok(FAILED(Container->FindConnectionPoint(IID_IStream, &Point)), "Found a stream source\n");
        Container->Release();
    }

    ok_hr(Browser->QueryInterface(EF_ARGS(IServiceProvider, &Provider)), S_OK);
    if (Provider)
    {
        IUnknown *Service = EF_BAD_POINTER;
        ok(FAILED(Provider->QueryService(IID_IStream, IID_IUnknown, (void **)&Service)),
           "Found a service without a frame\n");
        ok_ptr(Service, NULL);
        Provider->Release();
    }

    ok_hr(Browser->Quit(), S_OK);
    ok_int(Browser->Release(), 0);
}
