/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Exported entry points for ReactUI classes that are mostly stubs
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "RosuiSideTable.h"
#include "RosuiNavigate.h"
#include <strsafe.h>

/* Property flags shared by the RichText properties defined below */
static const int s_RichTextPropertyFlags = 0x26;

/* Active property values given to new elements */
static const UINT s_ActiveMouse = 0x1;
static const UINT s_ActiveMouseKeyboard = 0x3;

/* Element::Initialize flag: the element lays out its own children */
static const UINT s_CreateSelfLayout = 0x2;

/* Debug look of an UnknownElement made with explicit active flags */
static const COLORREF s_UnknownElementFill = 0x800000FF;

namespace DirectUI
{

Element*
WINAPI
DuiNavigate::Navigate(
    _In_ Element* From,
    _In_opt_ DynamicArray<Element*, 0>* Candidates,
    _In_ int Direction)
{
    return NULL;
}

DuiNavigate&
DuiNavigate::operator=(
    _In_ const DuiNavigate& Other)
{
    return *this;
}

Expandable::Expandable(
    _In_ const Expandable& Other)
{
}

Expandable::Expandable()
{
}

Expandable::~Expandable()
{
}

Expandable&
Expandable::operator=(
    _In_ const Expandable& Other)
{
    return *this;
}

HRESULT
WINAPI
Expandable::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

const PropertyInfo*
WINAPI
Expandable::ExpandedProp()
{
    return NULL;
}

IClassInfo*
WINAPI
Expandable::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Expandable::Register()
{
    return S_OK;
}

void
WINAPI
Expandable::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

bool
Expandable::GetExpanded()
{
    return false;
}

HRESULT
Expandable::SetExpanded(
    _In_ bool Expanded)
{
    return S_OK;
}

IClassInfo*
Expandable::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo* Expandable::s_pClassInfo;

ExpandCollapseProvider::ExpandCollapseProvider()
{
}

ExpandCollapseProvider::~ExpandCollapseProvider()
{
}

ProviderProxyCall
ExpandCollapseProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
ExpandCollapseProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    *Object = NULL;
    return E_NOTIMPL;
}

ULONG
STDMETHODCALLTYPE
ExpandCollapseProvider::AddRef()
{
    return 0;
}

ULONG
STDMETHODCALLTYPE
ExpandCollapseProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
ExpandCollapseProvider::Expand()
{
    return E_NOTIMPL;
}

HRESULT
STDMETHODCALLTYPE
ExpandCollapseProvider::Collapse()
{
    return E_NOTIMPL;
}

HRESULT
STDMETHODCALLTYPE
ExpandCollapseProvider::get_ExpandCollapseState(
    _Out_ ExpandCollapseState* State)
{
    return E_NOTIMPL;
}

ExpandCollapseProxy::ExpandCollapseProxy(
    _In_ const ExpandCollapseProxy& Other)
{
}

ExpandCollapseProxy::ExpandCollapseProxy()
{
}

ExpandCollapseProxy&
ExpandCollapseProxy::operator=(
    _In_ const ExpandCollapseProxy& Other)
{
    return *this;
}

ExpandCollapseProxy*
WINAPI
ExpandCollapseProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

HRESULT
ExpandCollapseProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

bool
WINAPI
ExpandCollapseProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

void
ExpandCollapseProxy::Init(
    _In_ Element* Target)
{
}

Expando::Expando(
    _In_ const Expando& Other)
{
}

Expando::Expando()
{
}

Expando::~Expando()
{
}

Expando&
Expando::operator=(
    _In_ const Expando& Other)
{
    return *this;
}

HRESULT
WINAPI
Expando::Register()
{
    return S_OK;
}

void
WINAPI
Expando::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
Expando::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Expando>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Expando::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
Expando::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* Not expanding yet; the zeroed allocation already says so */
    return Element::Initialize(0, Parent, DeferCookie);
}

HRESULT
Expando::Add(
    _In_reads_(Count) Element** Elements,
    _In_ UINT Count)
{
    return S_OK;
}

IClassInfo*
Expando::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Expando::OnEvent(
    _In_ Event* EventData)
{
}

void
Expando::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

ATOM
WINAPI
Expando::Arrow()
{
    return 0;
}

ATOM
WINAPI
Expando::Clipper()
{
    return 0;
}

void
Expando::UpdateChildren(
    _In_ Value* NewValue)
{
}

ATOM Expando::_atmArrow;
ATOM Expando::_atmClipper;
IClassInfo* Expando::s_pClassInfo;

ExpandoButtonGlyph::ExpandoButtonGlyph(
    _In_ const ExpandoButtonGlyph& Other)
{
}

ExpandoButtonGlyph::ExpandoButtonGlyph()
{
}

ExpandoButtonGlyph::~ExpandoButtonGlyph()
{
}

ExpandoButtonGlyph&
ExpandoButtonGlyph::operator=(
    _In_ const ExpandoButtonGlyph& Other)
{
    return *this;
}

HRESULT
WINAPI
ExpandoButtonGlyph::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<ExpandoButtonGlyph, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
ExpandoButtonGlyph::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
ExpandoButtonGlyph::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
ExpandoButtonGlyph::Register()
{
    return S_OK;
}

void
WINAPI
ExpandoButtonGlyph::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
ExpandoButtonGlyph::Initialize(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Button::Initialize(ActiveFlags, Parent, DeferCookie);
}

IClassInfo*
ExpandoButtonGlyph::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
ExpandoButtonGlyph::OnLostDialogFocus(
    _In_opt_ IDialogElement* DialogElement)
{
    return false;
}

bool
ExpandoButtonGlyph::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* DialogElement)
{
    return false;
}

IClassInfo* ExpandoButtonGlyph::s_pClassInfo;

FontCheckOut::FontCheckOut(
    _In_ Element* Source,
    _In_ HDC DeviceContext)
{
}

FontCheckOut::~FontCheckOut()
{
}

FontCheckOut&
FontCheckOut::operator=(
    _In_ const FontCheckOut& Other)
{
    return *this;
}

GridProvider::GridProvider()
{
}

GridProvider::~GridProvider()
{
}

ULONG
STDMETHODCALLTYPE
GridProvider::AddRef()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
GridProvider::GetItem(
    _In_ int Row,
    _In_ int Column,
    _Outptr_result_maybenull_ IRawElementProviderSimple** Item)
{
    return S_OK;
}

ProviderProxyCall
GridProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
GridProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
GridProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
GridProvider::get_ColumnCount(
    _Out_ int* ColumnCount)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
GridProvider::get_RowCount(
    _Out_ int* RowCount)
{
    return S_OK;
}

GridProxy::GridProxy(
    _In_ const GridProxy& Other)
{
}

GridProxy::GridProxy()
{
}

GridProxy&
GridProxy::operator=(
    _In_ const GridProxy& Other)
{
    return *this;
}

GridProxy*
WINAPI
GridProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
GridProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
GridProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
GridProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
GridProxy::GetColumnCount(
    _Out_ int* ColumnCount)
{
    return S_OK;
}

HRESULT
GridProxy::GetItem(
    _In_ UINT Row,
    _In_ UINT Column,
    _Outptr_result_maybenull_ IRawElementProviderSimple** Item)
{
    return S_OK;
}

HRESULT
GridProxy::GetRowCount(
    _Out_ int* RowCount)
{
    return S_OK;
}

GridItemProvider::GridItemProvider()
{
}

GridItemProvider::~GridItemProvider()
{
}

ULONG
STDMETHODCALLTYPE
GridItemProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
GridItemProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
GridItemProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
GridItemProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
GridItemProvider::get_Column(
    _Out_ int* Column)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
GridItemProvider::get_ColumnSpan(
    _Out_ int* ColumnSpan)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
GridItemProvider::get_ContainingGrid(
    _Outptr_result_maybenull_ IRawElementProviderSimple** Grid)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
GridItemProvider::get_Row(
    _Out_ int* Row)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
GridItemProvider::get_RowSpan(
    _Out_ int* RowSpan)
{
    return S_OK;
}

GridItemProxy::GridItemProxy(
    _In_ const GridItemProxy& Other)
{
}

GridItemProxy::GridItemProxy()
{
}

GridItemProxy&
GridItemProxy::operator=(
    _In_ const GridItemProxy& Other)
{
    return *this;
}

GridItemProxy*
WINAPI
GridItemProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
GridItemProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
GridItemProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
GridItemProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
GridItemProxy::GetColumn(
    _Out_ int* Column)
{
    return S_OK;
}

HRESULT
GridItemProxy::GetContainingGrid(
    _Outptr_result_maybenull_ IRawElementProviderSimple** Grid)
{
    return S_OK;
}

HRESULT
GridItemProxy::GetRow(
    _Out_ int* Row)
{
    return S_OK;
}

/* Window class every XHost window is made from */
static const WCHAR s_XHostClassName[] = L"XBabyHost";
static const int s_XHostWindowExtra = 30;

/* DirectUI's code for a host window that could not be made */
static const HRESULT s_XHostWindowFailed = (HRESULT)0x800403E9;

struct RosuiXHostState
{
    HWND Window;
    Element* Hosted;
};

static
RosuiSideTable<XHost, RosuiXHostState>&
RosuiGetXHostStates()
{
    static RosuiSideTable<XHost, RosuiXHostState> s_Table;
    return s_Table;
}

XHost::XHost()
{
}

XHost::~XHost()
{
    RosuiGetXHostStates().Forget(this);
}

XHost&
XHost::operator=(
    _In_ const XHost& Other)
{
    return *this;
}

HRESULT
WINAPI
XHost::Create(
    _In_ IXElementCP* ElementCP,
    _Outptr_ XHost** Result)
{
    XHost* NewHost = HNew<XHost>();
    HRESULT hr;

    if (!NewHost)
    {
        *Result = NULL;
        return E_OUTOFMEMORY;
    }

    hr = NewHost->Initialize(ElementCP);
    if (FAILED(hr))
    {
        HDelete(NewHost);
        NewHost = NULL;
    }

    *Result = NewHost;
    return hr;
}

void
XHost::Destroy()
{
    HDelete(this);
}

void
XHost::DestroyWindow()
{
    PostMessageW(GetHWND(), NativeHWNDHost::AsyncDestroyMsg(), 0, 0);
}

Element*
XHost::GetElement()
{
    RosuiXHostState* State = RosuiGetXHostStates().Find(this);

    return State ? State->Hosted : NULL;
}

HWND
XHost::GetHWND()
{
    RosuiXHostState* State = RosuiGetXHostStates().Find(this);

    return State ? State->Window : NULL;
}

void
XHost::HideWindow()
{
    ::ShowWindow(GetHWND(), SW_HIDE);
}

void
XHost::Host(
    _In_ Element* Content)
{
    RosuiXHostState* State = RosuiGetXHostStates().Get(this);
    DWORD Cookie;
    RECT Client;

    State->Hosted = Content;

    /* Mirror the window for right to left content, without passing it on to children */
    if (Content->IsRTL())
    {
        LONG ExStyle = GetWindowLongW(State->Window, GWL_EXSTYLE);
        SetWindowLongW(State->Window, GWL_EXSTYLE, ExStyle | WS_EX_LAYOUTRTL | WS_EX_NOINHERITLAYOUT);
    }

    GetClientRect(State->Window, &Client);
    Content->StartDefer(&Cookie);
    Content->SetWidth(Client.right - Client.left);
    Content->SetHeight(Client.bottom - Client.top);
    Content->EndDefer(Cookie);
}

HRESULT
XHost::Initialize(
    _In_ IXElementCP* ElementCP)
{
    RosuiXHostState* State;
    HINSTANCE Instance;
    WNDCLASSEXW ClassInfo;

    if (!ElementCP)
        return E_POINTER;

    State = RosuiGetXHostStates().Get(this);
    State->Hosted = NULL;
    State->Window = NULL;

    Instance = GetModuleHandleW(NULL);
    ClassInfo.cbSize = sizeof(ClassInfo);
    if (!GetClassInfoExW(Instance, s_XHostClassName, &ClassInfo))
    {
        ZeroMemory(&ClassInfo, sizeof(ClassInfo));
        ClassInfo.cbSize = sizeof(ClassInfo);
        ClassInfo.hInstance = Instance;
        ClassInfo.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        ClassInfo.hbrBackground = (HBRUSH)GetStockObject(HOLLOW_BRUSH);
        ClassInfo.lpszClassName = s_XHostClassName;
        ClassInfo.lpfnWndProc = DefWindowProcW;
        ClassInfo.cbWndExtra = s_XHostWindowExtra;
        if (!RegisterClassExW(&ClassInfo))
            return s_XHostWindowFailed;
    }

    State->Window = CreateWindowExW(0,
                                    s_XHostClassName,
                                    NULL,
                                    WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                                    CW_USEDEFAULT,
                                    CW_USEDEFAULT,
                                    CW_USEDEFAULT,
                                    CW_USEDEFAULT,
                                    ElementCP->GetNotificationSinkHWND(),
                                    NULL,
                                    Instance,
                                    NULL);
    if (!State->Window)
        return s_XHostWindowFailed;

    /* The window owns this host from here on, see WM_DESTROY */
    SetWindowLongPtrW(State->Window, GWLP_WNDPROC, (LONG_PTR)WndProc);
    SetWindowLongPtrW(State->Window, GWLP_USERDATA, (LONG_PTR)this);
    return S_OK;
}

void
XHost::ShowWindow(
    _In_ int ShowCommand)
{
    ::ShowWindow(GetHWND(), ShowCommand);
}

