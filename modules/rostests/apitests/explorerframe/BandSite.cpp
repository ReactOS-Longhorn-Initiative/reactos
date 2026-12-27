/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the rebar band site with bands of our own
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

/* {5D3C1C0E-52B7-4B6C-9E0C-3E5C8E1B7A41}, only registered inside this process */
static const CLSID CLSID_TestBand =
    { 0x5D3C1C0E, 0x52B7, 0x4B6C, { 0x9E, 0x0C, 0x3E, 0x5C, 0x8E, 0x1B, 0x7A, 0x41 } };

#define BAND_STREAM_MARK 0x444E4142

/* A desk band that counts its calls. Tests own the storage, Release never deletes */
class CTestBand :
    public IDeskBand,
    public IObjectWithSite,
    public IPersistStream,
    public IInputObject
{
public:
    LONG Refs;
    HWND Window;
    IUnknown *Site;
    PCWSTR Title;
    DWORD ModeFlags;
    DWORD LastBandId;
    DWORD LastViewMode;
    BOOL Shown;
    UINT InfoCalls, ShowCalls, CloseCalls, LoadCalls, SaveCalls;

    CTestBand(
        _In_opt_ PCWSTR BandTitle,
        _In_ DWORD Flags) :
        Refs(1), Window(NULL), Site(NULL), Title(BandTitle), ModeFlags(Flags),
        LastBandId(~0u), LastViewMode(~0u), Shown(FALSE),
        InfoCalls(0), ShowCalls(0), CloseCalls(0), LoadCalls(0), SaveCalls(0)
    {
    }

    IUnknown *
    Unknown()
    {
        return static_cast<IDeskBand *>(this);
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        if (riid == IID_IUnknown || riid == IID_IOleWindow || riid == IID_IDockingWindow ||
            riid == IID_IDeskBand)
        {
            *ppv = static_cast<IDeskBand *>(this);
        }
        else if (riid == IID_IObjectWithSite)
            *ppv = static_cast<IObjectWithSite *>(this);
        else if (riid == IID_IPersist || riid == IID_IPersistStream)
            *ppv = static_cast<IPersistStream *>(this);
        else if (riid == IID_IInputObject)
            *ppv = static_cast<IInputObject *>(this);
        else
            return E_NOINTERFACE;

        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&Refs); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&Refs); }

    STDMETHODIMP
    GetWindow(
        _Out_ HWND *phwnd) override
    {
        *phwnd = Window;
        return Window ? S_OK : E_FAIL;
    }

    STDMETHODIMP
    ContextSensitiveHelp(
        _In_ BOOL fEnterMode) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    ShowDW(
        _In_ BOOL fShow) override
    {
        ShowCalls++;
        Shown = fShow;
        return S_OK;
    }

    STDMETHODIMP
    CloseDW(
        _In_ DWORD dwReserved) override
    {
        CloseCalls++;
        return S_OK;
    }

    STDMETHODIMP
    ResizeBorderDW(
        _In_ LPCRECT prcBorder,
        _In_opt_ IUnknown *punkToolbarSite,
        _In_ BOOL fReserved) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    GetBandInfo(
        _In_ DWORD dwBandID,
        _In_ DWORD dwViewMode,
        _Inout_ DESKBANDINFO *pdbi) override
    {
        InfoCalls++;
        LastBandId = dwBandID;
        LastViewMode = dwViewMode;
        pdbi->ptMinSize.x = 40;
        pdbi->ptMinSize.y = 24;
        pdbi->ptActual.x = 100;
        pdbi->ptActual.y = 24;
        pdbi->dwModeFlags = ModeFlags;
        if (Title)
            lstrcpynW(pdbi->wszTitle, Title, ARRAYSIZE(pdbi->wszTitle));
        else
            pdbi->dwMask &= ~DBIM_TITLE;
        return S_OK;
    }

    STDMETHODIMP
    SetSite(
        _In_opt_ IUnknown *pUnkSite) override
    {
        EfRelease(Site);
        if (Window)
            DestroyWindow(Window);
        Window = NULL;
        Site = pUnkSite;
        if (!Site)
            return S_OK;

        HWND Parent = NULL;
        Site->AddRef();
        IUnknown_GetWindow(Site, &Parent);
        Window = CreateWindowExW(0, L"STATIC", NULL, WS_CHILD, 0, 0, 100, 24, Parent, NULL,
                                 GetModuleHandleW(NULL), NULL);
        return S_OK;
    }

    STDMETHODIMP
    GetSite(
        _In_ REFIID riid,
        _Outptr_ void **ppvSite) override
    {
        *ppvSite = NULL;
        return Site ? Site->QueryInterface(riid, ppvSite) : E_FAIL;
    }

    STDMETHODIMP
    GetClassID(
        _Out_ CLSID *pClassID) override
    {
        *pClassID = CLSID_TestBand;
        return S_OK;
    }

    STDMETHODIMP IsDirty() override { return S_FALSE; }

    STDMETHODIMP
    Load(
        _In_ IStream *pStm) override
    {
        DWORD Mark = 0;

        LoadCalls++;
        pStm->Read(&Mark, sizeof(Mark), NULL);
        ok_hex(Mark, BAND_STREAM_MARK);
        return S_OK;
    }

    STDMETHODIMP
    Save(
        _In_ IStream *pStm,
        _In_ BOOL fClearDirty) override
    {
        DWORD Mark = BAND_STREAM_MARK;

        SaveCalls++;
        return pStm->Write(&Mark, sizeof(Mark), NULL);
    }

    STDMETHODIMP
    GetSizeMax(
        _Out_ ULARGE_INTEGER *pcbSize) override
    {
        pcbSize->QuadPart = sizeof(DWORD);
        return S_OK;
    }

    STDMETHODIMP
    UIActivateIO(
        _In_ BOOL fActivate,
        _In_opt_ MSG *pMsg) override
    {
        return S_OK;
    }

    STDMETHODIMP HasFocusIO() override { return S_FALSE; }

    STDMETHODIMP
    TranslateAcceleratorIO(
        _In_ MSG *pMsg) override
    {
        return S_FALSE;
    }
};

