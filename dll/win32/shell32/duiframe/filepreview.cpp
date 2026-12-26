/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Load file preview handlers and host their child windows
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <urlmon.h>
#include <atlbase.h>
#include <atlcom.h>
#include "tasks.h"
#include "filepreview.h"
#include "textpreview.h"

static void
ShowPreviewStatus(
    _In_ HWND Window,
    _In_ UINT Id)
{
    WCHAR Text[128] = {};
    if (Id)
        LoadStringW(_AtlBaseModule.GetModuleInstance(), Id, Text, _countof(Text));
    SetWindowTextW(Window, Text);
}

static HRESULT
FindPreviewHandler(
    _In_ IShellItem *Item,
    _Out_ CLSID *Class)
{
    CComHeapPtr<WCHAR> Path;
    HRESULT hr = Item->GetDisplayName(SIGDN_FILESYSPATH, &Path);
    if (FAILED(hr) || PathIsNetworkPathW(Path))
        return E_ACCESSDENIED;

    DWORD Attributes = GetFileAttributesW(Path);
    if (Attributes == INVALID_FILE_ATTRIBUTES ||
        (Attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE)))
        return E_ACCESSDENIED;

    CComPtr<IInternetSecurityManager> Security;
    DWORD Zone;
    hr = Security.CoCreateInstance(CLSID_InternetSecurityManager, IID_IInternetSecurityManager,
                                   NULL, CLSCTX_INPROC_SERVER);
    if (FAILED(hr) || FAILED(Security->MapUrlToZone(Path, &Zone, 0)) || Zone != URLZONE_LOCAL_MACHINE)
        return E_ACCESSDENIED;

    CComPtr<IQueryAssociations> Assoc;
    hr = Item->BindToHandler(NULL, BHID_AssociationArray, IID_IQueryAssociations,
                             reinterpret_cast<void **>(&Assoc));
    if (FAILED(hr))
        return hr;

    WCHAR Key[39], Name[40];
    StringFromGUID2(IID_IPreviewHandler, Key, _countof(Key));
    DWORD Length = _countof(Name);
    hr = Assoc->GetString(ASSOCF_NOTRUNCATE, ASSOCSTR_SHELLEXTENSION, Key, Name, &Length);
    if (hr != S_OK || FAILED(CLSIDFromString(Name, Class)))
        return REGDB_E_CLASSNOTREG;

    static const WCHAR Handlers[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\PreviewHandlers";
    StringFromGUID2(*Class, Name, _countof(Name));
    DWORD Size;
    if (RegGetValueW(HKEY_CURRENT_USER, Handlers, Name, RRF_RT_REG_SZ, NULL, NULL, &Size) &&
        RegGetValueW(HKEY_LOCAL_MACHINE, Handlers, Name, RRF_RT_REG_SZ, NULL, NULL, &Size))
        return REGDB_E_CLASSNOTREG;
    return S_OK;
}

HRESULT
InitializeFilePreview(
    _In_ IUnknown *Handler,
    _In_ IShellItem *Item)
{
    CComPtr<IInitializeWithStream> WithStream;
    if (SUCCEEDED(Handler->QueryInterface(IID_IInitializeWithStream, reinterpret_cast<void **>(&WithStream))))
    {
        CComPtr<IStream> Stream;
        if (SUCCEEDED(Item->BindToHandler(NULL, BHID_Stream, IID_IStream, reinterpret_cast<void **>(&Stream))) &&
            SUCCEEDED(WithStream->Initialize(Stream, STGM_READ)))
            return S_OK;
    }

    CComPtr<IInitializeWithItem> WithItem;
    if (SUCCEEDED(Handler->QueryInterface(IID_IInitializeWithItem, reinterpret_cast<void **>(&WithItem))) &&
        SUCCEEDED(WithItem->Initialize(Item, STGM_READ)))
        return S_OK;

    CComPtr<IInitializeWithFile> WithFile;
    HRESULT hr = Handler->QueryInterface(IID_IInitializeWithFile, reinterpret_cast<void **>(&WithFile));
    CComHeapPtr<WCHAR> Path;
    if (SUCCEEDED(hr))
        hr = Item->GetDisplayName(SIGDN_FILESYSPATH, &Path);
    return SUCCEEDED(hr) ? WithFile->Initialize(Path, STGM_READ) : hr;
}