LRESULT
WINAPI
XHost::WndProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    XHost* Host = (XHost*)GetWindowLongPtrW(Window, GWLP_USERDATA);
    Element* Hosted = Host ? Host->GetElement() : NULL;
    DWORD Cookie;

    if (Message == WM_DESTROY && Host)
    {
        SetWindowLongPtrW(Window, GWLP_USERDATA, 0);
        HDelete(Host);
    }
    else if (Message == WM_SIZE && Hosted && !(GetWindowLongW(Window, GWL_STYLE) & WS_MINIMIZE))
    {
        /* The hosted content follows the client size */
        Hosted->StartDefer(&Cookie);
        Hosted->SetWidth(LOWORD(LParam));
        Hosted->SetHeight(HIWORD(LParam));
        Hosted->EndDefer(Cookie);
    }
    else if (Message == WM_SETFOCUS && Hosted && Hosted->GetClassInfoW() &&
             Hosted->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr()))
    {
        HWNDElement* Root = static_cast<HWNDElement*>(Hosted);

        /* Hand focus on to the hosted root window when it takes it */
        if (Root->GetHWND() && Root->CanSetFocus())
            ::SetFocus(Root->GetHWND());
    }

    return DefWindowProcW(Window, Message, WParam, LParam);
}

HWNDElementProvider::HWNDElementProvider()
{
}

HWNDElementProvider::~HWNDElementProvider()
{
}

HRESULT
WINAPI
HWNDElementProvider::Create(
    _In_ HWNDElement* HostElement,
    _In_ InvokeHelper* Helper,
    _Outptr_ HWNDElementProvider** Result)
{
    HWNDElementProvider* Provider;
    HRESULT hr;

    *Result = NULL;

    Provider = AccHNew<HWNDElementProvider>();
    if (!Provider)
        return E_OUTOFMEMORY;

    hr = Provider->Init(HostElement, Helper);
    if (FAILED(hr))
    {
        AccHDelete(Provider);
        return hr;
    }

    *Result = Provider;
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
HWNDElementProvider::AddRef()
{
    return ElementProvider::AddRef();
}

HRESULT
STDMETHODCALLTYPE
HWNDElementProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    if (Object && IsEqualIID(InterfaceId, IID_IRawElementProviderFragmentRoot))
    {
        *Object = static_cast<IRawElementProviderFragmentRoot*>(this);
        AddRef();
        return S_OK;
    }

    return ElementProvider::QueryInterface(InterfaceId, Object);
}

ULONG
STDMETHODCALLTYPE
HWNDElementProvider::Release()
{
    return ElementProvider::Release();
}

ProviderProxyCall
HWNDElementProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
HWNDElementProvider::ElementProviderFromPoint(
    _In_ double X,
    _In_ double Y,
    _Outptr_result_maybenull_ IRawElementProviderFragment** Result)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
HWNDElementProvider::GetFocus(
    _Outptr_result_maybenull_ IRawElementProviderFragment** Result)
{
    return S_OK;
}

HRESULT
HWNDElementProvider::Init(
    _In_ HWNDElement* HostElement,
    _In_ InvokeHelper* Helper)
{
    return ElementProvider::Init(HostElement, Helper);
}

HWNDElementProxy::HWNDElementProxy(
    _In_ const HWNDElementProxy& Other)
    : ElementProxy(Other)
{
}

HWNDElementProxy::HWNDElementProxy()
{
}

HWNDElementProxy&
HWNDElementProxy::operator=(
    _In_ const HWNDElementProxy& Other)
{
    return *this;
}

HWNDElementProxy*
WINAPI
HWNDElementProxy::Create(
    _In_ HWNDElement* HostElement)
{
    return NULL;
}

HRESULT
HWNDElementProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
HWNDElementProxy::Init(
    _In_ HWNDElement* HostElement)
{
    ElementProxy::Init(HostElement);
}

HRESULT
HWNDElementProxy::ElementFromPoint(
    _In_ double X,
    _In_ double Y,
    _Outptr_result_maybenull_ IRawElementProviderFragment** Result)
{
    return S_OK;
}

HRESULT
HWNDElementProxy::GetFocus(
    _Outptr_result_maybenull_ IRawElementProviderFragment** Result)
{
    return S_OK;
}

Proxy::Proxy(
    _In_ const Proxy& Other)
{
}

Proxy::Proxy()
{
}

Proxy::~Proxy()
{
}

Proxy&
Proxy::operator=(
    _In_ const Proxy& Other)
{
    return *this;
}

HRESULT
WINAPI
Proxy::SyncCallback(
    _In_ HGADGET Gadget,
    _In_opt_ void* Context,
    _In_ EventMsg* Message)
{
    return S_OK;
}

void
Proxy::Invoke(
    _In_ UINT Type,
    _In_opt_ void* Data)
{
}

void
Proxy::OnInvoke(
    _In_ UINT Type,
    _In_opt_ void* Data)
{
}

ProviderProxy::ProviderProxy(
    _In_ const ProviderProxy& Other)
    : _pe(Other._pe)
{
}

ProviderProxy&
ProviderProxy::operator=(
    _In_ const ProviderProxy& Other)
{
    _pe = Other._pe;
    return *this;
}

ProviderProxy::ProviderProxy()
    : _pe(NULL)
{
}

void
ProviderProxy::Init(
    _In_ Element* Target)
{
    _pe = Target;
}

IProvider::IProvider(
    _In_ const IProvider& Other)
{
}

IProvider::IProvider()
{
}

IProvider&
IProvider::operator=(
    _In_ const IProvider& Other)
{
    return *this;
}

ISBLeak::ISBLeak(
    _In_ const ISBLeak& Other)
{
}

ISBLeak::ISBLeak()
{
}

ISBLeak&
ISBLeak::operator=(
    _In_ const ISBLeak& Other)
{
    return *this;
}

IXProviderCP::IXProviderCP(
    _In_ const IXProviderCP& Other)
{
}

IXProviderCP::IXProviderCP()
{
}

IXProviderCP&
IXProviderCP::operator=(
    _In_ const IXProviderCP& Other)
{
    return *this;
}

IXElementCP::IXElementCP(
    _In_ const IXElementCP& Other)
{
}

IXElementCP::IXElementCP()
{
}

IXElementCP&
IXElementCP::operator=(
    _In_ const IXElementCP& Other)
{
    return *this;
}

IDataEngine::IDataEngine(
    _In_ const IDataEngine& Other)
{
}

IDataEngine::IDataEngine()
{
}

IDataEngine&
IDataEngine::operator=(
    _In_ const IDataEngine& Other)
{
    return *this;
}

IDataEngine::~IDataEngine()
{
}

InvokeHelper::InvokeHelper()
{
}

InvokeHelper::~InvokeHelper()
{
}

HRESULT
InvokeHelper::DoInvoke(
    _In_ int MethodId,
    _In_ ElementProvider* Provider,
    _In_ ProviderProxyCall CreateProxy,
    _In_ va_list Args)
{
    return S_OK;
}

int
InvokeHelper::Init(
    _In_ DWORD ThreadId)
{
    return 0;
}

void
InvokeHelper::Uninit()
{
}

int
WINAPI
InvokeHelper::_WndProc(
    _In_ void* Context,
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return 0;
}

const UINT InvokeHelper::s_uInvokeHelperMsg = 0;

void
InvokeHelper::OnInvoke(
    _In_ InvokeArgs* Args)
{
}

InvokeManager&
InvokeManager::operator=(
    _In_ const InvokeManager& Other)
{
    return *this;
}

void
WINAPI
InvokeManager::Close()
{
}

void
WINAPI
InvokeManager::CloseThread()
{
}

HRESULT
WINAPI
InvokeManager::GetInvokeHelper(
    _Outptr_ InvokeHelper** Result)
{
    return S_OK;
}

HRESULT
WINAPI
InvokeManager::Init()
{
    return S_OK;
}

InvokeHelper*
WINAPI
InvokeManager::FindInvokeHelper(
    _Out_opt_ UINT* Index)
{
    return NULL;
}

UiaArray<InvokeHelper*>* InvokeManager::g_pArrayInvokeHelper;
CRITICAL_SECTION InvokeManager::g_cs;

InvokeProvider::InvokeProvider()
{
}

InvokeProvider::~InvokeProvider()
{
}

ULONG
STDMETHODCALLTYPE
InvokeProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
InvokeProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
InvokeProvider::Invoke()
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
InvokeProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
InvokeProvider::Release()
{
    return 0;
}

InvokeProxy::InvokeProxy(
    _In_ const InvokeProxy& Other)
{
}

InvokeProxy::InvokeProxy()
{
}

InvokeProxy&
InvokeProxy::operator=(
    _In_ const InvokeProxy& Other)
{
    return *this;
}

InvokeProxy*
WINAPI
InvokeProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
InvokeProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
InvokeProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
InvokeProxy::Init(
    _In_ Element* Target)
{
}

LinkedListNode&
LinkedListNode::operator=(
    _In_ const LinkedListNode& Other)
{
    return *this;
}

LinkedList::LinkedList()
{
}

LinkedList::~LinkedList()
{
}

LinkedList&
LinkedList::operator=(
    _In_ const LinkedList& Other)
{
    return *this;
}

void
LinkedList::Add(
    _In_ LinkedListNode* Node)
{
}

void
LinkedList::Remove(
    _In_ LinkedListNode* Node)
{
}

LinkedListNode*
LinkedList::RemoveTail()
{
    return NULL;
}

Macro::Macro(
    _In_ const Macro& Other)
{
}

Macro::Macro()
{
}

Macro::~Macro()
{
}

Macro&
Macro::operator=(
    _In_ const Macro& Other)
{
    return *this;
}

HRESULT
WINAPI
Macro::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Macro>(Parent, DeferCookie, Result);
}

const PropertyInfo*
WINAPI
Macro::ExpandProp()
{
    return NULL;
}

IClassInfo*
WINAPI
Macro::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Macro::Register()
{
    return S_OK;
}

void
WINAPI
Macro::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

void
Macro::SetDataEntry(
    _In_opt_ IDataEntry* DataEntry,
    _In_opt_ Element* BindingsElement)
{
}

HRESULT
Macro::SetExpand(
    _In_z_ LPCWSTR Expand)
{
    return S_OK;
}

void
Macro::SetParser(
    _In_opt_ DUIXmlParser* Parser)
{
}

IDataEntry*
Macro::GetDataEntry()
{
    return NULL;
}

LPCWSTR
Macro::GetExpand(
    _Outptr_ Value** ValueOut)
{
    return NULL;
}

HRESULT
Macro::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* The default graphic type and opaque flag start cleared by the zeroed allocation */
    return Element::Initialize(0, Parent, DeferCookie);
}

HRESULT
Macro::Add(
    _In_reads_(Count) Element** Elements,
    _In_ UINT Count)
{
    return S_OK;
}

IClassInfo*
Macro::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Macro::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

HRESULT
Macro::BuildElement()
{
    return S_OK;
}

void
Macro::ResolveBindings()
{
}

IClassInfo* Macro::s_pClassInfo;

template <typename T>
SafeArrayAccessor<T>::SafeArrayAccessor()
{
}

template <typename T>
SafeArrayAccessor<T>::~SafeArrayAccessor()
{
}

template <typename T>
SafeArrayAccessor<T>::operator T*()
{
}

template <typename T>
HRESULT
SafeArrayAccessor<T>::Access(
    _In_ SAFEARRAY* Array,
    _In_ VARTYPE ExpectedType)
{
    return S_OK;
}

template <typename T>
int
SafeArrayAccessor<T>::Count()
{
    return 0;
}

CritSecLock::CritSecLock(
    _In_ CRITICAL_SECTION* CriticalSection)
{
    m_CriticalSection = CriticalSection;
    EnterCriticalSection(CriticalSection);
}

CritSecLock::~CritSecLock()
{
    Unlock();
}

CritSecLock&
CritSecLock::operator=(
    _In_ const CritSecLock& Other)
{
    return *this;
}

void
CritSecLock::Unlock()
{
    if (m_CriticalSection)
    {
        LeaveCriticalSection(m_CriticalSection);
        m_CriticalSection = NULL;
    }
}

Expression&
Expression::operator=(
    _In_ const Expression& Other)
{
    return *this;
}

void
Expression::Destroy()
{
}

Surface::Surface(
    _In_ const Surface& Other)
{
}

Surface::Surface()
{
}

Surface::~Surface()
{
}

Surface&
Surface::operator=(
    _In_ const Surface& Other)
{
    return *this;
}

Surface::EType
WINAPI
Surface::GetSurfaceType(
    _In_ UINT Type)
{
    return Surface::EType();
}

UINT
WINAPI
Surface::GetSurfaceType(
    _In_ Surface::EType Type)
{
    return 0;
}

DCSurface::DCSurface(
    _In_ const DCSurface& Other)
{
    m_DeviceContext = Other.m_DeviceContext;
}

DCSurface::DCSurface(
    _In_ HDC DeviceContext)
{
    m_DeviceContext = DeviceContext;
}

DCSurface::~DCSurface()
{
}

DCSurface&
DCSurface::operator=(
    _In_ const DCSurface& Other)
{
    m_DeviceContext = Other.m_DeviceContext;
    return *this;
}

HDC
DCSurface::GetHDC()
{
    return m_DeviceContext;
}

Surface::EType
DCSurface::GetType() const
{
    return Surface::EType();
}

ResourceModuleHandles::ResourceModuleHandles()
{
}

ResourceModuleHandles::~ResourceModuleHandles()
{
}