/* Hands out one band, so the test can look at it after it was loaded */
class CTestBandFactory : public IClassFactory
{
public:
    CTestBand *Band;

    CTestBandFactory(
        _In_ CTestBand *Target) :
        Band(Target)
    {
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID riid,
        _Outptr_ void **ppv) override
    {
        *ppv = NULL;
        if (riid != IID_IUnknown && riid != IID_IClassFactory)
            return E_NOINTERFACE;

        *ppv = this;
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return 2; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }

    STDMETHODIMP
    CreateInstance(
        _In_opt_ IUnknown *pUnkOuter,
        _In_ REFIID riid,
        _Outptr_ void **ppvObject) override
    {
        return Band->QueryInterface(riid, ppvObject);
    }

    STDMETHODIMP
    LockServer(
        _In_ BOOL fLock) override
    {
        return S_OK;
    }
};

static
void
Test_WithoutSite(void)
{
    IDeskBarClient *Client = NULL;
    IInputObject *Input = NULL;
    IPersistStream *Persist = NULL;
    IWinEventHandler *Events = NULL;
    IBandSite *BandSite;
    BANDSITEINFO Info;
    ULARGE_INTEGER Size;
    DWORD Id = 0x1234;
    CLSID Clsid;

    if (!EfCreateChecked(EfRebarBandSite, EF_ARGS(IBandSite, &BandSite)))
        return;

    EfCheckNoWindow(BandSite, E_FAIL);
    ok_int(BandSite->EnumBands((UINT)-1, NULL), 0);
    ok_hr(BandSite->EnumBands(0, &Id), E_FAIL);
    ok_hr(BandSite->RemoveBand(0), E_FAIL);
    ok_hr(BandSite->SetBandState(0, BSSF_VISIBLE, 0), E_FAIL);
    ok_hr(BandSite->SetBandState((DWORD)-1, BSSF_VISIBLE, 0), S_OK);

    /* Only the members named by the mask move */
    Info.dwMask = BSIM_STATE | BSIM_STYLE;
    Info.dwState = Info.dwStyle = 0xCCCCCCCC;
    ok_hr(BandSite->GetBandSiteInfo(&Info), S_OK);
    ok_hex(Info.dwState, 0);
    ok_hex(Info.dwStyle, 0);

    Info.dwMask = BSIM_STYLE;
    Info.dwState = 0xCCCCCCCC;
    Info.dwStyle = BSIS_NOGRIPPER | BSIS_LEFTALIGN;
    ok_hr(BandSite->SetBandSiteInfo(&Info), S_OK);
    Info.dwMask = BSIM_STATE;
    Info.dwStyle = 0xCCCCCCCC;
    ok_hr(BandSite->GetBandSiteInfo(&Info), S_OK);
    ok_hex(Info.dwState, 0);
    ok_hex(Info.dwStyle, 0xCCCCCCCC);
    Info.dwMask = BSIM_STYLE;
    ok_hr(BandSite->GetBandSiteInfo(&Info), S_OK);
    ok_hex(Info.dwStyle, BSIS_NOGRIPPER | BSIS_LEFTALIGN);

    ok_hr(BandSite->QueryInterface(EF_ARGS(IPersistStream, &Persist)), S_OK);
    if (Persist)
    {
        ok_hr(Persist->GetClassID(&Clsid), S_OK);
        ok(Clsid == EfClasses[EfRebarBandSite].Clsid, "Got another class ID\n");
        ok_hr(Persist->IsDirty(), S_FALSE);
        ok_hr(Persist->GetSizeMax(&Size), S_OK);
        ok_int(Size.LowPart, 3 * sizeof(DWORD));
        ok_int(Size.HighPart, 0);
        Persist->Release();
    }

    ok_hr(BandSite->QueryInterface(EF_ARGS(IDeskBarClient, &Client)), S_OK);
    if (Client)
    {
        CEfSite Windowless(NULL);

        Windowless.WindowResult = E_FAIL;
        ok_hr(Client->SetModeDBC(DBIF_VIEWMODE_VERTICAL), S_OK);
        Info.dwMask = BSIM_STATE;
        ok_hr(BandSite->GetBandSiteInfo(&Info), S_OK);
        ok_hex(Info.dwState, DBIF_VIEWMODE_VERTICAL);

        ok_hr(Client->SetDeskBarSite(static_cast<IOleWindow *>(&Windowless)), E_FAIL);
        ok_hr(Client->SetDeskBarSite(NULL), S_OK);
        ok(Windowless.Refs == 1, "The site has %ld references left\n", Windowless.Refs);
        Client->Release();
    }

    ok_hr(BandSite->QueryInterface(EF_ARGS(IInputObject, &Input)), S_OK);
    if (Input)
    {
        ok(Input->HasFocusIO() != S_OK, "An empty band site has the focus\n");
        Input->Release();
    }

    ok_hr(BandSite->QueryInterface(EF_ARGS(IWinEventHandler, &Events)), S_OK);
    if (Events)
    {
        ok_hr(Events->IsWindowOwner(GetDesktopWindow()), S_FALSE);
        Events->Release();
    }

    ok_int(BandSite->Release(), 0);
}