static void
SetPreviewColors(
    _In_ IPreviewHandler *Handler)
{
    CComPtr<IPreviewHandlerVisuals> Visuals;
    if (FAILED(Handler->QueryInterface(IID_IPreviewHandlerVisuals, reinterpret_cast<void **>(&Visuals))))
        return;

    Visuals->SetBackgroundColor(GetSysColor(COLOR_WINDOW));
    Visuals->SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
    NONCLIENTMETRICSW Metrics = {};
    Metrics.cbSize = sizeof(Metrics);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0))
        Visuals->SetFont(&Metrics.lfMessageFont);
}

class CPreviewRequest :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IFrameWorkItem,
    public IPreviewHandlerFrame
{
    LONG m_Ready = -1;
    CComPtr<IGlobalInterfaceTable> m_Table;
    DWORD m_Cookie = 0;
    CComPtr<IPreviewHandler> m_Text;

    HRESULT Prepare()
    {
        CComPtr<IShellItem> Item;
        HRESULT hr = SHCreateItemFromIDList(Pidl, IID_IShellItem, reinterpret_cast<void **>(&Item));
        CLSID Class;
        if (SUCCEEDED(hr))
            hr = FindPreviewHandler(Item, &Class);
        if (FAILED(hr))
            return hr;
        if (InterlockedCompareExchange(&m_Ready, -1, -1) == FALSE)
            return E_ABORT;

        // The built-in reader transfers only buffered text to the frame thread.
        if (Class == CLSID_TextPreviewHandler)
        {
            hr = CTextPreviewHandler::_CreatorClass::CreateInstance(NULL, IID_IPreviewHandler,
                                                                   reinterpret_cast<void **>(&m_Text));
            if (SUCCEEDED(hr))
                hr = InitializeFilePreview(m_Text, Item);
            if (FAILED(hr))
                m_Text.Release();
            return hr;
        }

        CComPtr<IPreviewHandler> Handler;
        hr = Handler.CoCreateInstance(Class, IID_IPreviewHandler, NULL, CLSCTX_LOCAL_SERVER);
        if (SUCCEEDED(hr))
            hr = InitializeFilePreview(Handler, Item);
        if (FAILED(hr))
            return hr;

        hr = m_Table.CoCreateInstance(CLSID_StdGlobalInterfaceTable, IID_IGlobalInterfaceTable,
                                      NULL, CLSCTX_INPROC_SERVER);
        if (SUCCEEDED(hr))
            hr = m_Table->RegisterInterfaceInGlobal(Handler, IID_IPreviewHandler, &m_Cookie);
        if (FAILED(hr))
            Handler->Unload();
        return hr;
    }

public:
    CComHeapPtr<ITEMIDLIST> Pidl;
    HWND Window = NULL;
    CComPtr<IPreviewHandler> Active;

    BEGIN_COM_MAP(CPreviewRequest)
        COM_INTERFACE_ENTRY_IID(IID_IFrameWorkItem, IFrameWorkItem)
        COM_INTERFACE_ENTRY_IID(IID_IPreviewHandlerFrame, IPreviewHandlerFrame)
    END_COM_MAP()

    ~CPreviewRequest()
    {
        if (m_Cookie)
        {
            CComPtr<IPreviewHandler> Handler;
            if (SUCCEEDED(m_Table->GetInterfaceFromGlobal(m_Cookie, IID_IPreviewHandler,
                                                         reinterpret_cast<void **>(&Handler))))
                Handler->Unload();
            m_Table->RevokeInterfaceFromGlobal(m_Cookie);
        }
    }

    STDMETHODIMP DoWork() override
    {
        // Dispatch failures too so the pane can replace its loading message.
        HRESULT hr = Prepare();
        return hr == E_ABORT ? E_ABORT : S_OK;
    }

    STDMETHODIMP
    SetDispatchable(
        _In_ BOOL Dispatchable) override
    {
        InterlockedCompareExchange(&m_Ready, !!Dispatchable, -1);
        return S_OK;
    }

    STDMETHODIMP
    GetDispatchable(
        _Out_ BOOL *Dispatchable) override
    {
        if (!Dispatchable)
            return E_POINTER;
        *Dispatchable = InterlockedCompareExchange(&m_Ready, -1, -1) == TRUE;
        return S_OK;
    }

    STDMETHODIMP Dispatch() override
    {
        CComPtr<IPreviewHandler> Handler;
        Handler.Attach(m_Text.Detach());
        if (m_Cookie)
        {
            m_Table->GetInterfaceFromGlobal(m_Cookie, IID_IPreviewHandler, reinterpret_cast<void **>(&Handler));
            m_Table->RevokeInterfaceFromGlobal(m_Cookie);
            m_Cookie = 0;
        }

        HRESULT hr = E_FAIL;
        RECT Bounds;
        if (Handler && Window && GetClientRect(Window, &Bounds))
        {
            IUnknown_SetSite(Handler, static_cast<IPreviewHandlerFrame *>(this));
            hr = Window ? Handler->SetWindow(Window, &Bounds) : E_ABORT;
            if (SUCCEEDED(hr) && Window)
            {
                SetPreviewColors(Handler);
                hr = Window ? Handler->DoPreview() : E_ABORT;
            }
        }
        if (SUCCEEDED(hr) && Window)
            Active = Handler;
        else if (Handler)
        {
            Handler->Unload();
            IUnknown_SetSite(Handler, NULL);
        }

        if (Window)
            ShowPreviewStatus(Window, Active ? 0 : IDS_PREVIEW_UNAVAILABLE);
        return hr;
    }

    void Disconnect()
    {
        Window = NULL;
        if (Active)
        {
            Active->Unload();
            IUnknown_SetSite(Active, NULL);
            Active.Release();
        }
    }

    STDMETHODIMP
    GetWindowContext(
        _Out_ PREVIEWHANDLERFRAMEINFO *Info) override
    {
        if (!Info)
            return E_POINTER;

        ACCEL Keys[66] = {};
        UINT Count = 0;
        for (WORD Key = 'A'; Key <= 'Z'; ++Key)
            Keys[Count++] = { FVIRTKEY | FALT, Key, 0 };
        for (WORD Key = 'A'; Key <= 'Z'; ++Key)
            Keys[Count++] = { FVIRTKEY | FCONTROL, Key, 0 };
        for (WORD Key = VK_F1; Key <= VK_F12; ++Key)
            Keys[Count++] = { FVIRTKEY, Key, 0 };
        Keys[Count++] = { FVIRTKEY, VK_TAB, 0 };
        Keys[Count++] = { FVIRTKEY | FSHIFT, VK_TAB, 0 };
        Info->haccel = CreateAcceleratorTableW(Keys, Count);
        Info->cAccelEntries = Info->haccel ? Count : 0;
        return Info->haccel ? S_OK : E_FAIL;
    }

    STDMETHODIMP
    TranslateAccelerator(
        _Inout_ MSG *Message) override
    {
        if (!Message)
            return E_POINTER;
        if (!Window || Message->message != WM_KEYDOWN ||
            (Message->wParam != VK_TAB && Message->wParam != VK_F6))
            return S_FALSE;
        SetFocus(GetParent(GetParent(Window)));
        return S_OK;
    }
};