ResourceModuleHandles&
ResourceModuleHandles::operator=(
    _In_ const ResourceModuleHandles& Other)
{
    return *this;
}

HRESULT
ResourceModuleHandles::GetHandle(
    _In_z_ LPCWSTR ModuleName,
    _Out_ HINSTANCE* Instance)
{
    return S_OK;
}

volatile LONG ResourceModuleHandles::g_cRefCount;

Movie::Movie(
    _In_ const Movie& Other)
{
}

Movie::Movie()
{
}

Movie::~Movie()
{
}

Movie&
Movie::operator=(
    _In_ const Movie& Other)
{
    return *this;
}

HRESULT
WINAPI
Movie::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
Movie::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

UID
WINAPI
Movie::AdvanceFrame()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

void
WINAPI
Movie::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

void
WINAPI
Movie::RawActionProc(
    _In_ GMA_ACTIONINFO* ActionInfo)
{
}

HRESULT
WINAPI
Movie::Register()
{
    return S_OK;
}

IClassInfo*
WINAPI
Movie::GetClassInfoPtr()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::AutoStartProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::AutoStopProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::CompositingQualityProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::DrawOutlinesProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::InterpolationModeProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::PathProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::PixelOffsetModeProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::PlayAllFramesModeProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::RepeatProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Movie::SmoothingModeProp()
{
    return NULL;
}

void
Movie::Forward()
{
}

bool
Movie::GetAutoStart()
{
    return false;
}

bool
Movie::GetAutoStop()
{
    return false;
}

int
Movie::GetCompositingQuality()
{
    return 0;
}

bool
Movie::GetDrawOutlines()
{
    return false;
}

int
Movie::GetInterpolationMode()
{
    return 0;
}

LPCWSTR
Movie::GetPath(
    _Outptr_ Value** ValueOut)
{
    return NULL;
}

int
Movie::GetPixelOffsetMode()
{
    return 0;
}

bool
Movie::GetPlayAllFramesMode()
{
    return false;
}

bool
Movie::GetRepeat()
{
    return false;
}

int
Movie::GetSmoothingMode()
{
    return 0;
}

HRESULT
Movie::LoadFromPath(
    _In_z_ LPCWSTR Path)
{
    return E_NOTIMPL;
}

HRESULT
Movie::LoadFromResource(
    _In_ HINSTANCE Instance,
    _In_ int ResourceId)
{
    return E_NOTIMPL;
}

void
Movie::Pause()
{
}

void
Movie::Play()
{
}

void
Movie::Resume()
{
}

void
Movie::Rewind()
{
}

HRESULT
Movie::SetAutoStart(
    _In_ bool AutoStart)
{
    return S_OK;
}

HRESULT
Movie::SetAutoStop(
    _In_ bool AutoStop)
{
    return S_OK;
}

HRESULT
Movie::SetCompositingQuality(
    _In_ int CompositingQuality)
{
    return S_OK;
}

HRESULT
Movie::SetDrawOutlines(
    _In_ bool DrawOutlines)
{
    return S_OK;
}

HRESULT
Movie::SetInterpolationMode(
    _In_ int InterpolationMode)
{
    return S_OK;
}

HRESULT
Movie::SetPath(
    _In_z_ LPCWSTR Path)
{
    return S_OK;
}

HRESULT
Movie::SetPixelOffsetMode(
    _In_ int PixelOffsetMode)
{
    return S_OK;
}

HRESULT
Movie::SetPlayAllFramesMode(
    _In_ bool PlayAllFramesMode)
{
    return S_OK;
}

HRESULT
Movie::SetRepeat(
    _In_ bool Repeat)
{
    return S_OK;
}

HRESULT
Movie::SetSmoothingMode(
    _In_ int SmoothingMode)
{
    return S_OK;
}

void
Movie::doAction(
    _In_ GMA_ACTIONINFO* ActionInfo)
{
}

IClassInfo*
Movie::GetClassInfoW()
{
    return NULL;
}

void
Movie::OnDestroy()
{
    Element::OnDestroy();
}

void
Movie::OnEvent(
    _In_ Event* EventData)
{
}

void
Movie::OnHosted(
    _In_ Element* NewHost)
{
}

void
Movie::Paint(
    _In_ HDC DeviceContext,
    _In_ const RECT* Bounds,
    _In_opt_ const RECT* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
}

void
Movie::advanceFrameActionStart()
{
}

void
Movie::advanceFrameActionStop()
{
}

IClassInfo* Movie::s_pClassInfo;

Navigator::Navigator(
    _In_ const Navigator& Other)
{
}

Navigator::Navigator()
{
}

Navigator::~Navigator()
{
}

Navigator&
Navigator::operator=(
    _In_ const Navigator& Other)
{
    return *this;
}

UID
WINAPI
Navigator::ActionInitiated()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

HRESULT
WINAPI
Navigator::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Navigator>(Parent, DeferCookie, Result);
}

HRESULT
WINAPI
Navigator::Register()
{
    return S_OK;
}

void
WINAPI
Navigator::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
WINAPI
Navigator::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
Navigator::TargetPageProp()
{
    return NULL;
}

Browser*
Navigator::GetBrowser()
{
    return NULL;
}

LPCWSTR
Navigator::GetTargetPage(
    _Outptr_ Value** ValueOut)
{
    return NULL;
}

HRESULT
Navigator::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* Goes straight to the Button setup, PushButton adds nothing here */
    return Button::Initialize(s_ActiveMouseKeyboard, Parent, DeferCookie);
}

HRESULT
Navigator::SetTargetPage(
    _In_z_ LPCWSTR TargetPage)
{
    return S_OK;
}

IClassInfo*
Navigator::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Navigator::OnEvent(
    _In_ Event* EventData)
{
}

void
Navigator::FireNavigationEvent()
{
}

IClassInfo* Navigator::s_pClassInfo;

NavigatorSelectionItemProxy::NavigatorSelectionItemProxy(
    _In_ const NavigatorSelectionItemProxy& Other)
{
}

NavigatorSelectionItemProxy::NavigatorSelectionItemProxy()
{
}

NavigatorSelectionItemProxy&
NavigatorSelectionItemProxy::operator=(
    _In_ const NavigatorSelectionItemProxy& Other)
{
    return *this;
}

HRESULT
NavigatorSelectionItemProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
NavigatorSelectionItemProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
NavigatorSelectionItemProxy::AddToSelection(
    _In_ Browser* Owner)
{
    return S_OK;
}

HRESULT
NavigatorSelectionItemProxy::GetIsSelected(
    _In_ Browser* Owner,
    _Out_ int* IsSelected)
{
    return S_OK;
}

/*
 * Scores candidates by how much of the reference span they cover across the direction of
 * travel: x for up and down, y for left and right. The span is in Relative's coordinates.
 */
void
NavScoring::Init(
    _In_ Element* Relative,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference)
{
    Element* Source = (Reference && Reference->pe) ? Reference->pe : Relative;
    RECT Bounds;

    if (Reference && Reference->prc)
    {
        Bounds = *Reference->prc;
    }
    else
    {
        Value* ExtentValue;
        const SIZE* Extent = Source->GetExtent(&ExtentValue);

        SetRect(&Bounds, 0, 0, Extent ? Extent->cx : 0, Extent ? Extent->cy : 0);
        ExtentValue->Release();
    }

    if (Source != Relative)
    {
        POINT Origin = { 0, 0 };

        Relative->MapElementPoint(Source, &Origin, &Origin);
        OffsetRect(&Bounds, Origin.x, Origin.y);
    }

    iHighScore = 0;
    peWinner = NULL;
    iBaseIndex = (Direction & ROSUI_NAV_VERTICAL) ? 0 : 1;
    iLow = iBaseIndex ? Bounds.top : Bounds.left;
    iHigh = iBaseIndex ? Bounds.bottom : Bounds.right;
    iMajorityScore = (iHigh - iLow + 1) / 2;
}

NavScoring&
NavScoring::operator=(
    _In_ const NavScoring& Other)
{
    iHighScore = Other.iHighScore;
    peWinner = Other.peWinner;
    iBaseIndex = Other.iBaseIndex;
    iLow = Other.iLow;
    iHigh = Other.iHigh;
    iMajorityScore = Other.iMajorityScore;
    return *this;
}

/* Keeps Child (or Current) when Current covers more of the span; true past the majority */
int
NavScoring::TrackScore(
    _In_ Element* Current,
    _In_ Element* Child)
{
    Value* LocationValue;
    Value* ExtentValue;
    const POINT* Location = Current->GetLocation(&LocationValue);
    const SIZE* Extent = Current->GetExtent(&ExtentValue);
    int Low = iBaseIndex ? Location->y : Location->x;
    int High = Low + (Extent ? (iBaseIndex ? Extent->cy : Extent->cx) : 0);
    int Score;

    LocationValue->Release();
    ExtentValue->Release();

    if (Low < iLow)
        Low = iLow;
    if (High > iHigh)
        High = iHigh;

    Score = High - Low;
    if (Score <= iHighScore)
        return FALSE;

    iHighScore = Score;
    peWinner = Child ? Child : Current;
    return Score > iMajorityScore;
}

/* Scores what Child would land on when entered in Direction */
int
NavScoring::Try(
    _In_ Element* Child,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ DWORD Flags)
{
    Element* Landing;

    if (!Child)
        return FALSE;

    Landing = Child->GetAdjacent(NULL, Direction, Reference, Flags);
    if (!Landing)
        return FALSE;

    return TrackScore(Child, Landing);
}

Page::Page(
    _In_ const Page& Other)
{
}

Page::Page()
{
}

Page::~Page()
{
}

Page&
Page::operator=(
    _In_ const Page& Other)
{
    return *this;
}

HRESULT
WINAPI
Page::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Page>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Page::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Page::Register()
{
    return S_OK;
}

void
WINAPI
Page::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
Page::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    HRESULT hr = Macro::Initialize(Parent, DeferCookie);

    /* Pages stay hidden until a browser shows them */
    if (SUCCEEDED(hr))
        SetVisible(false);

    return hr;
}

IClassInfo*
Page::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo* Page::s_pClassInfo;

Pages::Pages(
    _In_ const Pages& Other)
{
}

Pages::Pages()
{
}

Pages::~Pages()
{
}

Pages&
Pages::operator=(
    _In_ const Pages& Other)
{
    return *this;
}

HRESULT
WINAPI
Pages::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Pages>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Pages::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Pages::Register()
{
    return S_OK;
}

void
WINAPI
Pages::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

UINT
Pages::GetCount()
{
    return 0;
}

Element*
Pages::GetPage(
    _In_ UINT Index)
{
    return NULL;
}

Element*
Pages::GetPage(
    _In_z_ LPCWSTR Name)
{
    return NULL;
}

HRESULT
Pages::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

void
Pages::SetNoBrowseOnFirstAdd()
{
}

HRESULT
Pages::Add(
    _In_reads_(Count) Element** Elements,
    _In_ UINT Count)
{
    return S_OK;
}

IClassInfo*
Pages::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo* Pages::s_pClassInfo;

Schema&
Schema::operator=(
    _In_ const Schema& Other)
{
    return *this;
}

HRESULT
WINAPI
Schema::CreatePatternProvider(
    _In_ Pattern TargetPattern,
    _In_ ElementProvider* Provider,
    _Outptr_ IUnknown** Result)
{
    return S_OK;
}

Schema::Event
WINAPI
Schema::EventFromEventId(
    _In_ int EventId)
{
    return Schema::Event();
}

HRESULT
WINAPI
Schema::Init()
{
    return S_OK;
}

int
WINAPI
Schema::LookupAccessibleRole(
    _In_ int Role,
    _Out_opt_ bool* IsContentElement)
{
    return 0;
}

Schema::Pattern
WINAPI
Schema::PatternFromPatternId(
    _In_ int PatternId)
{
    return Schema::Pattern();
}

PatternSupportedCallback
WINAPI
Schema::PfnIsSupportedFromPattern(
    _In_ Pattern TargetPattern)
{
    return NULL;
}

HRESULT
WINAPI
Schema::LookupControlInfos()
{
    return S_OK;
}

HRESULT
WINAPI
Schema::LookupEventInfos()
{
    return S_OK;
}

HRESULT
WINAPI
Schema::LookupPatternInfos()
{
    return S_OK;
}

HRESULT
WINAPI
Schema::LookupPropertyInfos()
{
    return S_OK;
}

HRESULT
WINAPI
Schema::GetProcs()
{
    return S_OK;
}