static
void
Test_BandState(
    _In_ IBandSite *BandSite,
    _In_ CTestBand *Band,
    _In_ DWORD Id)
{
    DWORD State = 0;

    ok_hr(BandSite->QueryBand(Id, NULL, &State, NULL, 0), S_OK);
    ok_hex(State, BSSF_VISIBLE);

    ok_hr(BandSite->SetBandState(Id, BSSF_VISIBLE, 0), S_OK);
    ok_hr(BandSite->QueryBand(Id, NULL, &State, NULL, 0), S_OK);
    ok_hex(State, 0);
    ok_int(Band->Shown, FALSE);

    /* Nothing left to change */
    ok_hr(BandSite->SetBandState(Id, BSSF_VISIBLE, 0), E_FAIL);
    ok_hr(BandSite->SetBandState(Id, BSSF_VISIBLE, BSSF_VISIBLE), S_OK);
    ok_int(Band->Shown, TRUE);

    ok_hr(BandSite->SetBandState(Id, BSSF_NOTITLE, BSSF_NOTITLE), S_OK);
    ok_hr(BandSite->QueryBand(Id, NULL, &State, NULL, 0), S_OK);
    ok_hex(State, BSSF_VISIBLE | BSSF_NOTITLE);
    ok_hr(BandSite->SetBandState(Id, BSSF_NOTITLE, 0), S_OK);

    ok_hr(BandSite->SetBandState(0x7777, BSSF_VISIBLE, 0), E_FAIL);
    ok_hr(BandSite->SetBandState((DWORD)-1, BSSF_VISIBLE, 0), S_OK);
    ok_int(Band->Shown, FALSE);
    ok_hr(BandSite->SetBandState((DWORD)-1, BSSF_VISIBLE, BSSF_VISIBLE), S_OK);
    ok_int(Band->Shown, TRUE);
}

