/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Host a shell view in a DirectUI folder layout
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include "objects.h"
#include <strsafe.h>
#define DIRECTUI_DELAYLOAD
#include <DirectUI.h>
#include "preview.h"
#include "details.h"
#include "filepreview.h"

class CFrameContent
{
    DirectUI::DUIXmlParser *m_Parser = NULL;
    DirectUI::HWNDElement *m_Root = NULL;
    DirectUI::Element *m_Client = NULL;
    DirectUI::Element *m_Preview = NULL;
    int m_DefaultHeight = 0;
    CDetailsEditor m_Editor;
    DirectUI::Element *m_FileSlot = NULL;
    CFilePreview m_FilePreview;

public:
    ~CFrameContent()
    {
        if (m_Root)
        {
            m_FilePreview.SetVisible(m_Root->GetHWND(), false);
            m_Editor.Clear(m_Root);
            HWND Window = m_Root->GetHWND();
            m_Root->Destroy(false);
            if (IsWindow(Window))
                DestroyWindow(Window);
        }
        if (m_Parser)
            m_Parser->Destroy();
    }

    HRESULT Create(_In_ HWND Parent, _In_ PCWSTR Markup)
    {
        HINSTANCE Instance = _AtlBaseModule.GetModuleInstance();
        HRESULT hr = DirectUI::DUIXmlParser::Create(&m_Parser, NULL, NULL, NULL, NULL);
        if (SUCCEEDED(hr))
            hr = m_Parser->SetXML(Markup, Instance, Instance);
        if (FAILED(hr))
            return hr;

        ULONG Cookie = 0;
        DirectUI::Element *Root = NULL, *Created = NULL;
        hr = DirectUI::HWNDElement::Create(Parent, true, 0, NULL, &Cookie, &Root);
        m_Root = static_cast<DirectUI::HWNDElement *>(Root);
        if (FAILED(hr))
            return hr;

        hr = m_Parser->CreateElement(L"main", Root, NULL, NULL, &Created);
        Root->EndDefer(Cookie);
        if (FAILED(hr))
            return hr;
        if (Created != Root)
            return E_INVALIDARG;

        DirectUI::Element *Container = FindLayoutElement(Root, L"FolderLayoutContainer");
        if (Container)
        {
            hr = m_Parser->CreateElement(L"FolderLayout", Container, NULL, NULL, &Created);
            if (FAILED(hr))
                return hr;
        }
        else
        {
            Container = FindLayoutElement(Root, L"FolderLayoutContainerForce");
            if (!Container)
                return E_INVALIDARG;
        }
        m_FileSlot = FindLayoutElement(Container, L"FilePreview");
        m_Preview = FindLayoutElement(Container, L"PreviewContainer");
        if (m_Preview)
            m_DefaultHeight = m_Preview->GetHeight();
        m_Client = FindLayoutElement(Container, L"clientviewhost");
        return m_Client ? S_OK : E_INVALIDARG;
    }

    void
    SetPaneVisibility(
        _Inout_ FramePane &Details,
        _Inout_ FramePane &Preview)
    {
        if (m_FileSlot)
        {
            m_FileSlot->SetLayoutPos(Preview.Visible ? ROSUI_LP_RIGHT : ROSUI_LP_NONE);
            m_FileSlot->SetVisible(Preview.Visible);
            m_FilePreview.SetVisible(m_Root->GetHWND(), Preview.Visible);
        }
        else
            Preview.Visible = Preview.Enabled = false;

        if (m_Preview)
        {
            m_Preview->SetLayoutPos(Details.Visible ? ROSUI_LP_BOTTOM : ROSUI_LP_NONE);
            m_Preview->SetVisible(Details.Visible);
        }
        else
            Details.Visible = Details.Enabled = false;
    }

    void
    UpdateSelection(
        _In_opt_ IShellView *View,
        _In_ CFrameTasks *Tasks)
    {
        m_FilePreview.Update(View, Tasks);
        Tasks->Cancel(&PreviewTaskId);
        if (!m_Preview || !m_Preview->GetVisible())
        {
            m_Editor.Clear(m_Root);
            return;
        }
        UpdateFolderPreview(m_Preview, View, m_Root->GetHWND(), Tasks, &m_Editor);
        InvalidateRect(m_Root->GetHWND(), NULL, FALSE);
    }