int Schema::AcceleratorKeyProperty;
int Schema::AccessKeyProperty;
int Schema::AsyncContentLoadedEvent;
int Schema::AutomationFocusChangedEvent;
int Schema::AutomationIdProperty;
int Schema::AutomationPropertyChangedEvent;
int Schema::BoundingRectangleProperty;
int Schema::ButtonControlType;
int Schema::CalendarControlType;
int Schema::CheckBoxControlType;
int Schema::ClassNameProperty;
int Schema::ClickablePointProperty;
int Schema::ComboBoxControlType;
int Schema::ControlTypeProperty;
int Schema::CultureProperty;
int Schema::CustomControlType;
int Schema::DataGridControlType;
int Schema::DataItemControlType;
int Schema::DockPattern;
int Schema::DocumentControlType;
int Schema::EditControlType;
int Schema::ExpandCollapsePattern;
int Schema::ExpandCollapse_ExpandCollapseState_Property;
int Schema::FrameworkId;
int Schema::GridItemPattern;
int Schema::GridItem_ColumnSpan_Property;
int Schema::GridItem_Column_Property;
int Schema::GridItem_Parent_Property;
int Schema::GridItem_RowSpan_Property;
int Schema::GridItem_Row_Property;
int Schema::GridPattern;
int Schema::Grid_ColumnCount_Property;
int Schema::Grid_RowCount_Property;
int Schema::GroupControlType;
int Schema::HasKeyboardFocusProperty;
int Schema::HeaderControlType;
int Schema::HeaderItemControlType;
int Schema::HelpTextProperty;
int Schema::HyperlinkControlType;
int Schema::ImageControlType;
int Schema::InvokeInvokedEvent;
int Schema::InvokePattern;
int Schema::IsContentElementProperty;
int Schema::IsControlElementProperty;
int Schema::IsEnabledProperty;
int Schema::IsKeyboardFocusableProperty;
int Schema::IsOffscreen;
int Schema::IsPasswordProperty;
int Schema::ItemContainerPattern;
int Schema::ItemStatusProperty;
int Schema::ItemTypeProperty;
int Schema::LabeledByProperty;
int Schema::LayoutInvalidatedEvent;
int Schema::ListControlType;
int Schema::ListItemControlType;
int Schema::LocalizedControlTypeProperty;
int Schema::MenuBarControlType;
int Schema::MenuClosedEvent;
int Schema::MenuControlType;
int Schema::MenuItemControlType;
int Schema::MenuOpenedEvent;
int Schema::MultipleViewPattern;
int Schema::NameProperty;
int Schema::NewNativeWindowHandleProperty;
int Schema::NullControlType;
int Schema::Orientation;
int Schema::PaneControlType;
int Schema::ProcessIdProperty;
int Schema::ProgressBarControlType;
int Schema::RadioButtonControlType;
int Schema::RangeValuePattern;
int Schema::RangeValue_IsReadOnly_Property;
int Schema::RangeValue_LargeChange_Property;
int Schema::RangeValue_Maximum_Property;
int Schema::RangeValue_Minimum_Property;
int Schema::RangeValue_SmallChange_Property;
int Schema::RangeValue_Value_Property;
int Schema::RuntimeIdProperty;
int Schema::ScrollBarControlType;
int Schema::ScrollItemPattern;
int Schema::ScrollPattern;
int Schema::Scroll_HorizontalScrollPercent_Property;
int Schema::Scroll_HorizontalViewSize_Property;
int Schema::Scroll_HorizontallyScrollable_Property;
int Schema::Scroll_VerticalScrollPercent_Property;
int Schema::Scroll_VerticalViewSize_Property;
int Schema::Scroll_VerticallyScrollable_Property;
int Schema::SelectionInvalidatedEvent;
int Schema::SelectionItemElementAddedToSelectionEvent;
int Schema::SelectionItemElementRemovedFromSelectionEvent;
int Schema::SelectionItemElementSelectedEvent;
int Schema::SelectionItemPattern;
int Schema::SelectionItem_IsSelected_Property;
int Schema::SelectionItem_SelectionContainer_Property;
int Schema::SelectionPattern;
int Schema::Selection_CanSelectMultiple_Property;
int Schema::Selection_IsSelectionRequired_Property;
int Schema::Selection_Selection_Property;
int Schema::SeparatorControlType;
int Schema::SliderControlType;
int Schema::SpinnerControlType;
int Schema::SplitButtonControlType;
int Schema::StatusBarControlType;
int Schema::StructureChangedEvent;
int Schema::TabControlType;
int Schema::TabItemControlType;
int Schema::TableControlType;
int Schema::TableItemPattern;
int Schema::TableItem_ColumnHeaderItems_Property;
int Schema::TableItem_RowHeaderItems_Property;
int Schema::TablePattern;
int Schema::Table_ColumnHeaders_Property;
int Schema::Table_RowHeaders_Property;
int Schema::Table_RowOrColumnMajor_Property;
int Schema::TextControlType;
int Schema::TextPattern;
int Schema::TextTextSelectionChangedEvent;
int Schema::ThumbControlType;
int Schema::TitleBarControlType;
int Schema::TogglePattern;
int Schema::Toggle_ToggleState_Property;
int Schema::ToolBarControlType;
int Schema::ToolTipClosedEvent;
int Schema::ToolTipControlType;
int Schema::ToolTipOpenedEvent;
int Schema::TransformPattern;
int Schema::TreeControlType;
int Schema::TreeItemControlType;

HRESULT (WINAPI* Schema::UiaHostProviderFromHwnd)(
    _In_ HWND Window,
    _Outptr_ IRawElementProviderSimple** Provider);

int (WINAPI* Schema::UiaLookupId)(
    _In_ AutomationIdentifierType Type,
    _In_ const GUID* Guid);

HRESULT (WINAPI* Schema::UiaRaiseAutomationEvent)(
    _In_ IRawElementProviderSimple* Provider,
    _In_ EVENTID Id);

HRESULT (WINAPI* Schema::UiaRaiseAutomationPropertyChangedEvent)(
    _In_ IRawElementProviderSimple* Provider,
    _In_ PROPERTYID Id,
    _In_ VARIANT OldValue,
    _In_ VARIANT NewValue);

HRESULT (WINAPI* Schema::UiaRaiseStructureChangedEvent)(
    _In_ IRawElementProviderSimple* Provider,
    _In_ StructureChangeType ChangeType,
    _In_reads_(RuntimeIdLength) int* RuntimeId,
    _In_ int RuntimeIdLength);

LRESULT (WINAPI* Schema::UiaReturnRawElementProvider)(
    _In_ HWND Window,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _In_ IRawElementProviderSimple* Provider);

int Schema::ValuePattern;
int Schema::Value_IsReadOnly_Property;
int Schema::Value_Value_Property;
int Schema::VirtualizedItemPattern;
int Schema::WindowControlType;
int Schema::WindowPattern;
int Schema::WindowWindowClosedEvent;
int Schema::WindowWindowOpenedEvent;
const Schema::RoleMap* __ptr32 const Schema::_roleMapping = NULL;
const Schema::ControlInfo* __ptr32 const Schema::g_controlInfoTable = NULL;
const Schema::EventInfo* __ptr32 const Schema::g_eventInfoTable = NULL;
const Schema::EventMap* __ptr32 const Schema::g_eventMapping = NULL;
bool Schema::g_fInited;
const Schema::PatternInfo* __ptr32 const Schema::g_patternInfoTable = NULL;
const Schema::PatternMap* __ptr32 const Schema::g_patternMapping = NULL;
const Schema::PropertyInfo* __ptr32 const Schema::g_propertyInfoTable = NULL;

void
NavReference::Init(
    _In_ Element* Target,
    _In_opt_ RECT* Bounds)
{
    cbSize = sizeof(*this);
    pe = Target;
    prc = Bounds;
}

NavReference&
NavReference::operator=(
    _In_ const NavReference& Other)
{
    cbSize = Other.cbSize;
    pe = Other.pe;
    prc = Other.prc;
    return *this;
}

Progress::Progress(
    _In_ const Progress& Other)
{
}

Progress::Progress()
{
}

Progress::~Progress()
{
}

Progress&
Progress::operator=(
    _In_ const Progress& Other)
{
    return *this;
}

HRESULT
WINAPI
Progress::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Progress>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Progress::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
Progress::PositionProp()
{
    return NULL;
}

HRESULT
WINAPI
Progress::Register()
{
    return S_OK;
}

void
WINAPI
Progress::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
Progress::MaximumProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Progress::MinimumProp()
{
    return NULL;
}

int
Progress::GetMaximum()
{
    return 0;
}

int
Progress::GetMinimum()
{
    return 0;
}

int
Progress::GetPosition()
{
    return 0;
}

HRESULT
Progress::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

HRESULT
Progress::SetMaximum(
    _In_ int Maximum)
{
    return S_OK;
}

HRESULT
Progress::SetMinimum(
    _In_ int Minimum)
{
    return S_OK;
}

HRESULT
Progress::SetPosition(
    _In_ int Position)
{
    return S_OK;
}

IClassInfo*
Progress::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
Progress::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

void
Progress::Paint(
    _In_ HDC DeviceContext,
    _In_ const RECT* Bounds,
    _In_opt_ const RECT* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
}

IClassInfo* Progress::s_pClassInfo;

ProgressRangeValueProxy::ProgressRangeValueProxy(
    _In_ const ProgressRangeValueProxy& Other)
{
}

ProgressRangeValueProxy::ProgressRangeValueProxy()
{
}

ProgressRangeValueProxy&
ProgressRangeValueProxy::operator=(
    _In_ const ProgressRangeValueProxy& Other)
{
    return *this;
}

HRESULT
ProgressRangeValueProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
ProgressRangeValueProxy::Init(
    _In_ Element* Target)
{
}

/* What Initialize was given, copied so the caller's strings may go away */
struct RosuiResourceProviderState
{
    HINSTANCE Instance;
    LPCWSTR Resource;
    WCHAR ResourceName[MAX_PATH];
    WCHAR ResourceId[MAX_PATH];
    WCHAR FileName[MAX_PATH];
};

static
RosuiSideTable<XResourceProvider, RosuiResourceProviderState>&
RosuiGetResourceProviderStates()
{
    static RosuiSideTable<XResourceProvider, RosuiResourceProviderState> s_Table;
    return s_Table;
}

XResourceProvider::XResourceProvider()
{
}

XResourceProvider::XResourceProvider(
    _In_ const XResourceProvider& Other)
{
}

XResourceProvider&
XResourceProvider::operator=(
    _In_ const XResourceProvider& Other)
{
    return *this;
}

HRESULT
WINAPI
XResourceProvider::Create(
    _Outptr_ XResourceProvider** Result)
{
    *Result = HNew<XResourceProvider>();
    return *Result ? S_OK : E_OUTOFMEMORY;
}

HRESULT
WINAPI
XResourceProvider::Create(
    _In_opt_ HINSTANCE Resource,
    _In_opt_z_ LPCWSTR ResourceName,
    _In_opt_z_ LPCWSTR ResourceId,
    _In_opt_z_ LPCWSTR FileName,
    _Outptr_ XResourceProvider** Result)
{
    XResourceProvider* Provider;
    HRESULT hr;

    hr = Create(&Provider);
    if (SUCCEEDED(hr))
    {
        hr = Provider->Initialize(Resource, ResourceName, ResourceId, FileName);
        if (FAILED(hr))
        {
            Provider->DestroyCP();
            Provider = NULL;
        }
    }

    *Result = Provider;
    return hr;
}

HRESULT
XResourceProvider::Initialize(
    _In_opt_ HINSTANCE Resource,
    _In_opt_z_ LPCWSTR ResourceName,
    _In_opt_z_ LPCWSTR ResourceId,
    _In_opt_z_ LPCWSTR FileName)
{
    RosuiResourceProviderState* State = RosuiGetResourceProviderStates().Get(this);
    HRESULT hr;

    /* Integer resource names are kept as they are, strings are copied */
    State->Resource = ResourceName;
    if (!IS_INTRESOURCE(ResourceName))
    {
        hr = StringCchCopyW(State->ResourceName, _countof(State->ResourceName), ResourceName);
        if (FAILED(hr))
            return hr;

        State->Resource = State->ResourceName;
    }

    hr = StringCchCopyW(State->ResourceId, _countof(State->ResourceId), ResourceId ? ResourceId : L"");
    if (FAILED(hr))
        return hr;

    hr = StringCchCopyW(State->FileName, _countof(State->FileName), FileName ? FileName : L"");
    if (SUCCEEDED(hr))
        State->Instance = Resource;

    return hr;
}

HRESULT
XResourceProvider::CreateDUICP(
    _In_ HWNDElement* HostElement,
    _In_ HWND ParentWindow,
    _In_ HWND HostWindow,
    _Outptr_ Element** Result,
    _Outptr_opt_ DUIXmlParser** Parser)
{
    return S_OK;
}

HRESULT
XResourceProvider::CreateParserCP(
    _Outptr_ DUIXmlParser** Parser)
{
    return S_OK;
}

void
XResourceProvider::DestroyCP()
{
    RosuiGetResourceProviderStates().Forget(this);
    HDelete(this);
}

PText::PText(
    _In_ const PText& Other)
{
}

PText::PText()
{
}

PText::~PText()
{
}

PText&
PText::operator=(
    _In_ const PText& Other)
{
    return *this;
}

HRESULT
WINAPI
PText::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<PText>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
PText::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
PText::Register()
{
    return S_OK;
}

void
WINAPI
PText::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
PText::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return TextGraphic::Initialize(Parent, DeferCookie);
}

void
PText::SetDataEntry(
    _In_opt_ IDataEntry* DataEntry)
{
}

IClassInfo*
PText::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
PText::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    return false;
}

IClassInfo* PText::s_pClassInfo;

RadioButtonGlyph::RadioButtonGlyph(
    _In_ const RadioButtonGlyph& Other)
{
}

RadioButtonGlyph::RadioButtonGlyph()
{
}

RadioButtonGlyph::~RadioButtonGlyph()
{
}

RadioButtonGlyph&
RadioButtonGlyph::operator=(
    _In_ const RadioButtonGlyph& Other)
{
    return *this;
}

HRESULT
WINAPI
RadioButtonGlyph::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<RadioButtonGlyph, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
RadioButtonGlyph::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
RadioButtonGlyph::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
RadioButtonGlyph::Register()
{
    return S_OK;
}

void
WINAPI
RadioButtonGlyph::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
RadioButtonGlyph::Initialize(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Button::Initialize(ActiveFlags, Parent, DeferCookie);
}

IClassInfo*
RadioButtonGlyph::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
RadioButtonGlyph::OnLostDialogFocus(
    _In_opt_ IDialogElement* DialogElement)
{
    return false;
}