static
void
Test_BandQueries(
    _In_ IBandSite *BandSite,
    _In_ CTestBand *Band,
    _In_ DWORD Id)
{
    IDeskBand *Found = NULL;
    IUnknown *Object;
    WCHAR Name[32] = L"";
    WCHAR Short[4] = L"";

    ok_hr(BandSite->QueryBand(Id, NULL, NULL, NULL, 0), S_OK);
    ok_hr(BandSite->QueryBand(Id, &Found, NULL, Name, ARRAYSIZE(Name)), S_OK);
    ok_ptr(Found, static_cast<IDeskBand *>(Band));
    ok_wstr(Name, Band->Title);
    EfRelease(Found);
    ok_hr(BandSite->QueryBand(Id, NULL, NULL, Short, ARRAYSIZE(Short)), S_OK);
    ok_int(lstrlenW(Short), ARRAYSIZE(Short) - 1);

    Found = (IDeskBand *)EF_BAD_POINTER;
    ok_hr(BandSite->QueryBand(0x7777, &Found, NULL, NULL, 0), E_FAIL);
    ok_ptr(Found, NULL);

    Object = NULL;
    ok_hr(BandSite->GetBandObject(Id, IID_IDeskBand, (void **)&Object), S_OK);
    ok_ptr(Object, static_cast<IDeskBand *>(Band));
    EfRelease(Object);
    Object = EF_BAD_POINTER;
    ok_hr(BandSite->GetBandObject(Id, IID_IDispatch, (void **)&Object), E_NOINTERFACE);
    ok_ptr(Object, NULL);
    Object = EF_BAD_POINTER;
    ok_hr(BandSite->GetBandObject(0x7777, IID_IUnknown, (void **)&Object), E_FAIL);
    ok_ptr(Object, NULL);

    /* The band site makes the data object itself */
    IDataObject *Data = NULL;
    ok_hr(BandSite->GetBandObject(Id, EF_ARGS(IDataObject, &Data)), S_OK);
    EfRelease(Data);
}

