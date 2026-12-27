/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Loads the tested DLL and holds the shared helpers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#define TOOLBAND_INTERFACES \
    "IDeskBand IDockingWindow IInputObject IObjectWithSite IOleCommandTarget IOleWindow " \
    "IPersist IPersistStream IServiceProvider"

typedef HRESULT (WINAPI *PFN_GET_CLASS_OBJECT)(REFCLSID, REFIID, void **);
typedef HRESULT (WINAPI *PFN_CAN_UNLOAD)(void);

const GUID IID_IEfVisualProperties =
    { 0xE693CF68, 0xD967, 0x4112, { 0x87, 0x63, 0x99, 0x17, 0x2A, 0xEE, 0x5E, 0x5A } };

/* In the order of EF_CLASS_INDEX */
const EF_CLASS EfClasses[EfClassCount] =
{
    { { 0x01E04581, 0x4EEE, 0x11D0, { 0xBF, 0xE9, 0x00, 0xAA, 0x00, 0x5B, 0x43, 0x83 } },
      "AddressBand", 0,
      TOOLBAND_INTERFACES " IInputObjectSite IShellChangeNotify IWinEventHandler", "" },
    { { 0xA542E116, 0x8088, 0x4146, { 0xA3, 0x52, 0xB0, 0xD0, 0x6E, 0x7F, 0x6A, 0xF6 } },
      "AddressEditBox", 0,
      "IOleCommandTarget IPersistStream IShellChangeNotify IShellService IWinEventHandler", "" },
    { { 0xECD4FC4E, 0x521C, 0x11D0, { 0xB7, 0x92, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1 } },
      "BandSiteMenu", 0,
      "IContextMenu IContextMenu2 IContextMenu3 IShellService", "" },
    { { 0x596742A5, 0x1393, 0x4E13, { 0x87, 0x65, 0xAE, 0x1D, 0xF7, 0x1A, 0xCA, 0xFB } },
      "BreadcrumbBar", 0,
      "IInputObject IObjectWithSite IOleWindow IPersist IPersistIDList IServiceProvider",
      "IDropTarget" },
    { { 0x57F8510B, 0xA5E2, 0x41DA, { 0xA8, 0xF0, 0x8A, 0x5A, 0xE8, 0x5D, 0xFF, 0xFD } },
      "BrowserClassFactoryCreator", EFC_LATER_REMOVED, "", "" },
    { { 0xE69FD98D, 0x7EBE, 0x4C01, { 0xBF, 0xED, 0x67, 0xB4, 0xE4, 0x61, 0x6A, 0x49 } },
      "BrowserThreadHandshake", EFC_THREADING_BOTH, "", "" },
    { { 0x8C7461EF, 0x2B13, 0x11D2, { 0xBE, 0x35, 0x30, 0x78, 0x30, 0x2C, 0x20, 0x30 } },
      "ComCatCacheTask", 0,
      "IQueryContinue IRunnableTask IServiceProvider", "" },
    { { 0x3CCF8A41, 0x5C85, 0x11D0, { 0x97, 0x96, 0x00, 0xAA, 0x00, 0xB9, 0x0A, 0xDF } },
      "DeskBarApp", EFC_SELF_REFERENCE,
      "IContextMenu IContextMenu2 IContextMenu3 IDeskBar IDockingWindow IInputObject "
      "IInputObjectSite IObjectWithSite IOleCommandTarget IOleWindow IPersist IPersistPropertyBag "
      "IPersistStream IPersistStreamInit IServiceProvider", "" },
    { { 0x4AF4A5FC, 0x912A, 0x11D1, { 0xB9, 0x45, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1 } },
      "DockingBarPropertyBag", 0, "IPropertyBag", "" },
    { { 0x11DBB47C, 0xA525, 0x400B, { 0x9E, 0x80, 0xA5, 0x46, 0x15, 0xA0, 0x90, 0xC0 } },
      "ExecuteFolder", 0,
      "IExecuteCommand IObjectWithAssociationElement IObjectWithSelection IObjectWithSite",
      "IExplorerCommandState IInitializeCommand" },
    { { 0x93A56381, 0xE0CD, 0x485A, { 0xB6, 0x0E, 0x67, 0x81, 0x9E, 0x12, 0xF8, 0x1B } },
      "CommonExplorerHost", 0, "", "" },
    { { 0xAB0B37EC, 0x56F6, 0x4A0E, { 0xA8, 0xFD, 0x7A, 0x8B, 0xF7, 0xC2, 0xDA, 0x96 } },
      "ExplorerHostCreator", 0, "", "" },
    { { 0x1F849CCE, 0x2546, 0x4B9F, { 0xB0, 0x3E, 0x40, 0x04, 0x78, 0x1B, 0xDC, 0x40 } },
      "ExplorerLauncher", 0, "", "" },
    { { 0x13A4BBE8, 0x6527, 0x40CB, { 0xA9, 0x96, 0x16, 0x02, 0x82, 0x95, 0x41, 0xEF } },
      "FrameAutomation", 0,
      "IConnectionPointContainer IDispatch IExpDispSupport IOleCommandTarget IServiceProvider "
      "IShellService IWebBrowser IWebBrowser2 IWebBrowserApp", "" },
    { { 0xEF8AD2D1, 0xAE36, 0x11D1, { 0xB2, 0xD2, 0x00, 0x60, 0x97, 0xDF, 0x8C, 0x11 } },
      "GlobalFolderSettings", EFC_THREADING_BOTH, "IGlobalFolderSettings", "" },
    { { 0x5E6AB780, 0x7743, 0x11CF, { 0xA1, 0x2B, 0x00, 0xAA, 0x00, 0x4A, 0xE8, 0x37 } },
      "InternetToolbar", EFC_LATER_NOTIMPL,
      "IDeskBar IDockingWindow IInputObject IInputObjectSite IObjectWithSite IOleCommandTarget "
      "IOleWindow IPersistStreamInit IServiceProvider", "" },
    { { 0x1EEB5B5A, 0x06FB, 0x4732, { 0x96, 0xB3, 0x97, 0x5C, 0x01, 0x94, 0xEB, 0x39 } },
      "ItemsView", 0,
      "IInputObject IObjectWithSite IOleWindow IPersist IPersistIDList IVisualProperties", "" },
    { { 0x8BE9F5EA, 0xE746, 0x4E47, { 0xAD, 0x57, 0x3F, 0xB1, 0x91, 0xCA, 0x1E, 0xED } },
      "ListViewPopup", 0, "IOleWindow IPropertyControlSite IVisualProperties", "" },
    { { 0xAE054212, 0x3535, 0x4430, { 0x83, 0xED, 0xD5, 0x01, 0xAA, 0x66, 0x80, 0xE6 } },
      "NamespaceTreeControl", 0,
      "IDropTarget IFolderFilterSite INameSpaceTreeControl INameSpaceTreeControl2 INewMenuClient "
      "IObjectWithSite IOleWindow IServiceProvider IShellBrowser IVisualProperties", "" },
    { { 0x056440FD, 0x8568, 0x48E7, { 0xA6, 0x32, 0x72, 0x15, 0x72, 0x43, 0xB5, 0x5B } },
      "NavigationBar", 0,
      "IDeskBar IDockingWindow IInputObject IInputObjectSite IObjectWithSite IOleCommandTarget "
      "IOleWindow IPersistStreamInit IServiceProvider IShellChangeNotify", "" },
    { { 0xF3368374, 0xCF19, 0x11D0, { 0xB9, 0x3D, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1 } },
      "OrderListExport", 0, "IPersist IPersistFolder", "" },
    { { 0xECD4FC4D, 0x521C, 0x11D0, { 0xB7, 0x92, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1 } },
      "RebarBandSite", EFC_AGGREGATES,
      "IBandSite IBandSiteHelper IDeskBarClient IDropTarget IInputObject IInputObjectSite "
      "IOleCommandTarget IOleWindow IPersist IPersistStream IServiceProvider IWinEventHandler",
      "" },
    { { 0x6D8BB3D3, 0x9D87, 0x4A91, { 0xAB, 0x56, 0x4F, 0x30, 0xCF, 0xFE, 0xFE, 0x9F } },
      "UniversalSearchBand", 0, TOOLBAND_INTERFACES " IInputObjectSite", "" },
    { { 0x64BC32B5, 0x4EEC, 0x4DE7, { 0x97, 0x2D, 0xBD, 0x8B, 0xD0, 0x32, 0x45, 0x37 } },
      "SearchBox", 0, "IInputObject IObjectWithSite IOleWindow IWinEventHandler", "" },
    { { 0xFCCF70C8, 0xF4D7, 0x4D8B, { 0x8C, 0x17, 0xCD, 0x67, 0x15, 0xE3, 0x7F, 0xFF } },
      "SearchControl", 0, "IInputObject IObjectWithSite IOleWindow IWinEventHandler", "" },
    { { 0x90B9BCE2, 0xB6DB, 0x4FD3, { 0x84, 0x51, 0x35, 0x91, 0x7E, 0xA1, 0x08, 0x1B } },
      "SearchMSExecute", 0,
      "IExecuteCommand IObjectWithAssociationElement IObjectWithSelection IObjectWithSite",
      "IExplorerCommandState IInitializeCommand" },
    { { 0x2F2DC38B, 0x34D2, 0x462C, { 0xAD, 0xD4, 0xF7, 0x4C, 0xC1, 0x55, 0x10, 0xA1 } },
      "SuggestPopup", 0, "IInputObject IObjectWithSite", "" },
    { { 0x56FDF344, 0xFD6D, 0x11D0, { 0x95, 0x8A, 0x00, 0x60, 0x97, 0xC9, 0xA0, 0x90 } },
      "TaskbarList", 0, "ITaskbarList ITaskbarList2 ITaskbarList3 ITaskbarList4", "" },
    { { 0xC4EC38BD, 0x4E9E, 0x4B5E, { 0x93, 0x5A, 0xD1, 0xBF, 0xF2, 0x37, 0xD9, 0x80 } },
      "TravelBand", 0, TOOLBAND_INTERFACES, "" },
};