bool
RadioButtonGlyph::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* DialogElement)
{
    return false;
}

IClassInfo* RadioButtonGlyph::s_pClassInfo;

RangeValueProxy::RangeValueProxy(
    _In_ const RangeValueProxy& Other)
{
}

RangeValueProxy&
RangeValueProxy::operator=(
    _In_ const RangeValueProxy& Other)
{
    return *this;
}

RangeValueProxy*
WINAPI
RangeValueProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

HRESULT
RangeValueProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

RangeValueProxy::RangeValueProxy()
{
}

bool
WINAPI
RangeValueProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

void
RangeValueProxy::Init(
    _In_ Element* Target)
{
}

RefPointElement::RefPointElement(
    _In_ const RefPointElement& Other)
{
}

RefPointElement::RefPointElement()
{
}

RefPointElement::~RefPointElement()
{
}

RefPointElement&
RefPointElement::operator=(
    _In_ const RefPointElement& Other)
{
    return *this;
}

const PropertyInfo*
WINAPI
RefPointElement::ActualReferencePointProp()
{
    return NULL;
}

HRESULT
WINAPI
RefPointElement::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
RefPointElement::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

Element*
WINAPI
RefPointElement::FindRefPoint(
    _In_ Element* Start,
    _Out_opt_ POINT* ReferencePoint)
{
    return NULL;
}

IClassInfo*
WINAPI
RefPointElement::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
RefPointElement::ReferencePointProp()
{
    return NULL;
}

HRESULT
WINAPI
RefPointElement::Register()
{
    return S_OK;
}

void
WINAPI
RefPointElement::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

RefPointElement*
WINAPI
RefPointElement::Locate(
    _In_ Element* Start)
{
    return NULL;
}

const POINT*
RefPointElement::GetActualReferencePoint(
    _Outptr_ Value** ValueOut)
{
    return NULL;
}

const POINT*
RefPointElement::GetReferencePoint(
    _Outptr_ Value** ValueOut)
{
    return NULL;
}

HRESULT
RefPointElement::Initialize(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    HRESULT hr = Element::Initialize(0, Parent, DeferCookie);
    if (SUCCEEDED(hr))
        SetActive((int)ActiveFlags);

    return hr;
}

HRESULT
RefPointElement::SetReferencePoint(
    _In_ int X,
    _In_ int Y)
{
    return S_OK;
}

IClassInfo*
RefPointElement::GetClassInfoW()
{
    return s_pClassInfo;
}

void
RefPointElement::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

IClassInfo* RefPointElement::s_pClassInfo;

RepeatButton::RepeatButton(
    _In_ const RepeatButton& Other)
{
}

RepeatButton::RepeatButton()
{
}

RepeatButton::~RepeatButton()
{
}

RepeatButton&
RepeatButton::operator=(
    _In_ const RepeatButton& Other)
{
    return *this;
}

HRESULT
WINAPI
RepeatButton::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<RepeatButton, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
RepeatButton::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
RepeatButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
RepeatButton::Register()
{
    return S_OK;
}

void
WINAPI
RepeatButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
RepeatButton::Initialize(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* No repeat action is pending yet; the zeroed allocation covers that state */
    return Button::Initialize(ActiveFlags, Parent, DeferCookie);
}

IClassInfo*
RepeatButton::GetClassInfoW()
{
    return s_pClassInfo;
}

void
RepeatButton::OnInput(
    _In_ InputEvent* Input)
{
    Button::OnInput(Input);
}

void
WINAPI
RepeatButton::_RepeatButtonActionCallback(
    _In_ GMA_ACTIONINFO* ActionInfo)
{
}

IClassInfo* RepeatButton::s_pClassInfo;

Repeater::Repeater(
    _In_ const Repeater& Other)
{
}

Repeater::Repeater()
{
}

Repeater::~Repeater()
{
}

Repeater&
Repeater::operator=(
    _In_ const Repeater& Other)
{
    return *this;
}

HRESULT
WINAPI
Repeater::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Repeater>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Repeater::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Repeater::Register()
{
    return S_OK;
}

void
WINAPI
Repeater::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
Repeater::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Macro::Initialize(Parent, DeferCookie);
}

void
Repeater::SetDataEngine(
    _In_opt_ IDataEngine* DataEngine)
{
}

IClassInfo*
Repeater::GetClassInfoW()
{
    return s_pClassInfo;
}

HRESULT
Repeater::BuildElement()
{
    return S_OK;
}

IClassInfo* Repeater::s_pClassInfo;

ScrollProvider::ScrollProvider()
{
}

ScrollProvider::~ScrollProvider()
{
}

ULONG
STDMETHODCALLTYPE
ScrollProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
ScrollProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
ScrollProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::Scroll(
    _In_ ScrollAmount HorizontalAmount,
    _In_ ScrollAmount VerticalAmount)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::SetScrollPercent(
    _In_ double HorizontalPercent,
    _In_ double VerticalPercent)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::get_HorizontalScrollPercent(
    _Out_ double* HorizontalScrollPercent)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::get_HorizontalViewSize(
    _Out_ double* HorizontalViewSize)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::get_HorizontallyScrollable(
    _Out_ int* HorizontallyScrollable)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::get_VerticalScrollPercent(
    _Out_ double* VerticalScrollPercent)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::get_VerticalViewSize(
    _Out_ double* VerticalViewSize)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ScrollProvider::get_VerticallyScrollable(
    _Out_ int* VerticallyScrollable)
{
    return S_OK;
}

ScrollProxy::ScrollProxy(
    _In_ const ScrollProxy& Other)
{
}

ScrollProxy::ScrollProxy()
{
}

ScrollProxy&
ScrollProxy::operator=(
    _In_ const ScrollProxy& Other)
{
    return *this;
}

ScrollProxy*
WINAPI
ScrollProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
ScrollProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
ScrollProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
ScrollProxy::Init(
    _In_ Element* Target)
{
}

BaseScrollBar*
ScrollProxy::GetScrollBar(
    _In_ bool Vertical)
{
    return NULL;
}

HRESULT
ScrollProxy::GetScrollPercent(
    _In_ bool Vertical,
    _Out_ double* Percent)
{
    return S_OK;
}

HRESULT
ScrollProxy::GetScrollable(
    _In_ bool Vertical,
    _Out_ int* IsScrollable)
{
    return S_OK;
}

HRESULT
ScrollProxy::GetViewSize(
    _In_ bool Vertical,
    _Out_ double* ViewSize)
{
    return S_OK;
}

HRESULT
ScrollProxy::GetViewer(
    _Outptr_ Viewer** Result)
{
    return S_OK;
}

HRESULT
ScrollProxy::Scroll(
    _In_ ScrollAmount HorizontalAmount,
    _In_ ScrollAmount VerticalAmount)
{
    return S_OK;
}

HRESULT
ScrollProxy::ScrollLine(
    _In_ bool Vertical,
    _In_ bool Forward)
{
    return S_OK;
}

HRESULT
ScrollProxy::ScrollPage(
    _In_ bool Vertical,
    _In_ bool Forward)
{
    return S_OK;
}

HRESULT
ScrollProxy::ScrollToHorizontalPosition(
    _In_ int Position,
    _In_ bool Forward)
{
    return S_OK;
}

HRESULT
ScrollProxy::ScrollToVerticalPosition(
    _In_ int Position,
    _In_ bool Forward)
{
    return S_OK;
}

HRESULT
ScrollProxy::SetPercent(
    _In_ BaseScrollBar* Bar,
    _In_ double Percent)
{
    return S_OK;
}

HRESULT
ScrollProxy::SetScrollPercent(
    _In_ double HorizontalPercent,
    _In_ double VerticalPercent)
{
    return S_OK;
}

ScrollBar::ScrollBar(
    _In_ const ScrollBar& Other)
{
}

/* Line up, page up, thumb, page down and line down, in child order */
static const UINT s_ScrollBarPartCount = 5;

struct RosuiScrollBarParts
{
    Element* Parts[s_ScrollBarPartCount];
};

static
RosuiSideTable<ScrollBar, RosuiScrollBarParts>&
RosuiGetScrollBarParts()
{
    static RosuiSideTable<ScrollBar, RosuiScrollBarParts> s_Table;
    return s_Table;
}

ScrollBar::ScrollBar()
{
}

ScrollBar::~ScrollBar()
{
    RosuiGetScrollBarParts().Forget(this);
}

ScrollBar&
ScrollBar::operator=(
    _In_ const ScrollBar& Other)
{
    return *this;
}