static
void
Test_Commands(
    _In_ IBandSite *BandSite,
    _In_ CTestBand *Band,
    _In_ DWORD Id)
{
    IOleCommandTarget *Target = NULL;
    IServiceProvider *Provider = NULL;
    OLECMD Commands[] = { { 0, 0xCC }, { 3, 0xCC }, { 99, 0xCC } };
    VARIANT Argument;

    ok_hr(BandSite->QueryInterface(EF_ARGS(IOleCommandTarget, &Target)), S_OK);
    if (!Target)
        return;

    UINT Calls = Band->InfoCalls;
    ok_hr(Target->Exec(&CGID_DeskBand, DBID_BANDINFOCHANGED, 0, NULL, NULL), S_OK);
    ok(Band->InfoCalls > Calls, "The band was not asked again\n");
    ok_int(Band->LastBandId, Id);

    Calls = Band->InfoCalls;
    V_VT(&Argument) = VT_I4;
    V_I4(&Argument) = Id;
    ok_hr(Target->Exec(&CGID_DeskBand, DBID_BANDINFOCHANGED, 0, &Argument, NULL), S_OK);
    ok(Band->InfoCalls > Calls, "The band was not asked again\n");

    V_VT(&Argument) = VT_UI4;
    V_UI4(&Argument) = Id;
    ok_hr(Target->Exec(&CGID_DeskBand, DBID_MAXIMIZEBAND, 0, &Argument, NULL), S_OK);
    ok_hr(Target->Exec(&CGID_DeskBand, DBID_MAXIMIZEBAND, 0, NULL, NULL), S_OK);
    ok_hr(Target->Exec(&CGID_DeskBand, DBID_PUSHCHEVRON, 0, NULL, NULL), OLECMDERR_E_UNKNOWNGROUP);
    ok_hr(Target->Exec(&CLSID_TestBand, 1, 0, NULL, NULL), OLECMDERR_E_UNKNOWNGROUP);

    ok_hr(Target->QueryStatus(&IID_IDockingWindow, ARRAYSIZE(Commands), Commands, NULL), S_OK);
    ok_hex(Commands[0].cmdf, OLECMDF_ENABLED);
    ok_hex(Commands[1].cmdf, OLECMDF_ENABLED);
    ok_hex(Commands[2].cmdf, 0);
    Target->Release();

    ok_hr(BandSite->QueryInterface(EF_ARGS(IServiceProvider, &Provider)), S_OK);
    if (Provider)
    {
        IUnknown *Service = EF_BAD_POINTER;
        ok_hr(Provider->QueryService(CLSID_TestBand, IID_IUnknown, (void **)&Service),
              E_NOINTERFACE);
        ok_ptr(Service, NULL);
        Provider->Release();
    }
}

static
void
Test_ShowOnly(
    _In_ IBandSite *BandSite,
    _In_ CTestBand *Band,
    _In_ CTestBand *Other)
{
    IOleCommandTarget *Target = NULL;
    VARIANT Argument;

    ok_hr(BandSite->QueryInterface(EF_ARGS(IOleCommandTarget, &Target)), S_OK);
    if (!Target)
        return;

    V_VT(&Argument) = VT_UNKNOWN;
    V_UNKNOWN(&Argument) = Band->Unknown();
    Target->Exec(&CGID_DeskBand, DBID_SHOWONLY, 0, &Argument, NULL);
    ok_int(Band->Shown, TRUE);
    ok_int(Other->Shown, FALSE);

    /* One in place of a band shows all of them */
    V_UNKNOWN(&Argument) = (IUnknown *)(ULONG_PTR)1;
    Target->Exec(&CGID_DeskBand, DBID_SHOWONLY, 0, &Argument, NULL);
    ok_int(Band->Shown, TRUE);
    ok_int(Other->Shown, TRUE);
    Target->Release();
}

