/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Shell view hosting for the DirectUI test window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <viewframe.h>
#include <foldertype.h>

class CBrowser :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IShellBrowser,
    public ICommDlgBrowser,
    public IExplorerPaneVisibility,
    public IViewFrameHost,
    public IServiceProvider,
    public ILayoutModifier
{
    HWND m_Parent;
    HWND m_Window;
    HWND m_FrameWindow = NULL;
    CComPtr<IViewFrame> m_Frame;
    CComPtr<ICommonLayoutDefinition> m_Layout;
    CComPtr<ILayoutModifier> m_Modifier;
    CComHeapPtr<WCHAR> m_Markup;
    CComPtr<IShellView> m_View;
    CComPtr<IFolderView2> m_FolderView;
    bool m_ExternalPane = false;
    CComPtr<IPropertyBag> m_PaneSettings;
    int m_LayoutType = LAYOUTTYPE_NORMAL;
    UINT m_ViewMode = FVM_DETAILS;
    DWORD m_BagFlags = SHGVSPB_FOLDERNODEFAULTS;
    decltype(&SHGetFolderTypeFromCanonicalName) m_GetType = SHGetFolderTypeFromCanonicalName;
    decltype(&SHGetFolderTypeDescription) m_GetProfile = SHGetFolderTypeDescription;
    decltype(&SHGetTopViewDescription) m_GetView = SHGetTopViewDescription;

    int GetSettings(
        _In_ PCWSTR Path,
        _In_ PCIDLIST_ABSOLUTE Pidl,
        _Inout_ FOLDERSETTINGS *Settings,
        _COM_Outptr_result_maybenull_ IFolderViewSettings **View);

public:
    CBrowser() : m_Parent(NULL), m_Window(NULL) {}

    BEGIN_COM_MAP(CBrowser)
        COM_INTERFACE_ENTRY_IID(IID_IShellBrowser, IShellBrowser)
        COM_INTERFACE_ENTRY2_IID(IID_IOleWindow, IOleWindow, IShellBrowser)
        COM_INTERFACE_ENTRY_IID(IID_IViewFrameHost, IViewFrameHost)
        COM_INTERFACE_ENTRY_IID(IID_IServiceProvider, IServiceProvider)
        COM_INTERFACE_ENTRY_IID(IID_ILayoutModifier, ILayoutModifier)
        COM_INTERFACE_ENTRY_IID(IID_ICommDlgBrowser, ICommDlgBrowser)
        COM_INTERFACE_ENTRY_IID(IID_IExplorerPaneVisibility, IExplorerPaneVisibility)
    END_COM_MAP()

    HRESULT Initialize(_In_ HWND Parent, _In_ const RECT *Bounds, _In_ BOOL Registered);
    HRESULT Open(_In_ PCWSTR Path);
    HRESULT LoadLayout(_In_opt_ PCWSTR Path);
    HWND FrameWindow() const { return m_FrameWindow; }
    void UpdatePreview();
    HRESULT SetFilePreview(_In_ bool Show);
    HRESULT SetExternalPane(_In_ bool External);
    STDMETHOD(GetPaneState)(_In_ REFEXPLORERPANE Pane, _Out_ EXPLORERPANESTATE *State) override;
    BOOL CheckFrame();
    BOOL CheckLayout(_In_ int Expected);
    BOOL CheckInset();
    STDMETHOD(QueryService)(_In_ REFGUID Service, _In_ REFIID Iid, _COM_Outptr_ void **Object) override;
    STDMETHOD(AdjustLayout)(_In_ IUnknown *Folder, _COM_Outptr_ IUnknown **Result) override;
    STDMETHOD(GetViewFrame)(_COM_Outptr_ IViewFrame **Frame) override;
    STDMETHOD(RefreshViewFrame)() override;
    void Close();
    void Resize(_In_ const RECT *Bounds);
    BOOL Translate(_Inout_ MSG *Message);
    HRESULT Select(_In_ int Count);
    HRESULT SelectIndex(_In_ int Index);
    HRESULT ReadSelection(_Out_ DETAILS *Details, _In_ BOOL ReadStore);
    int Count();
    HRESULT SelectedFolder(_Out_writes_(MAX_PATH) PWSTR Path);

    STDMETHOD(GetWindow)(_Out_ HWND *Window) override;
    STDMETHOD(ContextSensitiveHelp)(BOOL) override { return E_NOTIMPL; }
    STDMETHOD(InsertMenusSB)(HMENU, LPOLEMENUGROUPWIDTHS) override { return E_NOTIMPL; }
    STDMETHOD(SetMenuSB)(HMENU, HOLEMENU, HWND) override { return E_NOTIMPL; }
    STDMETHOD(RemoveMenusSB)(HMENU) override { return E_NOTIMPL; }
    STDMETHOD(SetStatusTextSB)(LPCWSTR) override { return E_NOTIMPL; }
    STDMETHOD(EnableModelessSB)(BOOL) override { return E_NOTIMPL; }
    STDMETHOD(TranslateAcceleratorSB)(MSG *, WORD) override { return S_FALSE; }
    STDMETHOD(BrowseObject)(PCUIDLIST_RELATIVE, UINT) override { return E_NOTIMPL; }
    STDMETHOD(GetViewStateStream)(DWORD, IStream **) override { return E_NOTIMPL; }
    STDMETHOD(GetControlWindow)(UINT, HWND *) override { return E_NOTIMPL; }
    STDMETHOD(SendControlMsg)(UINT, UINT, WPARAM, LPARAM, LRESULT *) override { return E_NOTIMPL; }
    STDMETHOD(QueryActiveShellView)(_COM_Outptr_ IShellView **View) override;
    STDMETHOD(OnViewWindowActive)(IShellView *) override { return S_OK; }
    STDMETHOD(SetToolbarItems)(LPTBBUTTONSB, UINT, UINT) override { return E_NOTIMPL; }

    STDMETHOD(OnDefaultCommand)(_In_ IShellView *View) override;
    STDMETHOD(OnStateChange)(_In_ IShellView *View, _In_ ULONG Change) override;
    STDMETHOD(IncludeObject)(IShellView *, PCUITEMID_CHILD) override { return S_OK; }
};

BOOL
StartFrameMonitor(
    _In_ HANDLE Log);

void StopFrameMonitor();

void
TestStage(
    _In_z_ PCSTR Action,
    _In_ UINT Cycle = 0,
    _In_ UINT Request = 0);

BOOL
WaitForFrameWork(
    _In_ CBrowser *Browser);

BOOL
TestFrameTasks(
    _In_ CBrowser *Browser);

static const SIZE StressSizes[] = { { 2304, 1280 }, { 1152, 2048 } };

BOOL
TestLargePreviews(
    _In_ CBrowser *Browser);

BOOL
TestPreviewNavigation(
    _In_ CBrowser *Browser,
    _In_ PCWSTR Parent,
    _In_ UINT Cycle);

BOOL
TestFrameShutdown(
    _In_ CBrowser *Browser,
    _In_ UINT Cycle = 0);
