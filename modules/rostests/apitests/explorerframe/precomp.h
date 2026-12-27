/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared declarations for the explorerframe tests
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <apitest.h>
#include <windows.h>
#include <ole2.h>
#include <winreg.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <exdisp.h>
#include <docobj.h>
#include <shdeprecated.h>
#include <shlguid_undoc.h>
#include <shlobj_undoc.h>

typedef enum
{
    EfAddressBand,
    EfAddressEditBox,
    EfBandSiteMenu,
    EfBreadcrumbBar,
    EfBrowserFactoryCreator,
    EfBrowserHandshake,
    EfComCatCacheTask,
    EfDeskBarApp,
    EfDockPropertyBag,
    EfExecuteFolder,
    EfExplorerHost,
    EfExplorerHostCreator,
    EfExplorerLauncher,
    EfFrameAutomation,
    EfFolderSettings,
    EfInternetToolbar,
    EfItemsView,
    EfListViewPopup,
    EfNamespaceTree,
    EfNavigationBar,
    EfOrderList,
    EfRebarBandSite,
    EfSearchBand,
    EfSearchBox,
    EfSearchControl,
    EfSearchExecute,
    EfSuggestPopup,
    EfTaskbarList,
    EfTravelBand,
    EfClassCount
} EF_CLASS_INDEX;

#define EFC_AGGREGATES      0x01
#define EFC_THREADING_BOTH  0x02
/* The object keeps references to itself until it is closed */
#define EFC_SELF_REFERENCE  0x04
/* Classes that versions after Windows 7 removed or stopped creating */
#define EFC_LATER_REMOVED   0x08
#define EFC_LATER_NOTIMPL   0x10

typedef struct
{
    CLSID Clsid;
    PCSTR Name;
    UINT Flags;
    PCSTR Interfaces;
    /* Interfaces that only later versions answer */
    PCSTR LaterInterfaces;
} EF_CLASS;

extern const EF_CLASS EfClasses[EfClassCount];
extern HMODULE EfModule;
/* TRUE when the tested DLL is newer than Windows 7 */
extern BOOL EfLater;
/* TRUE when the DLL comes from the system directory and not from the command line */
extern BOOL EfIsSystemDll;

/* Checks a result that changed after Windows 7 */
#define ok_hr_ver(expression, win7, later) \
    do { \
        HRESULT _hr = (expression); \
        HRESULT _want = EfLater ? (later) : (win7); \
        ok(_hr == _want, "Wrong value for '%s', expected: 0x%lx, got: 0x%lx\n", \
           #expression, _want, _hr); \
    } while (0)

/* Checks something only Windows 7 promises */
#define ok_win7(condition, ...) \
    do { \
        if (!EfLater) \
            ok(condition, __VA_ARGS__); \
    } while (0)

#define EF_WAIT(condition, ms) \
    do { \
        DWORD _start = GetTickCount(); \
        while (!(condition) && GetTickCount() - _start < (ms)) \
            EfPump(20); \
    } while (0)

/* The IID and pointer pair for a public interface */
#define EF_ARGS(Interface, pp) \
    IID_##Interface, reinterpret_cast<void **>(static_cast<Interface **>(pp))

#define EF_BAD_POINTER ((IUnknown *)(ULONG_PTR)0xDEADBEEF)

template <class T>
void
EfRelease(
    _Inout_ T *&Object)
{
    if (Object)
        Object->Release();
    Object = NULL;
}

BOOL
WINAPI
EfStart(VOID);

HRESULT
WINAPI
EfGetClassObject(
    _In_ REFCLSID Clsid,
    _In_ REFIID Iid,
    _Outptr_ void **Object);

HRESULT
WINAPI
EfCanUnload(VOID);

HRESULT
WINAPI
EfCreate(
    _In_ EF_CLASS_INDEX Class,
    _In_ REFIID Iid,
    _Outptr_ void **Object);

BOOL
WINAPI
EfCreateChecked(
    _In_ EF_CLASS_INDEX Class,
    _In_ REFIID Iid,
    _Outptr_result_maybenull_ void **Object);

HWND
WINAPI
EfCreateHost(VOID);

VOID
WINAPI
EfPump(
    _In_ DWORD Milliseconds);

ULONG
WINAPI
EfGetRefs(
    _In_ IUnknown *Object);

BOOL
WINAPI
EfHasClass(
    _In_opt_ HWND Window,
    _In_z_ PCWSTR ClassName);

/* Checks the calls every windowless IOleWindow shares */
VOID
WINAPI
EfCheckNoWindow(
    _In_ IUnknown *Object,
    _In_ HRESULT Expected,
    _In_ HRESULT HelpExpected = E_NOTIMPL);

/* The public Windows 7 SDK interface, which the ReactOS headers do not have yet */
#undef INTERFACE
#define INTERFACE IEfVisualProperties
DECLARE_INTERFACE_(IEfVisualProperties, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppv) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(SetWatermark)(THIS_ HBITMAP hbmp, DWORD vpwf) PURE;
    STDMETHOD(SetColor)(THIS_ DWORD vpcf, COLORREF cr) PURE;
    STDMETHOD(GetColor)(THIS_ DWORD vpcf, COLORREF *pcr) PURE;
    STDMETHOD(SetItemHeight)(THIS_ int cyItemInPixels) PURE;
    STDMETHOD(GetItemHeight)(THIS_ int *cyItemInPixels) PURE;
    STDMETHOD(SetFont)(THIS_ const LOGFONTW *plf, BOOL bRedraw) PURE;
    STDMETHOD(GetFont)(THIS_ LOGFONTW *plf) PURE;
    STDMETHOD(SetTheme)(THIS_ LPCWSTR pszSubAppName, LPCWSTR pszSubIdList) PURE;
};
#undef INTERFACE

extern const GUID IID_IEfVisualProperties;

#define EF_COLOR_TEXT       1
#define EF_COLOR_BACKGROUND 2

/* A site with a window that records what it is told */
class CEfSite :
    public IOleWindow,
    public IServiceProvider,
    public IInputObjectSite,
    public IOleCommandTarget
{
public:
    LONG Refs;
    HWND Window;
    HRESULT WindowResult;
    UINT ServiceCalls;
    UINT FocusCalls;
    UINT ExecCalls;
    GUID ExecGroup[8];
    DWORD ExecCommand[8];

    CEfSite(
        _In_opt_ HWND hWnd);

    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP GetWindow(HWND *phwnd) override;
    STDMETHODIMP ContextSensitiveHelp(BOOL fEnterMode) override;
    STDMETHODIMP QueryService(REFGUID guidService, REFIID riid, void **ppv) override;
    STDMETHODIMP OnFocusChangeIS(IUnknown *punkObj, BOOL fSetFocus) override;
    STDMETHODIMP QueryStatus(const GUID *pguidCmdGroup, ULONG cCmds, OLECMD prgCmds[],
                             OLECMDTEXT *pCmdText) override;
    STDMETHODIMP Exec(const GUID *pguidCmdGroup, DWORD nCmdID, DWORD nCmdexecopt, VARIANT *pvaIn,
                      VARIANT *pvaOut) override;
};