    void ClearSelection()
    {
        m_FilePreview.Clear();
        m_Editor.Clear(m_Root);
    }

    HRESULT
    Translate(
        _Inout_ MSG *Message)
    {
        if (m_Editor.Translate(Message) || m_FilePreview.Translate(Message))
            return S_OK;
        // Pane controls handle their own editing keys, including Delete.
        return IsChild(m_Root->GetHWND(), Message->hwnd) ? S_FALSE : E_NOTIMPL;
    }

    void
    Arrange(
        _Inout_ RECT *Bounds,
        _In_ const FramePane &Details,
        _In_ const FramePane &Preview)
    {
        m_Root->SetWidth(Bounds->right);
        m_Root->SetHeight(Bounds->bottom);
        m_Root->SetVisible(true);
        if (Preview.Visible)
            m_FileSlot->SetWidth(Preview.Extent(Bounds->right, Bounds->right / 3));
        if (Details.Visible)
            m_Preview->SetHeight(Details.Extent(Bounds->bottom, m_DefaultHeight));
        m_Root->PerformLayout(Bounds->right, Bounds->bottom);
        RECT Pane;
        if (m_FileSlot && m_FileSlot->GetVisible() && SUCCEEDED(m_FileSlot->GetRootRelativeBounds(&Pane)))
        {
            if (Pane.right - Pane.left > 4)
                Pane.left += 4;
            m_FilePreview.Arrange(&Pane);
        }
        m_Editor.Arrange(m_Root);
        m_Client->GetRootRelativeBounds(Bounds);
    }
};

HRESULT
CFolderFrame::ResolveLayout(
    _In_ IFrameLayoutDefinition *Layout,
    _COM_Outptr_ IUnknown **Result)
{
    *Result = NULL;
    CComPtr<IUnknown> Folder;
    HRESULT hr = Layout->GetLayoutDefinition(&Folder);
    if (FAILED(hr))
        return hr;
    if (!Folder)
        return E_FAIL;

    CComPtr<ILayoutModifier> Modifier;
    hr = E_NOINTERFACE;
    if (m_Host)
        hr = IUnknown_QueryService(m_Host, IID_ILayoutModifier, IID_ILayoutModifier,
                                   reinterpret_cast<void **>(&Modifier));
    if (FAILED(hr))
    {
        hr = CBrowserLayout::_CreatorClass::CreateInstance(NULL, IID_ILayoutModifier,
                                                           reinterpret_cast<void **>(&Modifier));
        if (FAILED(hr))
            return hr;
    }

    CComPtr<ICommonLayoutModifier> Common;
    if (SUCCEEDED(Modifier->QueryInterface(IID_ICommonLayoutModifier, reinterpret_cast<void **>(&Common))))
        Common->ChooseBrowserLayout(BROWSERLAYOUTTYPE_NORMAL);
    return Modifier->AdjustLayout(Folder, Result);
}

STDMETHODIMP
CFolderFrame::IsLayoutSupported(
    _In_ IFrameLayoutDefinition *Layout)
{
    if (!Layout)
        return E_INVALIDARG;

    CComPtr<IUnknown> Data;
    return ResolveLayout(Layout, &Data);
}

void CFolderFrame::ClearLayout()
{
    if (m_Tasks)
    {
        m_Tasks->Cancel(&PreviewTaskId);
        m_Tasks->Cancel(&FilePreviewTaskId);
    }
    CFrameContent *Content = m_Content;
    m_Content = NULL;
    m_Type = LAYOUTTYPE_LEGACYSHELLVIEW;
    m_Details.Visible = m_Details.Enabled = false;
    m_Preview.Visible = m_Preview.Enabled = false;
    delete Content;
    m_Markup.Free();
}