static
void
Test_WithBands(
    _In_ HWND Host)
{
    CTestBand First(L"First band", DBIMF_NORMAL);
    CTestBand Second(L"Second band", DBIMF_UNDELETEABLE);
    CTestBand Front(NULL, DBIMF_ADDTOFRONT);
    CEfSite Site(Host);
    IDeskBarClient *Client = NULL;
    IBandSite *BandSite;
    HWND Window = NULL;
    RECT Rect;
    DWORD Id, State;

    if (!EfCreateChecked(EfRebarBandSite, EF_ARGS(IBandSite, &BandSite)))
        return;

    ok_hr(BandSite->QueryInterface(EF_ARGS(IDeskBarClient, &Client)), S_OK);
    if (!Client)
    {
        BandSite->Release();
        return;
    }

    ok_hr(Client->SetDeskBarSite(static_cast<IOleWindow *>(&Site)), S_OK);
    ok_hr(Client->GetWindow(&Window), S_OK);
    ok(EfHasClass(Window, REBARCLASSNAMEW), "The window is not a rebar\n");
    ok(IsChild(Host, Window), "The rebar is not inside the site\n");
    ok_hr(Client->UIActivateDBC(DBC_SHOW), S_OK);

    SetRect(&Rect, 0, 0, 600, 400);
    ok_hr(Client->GetSize(DBC_GS_IDEAL, &Rect), E_FAIL);
    SetRect(&Rect, 0, 0, 600, 400);
    ok_hr(Client->GetSize(DBC_GS_SIZEDOWN, &Rect), S_OK);
    ok_hr(Client->GetSize(7, &Rect), E_FAIL);

    /* Something that is no band is refused and does not use up an ID */
    CEfSite NoBand(NULL);
    ok_hr(BandSite->AddBand(static_cast<IOleWindow *>(&NoBand)), E_NOINTERFACE);
    ok(NoBand.Refs == 1, "The refused object has %ld references\n", NoBand.Refs);

    /* The success code carries the new band ID */
    Site.ExecCalls = 0;
    ok_hr(BandSite->AddBand(First.Unknown()), 0);
    ok(First.Site != NULL && First.Window != NULL, "The band got no site\n");
    ok_int(First.LastBandId, 0);
    ok_int(First.LastViewMode, DBIF_VIEWMODE_NORMAL);
    ok(IsChild(Window, First.Window), "The band is not inside the rebar\n");
    ok(Site.ExecCalls >= 1, "The site was not told about the band\n");
    ok(Site.ExecGroup[0] == IID_IBandSite && Site.ExecCommand[0] == BSID_BANDADDED,
       "The site got command %lu\n", Site.ExecCommand[0]);

    ok_hr(BandSite->AddBand(Second.Unknown()), 1);
    ok_int(BandSite->EnumBands((UINT)-1, NULL), 2);
    ok_hr(BandSite->EnumBands(0, &Id), S_OK);
    ok_int(Id, 0);
    ok_hr(BandSite->EnumBands(1, &Id), S_OK);
    ok_int(Id, 1);
    ok_hr(BandSite->EnumBands(2, &Id), E_FAIL);

    Test_BandQueries(BandSite, &First, 0);
    Test_BandState(BandSite, &First, 0);
    Test_Commands(BandSite, &First, 0);
    Test_ShowOnly(BandSite, &First, &Second);
    ok_hr(BandSite->QueryBand(1, NULL, &State, NULL, 0), S_OK);
    ok_hex(State, BSSF_VISIBLE | BSSF_UNDELETEABLE);

    ok_hr(BandSite->AddBand(Front.Unknown()), 2);
    ok_hr(BandSite->EnumBands(0, &Id), S_OK);
    ok_int(Id, 2);
    ok_hr(BandSite->QueryBand(2, NULL, &State, NULL, 0), S_OK);
    ok_hex(State, BSSF_VISIBLE | BSSF_NOTITLE);

    SetRect(&Rect, 0, 0, 0, 0);
    ok_hr(Client->GetSize(DBC_GS_IDEAL, &Rect), S_OK);
    ok(Rect.right >= 300 && Rect.bottom >= 24 && Rect.bottom < 72, "Horizontal size is %ldx%ld\n",
       Rect.right, Rect.bottom);
    ok_hr(Client->SetModeDBC(DBIF_VIEWMODE_VERTICAL), S_OK);
    ok_int(First.LastViewMode, DBIF_VIEWMODE_VERTICAL);
    ok_hr(Client->GetSize(DBC_GS_IDEAL, &Rect), S_OK);
    ok(Rect.right >= 100 && Rect.right < 300 && Rect.bottom >= 72, "Vertical size is %ldx%ld\n",
       Rect.right, Rect.bottom);
    ok_hr(Client->SetModeDBC(DBIF_VIEWMODE_NORMAL), S_OK);

    ok_hr(Client->UIActivateDBC(DBC_HIDE), S_OK);
    ok_int(First.Shown, FALSE);
    ok_hr(Client->UIActivateDBC(DBC_SHOW), S_OK);
    ok_int(First.Shown, TRUE);
    ok_hr(Client->UIActivateDBC(DBC_SHOWOBSCURE), S_OK);
    ok_int(First.Shown, FALSE);

    IWinEventHandler *Events = NULL;
    ok_hr(BandSite->QueryInterface(EF_ARGS(IWinEventHandler, &Events)), S_OK);
    if (Events)
    {
        ok_hr(Events->IsWindowOwner(Window), S_OK);
        ok_hr(Events->IsWindowOwner(Host), S_FALSE);
        Events->Release();
    }

    IInputObjectSite *Focus = NULL;
    ok_hr(BandSite->QueryInterface(EF_ARGS(IInputObjectSite, &Focus)), S_OK);
    if (Focus)
    {
        Site.FocusCalls = 0;
        ok_hr(Focus->OnFocusChangeIS(First.Unknown(), TRUE), S_OK);
        ok(Site.FocusCalls >= 1, "The site was not told about the focus\n");
        ok_hr(Focus->OnFocusChangeIS(First.Unknown(), FALSE), S_OK);
        Focus->Release();
    }

    /* Even a band that calls itself undeleteable goes away through the interface */
    Site.ExecCalls = 0;
    ok_hr(BandSite->RemoveBand(1), S_OK);
    ok_int(Second.CloseCalls, 1);
    ok_ptr(Second.Site, NULL);
    ok(Second.Refs == 1, "The removed band has %ld references\n", Second.Refs);
    ok(Site.ExecGroup[0] == IID_IBandSite && Site.ExecCommand[0] == BSID_BANDREMOVED,
       "The site got command %lu\n", Site.ExecCommand[0]);
    ok_hr(BandSite->RemoveBand(1), E_FAIL);

    /* IDs are not used again */
    ok_hr(BandSite->AddBand(Second.Unknown()), 3);
    ok_int(BandSite->EnumBands((UINT)-1, NULL), 3);

    /* Losing the site closes everything */
    ok_hr(Client->SetDeskBarSite(NULL), S_OK);
    ok(!IsWindow(Window), "The rebar is still there\n");
    ok_hr(Client->GetWindow(&Window), E_FAIL);
    ok_int(BandSite->EnumBands((UINT)-1, NULL), 0);
    ok_int(First.CloseCalls, 1);

    Client->Release();
    ok_int(BandSite->Release(), 0);
    ok(First.Refs == 1 && Second.Refs == 1 && Front.Refs == 1, "Bands have %ld, %ld, %ld refs\n",
       First.Refs, Second.Refs, Front.Refs);
    ok(Site.Refs == 1, "The site has %ld references left\n", Site.Refs);
}