HRESULT
WINAPI
ScrollBar::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(true, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
ScrollBar::Create(
    _In_ bool BuildSubTree,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<ScrollBar, bool>(BuildSubTree, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
ScrollBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
ScrollBar::LineProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
ScrollBar::MaximumProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
ScrollBar::MinimumProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
ScrollBar::OrderProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
ScrollBar::PageProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
ScrollBar::PositionProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
ScrollBar::ProportionalProp()
{
    return NULL;
}

HRESULT
WINAPI
ScrollBar::Register()
{
    return S_OK;
}

void
WINAPI
ScrollBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
ScrollBar::VerticalProp()
{
    return NULL;
}

int
ScrollBar::GetOrder()
{
    return 0;
}

bool
ScrollBar::GetVertical()
{
    return false;
}

HRESULT
ScrollBar::Initialize(
    _In_ bool BuildSubTree,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* Part ids and classes, matched to the order CreateButtons makes them in */
    static const LPCWSTR PartIds[s_ScrollBarPartCount] =
    {
        L"LineUp", L"PageUp", L"Thumb", L"PageDown", L"LineDown"
    };
    static const LPCWSTR PartClasses[s_ScrollBarPartCount] =
    {
        L"Line", L"Page", NULL, L"Page", L"Line"
    };
    Element** Parts = RosuiGetScrollBarParts().Get(this)->Parts;
    DWORD Cookie;
    HRESULT hr;

    ZeroMemory(Parts, s_ScrollBarPartCount * sizeof(*Parts));

    hr = Element::Initialize(s_CreateSelfLayout, Parent, DeferCookie);
    if (SUCCEEDED(hr) && !BuildSubTree)
        return hr;

    if (SUCCEEDED(hr))
        hr = CreateButtons();

    if (SUCCEEDED(hr))
    {
        StartDefer(&Cookie);
        SetActive(s_ActiveMouse);
        SetPinned(false);

        for (UINT Index = 0; Index < s_ScrollBarPartCount; Index++)
        {
            Parts[Index]->SetID(PartIds[Index]);
            if (PartClasses[Index])
                Parts[Index]->SetClass(PartClasses[Index]);
        }

        Add(Parts, s_ScrollBarPartCount);
        EndDefer(Cookie);
        return S_OK;
    }

    /* Parts made before the failure are not children yet */
    for (UINT Index = 0; Index < s_ScrollBarPartCount; Index++)
    {
        if (Parts[Index])
        {
            Parts[Index]->Destroy(true);
            Parts[Index] = NULL;
        }
    }

    return hr;
}

HRESULT
ScrollBar::SetOrder(
    _In_ int Order)
{
    return S_OK;
}

HRESULT
ScrollBar::SetProportional(
    _In_ bool Proportional)
{
    return S_OK;
}

HRESULT
ScrollBar::SetVertical(
    _In_ bool Vertical)
{
    return S_OK;
}

IClassInfo*
ScrollBar::GetClassInfoW()
{
    return s_pClassInfo;
}

Element*
ScrollBar::GetElement()
{
    return this;
}

int
ScrollBar::GetLine()
{
    return 0;
}

int
ScrollBar::GetMaximum()
{
    return 0;
}

int
ScrollBar::GetMinimum()
{
    return 0;
}

int
ScrollBar::GetPage()
{
    return 0;
}

int
ScrollBar::GetPosition()
{
    return 0;
}

bool
ScrollBar::GetProportional()
{
    return false;
}

void
ScrollBar::OnEvent(
    _In_ Event* EventData)
{
}

void
ScrollBar::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

bool
ScrollBar::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    return false;
}

HRESULT
ScrollBar::SetLine(
    _In_ int Line)
{
    return S_OK;
}

HRESULT
ScrollBar::SetMaximum(
    _In_ int Maximum)
{
    return S_OK;
}

HRESULT
ScrollBar::SetMinimum(
    _In_ int Minimum)
{
    return S_OK;
}

HRESULT
ScrollBar::SetPage(
    _In_ int PageSize)
{
    return S_OK;
}

HRESULT
ScrollBar::SetPosition(
    _In_ int Position)
{
    return S_OK;
}

void
ScrollBar::_SelfLayoutDoLayout(
    _In_ int Width,
    _In_ int Height)
{
}

SIZE
ScrollBar::_SelfLayoutUpdateDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

HRESULT
ScrollBar::CreateButtons()
{
    Element** Parts = RosuiGetScrollBarParts().Get(this)->Parts;
    HRESULT hr = S_OK;

    for (UINT Index = 0; Index < s_ScrollBarPartCount && SUCCEEDED(hr); Index++)
    {
        /* The middle part is the thumb, the rest repeat while held */
        if (Index == s_ScrollBarPartCount / 2)
            hr = CreateAndInit<Thumb, UINT>(s_ActiveMouse, this, NULL, &Parts[Index]);
        else
            hr = CreateAndInit<RepeatButton, UINT>(s_ActiveMouse, this, NULL, &Parts[Index]);
    }

    return hr;
}

IClassInfo* ScrollBar::s_pClassInfo;

ScrollBarRangeValueProxy::ScrollBarRangeValueProxy(
    _In_ const ScrollBarRangeValueProxy& Other)
{
}

ScrollBarRangeValueProxy::ScrollBarRangeValueProxy()
{
}

ScrollBarRangeValueProxy&
ScrollBarRangeValueProxy::operator=(
    _In_ const ScrollBarRangeValueProxy& Other)
{
    return *this;
}

HRESULT
ScrollBarRangeValueProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
ScrollBarRangeValueProxy::Init(
    _In_ Element* Target)
{
}

ScrollItemProvider::ScrollItemProvider()
{
}

ScrollItemProvider::~ScrollItemProvider()
{
}

ULONG
STDMETHODCALLTYPE
ScrollItemProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
ScrollItemProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
ScrollItemProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
ScrollItemProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
ScrollItemProvider::ScrollIntoView()
{
    return S_OK;
}

ScrollItemProxy::ScrollItemProxy(
    _In_ const ScrollItemProxy& Other)
{
}

ScrollItemProxy::ScrollItemProxy()
{
}

ScrollItemProxy&
ScrollItemProxy::operator=(
    _In_ const ScrollItemProxy& Other)
{
    return *this;
}

ScrollItemProxy*
WINAPI
ScrollItemProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
ScrollItemProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
ScrollItemProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
ScrollItemProxy::Init(
    _In_ Element* Target)
{
}

ScrollViewer::ScrollViewer(
    _In_ const ScrollViewer& Other)
{
}

ScrollViewer::ScrollViewer()
{
}

ScrollViewer::~ScrollViewer()
{
}

ScrollViewer&
ScrollViewer::operator=(
    _In_ const ScrollViewer& Other)
{
    return *this;
}

HRESULT
WINAPI
ScrollViewer::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
ScrollViewer::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
ScrollViewer::Register()
{
    return S_OK;
}

void
WINAPI
ScrollViewer::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
ScrollViewer::GetClassInfoW()
{
    return s_pClassInfo;
}

void
ScrollViewer::OnListenedPropertyChanged(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

void
ScrollViewer::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

HRESULT
ScrollViewer::CreateScrollBars()
{
    return S_OK;
}

HRESULT
ScrollViewer::AddChildren()
{
    return S_OK;
}

BaseScrollBar*
ScrollViewer::GetHScroll()
{
    return NULL;
}

BaseScrollBar*
ScrollViewer::GetVScroll()
{
    return NULL;
}

IClassInfo* ScrollViewer::s_pClassInfo;

SelectionProvider::SelectionProvider()
{
}

SelectionProvider::~SelectionProvider()
{
}

ULONG
STDMETHODCALLTYPE
SelectionProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
SelectionProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
SelectionProvider::GetSelection(
    _Outptr_result_maybenull_ SAFEARRAY** Selection)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
SelectionProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
SelectionProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
SelectionProvider::get_CanSelectMultiple(
    _Out_ int* CanSelectMultiple)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
SelectionProvider::get_IsSelectionRequired(
    _Out_ int* IsSelectionRequired)
{
    return S_OK;
}

SelectionProxy::SelectionProxy()
{
}

SelectionProxy::SelectionProxy(
    _In_ const SelectionProxy& Other)
{
}

SelectionProxy&
SelectionProxy::operator=(
    _In_ const SelectionProxy& Other)
{
    return *this;
}

SelectionProxy*
WINAPI
SelectionProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
SelectionProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
SelectionProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
SelectionProxy::Init(
    _In_ Element* Target)
{
}

SelectionItemProvider::SelectionItemProvider()
{
}

SelectionItemProvider::~SelectionItemProvider()
{
}

ULONG
STDMETHODCALLTYPE
SelectionItemProvider::AddRef()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
SelectionItemProvider::AddToSelection()
{
    return S_OK;
}

ProviderProxyCall
SelectionItemProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
SelectionItemProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
SelectionItemProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
SelectionItemProvider::RemoveFromSelection()
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
SelectionItemProvider::Select()
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
SelectionItemProvider::get_IsSelected(
    _Out_ int* IsSelected)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
SelectionItemProvider::get_SelectionContainer(
    _Outptr_result_maybenull_ IRawElementProviderSimple** Container)
{
    return S_OK;
}

SelectionItemProxy::SelectionItemProxy()
{
}

SelectionItemProxy::SelectionItemProxy(
    _In_ const SelectionItemProxy& Other)
{
}

SelectionItemProxy&
SelectionItemProxy::operator=(
    _In_ const SelectionItemProxy& Other)
{
    return *this;
}

SelectionItemProxy*
WINAPI
SelectionItemProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
SelectionItemProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
SelectionItemProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
SelectionItemProxy::Init(
    _In_ Element* Target)
{
}

Selector::Selector(
    _In_ const Selector& Other)
{
}

Selector::Selector()
{
}

Selector::~Selector()
{
}

Selector&
Selector::operator=(
    _In_ const Selector& Other)
{
    return *this;
}

HRESULT
WINAPI
Selector::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Selector>(Parent, DeferCookie, Result);
}

HRESULT
WINAPI
Selector::Register()
{
    return S_OK;
}

UID
WINAPI
Selector::SelectionChange()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

const PropertyInfo*
WINAPI
Selector::SelectionProp()
{
    return NULL;
}

HRESULT
Element::GetUIAElementProvider(
    _In_ REFIID InterfaceId,
    _Outptr_ void** Provider)
{
    return S_OK;
}

void
WINAPI
Selector::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
WINAPI
Selector::GetClassInfoPtr()
{
    return s_pClassInfo;
}

Element*
Selector::GetSelection()
{
    return NULL;
}

HRESULT
Selector::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

Element*
Selector::GetAdjacent(
    _In_opt_ Element* From,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ DWORD Flags)
{
    Element* Selection;
    Element* Result;

    /* Leaving a selector in tab order is up to its parent */
    if (From)
    {
        if (Direction & ROSUI_NAV_LOGICAL)
            return NULL;
        return Element::GetAdjacent(From, Direction, Reference, Flags);
    }

    /* Entering one lands on the selected item when it can take the focus */
    Selection = GetSelection();
    if (Selection)
    {
        Result = Selection->GetAdjacent(NULL, Direction, Reference, Flags);
        if (Result)
            return Result;
    }

    return Element::GetAdjacent(From, Direction, Reference, Flags);
}

IClassInfo*
Selector::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Selector::OnEvent(
    _In_ Event* EventData)
{
    Element::OnEvent(EventData);
}

void
Selector::OnInput(
    _In_ InputEvent* Input)
{
    Element::OnInput(Input);
}

void
Selector::OnKeyFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
    Element::OnKeyFocusMoved(From, To);
}

void
Selector::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

HRESULT
Selector::SetSelection(
    _In_opt_ Element* Selection)
{
    return S_OK;
}

IClassInfo* Selector::s_pClassInfo;

SelectorNoDefault::SelectorNoDefault(
    _In_ const SelectorNoDefault& Other)
{
}

SelectorNoDefault::SelectorNoDefault()
{
}

SelectorNoDefault::~SelectorNoDefault()
{
}

SelectorNoDefault&
SelectorNoDefault::operator=(
    _In_ const SelectorNoDefault& Other)
{
    return *this;
}

HRESULT
WINAPI
SelectorNoDefault::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<SelectorNoDefault>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
SelectorNoDefault::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
SelectorNoDefault::Register()
{
    return S_OK;
}

void
WINAPI
SelectorNoDefault::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
SelectorNoDefault::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Selector::Initialize(Parent, DeferCookie);
}

IClassInfo*
SelectorNoDefault::GetClassInfoW()
{
    return s_pClassInfo;
}

void
SelectorNoDefault::OnEvent(
    _In_ Event* EventData)
{
    Selector::OnEvent(EventData);
}

void
SelectorNoDefault::OnKeyFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
    Selector::OnKeyFocusMoved(From, To);
}

HRESULT
SelectorNoDefault::SetSelection(
    _In_opt_ Element* Selection)
{
    return S_OK;
}

IClassInfo* SelectorNoDefault::s_pClassInfo;

SelectorSelectionProxy::SelectorSelectionProxy(
    _In_ const SelectorSelectionProxy& Other)
{
}

SelectorSelectionProxy::SelectorSelectionProxy()
{
}

SelectorSelectionProxy&
SelectorSelectionProxy::operator=(
    _In_ const SelectorSelectionProxy& Other)
{
    return *this;
}

HRESULT
SelectorSelectionProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
SelectorSelectionProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
SelectorSelectionProxy::GetIsSelectionRequired(
    _Out_ int* IsSelectionRequired)
{
    return S_OK;
}

SelectorSelectionItemProxy::SelectorSelectionItemProxy(
    _In_ const SelectorSelectionItemProxy& Other)
{
}

SelectorSelectionItemProxy::SelectorSelectionItemProxy()
{
}

SelectorSelectionItemProxy&
SelectorSelectionItemProxy::operator=(
    _In_ const SelectorSelectionItemProxy& Other)
{
    return *this;
}

HRESULT
SelectorSelectionItemProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
SelectorSelectionItemProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
SelectorSelectionItemProxy::AddToSelection()
{
    return S_OK;
}

HRESULT
SelectorSelectionItemProxy::GetSelectionContainer(
    _Outptr_result_maybenull_ IRawElementProviderSimple** Container)
{
    return S_OK;
}

HRESULT
SelectorSelectionItemProxy::Select()
{
    return S_OK;
}

StyledScrollViewer::StyledScrollViewer(
    _In_ const StyledScrollViewer& Other)
{
}

StyledScrollViewer::StyledScrollViewer()
{
}

StyledScrollViewer::~StyledScrollViewer()
{
}

StyledScrollViewer&
StyledScrollViewer::operator=(
    _In_ const StyledScrollViewer& Other)
{
    return *this;
}

HRESULT
WINAPI
StyledScrollViewer::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
StyledScrollViewer::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
StyledScrollViewer::Register()
{
    return S_OK;
}

void
WINAPI
StyledScrollViewer::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
StyledScrollViewer::GetClassInfoW()
{
    return s_pClassInfo;
}

void
StyledScrollViewer::OnListenedPropertyChanged(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

HRESULT
StyledScrollViewer::AddChildren()
{
    return S_OK;
}

HRESULT
StyledScrollViewer::CreateScrollBars()
{
    return S_OK;
}

BaseScrollBar*
StyledScrollViewer::GetHScroll()
{
    return NULL;
}

BaseScrollBar*
StyledScrollViewer::GetVScroll()
{
    return NULL;
}

IClassInfo* StyledScrollViewer::s_pClassInfo;

TableProvider::TableProvider()
{
}

TableProvider::~TableProvider()
{
}

ULONG
STDMETHODCALLTYPE
TableProvider::AddRef()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
TableProvider::GetColumnHeaders(
    _Outptr_result_maybenull_ SAFEARRAY** Headers)
{
    return S_OK;
}

ProviderProxyCall
TableProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
TableProvider::GetRowHeaders(
    _Outptr_result_maybenull_ SAFEARRAY** Headers)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
TableProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
TableProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
TableProvider::get_RowOrColumnMajor(
    _Out_ RowOrColumnMajor* Order)
{
    return S_OK;
}

TableProxy::TableProxy(
    _In_ const TableProxy& Other)
{
}

TableProxy::TableProxy()
{
}

TableProxy&
TableProxy::operator=(
    _In_ const TableProxy& Other)
{
    return *this;
}

TableProxy*
WINAPI
TableProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
TableProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
TableProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
TableProxy::Init(
    _In_ Element* Target)
{
}

TableItemProvider::TableItemProvider()
{
}

TableItemProvider::~TableItemProvider()
{
}

ULONG
STDMETHODCALLTYPE
TableItemProvider::AddRef()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
TableItemProvider::GetColumnHeaderItems(
    _Outptr_result_maybenull_ SAFEARRAY** HeaderItems)
{
    return S_OK;
}

ProviderProxyCall
TableItemProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
TableItemProvider::GetRowHeaderItems(
    _Outptr_result_maybenull_ SAFEARRAY** HeaderItems)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
TableItemProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
TableItemProvider::Release()
{
    return 0;
}

TableItemProxy::TableItemProxy(
    _In_ const TableItemProxy& Other)
{
}

TableItemProxy::TableItemProxy()
{
}

TableItemProxy&
TableItemProxy::operator=(
    _In_ const TableItemProxy& Other)
{
    return *this;
}

TableItemProxy*
WINAPI
TableItemProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
TableItemProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
TableItemProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
TableItemProxy::Init(
    _In_ Element* Target)
{
}

TaskPage::TaskPage(
    _In_ const TaskPage& Other)
{
}

TaskPage::TaskPage()
{
}

TaskPage::~TaskPage()
{
}

TaskPage&
TaskPage::operator=(
    _In_ const TaskPage& Other)
{
    return *this;
}

TaskPage::operator struct _PSP*()
{
    return NULL;
}

HRESULT
TaskPage::DUICreatePropertySheetPage(
    _In_ HINSTANCE Instance)
{
    return S_OK;
}

HWND
TaskPage::GetParentHWND()
{
    return NULL;
}

Element*
TaskPage::GetElement()
{
    return NULL;
}

LRESULT
TaskPage::PropSheet_SendMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    return 0;
}

void
TaskPage::OnListenerAttach(
    _In_ Element* Source)
{
}

void
TaskPage::OnListenerDetach(
    _In_ Element* Source)
{
}

bool
TaskPage::OnListenedPropertyChanging(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    return false;
}