HRESULT
CFolderFrame::ApplyLayout(
    _In_ IFrameLayoutDefinition *Layout)
{
    int Type;
    CComHeapPtr<WCHAR> Markup;
    CComPtr<IUnknown> Data;
    HRESULT hr = ResolveLayout(Layout, &Data);
    if (SUCCEEDED(hr))
        hr = ReadLayoutStream(Data, &Type, &Markup);
    if (FAILED(hr))
        return hr;

    bool Keep = m_Content && (m_Mode & VFM_SUPPRESSTEMPLATECHANGES);
    if (!Keep && (!m_Content || lstrcmpW(m_Markup, Markup)))
    {
        CFrameContent *Content = new CFrameContent();
        if (!Content)
            return E_OUTOFMEMORY;
        hr = Content->Create(m_Window, Markup);
        if (FAILED(hr))
        {
            m_Details.Visible = m_Details.Enabled = false;
    m_Preview.Visible = m_Preview.Enabled = false;
    delete Content;
            return hr;
        }
        ClearLayout();
        m_Content = Content;
        m_Markup.Attach(Markup.Detach());
    }
    if (!Keep)
        m_Type = Type;

    UpdatePanes();
    if (m_Pending && m_View)
        hr = UIActivateVF(m_Activation, 0);
    return hr;
}

STDMETHODIMP
CFolderFrame::SetLayoutDefinition(
    _In_opt_ IFrameLayoutDefinition *Layout)
{
    if (!m_Window || m_Changing)
        return E_FAIL;

    m_Changing = true;
    HRESULT hr = S_OK;
    if (Layout)
        hr = ApplyLayout(Layout);
    else
    {
        ClearLayout();
        Resize();
    }
    m_Changing = false;
    return hr;
}

void CFolderFrame::UpdatePanes()
{
    CComPtr<IExplorerPaneVisibility> Policy;
    IUnknown_QueryService(m_Host, SID_ExplorerPaneVisibility, IID_IExplorerPaneVisibility,
                          reinterpret_cast<void **>(&Policy));

    EXPLORERPANESTATE Details = EPS_DONTCARE, Preview = EPS_DONTCARE;
    if (Policy)
    {
        EXPLORERPANE Pane = EP_DetailsPane;
        Policy->GetPaneState(&Pane, &Details);
        Pane = EP_PreviewPane;
        Policy->GetPaneState(&Pane, &Preview);
    }
    m_Details.Resolve(Details, m_Type == LAYOUTTYPE_DOCUMENTS || m_Type == LAYOUTTYPE_PHOTO);
    m_Preview.Resolve(Preview, false);
    m_Content->SetPaneVisibility(m_Details, m_Preview);
    Resize();
    m_Content->UpdateSelection(m_View, m_Tasks);
}