static
IBandSite *
WINAPI
CreateSited(
    _In_ CEfSite *Site,
    _Outptr_ IDeskBarClient **Client)
{
    IBandSite *BandSite = NULL;

    *Client = NULL;
    if (!EfCreateChecked(EfRebarBandSite, EF_ARGS(IBandSite, &BandSite)))
        return NULL;

    BandSite->QueryInterface(EF_ARGS(IDeskBarClient, Client));
    if (!*Client)
    {
        BandSite->Release();
        return NULL;
    }

    ok_hr((*Client)->SetDeskBarSite(static_cast<IOleWindow *>(Site)), S_OK);
    return BandSite;
}

static
void
Test_Persistence(
    _In_ HWND Host)
{
    CTestBand Saved(L"Saved band", DBIMF_NORMAL);
    CTestBand Loaded(L"Loaded band", DBIMF_NORMAL);
    CTestBandFactory Factory(&Loaded);
    CEfSite Site(Host);
    IDeskBarClient *Client;
    IPersistStream *Persist = NULL;
    IBandSite *BandSite;
    IStream *Stream;
    DWORD Header[3] = { 0 };
    DWORD Cookie = 0, State = 0;
    LARGE_INTEGER Start = { { 0 } };

    BandSite = CreateSited(&Site, &Client);
    if (!BandSite)
        return;

    Stream = SHCreateMemStream(NULL, 0);
    ok_hr(BandSite->AddBand(Saved.Unknown()), 0);
    ok_hr(BandSite->SetBandState(0, BSSF_NOTITLE, BSSF_NOTITLE), S_OK);
    ok_hr(BandSite->QueryInterface(EF_ARGS(IPersistStream, &Persist)), S_OK);
    if (Persist)
    {
        ok_hr(Persist->Save(Stream, TRUE), S_OK);
        ok_int(Saved.SaveCalls, 1);
        EfRelease(Persist);
    }
    Client->SetDeskBarSite(NULL);
    EfRelease(Client);
    BandSite->Release();

    /* Size, version and band count come first, then the index and class of each band */
    Stream->Seek(Start, STREAM_SEEK_SET, NULL);
    ok_hr(Stream->Read(Header, sizeof(Header), NULL), S_OK);
    ok_int(Header[0], sizeof(Header));
    ok_int(Header[1], 8);
    ok_int(Header[2], 1);
    DWORD Index = ~0u;
    CLSID Clsid;
    ok_hr(Stream->Read(&Index, sizeof(Index), NULL), S_OK);
    ok_int(Index, 0);
    ok_hr(Stream->Read(&Clsid, sizeof(Clsid), NULL), S_OK);
    ok(Clsid == CLSID_TestBand, "The class of the band was not saved\n");

    ok_hr(CoRegisterClassObject(CLSID_TestBand, &Factory, CLSCTX_INPROC_SERVER,
                                REGCLS_MULTIPLEUSE, &Cookie), S_OK);
    BandSite = CreateSited(&Site, &Client);
    if (BandSite)
    {
        Stream->Seek(Start, STREAM_SEEK_SET, NULL);
        ok_hr(BandSite->QueryInterface(EF_ARGS(IPersistStream, &Persist)), S_OK);
    }

    if (BandSite && Persist)
    {
        ok_hr(Persist->Load(Stream), S_OK);
        ok_int(Loaded.LoadCalls, 1);
        ok_int(BandSite->EnumBands((UINT)-1, NULL), 1);
        ok_hr(BandSite->QueryBand(0, NULL, &State, NULL, 0), S_OK);
        ok_hex(State, BSSF_VISIBLE | BSSF_NOTITLE);

        /* A wrong size or version is refused */
        static const DWORD Bad[][3] = { { 8, 8, 0 }, { 12, 7, 0 }, { 12, 9, 0 } };
        for (UINT i = 0; i < ARRAYSIZE(Bad); i++)
        {
            IStream *Broken = SHCreateMemStream((const BYTE *)Bad[i], sizeof(Bad[i]));
            ok_hr(Persist->Load(Broken), E_FAIL);
            Broken->Release();
        }

        static const DWORD Empty[] = { 12, 3, 0 };
        IStream *Old = SHCreateMemStream((const BYTE *)Empty, sizeof(Empty));
        ok_hr(Persist->Load(Old), S_OK);
        Old->Release();

        EfRelease(Persist);
    }

    if (BandSite)
    {
        Client->SetDeskBarSite(NULL);
        EfRelease(Client);
        ok_int(BandSite->Release(), 0);
    }

    CoRevokeClassObject(Cookie);
    ok(Loaded.Refs == 1, "The loaded band has %ld references\n", Loaded.Refs);
    Stream->Release();
}

START_TEST(BandSite)
{
    if (!EfStart())
        return;

    HWND Host = EfCreateHost();
    Test_WithoutSite();
    Test_WithBands(Host);
    Test_Persistence(Host);
    DestroyWindow(Host);
}