void
TaskPage::OnListenedPropertyChanged(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

void
TaskPage::OnListenedEvent(
    _In_ Element* Source,
    _In_ Event* EventData)
{
}

void
TaskPage::OnListenedInput(
    _In_ Element* Source,
    _In_ InputEvent* Input)
{
}

HRESULT
TaskPage::LoadParser(
    _Outptr_ DUIXmlParser** Parser)
{
    return S_OK;
}

HRESULT
TaskPage::LoadPage(
    _In_ HWNDElement* HostElement,
    _In_ HINSTANCE Instance,
    _Outptr_ Element** Result,
    _Outptr_opt_ DUIXmlParser** Parser)
{
    return S_OK;
}

UINT
TaskPage::GetPageRCID()
{
    return 0;
}

LPCWSTR
TaskPage::GetPageResID()
{
    return NULL;
}

void
TaskPage::InitPropSheetPage(
    _Inout_ PROPSHEETPAGEW* SheetPage)
{
}

LRESULT
TaskPage::OnKillActive()
{
    return 0;
}

LRESULT
TaskPage::OnQueryCancel()
{
    return 0;
}

Element*
TaskPage::OnQueryInitialFocus()
{
    return NULL;
}

LRESULT
TaskPage::OnReset()
{
    return 0;
}

LRESULT
TaskPage::OnSetActive()
{
    return 0;
}

LRESULT
TaskPage::OnWizBack()
{
    return 0;
}

LRESULT
TaskPage::OnWizFinish()
{
    return 0;
}

LRESULT
TaskPage::OnWizNext()
{
    return 0;
}

bool
TaskPage::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

LRESULT
WINAPI
TaskPage::StaticXHostSubclassProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    return 0;
}

void
WINAPI
TaskPage::StaticXmlParserError(
    _In_z_ LPCWSTR Error,
    _In_opt_z_ LPCWSTR Token,
    _In_ int Line,
    _In_opt_ void* Context)
{
}

void
TaskPage::FreeComCtl32()
{
}

int
TaskPage::OnWndMsg(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return 0;
}

HRESULT
TaskPage::LoadComCtl32()
{
    return S_OK;
}

HRESULT
TaskPage::LoadPage(
    _Outptr_ Element** Result,
    _In_ Element* Parent,
    _Outptr_opt_ DUIXmlParser** Parser)
{
    return S_OK;
}

HRESULT
TaskPage::CreateDUICP(
    _In_ HWNDElement* HostElement,
    _In_ HWND ParentWindow,
    _In_ HWND HostWindow,
    _Outptr_ Element** Result,
    _Outptr_opt_ DUIXmlParser** Parser)
{
    return S_OK;
}

HRESULT
TaskPage::CreateParserCP(
    _Outptr_ DUIXmlParser** Parser)
{
    return S_OK;
}

void
TaskPage::DestroyCP()
{
}

TextGraphic::TextGraphic(
    _In_ const TextGraphic& Other)
{
}

/* The graphic and text children TextGraphic builds in Initialize */
struct RosuiTextGraphicParts
{
    Element* Graphic;
    Element* Text;
};

static
RosuiSideTable<TextGraphic, RosuiTextGraphicParts>&
RosuiGetTextGraphicParts()
{
    static RosuiSideTable<TextGraphic, RosuiTextGraphicParts> s_Table;
    return s_Table;
}

TextGraphic::TextGraphic()
{
}

TextGraphic::~TextGraphic()
{
    RosuiGetTextGraphicParts().Forget(this);
}

TextGraphic&
TextGraphic::operator=(
    _In_ const TextGraphic& Other)
{
    return *this;
}

HRESULT
WINAPI
TextGraphic::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<TextGraphic>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
TextGraphic::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
TextGraphic::Register()
{
    return S_OK;
}

void
WINAPI
TextGraphic::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
TextGraphic::SideGraphicProp()
{
    return NULL;
}

HRESULT
TextGraphic::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    RosuiTextGraphicParts* Parts;
    Layout* Flow = NULL;
    HRESULT hr;

    hr = Element::Initialize(0, Parent, DeferCookie);
    if (FAILED(hr))
        return hr;

    hr = FlowLayout::Create(false, 0, 0, 0, &Flow);
    if (FAILED(hr))
        return hr;

    SetLayout(Flow);

    /* Graphic first, then text, both plain elements in the flow */
    Parts = RosuiGetTextGraphicParts().Get(this);
    hr = CreateAndInit<Element, UINT>(0, this, NULL, &Parts->Graphic);
    if (FAILED(hr))
        return hr;

    Add(Parts->Graphic);

    hr = CreateAndInit<Element, UINT>(0, this, NULL, &Parts->Text);
    if (SUCCEEDED(hr))
        Add(Parts->Text);

    return hr;
}

IClassInfo*
TextGraphic::GetClassInfoW()
{
    return s_pClassInfo;
}

LPCWSTR
TextGraphic::GetContentStringAsDisplayed(
    _Outptr_ Value** ValueOut)
{
    return NULL;
}

void
TextGraphic::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

bool
TextGraphic::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    return false;
}

IClassInfo* TextGraphic::s_pClassInfo;

Thumb::Thumb(
    _In_ const Thumb& Other)
{
}

Thumb::Thumb()
{
}

Thumb::~Thumb()
{
}

Thumb&
Thumb::operator=(
    _In_ const Thumb& Other)
{
    return *this;
}

HRESULT
WINAPI
Thumb::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Thumb, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
Thumb::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouse, Parent, DeferCookie, Result);
}

UID
WINAPI
Thumb::Drag()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

IClassInfo*
WINAPI
Thumb::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Thumb::Register()
{
    return RosuiClassInfo<Thumb, Button, StandardCreator<Thumb>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"Thumb",
        NULL,
        0,
        TRUE);
}

void
WINAPI
Thumb::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
Thumb::Initialize(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Button::Initialize(ActiveFlags, Parent, DeferCookie);
}

IClassInfo*
Thumb::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Thumb::OnInput(
    _In_ InputEvent* Input)
{
    Button::OnInput(Input);
}

IClassInfo* Thumb::s_pClassInfo;

ToggleProvider::~ToggleProvider()
{
}

ULONG
STDMETHODCALLTYPE
ToggleProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
ToggleProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
ToggleProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
ToggleProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
ToggleProvider::Toggle()
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ToggleProvider::get_ToggleState(
    _Out_ ToggleState* State)
{
    return S_OK;
}

ToggleProxy::ToggleProxy(
    _In_ const ToggleProxy& Other)
{
}

ToggleProxy::ToggleProxy()
{
}

ToggleProxy&
ToggleProxy::operator=(
    _In_ const ToggleProxy& Other)
{
    return *this;
}

ToggleProxy*
WINAPI
ToggleProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
ToggleProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
ToggleProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
ToggleProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
ToggleProxy::GetToggleState(
    _Out_ ToggleState* State)
{
    return S_OK;
}

UnknownElement::UnknownElement(
    _In_ const UnknownElement& Other)
{
}

UnknownElement::UnknownElement()
{
}

UnknownElement::~UnknownElement()
{
}

UnknownElement&
UnknownElement::operator=(
    _In_ const UnknownElement& Other)
{
    return *this;
}

HRESULT
WINAPI
UnknownElement::Create(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    Fill DebugFill = {};
    HRESULT hr;

    hr = CreateAndInit<UnknownElement, UINT>(ActiveFlags, Parent, DeferCookie, Result);
    if (FAILED(hr))
        return hr;

    /* Translucent red, so a missing class stands out */
    DebugFill.dType = ROSUI_FILL_SOLID;
    DebugFill.ref.cr = s_UnknownElementFill;
    (*Result)->SetBackgroundColor(DebugFill);
    return hr;
}

HRESULT
WINAPI
UnknownElement::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    UnknownElement* Placeholder = HNewAndZero<UnknownElement>();
    if (!Placeholder)
        return E_OUTOFMEMORY;
    *Result = Placeholder;

    /*
     * The parser falls back to this class for every class not registered yet, so it skips
     * the active flags and red fill of the flagged Create and keeps a plain element.
     */
    return Placeholder->Element::Initialize(0, Parent, DeferCookie);
}

IClassInfo*
WINAPI
UnknownElement::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
UnknownElement::Register()
{
    return RosuiClassInfo<UnknownElement, Element, StandardCreator<UnknownElement>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"UnknownElement",
        NULL,
        0,
        TRUE);
}

void
WINAPI
UnknownElement::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
UnknownElement::Initialize(
    _In_ UINT ActiveFlags,
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    HRESULT hr = Element::Initialize(0, Parent, DeferCookie);
    if (SUCCEEDED(hr))
        SetActive((int)ActiveFlags);

    return hr;
}

IClassInfo*
UnknownElement::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo* UnknownElement::s_pClassInfo;

ValueProvider::ValueProvider()
{
}

ValueProvider::~ValueProvider()
{
}

ULONG
STDMETHODCALLTYPE
ValueProvider::AddRef()
{
    return 0;
}

ProviderProxyCall
ValueProvider::GetProxyCreator()
{
    return NULL;
}

HRESULT
STDMETHODCALLTYPE
ValueProvider::QueryInterface(
    _In_ REFIID InterfaceId,
    _COM_Outptr_ void** Object)
{
    return S_OK;
}

ULONG
STDMETHODCALLTYPE
ValueProvider::Release()
{
    return 0;
}

HRESULT
STDMETHODCALLTYPE
ValueProvider::SetValue(
    _In_z_ LPCWSTR NewValue)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ValueProvider::get_IsReadOnly(
    _Out_ int* IsReadOnly)
{
    return S_OK;
}

HRESULT
STDMETHODCALLTYPE
ValueProvider::get_Value(
    _Out_ BSTR* CurrentValue)
{
    return S_OK;
}

ValueProxy::ValueProxy(
    _In_ const ValueProxy& Other)
{
}

ValueProxy::ValueProxy()
{
}

ValueProxy&
ValueProxy::operator=(
    _In_ const ValueProxy& Other)
{
    return *this;
}

ValueProxy*
WINAPI
ValueProxy::Create(
    _In_ Element* Target)
{
    return NULL;
}

bool
WINAPI
ValueProxy::IsPatternSupported(
    _In_ Element* Target)
{
    return false;
}

HRESULT
ValueProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
ValueProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
ValueProxy::GetIsReadOnly(
    _Out_ int* IsReadOnly)
{
    return S_OK;
}

HRESULT
ValueProxy::GetValue(
    _Out_ BSTR* CurrentValue)
{
    return S_OK;
}

HRESULT
ValueProxy::SetValue(
    _In_z_ LPCWSTR NewValue)
{
    return S_OK;
}

ElementProviderManager&
ElementProviderManager::operator=(
    _In_ const ElementProviderManager& Other)
{
    return *this;
}

HRESULT
WINAPI
ElementProviderManager::Add(
    _In_ ElementProvider* Provider)
{
    ElementProvider** Slot;
    HRESULT hr = E_UNEXPECTED;

    EnterCriticalSection(&g_cs);
    if (g_pArrayPprv)
    {
        hr = g_pArrayPprv->InsertPtr(g_pArrayPprv->GetSize(), &Slot);
        if (SUCCEEDED(hr))
            *Slot = Provider;
    }
    LeaveCriticalSection(&g_cs);
    return hr;
}

void
WINAPI
ElementProviderManager::Close()
{
    if (!g_pArrayPprv)
        return;

    DeleteCriticalSection(&g_cs);
    g_pArrayPprv->Release();
    HFree(g_pArrayPprv);
    g_pArrayPprv = NULL;
}

/* The provider comes back with a reference the caller releases */
ElementProvider*
WINAPI
ElementProviderManager::Find(
    _In_ Element* Target)
{
    ElementProvider* Found = NULL;

    if (!g_pArrayPprv)
        return NULL;

    EnterCriticalSection(&g_cs);
    for (UINT i = 0; i < g_pArrayPprv->GetSize(); i++)
    {
        ElementProvider* Provider = g_pArrayPprv->GetItem(i);

        if (FindProviderCallback(Provider, Target))
        {
            Provider->AddRef();
            Found = Provider;
            break;
        }
    }
    LeaveCriticalSection(&g_cs);
    return Found;
}

bool
WINAPI
ElementProviderManager::FindProviderCallback(
    _In_ ElementProvider* Provider,
    _In_opt_ void* Context)
{
    return Provider->GetElementKey() == Context;
}

/* Called once per process; the list lives until the last UnInitProcessPriv */
HRESULT
WINAPI
ElementProviderManager::Init()
{
    if (g_pArrayPprv)
        return S_OK;

    if (!InitializeCriticalSectionAndSpinCount(&g_cs, 0))
        return HRESULT_FROM_WIN32(GetLastError());

    g_pArrayPprv = AccHNew<UiaArray<ElementProvider*> >();
    if (!g_pArrayPprv)
    {
        DeleteCriticalSection(&g_cs);
        return E_OUTOFMEMORY;
    }

    return S_OK;
}

void
WINAPI
ElementProviderManager::Remove(
    _In_ ElementProvider* Provider)
{
    if (!g_pArrayPprv)
        return;

    EnterCriticalSection(&g_cs);
    g_pArrayPprv->FindRemove(Provider);
    LeaveCriticalSection(&g_cs);
}

CRITICAL_SECTION ElementProviderManager::g_cs;
UiaArray<ElementProvider*>* ElementProviderManager::g_pArrayPprv;

BrowserSelectionProxy::BrowserSelectionProxy(
    _In_ const BrowserSelectionProxy& Other)
{
}

BrowserSelectionProxy::BrowserSelectionProxy()
{
}

