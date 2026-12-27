/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests scripting, events and properties of the browser automation object
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include <exdispid.h>
#include <olectl.h>

/* Remembers the last event */
class CEventSink : public IDispatch
{
public:
    LONG Refs;
    IID Source;
    UINT Calls;
    DISPID LastId;
    WCHAR LastText[64];
    VARIANT_BOOL LastFlag;

    CEventSink(
        _In_ REFIID SourceIid) :
        Refs(1), Source(SourceIid), Calls(0), LastId(0), LastFlag(VARIANT_FALSE)
    {
        LastText[0] = UNICODE_NULL;
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        if (riid != IID_IUnknown && riid != IID_IDispatch && riid != Source)
            return E_NOINTERFACE;

        *ppv = this;
        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&Refs); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&Refs); }

    STDMETHODIMP
    GetTypeInfoCount(
        _Out_ UINT *pctinfo) override
    {
        *pctinfo = 0;
        return S_OK;
    }

    STDMETHODIMP
    GetTypeInfo(
        _In_ UINT iTInfo,
        _In_ LCID lcid,
        _Outptr_ ITypeInfo **ppTInfo) override
    {
        *ppTInfo = NULL;
        return E_NOTIMPL;
    }

    STDMETHODIMP
    GetIDsOfNames(
        _In_ REFIID riid,
        _In_reads_(cNames) LPOLESTR *rgszNames,
        _In_ UINT cNames,
        _In_ LCID lcid,
        _Out_writes_(cNames) DISPID *rgDispId) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    Invoke(
        _In_ DISPID dispIdMember,
        _In_ REFIID riid,
        _In_ LCID lcid,
        _In_ WORD wFlags,
        _In_ DISPPARAMS *pDispParams,
        _Out_opt_ VARIANT *pVarResult,
        _Out_opt_ EXCEPINFO *pExcepInfo,
        _Out_opt_ UINT *puArgErr) override
    {
        Calls++;
        LastId = dispIdMember;
        if (pDispParams && pDispParams->cArgs == 1)
        {
            const VARIANT *Argument = &pDispParams->rgvarg[0];

            if (V_VT(Argument) == VT_BSTR && V_BSTR(Argument))
                lstrcpynW(LastText, V_BSTR(Argument), ARRAYSIZE(LastText));
            else if (V_VT(Argument) == VT_BOOL)
                LastFlag = V_BOOL(Argument);
        }
        return S_OK;
    }
};

static
void
Test_Dispatch(
    _In_ IWebBrowser2 *Browser)
{
    static const struct
    {
        PCWSTR Name;
        DISPID Id;
    } Members[] =
    {
        { L"GoBack", 100 },
        { L"Navigate", 104 },
        { L"Stop", 106 },
        { L"Document", 203 },
        { L"LocationURL", 211 },
        { L"Busy", 212 },
        { L"Quit", 300 },
        { L"Visible", 402 },
        { L"Navigate2", 500 },
        { L"ReadyState", DISPID_READYSTATE },
        { L"Silent", 551 },
    };
    LPOLESTR Unknown = (LPOLESTR)L"NoSuchMember";
    ITypeInfo *Info = NULL;
    DISPPARAMS None = { 0 };
    TYPEATTR *Attributes;
    VARIANT Value;
    DISPID Id;
    UINT Count = 0;

    ok_hr(Browser->GetTypeInfoCount(&Count), S_OK);
    ok_int(Count, 1);

    Info = (ITypeInfo *)EF_BAD_POINTER;
    ok_hr(Browser->GetTypeInfo(1, 0, &Info), DISP_E_BADINDEX);
    ok_ptr(Info, NULL);
    ok_hr(Browser->GetTypeInfo(0, 0, &Info), S_OK);
    if (Info)
    {
        ok_hr(Info->GetTypeAttr(&Attributes), S_OK);
        ok(Attributes->guid == IID_IWebBrowser2, "The type is not IWebBrowser2\n");
        Info->ReleaseTypeAttr(Attributes);
        Info->Release();
    }

    for (UINT i = 0; i < ARRAYSIZE(Members); i++)
    {
        LPOLESTR Name = (LPOLESTR)Members[i].Name;

        Id = DISPID_UNKNOWN;
        ok_hr(Browser->GetIDsOfNames(IID_NULL, &Name, 1, LOCALE_USER_DEFAULT, &Id), S_OK);
        ok(Id == Members[i].Id, "%S is %ld\n", Members[i].Name, Id);
    }

    ok_hr(Browser->GetIDsOfNames(IID_NULL, &Unknown, 1, 0, &Id), DISP_E_UNKNOWNNAME);
    ok_hr(Browser->GetIDsOfNames(IID_IDispatch, &Unknown, 1, 0, &Id), DISP_E_UNKNOWNINTERFACE);

    VariantInit(&Value);
    ok_hr(Browser->Invoke(402, IID_NULL, 0, DISPATCH_PROPERTYGET, &None, &Value, NULL, NULL),
          S_OK);
    ok_int(V_VT(&Value), VT_BOOL);
    ok_int(V_BOOL(&Value), VARIANT_FALSE);
    VariantInit(&Value);
    ok_hr(Browser->Invoke(402, IID_IDispatch, 0, DISPATCH_PROPERTYGET, &None, &Value, NULL, NULL),
          DISP_E_UNKNOWNINTERFACE);
    ok_hr(Browser->Invoke(99999, IID_NULL, 0, DISPATCH_PROPERTYGET, &None, &Value, NULL, NULL),
          DISP_E_MEMBERNOTFOUND);
}