CFilePreview::~CFilePreview()
{
    Clear();
    if (m_Window)
        DestroyWindow(m_Window);
}

void CFilePreview::Clear()
{
    CPreviewRequest *Request = m_Request;
    m_Request = NULL;
    if (Request)
    {
        Request->Disconnect();
        static_cast<IFrameWorkItem *>(Request)->Release();
    }
    if (m_Window)
        ShowPreviewStatus(m_Window, IDS_PREVIEW_SELECT_FILE);
}

void
CFilePreview::SetVisible(
    _In_ HWND Parent,
    _In_ bool Visible)
{
    if (!Visible)
    {
        Clear();
        if (m_Window)
            DestroyWindow(m_Window);
        m_Window = NULL;
    }
    else if (!m_Window)
    {
        m_Window = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", NULL, WS_VISIBLE | WS_CHILD |
                                   WS_CLIPCHILDREN | SS_CENTER | SS_CENTERIMAGE | SS_NOPREFIX,
                                   0, 0, 0, 0, Parent, reinterpret_cast<HMENU>(IDC_FILE_PREVIEW),
                                   _AtlBaseModule.GetModuleInstance(), NULL);
        if (m_Window)
            SendMessageW(m_Window, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), FALSE);
    }
}

void
CFilePreview::Update(
    _In_opt_ IShellView *View,
    _In_ CFrameTasks *Tasks)
{
    Tasks->Cancel(&FilePreviewTaskId);
    Clear();
    if (!m_Window || !View)
        return;

    DWORD Count;
    CComPtr<IFolderView2> Folder;
    CComPtr<IShellItemArray> Items;
    CComPtr<IShellItem> Item;
    if (FAILED(View->QueryInterface(IID_IFolderView2, reinterpret_cast<void **>(&Folder))) ||
        FAILED(Folder->GetSelection(FALSE, &Items)) || !Items ||
        FAILED(Items->GetCount(&Count)) || Count != 1 || FAILED(Items->GetItemAt(0, &Item)))
        return;

    CComObject<CPreviewRequest> *Request;
    if (FAILED(CComObject<CPreviewRequest>::CreateInstance(&Request)))
        return;
    Request->AddRef();
    Request->Window = m_Window;
    m_Request = Request;
    ShowPreviewStatus(m_Window, IDS_PREVIEW_LOADING);
    HRESULT hr = SHGetIDListFromObject(Item, &Request->Pidl);
    if (SUCCEEDED(hr))
        hr = Tasks->StartWorkItem(Request, FilePreviewTaskId, FRAME_WORK_REPLACE);
    if (FAILED(hr))
    {
        Clear();
        ShowPreviewStatus(m_Window, IDS_PREVIEW_UNAVAILABLE);
    }
}

void
CFilePreview::Arrange(
    _In_ const RECT *Bounds)
{
    if (!m_Window)
        return;
    MoveWindow(m_Window, Bounds->left, Bounds->top, Bounds->right - Bounds->left,
               Bounds->bottom - Bounds->top, TRUE);
    RECT Client;
    if (m_Request && m_Request->Active && GetClientRect(m_Window, &Client))
    {
        CComPtr<IPreviewHandler> Handler = m_Request->Active;
        Handler->SetRect(&Client);
    }
}

bool
CFilePreview::OwnsInput(
    _In_ HWND Window) const
{
    return m_Window && (Window == m_Window || IsChild(m_Window, Window));
}

bool
CFilePreview::Translate(
    _Inout_ MSG *Message)
{
    if (!m_Request || !m_Request->Active)
        return false;

    CComPtr<IPreviewHandler> Handler = m_Request->Active;
    if (OwnsInput(Message->hwnd))
        return Handler->TranslateAccelerator(Message) == S_OK;

    return Message->message == WM_KEYDOWN && Message->wParam == VK_F6 && Handler->SetFocus() == S_OK;
}