BrowserSelectionProxy&
BrowserSelectionProxy::operator=(
    _In_ const BrowserSelectionProxy& Other)
{
    return *this;
}

HRESULT
BrowserSelectionProxy::DoMethod(
    _In_ int MethodId,
    _In_ va_list Args)
{
    return S_OK;
}

void
BrowserSelectionProxy::Init(
    _In_ Element* Target)
{
}

HRESULT
BrowserSelectionProxy::GetIsSelectionRequired(
    _Out_ int* IsSelectionRequired)
{
    return S_OK;
}

HRESULT
BrowserSelectionProxy::GetSelection(
    _Outptr_result_maybenull_ SAFEARRAY** Selection)
{
    return S_OK;
}

IDataEntry::IDataEntry()
{
}

IDataEntry::IDataEntry(
    _In_ const IDataEntry& Other)
{
}

IDataEntry::~IDataEntry()
{
}

IDataEntry&
IDataEntry::operator=(
    _In_ const IDataEntry& Other)
{
    return *this;
}

PropertyInfo*
WINAPI
RichText::BaselineProp()
{
    static PropertyInfoData Data = {};
    static PropCapability Capability = { ValueType::Int, 0, UINT_MAX };
    static PropertyInfo Info = { L"Baseline", s_RichTextPropertyFlags, 0, &Capability, NULL,
                                 Value::GetIntZero, &Data };
    return &Info;
}

IClassInfo* RichText::s_pClassInfo;

IClassInfo*
WINAPI
RichText::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
RichText::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
RichText::GetClassInfoW()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
RichText::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    RichText* NewRichText = HNewAndZero<RichText>();
    if (!NewRichText)
        return E_OUTOFMEMORY;
    *Result = NewRichText;
    return NewRichText->Element::Initialize(0, Parent, DeferCookie);
}

PropertyInfo*
WINAPI
RichText::LineSpacingProp()
{
    static PropertyInfoData Data = {};
    static PropCapability Capability = { ValueType::Int, 0, UINT_MAX };
    static PropertyInfo Info = { L"LineSpacing", s_RichTextPropertyFlags, 0, &Capability, NULL,
                                 Value::GetIntZero, &Data };
    return &Info;
}

PropertyInfo*
WINAPI
RichText::OverhangOffsetProp()
{
    return NULL;
}

HRESULT
RichText::SetMaxLineCount(
    _In_ UINT MaxLineCount)
{
    return S_OK;
}

PropertyInfo*
WINAPI
RichText::TypographyProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::AliasedRenderingProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::ColorFontPaletteIndexProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::ConstrainLayoutProp()
{
    static PropertyInfoData Data = {};
    static PropCapability Capability = { ValueType::Bool, 0, UINT_MAX };
    static PropertyInfo Info = { L"ConstrainLayout", s_RichTextPropertyFlags, 0, &Capability,
                                 NULL, Value::GetBoolFalse, &Data };
    return &Info;
}

PropertyInfo*
WINAPI
RichText::DisableAccTextExtendProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::FontColorRunsProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::FontSizeRunsProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::FontWeightRunsProp()
{
    return NULL;
}

HRESULT
RichText::GetColorFontPaletteIndex()
{
    return S_OK;
}

HRESULT
RichText::GetConstrainLayout()
{
    return S_OK;
}

PropertyInfo*
WINAPI
RichText::LocaleProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::MapRunsToClustersProp()
{
    return NULL;
}

void
RichText::OnEvent(
    _In_ Event* EventData)
{
}

void
RichText::Paint(
    _In_ HDC DeviceContext,
    _In_ const RECT* Bounds,
    _In_opt_ const RECT* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    /* No DirectWrite path yet; the base Element paint draws the content string with GDI */
    Element::Paint(DeviceContext, Bounds, Invalid, SkipBorder, SkipContent);
}

PropertyInfo*
WINAPI
RichText::TypographyRunsProp()
{
    return NULL;
}

PropertyInfo*
WINAPI
RichText::VerticalScriptProp()
{
    return NULL;
}

HRESULT
RichText::_EnsureLeadDrawOffsetIsSet()
{
    return S_OK;
}

HRESULT
RichText::_FlushDWrite()
{
    return S_OK;
}

HRESULT
RichText::_PrepareTextRender()
{
    return S_OK;
}

HRESULT
RichText::_SetAcceleratorAccentIfAppropriate()
{
    return S_OK;
}

HRESULT
RichText::_SetTypographyInternal()
{
    return S_OK;
}

HRESULT
RichText::SetConstrainLayout(
    _In_ int ConstrainLayout)
{
    return S_OK;
}

HRESULT
RichText::GetShortcutChar()
{
    return S_OK;
}

HRESULT
RichText::SetAliasedRendering(
    _In_ bool Aliased)
{
    return S_OK;
}

HRESULT
RichText::SetBaseline(
    _In_ int Baseline)
{
    return S_OK;
}

HRESULT
RichText::SetColorFontPaletteIndex(
    _In_ int PaletteIndex)
{
    return S_OK;
}

HRESULT
RichText::SetDisableAccTextExtend(
    _In_ bool DisableExtend)
{
    return S_OK;
}

HRESULT
RichText::SetFontColorRuns(
    _In_z_ LPCWSTR Runs)
{
    return S_OK;
}

HRESULT
RichText::SetFontSizeRuns(
    _In_z_ LPCWSTR Runs)
{
    return S_OK;
}

HRESULT
RichText::SetFontWeightRuns(
    _In_z_ LPCWSTR Runs)
{
    return S_OK;
}

HRESULT
RichText::SetLineSpacing(
    _In_ int LineSpacing)
{
    return S_OK;
}

HRESULT
RichText::SetLocale(
    _In_z_ LPCWSTR Locale)
{
    return S_OK;
}

HRESULT
RichText::SetMapRunsToClusters(
    _In_ bool MapRuns)
{
    return S_OK;
}

HRESULT
RichText::SetOverhangOffset(
    _In_ int Offset)
{
    return S_OK;
}

HRESULT
RichText::SetTypography(
    _In_z_ LPCWSTR Typography)
{
    return S_OK;
}

HRESULT
RichText::SetTypographyRuns(
    _In_z_ LPCWSTR Runs)
{
    return S_OK;
}

HRESULT
RichText::SetVerticalScript(
    _In_ bool VerticalScript)
{
    return S_OK;
}

RichText::RichText()
{
}

HRESULT
RichText::CreateCache(
    _In_ UINT CacheSize,
    _Outptr_ struct IDUIRichTextCache** Cache)
{
    return S_OK;
}

SIZE
RichText::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return {};
}

HRESULT
RichText::GetFactory()
{
    return S_OK;
}

HRESULT
RichText::GetFontColorRuns(
    _Outptr_ Value** ValueOut)
{
    return S_OK;
}

HRESULT
RichText::GetForegroundColorRef(
    _Out_ DWORD* ColorRef)
{
    return S_OK;
}

HRESULT
RichText::GetLineCount()
{
    return S_OK;
}

HRESULT
RichText::GetTrimmedLineCount()
{
    return S_OK;
}

HRESULT
RichText::GetVerticalScript()
{
    return S_OK;
}

HRESULT
RichText::Initialize(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

void
RichText::OnHosted(
    _In_ Element* NewHost)
{
}

void
RichText::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int IndexKind,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

HRESULT
RichText::SetCache(
    _In_ ULONG CacheId,
    _In_opt_ struct IDUIRichTextCache* Cache)
{
    return S_OK;
}

HRESULT
RichText::SetDWriteFontCollection(
    _In_opt_ IDWriteFontCollection* FontCollection)
{
    return S_OK;
}

HRESULT
RichText::SetDWriteTextLayout(
    _In_opt_ IDWriteTextLayout* TextLayout)
{
    return S_OK;
}

HRESULT
RichText::StopUsingCache()
{
    return S_OK;
}

HRESULT
RichText::_AdjustRangeForPathJoinCharacters(
    _Inout_ DWRITE_TEXT_RANGE* Range)
{
    return S_OK;
}

HRESULT
RichText::_ApplyDrawTextFlags()
{
    return S_OK;
}

HRESULT
RichText::_ApplyIntratextFormatting()
{
    return S_OK;
}

HRESULT
RichText::_BuildRenderStringForDWrite(
    _In_z_ LPCWSTR Text,
    _In_ USHORT Shortcut,
    _In_ bool HidePrefix)
{
    return S_OK;
}

HRESULT
RichText::_CreateDWriteLayout(
    _In_ const RECT* Bounds,
    _In_ Value* Content)
{
    return S_OK;
}

HRESULT
RichText::_EnsureTextFormat()
{
    return S_OK;
}

HRESULT
RichText::_GetDWFontSize(
    _In_ float PointSize,
    _In_ bool ApplyScale)
{
    return S_OK;
}

HRESULT
RichText::_GetDWFontWeight()
{
    return S_OK;
}

HRESULT
RichText::_GetDWMetrics(
    _Out_ DWRITE_TEXT_METRICS* Metrics)
{
    return S_OK;
}

HRESULT
RichText::_GetDWOverhangMetrics(
    _Out_ DWRITE_OVERHANG_METRICS* Metrics)
{
    return S_OK;
}

HRESULT
RichText::_GetDefaultOverhang()
{
    return S_OK;
}

HRESULT
RichText::_GetMinSizeWidth()
{
    return S_OK;
}

HRESULT
RichText::_GetScaledOverhangOffset()
{
    return S_OK;
}

HRESULT
RichText::_InitDWrite()
{
    return S_OK;
}

HRESULT
RichText::_PaintStringContentDWrite(
    _In_ HDC DeviceContext,
    _In_ const RECT* Bounds,
    _In_opt_ const RECT* Invalid,
    _In_ Value* Content)
{
    return S_OK;
}

HRESULT
RichText::_SetFontColorRun(
    _In_z_ LPCWSTR Run,
    _In_ DWRITE_TEXT_RANGE Range)
{
    return S_OK;
}

HRESULT
RichText::_SetFontSizeRun(
    _In_z_ LPCWSTR Run,
    _In_ DWRITE_TEXT_RANGE Range)
{
    return S_OK;
}

HRESULT
RichText::_SetFontSizeRunsInternal()
{
    return S_OK;
}

HRESULT
RichText::_SetFontWeightRun(
    _In_z_ LPCWSTR Run,
    _In_ DWRITE_TEXT_RANGE Range)
{
    return S_OK;
}

HRESULT
RichText::_SetFontWeightRunsInternal()
{
    return S_OK;
}

HRESULT
RichText::_SetLineSpacingInternal()
{
    return S_OK;
}

HRESULT
RichText::_SetRangedStringRunsWithValue(
    _In_z_ LPCWSTR Runs,
    _In_ enum StringRunStyles Style)
{
    return S_OK;
}

HRESULT
RichText::_SetStrikethrough()
{
    return S_OK;
}

HRESULT
RichText::_SetTypographyRun(
    _In_z_ LPCWSTR Run,
    _In_ DWRITE_TEXT_RANGE Range)
{
    return S_OK;
}

HRESULT
RichText::_SetTypographyRunsInternal()
{
    return S_OK;
}

HRESULT
RichText::_SetUnderline()
{
    return S_OK;
}

HRESULT
RichText::_UpdateRangeForClusterMetrics(
    _Inout_ DWRITE_TEXT_RANGE* Range)
{
    return S_OK;
}

HRESULT
WINAPI
RichText::Register()
{
    static const PropertyInfo* Properties[] =
    {
        RichText::BaselineProp(),
        RichText::LineSpacingProp(),
        RichText::ConstrainLayoutProp()
    };

    return RosuiClassInfo<RichText, Element, StandardCreator<RichText>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"RichText",
        Properties,
        _countof(Properties),
        TRUE);
}

CheckedStateFlags
TouchCheckBox::GetCheckedState()
{
    Value* StateValue = GetValue(CheckedStateProp(), ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    CheckedStateFlags State = CheckedStateFlags_NONE;

    if (StateValue->GetType() == (int)ValueType::Int)
        State = (CheckedStateFlags)StateValue->GetInt();

    StateValue->Release();
    return State;
}

HRESULT
TouchCheckBox::SetCheckedState(
    _In_ CheckedStateFlags State)
{
    return SetValue(CheckedStateProp(), ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateInt((int)State));
}

bool
TouchCheckBox::GetToggleOnClick()
{
    return RosuiGetLocalBool(this, ToggleOnClickProp(), false);
}

HRESULT
TouchCheckBox::SetToggleOnClick(
    _In_ bool ToggleOnClick)
{
    return SetValue(ToggleOnClickProp(),
                    ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(ToggleOnClick));
}

HRESULT
WINAPI
TouchCheckBox::Create(
    _In_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    TouchCheckBox* CheckBox = HNewAndZero<TouchCheckBox>();
    if (!CheckBox)
        return E_OUTOFMEMORY;
    *Result = CheckBox;
    return CheckBox->Element::Initialize(0, Parent, DeferCookie);
}

IClassInfo*
TouchCheckBox::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo*
WINAPI
TouchCheckBox::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
TouchCheckBox::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
TouchCheckBox::Register()
{
    return RosuiClassInfo<TouchCheckBox, TouchButton, StandardCreator<TouchCheckBox>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"TouchCheckBox",
        properties,
        _countof(properties),
        TRUE);
}

const PropertyInfo* TouchCheckBox::properties[2] =
{
    TouchCheckBox::CheckedStateProp(),
    TouchCheckBox::ToggleOnClickProp()
};

IClassInfo* TouchCheckBox::s_pClassInfo;

} // namespace DirectUI