/* Without a frame most of the setters have nothing to work on */
static
void
Test_Setters(
    _In_ IWebBrowser2 *Browser)
{
    VARIANT_BOOL Flag = VARIANT_FALSE;
    BSTR Text;
    long Value = 77;

    ok_hr(Browser->put_Offline(VARIANT_TRUE), S_OK);
    ok_hr(Browser->get_Offline(&Flag), S_OK);
    ok_int(Flag, VARIANT_TRUE);
    ok_hr(Browser->put_Offline(VARIANT_TRUE), S_OK);
    ok_hr(Browser->put_Offline(VARIANT_FALSE), S_OK);
    ok_hr(Browser->get_Offline(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);

    ok_hr(Browser->put_Silent(1), S_OK);
    ok_hr(Browser->get_Silent(&Flag), S_OK);
    ok_int(Flag, VARIANT_TRUE);
    ok_hr(Browser->get_Offline(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->put_Silent(VARIANT_FALSE), S_OK);

    ok_hr(Browser->put_RegisterAsBrowser(VARIANT_FALSE), E_FAIL);
    ok_hr(Browser->put_RegisterAsBrowser(VARIANT_TRUE), S_FALSE);
    ok_hr(Browser->get_RegisterAsBrowser(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->get_RegisterAsDropTarget(NULL), E_INVALIDARG);
    ok_hr(Browser->get_RegisterAsDropTarget(&Flag), E_FAIL);
    ok_hr(Browser->put_RegisterAsDropTarget(VARIANT_TRUE), E_FAIL);

    ok_hr(Browser->put_FullScreen(VARIANT_TRUE), S_FALSE);
    ok_hr(Browser->get_FullScreen(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->put_TheaterMode(VARIANT_TRUE), S_FALSE);
    ok_hr(Browser->get_TheaterMode(&Flag), S_OK);
    ok_int(Flag, VARIANT_FALSE);
    ok_hr(Browser->put_AddressBar(VARIANT_TRUE), S_FALSE);
    ok_hr(Browser->put_ToolBar(1), S_FALSE);
    ok_hr(Browser->put_Resizable(VARIANT_TRUE), S_FALSE);
    ok_hr(Browser->get_Resizable(NULL), E_INVALIDARG);
    ok_hr(Browser->get_Resizable(&Flag), S_FALSE);
    ok_hr(Browser->put_StatusBar(VARIANT_TRUE), E_FAIL);
    ok_hr(Browser->put_MenuBar(VARIANT_TRUE), E_FAIL);

    Text = (BSTR)EF_BAD_POINTER;
    ok_hr(Browser->get_StatusText(&Text), E_FAIL);
    ok_ptr(Text, NULL);
    Text = SysAllocString(L"Status");
    ok_hr(Browser->put_StatusText(Text), E_FAIL);
    SysFreeString(Text);

    ok_hr(Browser->put_Left(10), S_FALSE);
    ok_hr(Browser->put_Top(10), S_FALSE);
    ok_hr(Browser->put_Width(10), S_FALSE);
    ok_hr(Browser->put_Height(10), S_FALSE);
    ok_hr(Browser->get_Top(NULL), E_POINTER);
    ok_hr(Browser->get_Width(NULL), E_POINTER);
    ok_hr(Browser->get_Height(NULL), E_POINTER);
    ok_hr(Browser->get_Top(&Value), S_FALSE);
    ok_int(Value, 0);
    Value = 77;
    ok_hr(Browser->get_Width(&Value), S_FALSE);
    ok_int(Value, 0);
    Value = 77;
    ok_hr(Browser->get_Height(&Value), S_FALSE);
    ok_int(Value, 0);
}

static
void
Test_Navigation(
    _In_ IWebBrowser2 *Browser)
{
    BSTR Empty = SysAllocString(L"");
    BSTR Home = SysAllocString(L"x-$home$://null");
    BSTR Text;
    OLECMDF Status = (OLECMDF)0;
    VARIANT Target;

    ok_hr(Browser->GoBack(), E_FAIL);
    ok_hr(Browser->GoForward(), E_FAIL);
    ok_hr(Browser->Refresh(), E_FAIL);
    VariantInit(&Target);
    ok_hr(Browser->Refresh2(&Target), E_FAIL);
    ok_hr(Browser->Navigate(Empty, NULL, NULL, NULL, NULL), E_FAIL);
    ok_hr(Browser->Navigate(NULL, NULL, NULL, NULL, NULL), E_FAIL);
    ok_hr(Browser->Navigate(Home, NULL, NULL, NULL, NULL), S_FALSE);
    ok_hr(Browser->ExecWB(OLECMDID_COPY, OLECMDEXECOPT_DODEFAULT, NULL, NULL), E_UNEXPECTED);
    ok_hr(Browser->QueryStatusWB(OLECMDID_COPY, &Status), E_UNEXPECTED);

    /* An empty string and not a failure */
    Text = NULL;
    ok_hr(Browser->get_LocationName(&Text), S_FALSE);
    ok(Text && !*Text, "The name is %S\n", Text);
    SysFreeString(Text);
    Text = NULL;
    ok_hr(Browser->get_LocationURL(&Text), S_FALSE);
    ok(Text && !*Text, "The URL is %S\n", Text);
    SysFreeString(Text);

    SysFreeString(Home);
    SysFreeString(Empty);
}

static
void
Test_PropertyStore(
    _In_ IWebBrowser2 *Browser,
    _In_ CEventSink *Sink)
{
    BSTR First = SysAllocString(L"First property");
    BSTR Other = SysAllocString(L"FIRST PROPERTY");
    CEfSite Object(NULL);
    VARIANT Value;

    /* A property nobody set is empty and no error */
    V_VT(&Value) = VT_I4;
    V_I4(&Value) = 5;
    ok_hr(Browser->GetProperty(First, &Value), S_OK);
    ok_int(V_VT(&Value), VT_EMPTY);
    ok_hr(Browser->GetProperty(NULL, &Value), E_INVALIDARG);
    ok_hr(Browser->GetProperty(First, NULL), E_INVALIDARG);

    Sink->Calls = 0;
    V_VT(&Value) = VT_I4;
    V_I4(&Value) = 5;
    ok_hr(Browser->PutProperty(NULL, Value), E_INVALIDARG);
    ok_int(Sink->Calls, 0);
    ok_hr(Browser->PutProperty(First, Value), S_OK);
    ok_int(Sink->Calls, 1);
    ok_int(Sink->LastId, DISPID_PROPERTYCHANGE);
    ok_wstr(Sink->LastText, First);

    VariantInit(&Value);
    ok_hr(Browser->GetProperty(First, &Value), S_OK);
    ok_int(V_VT(&Value), VT_I4);
    ok_int(V_I4(&Value), 5);

    /* Names are case sensitive */
    ok_hr(Browser->GetProperty(Other, &Value), S_OK);
    ok_int(V_VT(&Value), VT_EMPTY);

    /* The next value replaces the first one, and objects are referenced */
    V_VT(&Value) = VT_UNKNOWN;
    V_UNKNOWN(&Value) = static_cast<IOleWindow *>(&Object);
    ok_hr(Browser->PutProperty(First, Value), S_OK);
    ok(Object.Refs == 2, "The stored object has %ld references\n", Object.Refs);
    VariantInit(&Value);
    ok_hr(Browser->GetProperty(First, &Value), S_OK);
    ok_int(V_VT(&Value), VT_UNKNOWN);
    ok_ptr(V_UNKNOWN(&Value), static_cast<IOleWindow *>(&Object));
    VariantClear(&Value);

    ok_hr(Browser->PutProperty(First, Value), S_OK);
    ok(Object.Refs == 1, "The replaced object has %ld references\n", Object.Refs);
    ok_hr(Browser->GetProperty(First, &Value), S_OK);
    ok_int(V_VT(&Value), VT_EMPTY);

    SysFreeString(First);
    SysFreeString(Other);
}

static
void
Test_ConnectionPoint(
    _In_ IWebBrowser2 *Browser,
    _In_ IConnectionPoint *Point,
    _In_ REFIID Source)
{
    IConnectionPointContainer *Container = NULL;
    IEnumConnections *Connections = NULL, *Copy = NULL;
    CEventSink First(Source), Second(IID_IDispatch);
    CEfSite Unsuited(NULL);
    CONNECTDATA Data[3];
    DWORD Cookies[2] = { 0, 0 };
    DWORD Cookie = 77;
    ULONG Fetched = 77;

    ok_hr(Point->GetConnectionPointContainer(&Container), S_OK);
    if (Container)
    {
        IUnknown *Identity = NULL;
        ok_hr(Container->QueryInterface(IID_IUnknown, (void **)&Identity), S_OK);
        IUnknown *Expected = NULL;
        Browser->QueryInterface(IID_IUnknown, (void **)&Expected);
        ok_ptr(Identity, Expected);
        EfRelease(Expected);
        EfRelease(Identity);
        Container->Release();
    }

    ok_hr(Point->Advise(static_cast<IOleWindow *>(&Unsuited), &Cookie), CONNECT_E_CANNOTCONNECT);
    ok_int(Cookie, 0);
    ok(Unsuited.Refs == 1, "The refused object has %ld references\n", Unsuited.Refs);

    ok_hr(Point->Advise(&First, &Cookies[0]), S_OK);
    ok_hr(Point->Advise(&Second, &Cookies[1]), S_OK);
    ok(Cookies[0] && Cookies[1] && Cookies[0] != Cookies[1], "The cookies are %lu and %lu\n",
       Cookies[0], Cookies[1]);
    ok(First.Refs == 2 && Second.Refs == 2, "The sinks have %ld and %ld references\n",
       First.Refs, Second.Refs);

    ok_hr(Point->EnumConnections(&Connections), S_OK);
    if (Connections)
    {
        ok_hr(Connections->Next(1, Data, &Fetched), S_OK);
        ok_int(Fetched, 1);
        ok_ptr(Data[0].pUnk, &First);
        ok_int(Data[0].dwCookie, Cookies[0]);
        Data[0].pUnk->Release();

        /* The copy goes on where the first one was */
        ok_hr(Connections->Clone(&Copy), S_OK);
        if (Copy)
        {
            ok_hr(Copy->Next(ARRAYSIZE(Data), Data, &Fetched), S_FALSE);
            ok_int(Fetched, 1);
            ok_ptr(Data[0].pUnk, &Second);
            Data[0].pUnk->Release();
            Copy->Release();
        }

        ok_hr(Connections->Reset(), S_OK);
        ok_hr(Connections->Next(ARRAYSIZE(Data), Data, &Fetched), S_FALSE);
        ok_int(Fetched, 2);
        for (ULONG i = 0; i < Fetched; i++)
            Data[i].pUnk->Release();
        Connections->Release();
    }

    ok_hr(Point->Unadvise(0), S_OK);
    ok_hr(Point->Unadvise(7777), CONNECT_E_NOCONNECTION);
    ok_hr(Point->Unadvise(Cookies[0]), S_OK);
    ok_hr(Point->Unadvise(Cookies[0]), CONNECT_E_NOCONNECTION);
    ok_hr(Point->Unadvise(Cookies[1]), S_OK);
    ok(First.Refs == 1 && Second.Refs == 1, "The sinks have %ld and %ld references left\n",
       First.Refs, Second.Refs);
}

static
void
Test_Commands(
    _In_ IWebBrowser2 *Browser)
{
    IOleCommandTarget *Target = NULL;
    OLECMD Commands[] = { { 2, 0xCC }, { 3, 0xCC } };
    OLECMDTEXT Text = { OLECMDTEXTF_NAME, 0xCC, 1 };

    ok_hr(Browser->QueryInterface(EF_ARGS(IOleCommandTarget, &Target)), S_OK);
    if (!Target)
        return;

    ok_hr(Target->QueryStatus(NULL, 1, Commands, NULL), OLECMDERR_E_UNKNOWNGROUP);
    ok_hr(Target->QueryStatus(&CGID_Explorer, ARRAYSIZE(Commands), Commands, &Text), S_OK);
    ok_hex(Commands[0].cmdf, 0);
    ok_hex(Commands[1].cmdf, 0);
    ok_int(Text.cmdtextf, 0);
    ok_int(Text.cwActual, 0);
    ok_hr(Target->Exec(NULL, 2, 0, NULL, NULL), OLECMDERR_E_UNKNOWNGROUP);
    ok_hr(Target->Exec(&CGID_Explorer, 3, 0, NULL, NULL), OLECMDERR_E_NOTSUPPORTED);
    ok_hr(Target->Exec(&CGID_Explorer, 2, 0, NULL, NULL), S_OK);
    Target->Release();
}

START_TEST(BrowserScripting)
{
    static const IID * const Sources[] = { &DIID_DWebBrowserEvents, &DIID_DWebBrowserEvents2 };
    IConnectionPointContainer *Container = NULL;
    IEnumConnectionPoints *Points = NULL;
    IConnectionPoint *Point;
    IWebBrowser2 *Browser;
    CEventSink Sink(DIID_DWebBrowserEvents2);
    DWORD Cookie = 0;
    ULONG Count = 0;

    if (!EfStart() || !EfCreateChecked(EfFrameAutomation, EF_ARGS(IWebBrowser2, &Browser)))
        return;

    Test_Dispatch(Browser);
    Test_Setters(Browser);
    Test_Navigation(Browser);
    Test_Commands(Browser);

    ok_hr(Browser->QueryInterface(EF_ARGS(IConnectionPointContainer, &Container)), S_OK);
    if (Container)
    {
        ok_hr(Container->EnumConnectionPoints(&Points), S_OK);
        while (Points && Points->Next(1, &Point, NULL) == S_OK)
        {
            Count++;
            Point->Release();
        }
        ok_int(Count, 3);
        EfRelease(Points);

        for (UINT i = 0; i < ARRAYSIZE(Sources); i++)
        {
            winetest_push_context("Source %u", i);
            Point = NULL;
            ok_hr(Container->FindConnectionPoint(*Sources[i], &Point), S_OK);
            if (Point)
            {
                Test_ConnectionPoint(Browser, Point, *Sources[i]);
                Point->Release();
            }
            winetest_pop_context();
        }

        Point = NULL;
        Container->FindConnectionPoint(DIID_DWebBrowserEvents2, &Point);
        if (Point)
        {
            ok_hr(Point->Advise(&Sink, &Cookie), S_OK);
            Test_PropertyStore(Browser, &Sink);

            /* The event comes even though there is nothing to show */
            Sink.Calls = 0;
            ok_hr(Browser->put_Visible(VARIANT_TRUE), S_OK);
            ok_int(Sink.Calls, 1);
            ok_int(Sink.LastId, DISPID_ONVISIBLE);
            ok_int(Sink.LastFlag, VARIANT_TRUE);

            ok_hr(Point->Unadvise(Cookie), S_OK);
            ok_hr(Browser->put_Visible(VARIANT_FALSE), S_OK);
            ok_int(Sink.Calls, 1);
            Point->Release();
        }
        Container->Release();
    }

    ok_int(Browser->Release(), 0);
    ok(Sink.Refs == 1, "The sink has %ld references left\n", Sink.Refs);
}
