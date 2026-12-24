/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Shell view hosting for the DirectUI test window
 */

#pragma once

class CBrowser :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IShellBrowser,
    public ICommDlgBrowser
{
    HWND m_Parent;
    HWND m_Window;
    CComPtr<IShellView> m_View;
    CComPtr<IFolderView2> m_FolderView;

public:
    CBrowser() : m_Parent(NULL), m_Window(NULL) {}

    BEGIN_COM_MAP(CBrowser)
        COM_INTERFACE_ENTRY_IID(IID_IShellBrowser, IShellBrowser)
        COM_INTERFACE_ENTRY_IID(IID_IOleWindow, IOleWindow)
        COM_INTERFACE_ENTRY_IID(IID_ICommDlgBrowser, ICommDlgBrowser)
    END_COM_MAP()

    HRESULT Open(_In_ HWND Parent, _In_ PCWSTR Path, _In_ const RECT *Bounds);
    void Close();
    void Resize(_In_ const RECT *Bounds);
    BOOL Translate(_Inout_ MSG *Message);
    HRESULT Select(_In_ int Count);
    HRESULT ReadSelection(_Out_ DETAILS *Details);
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