HMODULE EfModule;
BOOL EfLater;
BOOL EfIsSystemDll;

static PFN_GET_CLASS_OBJECT GetClassObjectProc;
static PFN_CAN_UNLOAD CanUnloadProc;

static
WORD
WINAPI
GetFileBuild(VOID)
{
    WCHAR Path[MAX_PATH];
    VS_FIXEDFILEINFO *Info;
    DWORD Handle, Size;
    UINT Length;
    WORD Build = 0;

    GetModuleFileNameW(EfModule, Path, ARRAYSIZE(Path));
    Size = GetFileVersionInfoSizeW(Path, &Handle);
    if (!Size)
        return 0;

    void *Data = HeapAlloc(GetProcessHeap(), 0, Size);
    if (!Data)
        return 0;

    if (GetFileVersionInfoW(Path, 0, Size, Data) &&
        VerQueryValueW(Data, L"\\", (void **)&Info, &Length))
    {
        Build = HIWORD(Info->dwFileVersionLS);
    }

    HeapFree(GetProcessHeap(), 0, Data);
    return Build;
}

/**
 * Loads the DLL from the second command line argument, or the system one.
 * A test returns when this fails.
 */
BOOL
WINAPI
EfStart(VOID)
{
    WCHAR Path[MAX_PATH] = L"";
    char **Arguments;

    if (EfModule)
        return TRUE;

    OleInitialize(NULL);
    EfIsSystemDll = (winetest_get_mainargs(&Arguments) < 3);
    if (EfIsSystemDll)
    {
        GetSystemDirectoryW(Path, ARRAYSIZE(Path));
        PathAppendW(Path, L"explorerframe.dll");
        if (!PathFileExistsW(Path))
        {
            skip("This system has no explorerframe.dll\n");
            return FALSE;
        }
    }
    else
    {
        WCHAR Given[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, Arguments[2], -1, Given, ARRAYSIZE(Given));
        GetFullPathNameW(Given, ARRAYSIZE(Path), Path, NULL);
    }

    EfModule = LoadLibraryExW(Path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    ok(EfModule != NULL, "Cannot load %S, error %lu\n", Path, GetLastError());
    if (!EfModule)
        return FALSE;

    GetClassObjectProc = (PFN_GET_CLASS_OBJECT)GetProcAddress(EfModule, "DllGetClassObject");
    CanUnloadProc = (PFN_CAN_UNLOAD)GetProcAddress(EfModule, "DllCanUnloadNow");
    ok(GetClassObjectProc && CanUnloadProc, "%S is not a COM server\n", Path);
    if (!GetClassObjectProc || !CanUnloadProc)
    {
        EfModule = NULL;
        return FALSE;
    }

    /* The major version is capped for programs without a manifest, the build is not */
    EfLater = (GetFileBuild() > 7601);
    trace("Testing %S (build %u)\n", Path, GetFileBuild());
    return TRUE;
}

HRESULT
WINAPI
EfGetClassObject(
    _In_ REFCLSID Clsid,
    _In_ REFIID Iid,
    _Outptr_ void **Object)
{
    return GetClassObjectProc(Clsid, Iid, Object);
}

HRESULT
WINAPI
EfCanUnload(VOID)
{
    return CanUnloadProc();
}

/**
 * Creates an object straight from the tested DLL, without the registry.
 */
HRESULT
WINAPI
EfCreate(
    _In_ EF_CLASS_INDEX Class,
    _In_ REFIID Iid,
    _Outptr_ void **Object)
{
    IClassFactory *Factory;
    HRESULT Result;

    *Object = NULL;
    Result = GetClassObjectProc(EfClasses[Class].Clsid, IID_IClassFactory, (void **)&Factory);
    if (FAILED(Result))
        return Result;

    Result = Factory->CreateInstance(NULL, Iid, Object);
    Factory->Release();
    return Result;
}

/**
 * Creates an object and reports a failure, except where later versions dropped the class.
 */
BOOL
WINAPI
EfCreateChecked(
    _In_ EF_CLASS_INDEX Class,
    _In_ REFIID Iid,
    _Outptr_result_maybenull_ void **Object)
{
    HRESULT Result = EfCreate(Class, Iid, Object);

    if (FAILED(Result) && EfLater &&
        (EfClasses[Class].Flags & (EFC_LATER_REMOVED | EFC_LATER_NOTIMPL)))
    {
        skip("%s is gone in this version\n", EfClasses[Class].Name);
        return FALSE;
    }

    ok(Result == S_OK && *Object, "Creating %s gave 0x%lx\n", EfClasses[Class].Name, Result);
    return SUCCEEDED(Result) && *Object;
}

HWND
WINAPI
EfCreateHost(VOID)
{
    return CreateWindowExW(0, L"STATIC", L"explorerframe_apitest", WS_OVERLAPPEDWINDOW,
                           0, 0, 600, 400, NULL, NULL, GetModuleHandleW(NULL), NULL);
}

VOID
WINAPI
EfPump(
    _In_ DWORD Milliseconds)
{
    DWORD Start = GetTickCount();
    DWORD Elapsed;
    MSG Message;

    while ((Elapsed = GetTickCount() - Start) < Milliseconds)
    {
        MsgWaitForMultipleObjects(0, NULL, FALSE, Milliseconds - Elapsed, QS_ALLINPUT);
        while (PeekMessageW(&Message, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&Message);
            DispatchMessageW(&Message);
        }
    }
}

ULONG
WINAPI
EfGetRefs(
    _In_ IUnknown *Object)
{
    Object->AddRef();
    return Object->Release();
}

BOOL
WINAPI
EfHasClass(
    _In_opt_ HWND Window,
    _In_z_ PCWSTR ClassName)
{
    WCHAR Name[128] = L"";

    GetClassNameW(Window, Name, ARRAYSIZE(Name));
    return !_wcsicmp(Name, ClassName);
}

VOID
WINAPI
EfCheckNoWindow(
    _In_ IUnknown *Object,
    _In_ HRESULT Expected,
    _In_ HRESULT HelpExpected)
{
    IOleWindow *OleWindow = NULL;
    HWND Window = (HWND)EF_BAD_POINTER;

    ok_hr(Object->QueryInterface(EF_ARGS(IOleWindow, &OleWindow)), S_OK);
    if (!OleWindow)
        return;

    ok_hr(OleWindow->GetWindow(&Window), Expected);
    ok(Window == NULL, "Window is %p\n", Window);
    ok_hr(OleWindow->ContextSensitiveHelp(TRUE), HelpExpected);
    OleWindow->Release();
}

CEfSite::CEfSite(
    _In_opt_ HWND hWnd) :
    Refs(1),
    Window(hWnd),
    WindowResult(S_OK),
    ServiceCalls(0),
    FocusCalls(0),
    ExecCalls(0)
{
}

STDMETHODIMP
CEfSite::QueryInterface(
    _In_ REFIID riid,
    _Outptr_ void **ppv)
{
    *ppv = NULL;
    if (riid == IID_IUnknown || riid == IID_IOleWindow)
        *ppv = static_cast<IOleWindow *>(this);
    else if (riid == IID_IServiceProvider)
        *ppv = static_cast<IServiceProvider *>(this);
    else if (riid == IID_IInputObjectSite)
        *ppv = static_cast<IInputObjectSite *>(this);
    else if (riid == IID_IOleCommandTarget)
        *ppv = static_cast<IOleCommandTarget *>(this);
    else
        return E_NOINTERFACE;

    AddRef();
    return S_OK;
}

/* Tests keep sites on the stack and compare Refs, so nothing is deleted here */
STDMETHODIMP_(ULONG)
CEfSite::AddRef()
{
    return InterlockedIncrement(&Refs);
}

STDMETHODIMP_(ULONG)
CEfSite::Release()
{
    return InterlockedDecrement(&Refs);
}

STDMETHODIMP
CEfSite::GetWindow(
    _Out_ HWND *phwnd)
{
    *phwnd = Window;
    return WindowResult;
}

STDMETHODIMP
CEfSite::ContextSensitiveHelp(
    _In_ BOOL fEnterMode)
{
    return E_NOTIMPL;
}

STDMETHODIMP
CEfSite::QueryService(
    _In_ REFGUID guidService,
    _In_ REFIID riid,
    _Outptr_ void **ppv)
{
    ServiceCalls++;
    *ppv = NULL;
    return E_NOINTERFACE;
}

STDMETHODIMP
CEfSite::OnFocusChangeIS(
    _In_opt_ IUnknown *punkObj,
    _In_ BOOL fSetFocus)
{
    FocusCalls++;
    return S_OK;
}

STDMETHODIMP
CEfSite::QueryStatus(
    _In_opt_ const GUID *pguidCmdGroup,
    _In_ ULONG cCmds,
    _Inout_updates_(cCmds) OLECMD prgCmds[],
    _Inout_opt_ OLECMDTEXT *pCmdText)
{
    return OLECMDERR_E_UNKNOWNGROUP;
}

STDMETHODIMP
CEfSite::Exec(
    _In_opt_ const GUID *pguidCmdGroup,
    _In_ DWORD nCmdID,
    _In_ DWORD nCmdexecopt,
    _In_opt_ VARIANT *pvaIn,
    _Inout_opt_ VARIANT *pvaOut)
{
    if (ExecCalls < ARRAYSIZE(ExecGroup))
    {
        ExecGroup[ExecCalls] = pguidCmdGroup ? *pguidCmdGroup : GUID_NULL;
        ExecCommand[ExecCalls] = nCmdID;
    }

    ExecCalls++;
    return S_OK;
}