void CFolderFrame::Resize()
{
    RECT Bounds;
    if (!GetClientRect(m_Window, &Bounds))
        return;
    if (m_Content)
        m_Content->Arrange(&Bounds, m_Details, m_Preview);
    PositionGrip(m_Details, Bounds);
    PositionGrip(m_Preview, Bounds);
    if (m_ViewWindow && GetParent(m_ViewWindow) == m_Window)
    {
        SetWindowPos(m_ViewWindow, HWND_TOP, Bounds.left, Bounds.top, Bounds.right - Bounds.left,
                     Bounds.bottom - Bounds.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
}

LRESULT
CALLBACK
CFolderFrame::WindowProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    CFolderFrame *Frame = reinterpret_cast<CFolderFrame *>(GetWindowLongPtrW(Window, GWLP_USERDATA));
    if (Message == WM_NCCREATE)
    {
        CREATESTRUCTW *Create = reinterpret_cast<CREATESTRUCTW *>(LParam);
        Frame = static_cast<CFolderFrame *>(Create->lpCreateParams);
        Frame->m_Window = Window;
        SetWindowLongPtrW(Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(Frame));
    }
    if (Frame)
    {
        switch (Message)
        {
            case WM_SIZE:
                Frame->Resize();
                return 0;
            case WM_SETFOCUS:
                if (Frame->m_ViewWindow)
                    SetFocus(Frame->m_ViewWindow);
                return 0;
            case CFrameTasks::WM_DISPATCH_WORK:
            {
                CComPtr<IFrameTaskManager> Tasks = Frame->m_Tasks.p;
                if (Tasks)
                    Tasks->DispatchCompletedWorkItems();
                return 0;
            }
            case WM_DESTROY:
                if (Frame->m_Tasks)
                {
                    Frame->m_Tasks->Disconnect();
                    Frame->m_Tasks.Release();
                }
                Frame->DetachView();
                Frame->ClearLayout();
                break;
            case WM_NCDESTROY:
                SetWindowLongPtrW(Window, GWLP_USERDATA, 0);
                Frame->m_Details.Grip = Frame->m_Preview.Grip = NULL;
                Frame->m_Window = NULL;
                break;
        }
    }
    return DefWindowProcW(Window, Message, WParam, LParam);
}

STDMETHODIMP
CFolderFrame::CreateFrameWindow(
    _In_ IViewFrameHost *Host,
    _In_ const RECT *Bounds,
    _Out_ HWND *Window)
{
    if (!Window)
        return E_POINTER;
    *Window = NULL;
    if (!Host || !Bounds)
        return E_INVALIDARG;
    if (m_Host)
        return E_UNEXPECTED;

    HWND Parent = NULL;
    HRESULT hr = Host->GetWindow(&Parent);
    if (FAILED(hr))
        return hr;
    if (!IsWindow(Parent))
        return E_INVALIDARG;

    WNDCLASSW Class = {};
    Class.hInstance = _AtlBaseModule.GetModuleInstance();
    Class.lpfnWndProc = WindowProc;
    Class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    Class.lpszClassName = L"DUIViewWndClassName";
    if (!RegisterClassW(&Class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return HRESULT_FROM_WIN32(GetLastError());

    hr = InitProcessPriv(ROSUI_VERSION_WIN7, NULL, TRUE, false);
    if (FAILED(hr))
        return hr;
    hr = InitThread(2);
    if (FAILED(hr))
    {
        UnInitProcessPriv(NULL);
        return hr;
    }

    m_Host = Host;
    LoadPanes();
    *Window = CreateWindowExW(WS_EX_CONTROLPARENT, Class.lpszClassName, NULL,
                              WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                              Bounds->left, Bounds->top, Bounds->right - Bounds->left,
                              Bounds->bottom - Bounds->top, Parent, NULL, Class.hInstance, this);
    if (*Window)
    {
        CComObject<CFrameTasks> *Tasks;
        hr = CComObject<CFrameTasks>::CreateInstance(&Tasks);
        if (SUCCEEDED(hr))
        {
            m_Tasks = Tasks;
            hr = Tasks->Initialize(*Window, Host);
            if (SUCCEEDED(hr))
                return S_OK;
        }
        *Window = NULL;
    }
    else
        hr = HRESULT_FROM_WIN32(GetLastError());
    DestroyFrameWindow();
    return FAILED(hr) ? hr : E_FAIL;
}

STDMETHODIMP
CFolderFrame::QueryObject(
    _In_ REFGUID ObjectId,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!Object)
        return E_POINTER;
    *Object = NULL;
    if (!IsEqualGUID(ObjectId, OID_FrameTaskManager) || !m_Tasks)
        return E_NOINTERFACE;

    return m_Tasks->QueryInterface(Iid, Object);
}

STDMETHODIMP CFolderFrame::DestroyFrameWindow()
{
    if (m_Window && !DestroyWindow(m_Window))
        return HRESULT_FROM_WIN32(GetLastError());

    if (m_Host)
    {
        UnInitThread();
        UnInitProcessPriv(NULL);
        m_Settings.Release();
        m_Host.Release();
    }
    return S_OK;
}

void CFolderFrame::FinalRelease()
{
    DestroyFrameWindow();
}

void CFolderFrame::DetachView()
{
    HWND Window = m_ViewWindow;
    m_ViewWindow = NULL;
    m_Pending = false;
    if (Window && GetParent(Window) == m_Window)
    {
        ShowWindow(Window, SW_HIDE);
        SetParent(Window, m_ViewParent);
    }
    m_ViewParent = NULL;
    m_Site.Release();
    m_View.Release();
}

STDMETHODIMP
CFolderFrame::SetShellView(
    _In_opt_ IShellView *View,
    _In_opt_ HWND Window,
    _In_opt_ IUnknown *Site,
    _In_ DWORD Flags)
{
    if (!m_Window)
        return E_UNEXPECTED;
    if (!View && !Window)
    {
        DetachView();
        OnSelectionChanged(SELECTIONTYPE_NOTIFICATION);
        return S_OK;
    }
    if (!View || !IsWindow(Window) || Window == m_Window || IsChild(Window, m_Window) ||
        !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_CHILD))
        return E_INVALIDARG;

    if (Window != m_ViewWindow)
    {
        HWND Parent = SetParent(Window, m_Window);
        if (!Parent)
            return E_FAIL;
        DetachView();
        m_ViewParent = Parent == m_Window ? GetParent(m_Window) : Parent;
        m_ViewWindow = Window;
    }
    if (Flags & SVF_SKIPLAYOUTUPDATE)
    {
        m_Tasks->Cancel(&PreviewTaskId);
        m_Tasks->Cancel(&FilePreviewTaskId);
        if (m_Content)
            m_Content->ClearSelection();
    }
    m_View = View;
    m_Site = Site;
    if (!(Flags & SVF_SKIPLAYOUTUPDATE))
    {
        Resize();
        OnSelectionChanged(SELECTIONTYPE_NOTIFICATION);
    }
    return S_OK;
}

STDMETHODIMP
CFolderFrame::UIActivateVF(
    _In_ UINT State,
    _In_ int Reason)
{
    if (!m_View)
        return E_FAIL;
    m_Activation = State;
    m_Pending = !m_Content;
    return m_Pending ? S_OK : m_View->UIActivate(State);
}

STDMETHODIMP
CFolderFrame::TranslateAcceleratorVF(
    _Inout_ MSG *Message)
{
    if (!Message)
        return E_POINTER;
    if (m_Content)
    {
        HRESULT hr = m_Content->Translate(Message);
        if (hr != E_NOTIMPL)
            return hr;
    }
    return m_View ? m_View->TranslateAccelerator(Message) : S_FALSE;
}

STDMETHODIMP
CFolderFrame::TranslateAcceleratorGlobalVF(
    _Inout_ MSG *Message)
{
    if (!Message)
        return E_POINTER;
    if (m_Window && Message->message == WM_SYSCHAR && IsDialogMessageW(m_Window, Message))
        return S_OK;
    return S_FALSE;
}

STDMETHODIMP
CFolderFrame::SetMode(
    _In_ int Mode)
{
    m_Mode = Mode;
    return S_OK;
}

STDMETHODIMP
CFolderFrame::OnSelectionChanged(
    _In_ int Type)
{
    if (m_Content && m_Tasks && !m_Changing)
        m_Content->UpdateSelection(m_View, m_Tasks);
    return S_OK;
}

STDMETHODIMP
CFolderFrame::GetLayoutType(
    _Out_ int *Type)
{
    if (!Type)
        return E_POINTER;
    *Type = m_Type;
    return m_Content ? S_OK : E_FAIL;
}

STDMETHODIMP
CFolderFrame::GetShellView(
    _COM_Outptr_ IShellView **View)
{
    if (!View)
        return E_POINTER;
    *View = m_View;
    if (!*View)
        return E_FAIL;
    (*View)->AddRef();
    return S_OK;
}

STDMETHODIMP
CFolderFrame::GetPersistStream(
    _In_ int Scope,
    _In_ PCWSTR Module,
    _In_opt_ PCWSTR Name,
    _In_ DWORD Mode,
    _COM_Outptr_ IStream **Stream)
{
    if (!Stream)
        return E_POINTER;
    *Stream = NULL;
    if (!Module)
        return E_INVALIDARG;

    static const WCHAR Base[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Modules";
    WCHAR Key[MAX_PATH];
    HRESULT hr;
    if (Scope == 1)
        hr = StringCchPrintfW(Key, _countof(Key), L"%s\\PerExplorerSettings\\%d\\%s", Base, m_Type, Module);
    else if (Scope == 2)
        hr = StringCchPrintfW(Key, _countof(Key), L"%s\\GlobalSettings\\%s", Base, Module);
    else
        return E_FAIL;
    if (FAILED(hr))
        return hr;

    *Stream = SHOpenRegStream2W(HKEY_CURRENT_USER, Key, Name, Mode);
    return *Stream ? S_OK : E_FAIL;
}

STDMETHODIMP
CFolderFrame::SetSite(
    _In_opt_ IUnknown *Site)
{
    m_Site = Site;
    return S_OK;
}

STDMETHODIMP
CFolderFrame::GetSite(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!Object)
        return E_POINTER;
    *Object = NULL;
    return m_Site ? m_Site->QueryInterface(Iid, Object) : E_FAIL;
}
