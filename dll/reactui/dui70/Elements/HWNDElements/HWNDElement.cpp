/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Root element that owns the host child window
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"
#include "RosuiNavigate.h"
#include "RosuiSideTable.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

/* Window class shared by every render window */
static const WCHAR s_RenderWindowClass[] = L"DirectUIHWND";

/* Window extra slot that holds the owning HWNDElement */
static const int s_OwnerWindowLong = 0;

/* Group bit sent by the native host when its bounds change */
static const int s_HostBoundsGroup = 0x10000;

/* Element::Initialize flag, the root gadget is created here instead */
static const UINT s_CreateNoGadget = 0x1;

/* CreateGadget flag for a root gadget hosted in a window */
static const UINT s_GadgetHostedInWindow = 0x1;

/* Root gadget style bits this element controls */
static const UINT s_GadgetStyleMask = GS_RELATIVE | GS_VISIBLE | GS_BUFFERED | GS_KEYBOARDFOCUS |
                                      GS_HREDRAW | GS_VREDRAW | GS_OPAQUE;

/* ROOT_INFO mask bits that apply the palette */
static const UINT s_RootInfoMaskPalette = 0x6;

/* Stage an event has while it walks down the tree from BroadcastEvent */
static const UINT s_BroadcastStage = 4;

/* Sent along with WM_DPICHANGED when a child window follows its parent's DPI */
static const UINT s_DpiChangedAfterParentMsg = 0x2E2;

static const UINT s_PropertyCount = 1;

const PropertyInfo* HWNDElement::properties = HWNDElement::WrapKeyboardNavigateProp();

IClassInfo* HWNDElement::s_pClassInfo;

/* State the exported class layout has no room for */
struct RosuiHwndElementState
{
    /* UISF_HIDEFOCUS and UISF_HIDEACCEL as the window last reported them */
    unsigned short UIState;
};

static
RosuiSideTable<HWNDElement, RosuiHwndElementState>&
RosuiGetHwndElementStates()
{
    static RosuiSideTable<HWNDElement, RosuiHwndElementState> s_Table;
    return s_Table;
}

/* Upper case of a single character, as the shortcut lookup compares them */
static
WCHAR
RosuiCharUpper(
    _In_ WCHAR Char)
{
    return (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)Char);
}

static UINT
RealizeRenderPalette(
    _In_ HWND Window,
    _In_ HPALETTE Palette)
{
    HDC WindowDc = GetDC(Window);
    HPALETTE OldPalette = SelectPalette(WindowDc, Palette, FALSE);
    UINT ChangedEntries = RealizePalette(WindowDc);

    SelectPalette(WindowDc, OldPalette, TRUE);
    RealizePalette(WindowDc);
    ReleaseDC(Window, WindowDc);

    if (ChangedEntries)
        InvalidateRect(Window, NULL, TRUE);

    return ChangedEntries;
}

HWNDElement::HWNDElement(
    _In_ const HWNDElement& Other)
{
}

HWNDElement::HWNDElement()
{
}

HWNDElement::~HWNDElement()
{
}

HWNDElement&
HWNDElement::operator=(
    _In_ const HWNDElement& Other)
{
    return *this;
}

void
HWNDElement::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    Element::OnPropertyChanged(Property, Index, OldValue, NewValue);

    /* A root sized by its owner (Width and Height set on it) takes that size for its window */
    if (!GetParent() && m_RenderWindow && (Property == WidthProp() || Property == HeightProp()))
    {
        int Width = GetWidth();
        int Height = GetHeight();

        if (Width >= 0 && Height >= 0)
        {
            SetWindowPos(m_RenderWindow, NULL, 0, 0, Width, Height,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            if (m_Gadget)
            {
                SetGadgetRect(m_Gadget, 0, 0, Width, Height, 0);
                PerformLayout(Width, Height);
                InvalidateGadget(m_Gadget);
            }
        }
    }
}

void
HWNDElement::OnGroupChanged(
    _In_ int Groups,
    _In_ bool IsLowPriority)
{
    if (IsLowPriority && (Groups & s_HostBoundsGroup))
    {
        Value* LocationValue;
        Value* ExtentValue;
        const POINT* Location = GetLocation(&LocationValue);
        const SIZE* Extent = GetExtent(&ExtentValue);

        SetWindowPos(m_RenderWindow, NULL, Location->x, Location->y, Extent->cx, Extent->cy,
                     SWP_NOACTIVATE);

        /* Fill the parent's client area; its window rect also covers the frame and caption */
        HWND ParentWindow = ::GetParent(m_RenderWindow);
        if (ParentWindow)
        {
            RECT ClientRect;

            GetClientRect(ParentWindow, &ClientRect);
            SetWindowPos(m_RenderWindow, NULL, 0, 0, ClientRect.right - ClientRect.left,
                         ClientRect.bottom - ClientRect.top,
                         SWP_NOREPOSITION | SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
        }
    }

    Element::OnGroupChanged(Groups, IsLowPriority);
}

/*
 * Alt+key on its way down looks for the element with that access key: one match is
 * focused and pressed, several are focused in turn. Alt alone shows the access keys.
 */
void
HWNDElement::OnInput(
    _In_ InputEvent* Input)
{
    if (Input->nDevice == GINPUT_KEYBOARD && Input->nStage == GMF_ROUTED)
    {
        KeyboardEvent* KeyEvent = (KeyboardEvent*)Input;

        if (KeyEvent->nCode == GKEY_SYSCHAR && KeyEvent->ch > L' ')
        {
            Element* Found = NULL;
            int IsMultiple = FALSE;
            int UseNext = FALSE;

            FindShortcut(RosuiCharUpper(KeyEvent->ch), this, &Found, &IsMultiple, &UseNext, TRUE);
            if (!Found)
            {
                OnNoChildWithShortcutFound(KeyEvent);
                return;
            }

            Found->SetKeyFocus();
            if (!IsMultiple)
                Found->DefaultAction();
            Input->fHandled = true;
            return;
        }

        if (KeyEvent->nCode == GKEY_SYSDOWN && KeyEvent->ch == VK_MENU)
            ShowUIState(true, false);
    }
    else if (Input->nDevice == GINPUT_KEYBOARD && Input->nStage == GMF_BUBBLED &&
             Input->nCode == GKEY_DOWN)
    {
        /* A plain letter nothing below used is taken here */
        KeyboardEvent* KeyEvent = (KeyboardEvent*)Input;

        if (IsCharAlphaNumericW(KeyEvent->ch) && !Input->uModifiers)
        {
            Element* Found = NULL;
            int IsMultiple = FALSE;
            int UseNext = FALSE;

            FindShortcut(RosuiCharUpper(KeyEvent->ch), this, &Found, &IsMultiple, &UseNext, FALSE);
            if (Found)
                Found->SetKeyFocus();
            Input->fHandled = true;
        }
    }

    Element::OnInput(Input);
}

void
HWNDElement::OnDestroy()
{
    /* The window may outlive the element, so it stops calling into it */
    if (m_RenderWindow)
        SetWindowLongPtrW(m_RenderWindow, s_OwnerWindowLong, 0);

    if (m_Palette)
    {
        DeleteObject(m_Palette);
        m_Palette = NULL;
    }

    RosuiGetHwndElementStates().Forget(this);
    Element::OnDestroy();
}

/*
 * Keyboard navigation shows the focus rectangles, and a Tab past either end of the tree
 * starts over from the other end unless WrapKeyboardNavigate is off.
 */
void
HWNDElement::OnEvent(
    _In_ Event* EventInfo)
{
    bool IsNavigate = (EventInfo->uidType.m_Value == KeyboardNavigate().m_Value);

    if (EventInfo->nStage == GMF_ROUTED)
    {
        if (IsNavigate)
            ShowUIState(false, true);
    }
    else if (EventInfo->nStage == s_BroadcastStage)
    {
        if (EventInfo->uidType.m_Value == ImmersiveColorSchemeChange().m_Value)
            InvalidateGadget(m_Gadget);
    }
    else if (EventInfo->nStage == GMF_DIRECT || EventInfo->nStage == GMF_BUBBLED)
    {
        if (IsNavigate)
        {
            int Direction = ((KeyboardNavigateEvent*)EventInfo)->iNavDir;

            Element::OnEvent(EventInfo);
            if (!EventInfo->fHandled && GetWrapKeyboardNavigate() &&
                (Direction & (ROSUI_NAV_RELATIVE | ROSUI_NAV_LOGICAL)) ==
                (ROSUI_NAV_RELATIVE | ROSUI_NAV_LOGICAL))
            {
                Element* Source = EventInfo->peTarget;

                EventInfo->peTarget = NULL;
                Element::OnEvent(EventInfo);
                EventInfo->peTarget = Source;
            }
            return;
        }

        if (EventInfo->uidType.m_Value == ThemeChange().m_Value)
            OnThemeChanged((ThemeChangedEvent*)EventInfo);
    }

    Element::OnEvent(EventInfo);
}

void
HWNDElement::UpdateTooltip(
    _In_opt_ Element* Target)
{
}

void
HWNDElement::ActivateTooltip(
    _In_opt_ Element* Target,
    _In_ unsigned long Flags)
{
}

void
HWNDElement::RemoveTooltip(
    _In_opt_ Element* Target)
{
}

IClassInfo*
HWNDElement::GetClassInfoW()
{
    return s_pClassInfo;
}

long
HWNDElement::GetAccessibleImpl(
    _Outptr_ IAccessible** Accessible)
{
    return S_OK;
}

HWND
HWNDElement::GetHWND()
{
    return m_RenderWindow;
}

/* Direct child windows get the theme change, marked as forwarded */
static
BOOL
CALLBACK
RosuiForwardToDirectChild(
    _In_ HWND Child,
    _In_ LPARAM lParam)
{
    const MSG* Message = (const MSG*)lParam;

    if (::GetParent(Child) == Message->hwnd)
        SendMessageW(Child, Message->message, Message->wParam, Message->lParam);
    return TRUE;
}

/* Fresh theme handles and sheets for the new theme, then the whole window repaints */
void
HWNDElement::OnThemeChanged(
    _In_ ThemeChangedEvent* ThemeEvent)
{
    DUIXmlParser* Parser = NULL;
    MSG Forward = {};

    FlushThemeHandles(ThemeEvent->wParam);

    if (SUCCEEDED(CreateStyleParser(&Parser)) && Parser)
    {
        Parser->UpdateSheets(this);
        Parser->Destroy();
    }

    InvalidateRect(GetHWND(), NULL, FALSE);

    Forward.hwnd = GetHWND();
    Forward.message = WM_THEMECHANGED;
    Forward.wParam = ThemeEvent->wParam;
    Forward.lParam = ThemeEvent->lParam | 2;
    EnumChildWindows(GetHWND(), RosuiForwardToDirectChild, (LPARAM)&Forward);

    _HandleImmersiveColorSchemeChange();
}

void
HWNDElement::OnImmersiveColorSchemeChanged()
{
}

/* An Alt+key nothing here answers goes to the parent window, which may have a menu for it */
void
HWNDElement::OnNoChildWithShortcutFound(
    _In_ KeyboardEvent* KeyEvent)
{
    SendMessageW(::GetParent(GetHWND()), WM_SYSCHAR, KeyEvent->ch,
                 MAKELPARAM(KeyEvent->cRep, KeyEvent->wFlags));
    KeyEvent->fHandled = true;
}

void
HWNDElement::OnGetDlgCode(
    _In_ LPMSG Message,
    _Out_ LRESULT* Result)
{
}

/*
 * Raises ThemeChange on this element. The stale handles go first, so whoever reloads sheets
 * on the event opens the new theme. A change without a stamp always flushes.
 */
void
HWNDElement::OnWmThemeChanged(
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    ThemeChangedEvent ThemeEvent = {};

    FlushThemeHandles(wParam ? wParam : (WPARAM)-1);

    ThemeEvent.uidType = ThemeChange();
    ThemeEvent.wParam = wParam;
    ThemeEvent.lParam = lParam;
    FireEvent(&ThemeEvent, false, false);
}

/* High contrast and accent color changes repaint the whole tree */
void
HWNDElement::OnWmSettingChanged(
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    LPCWSTR Area = (LPCWSTR)lParam;
    bool IsColorChange = (wParam == SPI_SETHIGHCONTRAST);

    if (!IsColorChange && Area)
    {
        IsColorChange =
            (CompareStringOrdinal(Area, -1, L"ImmersiveColorSet", -1, TRUE) == CSTR_EQUAL);
    }

    if (IsColorChange)
        _HandleImmersiveColorSchemeChange();
}

void
HWNDElement::OnCompositionChanged()
{
    Event CompositionEvent = {};

    CompositionEvent.uidType = CompositionChange();
    FireEvent(&CompositionEvent, false, false);
}

bool
HWNDElement::CanSetFocus()
{
    return true;
}

bool
HWNDElement::IsMSAAEnabled()
{
    return true;
}

UID
WINAPI
HWNDElement::CompositionChange()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

HRESULT
WINAPI
HWNDElement::Create(
    _In_ HWND ParentWindow,
    _In_ bool IsDoubleBuffered,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    HWNDElement* NewElement = HNewAndZero<HWNDElement>();

    if (!NewElement)
        return E_OUTOFMEMORY;
    *Result = NewElement;
    return NewElement->Initialize(ParentWindow, IsDoubleBuffered, CreateFlags, Parent,
                                  DeferCookie);
}

long
HWNDElement::CreateStyleParser(
    _Outptr_result_maybenull_ DUIXmlParser** Parser)
{
    *Parser = NULL;
    return E_NOTIMPL;
}

void
HWNDElement::DelayActivateTooltip()
{
}

Element*
HWNDElement::ElementFromPoint(
    _In_ LPPOINT Point)
{
    return NULL;
}

bool
WINAPI
HWNDElement::FindShortcut(
    _In_ unsigned short Key,
    _In_ Element* Start,
    _Out_ Element** Found,
    _Out_ int* IsMultiple,
    _Out_ int* DidWrap,
    _In_ int SearchFlags)
{
    *Found = NULL;
    *DidWrap = FALSE;
    *IsMultiple = FALSE;
    return FindShortcutRecursive(Key, Start, Found, IsMultiple, DidWrap, SearchFlags);
}

void
HWNDElement::FlushWorkingSet()
{
}

IClassInfo*
WINAPI
HWNDElement::GetClassInfoPtr()
{
    return s_pClassInfo;
}

/* The caller may use this element only while its window is alive on the current thread. */
HWNDElement*
WINAPI
HWNDElement::FromHWND(
    _In_ HWND Window)
{
    if (GetWindowThreadProcessId(Window, NULL) != GetCurrentThreadId())
        return NULL;

    HWNDElement* Owner = reinterpret_cast<HWNDElement*>(GetWindowLongPtrW(Window, s_OwnerWindowLong));
    if (!Owner || !RosuiGetHwndElementStates().Find(Owner) || Owner->m_RenderWindow != Window)
        return NULL;
    return Owner;
}

/* The HWNDElement whose tree holds the key focus */
HWNDElement*
WINAPI
HWNDElement::GetFocusedHWNDElement()
{
    Element* Focused = GetKeyFocusedElement();
    Element* Root;

    if (!Focused || !Focused->IsHosted())
        return NULL;

    Root = Focused->GetRoot();
    if (!Root || !Root->GetClassInfoW()->IsSubclassOf(GetClassInfoPtr()))
        return NULL;

    return (HWNDElement*)Root;
}

Element*
WINAPI
HWNDElement::GetKeyFocusedElement()
{
    HGADGET Focus = GetGadgetFocus();

    return Focus ? (Element*)ElementFromGadget(Focus) : NULL;
}

unsigned short
HWNDElement::GetUIState()
{
    RosuiHwndElementState* State = RosuiGetHwndElementStates().Find(this);

    return State ? State->UIState : 0;
}

bool
HWNDElement::GetWrapKeyboardNavigate()
{
    Value* WrapValue = GetValue(WrapKeyboardNavigateProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool IsWrapping = true;

    if (WrapValue->GetType() == (int)ValueType::Bool)
        IsWrapping = WrapValue->GetBool();

    WrapValue->Release();
    return IsWrapping;
}

long
HWNDElement::Initialize(
    _In_ HWND ParentWindow,
    _In_ bool IsDoubleBuffered,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    HRESULT hr = Element::Initialize(CreateFlags | s_CreateNoGadget, Parent, DeferCookie);
    if (FAILED(hr))
        return hr;

    /* The window hosts this tree, so the root is hosted from the start */
    MarkHosted();

    const wchar_t* ClassName = NULL;
    unsigned int ClassStyle = CS_GLOBALCLASS;

    /* Subclasses may host the tree in a window class of their own */
    GetWindowClassNameAndStyle(&ClassName, &ClassStyle);
    if (!ClassName)
        return E_FAIL;

    WNDCLASSW WindowClass = {};
    if (!::GetClassInfoW(GetModuleHandleW(NULL), (LPCWSTR)ClassName, &WindowClass))
    {
        memset(&WindowClass, 0, sizeof(WindowClass));
        WindowClass.style = ClassStyle;
        WindowClass.hInstance = GetModuleHandle(NULL);
        WindowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
        WindowClass.hbrBackground = NULL;
        WindowClass.lpfnWndProc = DefWindowProcW;
        WindowClass.lpszClassName = (LPCWSTR)ClassName;
        WindowClass.cbWndExtra = sizeof(void*);

        if (!RegisterClassW(&WindowClass))
            return GetLastError();
    }

    m_RenderWindow = CreateWindowExW(0, (LPCWSTR)ClassName, NULL,
                                     WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 0, 0,
                                     ParentWindow, NULL, GetModuleHandle(NULL), NULL);
    if (!m_RenderWindow)
        return GetLastError();

    SetWindowLongPtrW(m_RenderWindow, GWLP_WNDPROC, (LONG_PTR)&StaticWndProc);
    SetWindowLongPtrW(m_RenderWindow, s_OwnerWindowLong, (LONG_PTR)this);
    RosuiGetHwndElementStates().Get(this)->UIState =
        (unsigned short)SendMessageW(ParentWindow, WM_QUERYUISTATE, 0, 0);

    m_Gadget = CreateGadget(m_RenderWindow, s_GadgetHostedInWindow, &Element::_DisplayNodeCallback,
                            this);
    if (!m_Gadget)
        return GetLastError();

    SetGadgetMessageFilter(m_Gadget, NULL,
                           ROSUI_FILTER_PAINT | ROSUI_FILTER_STATE_CHANGE |
                           ROSUI_FILTER_MOUSE | ROSUI_FILTER_MOUSEMOVE,
                           ROSUI_FILTER_ALL);
    SetGadgetStyle(m_Gadget,
                   (IsDoubleBuffered ? GS_BUFFERED : 0) | GS_OPAQUE | GS_RELATIVE,
                   s_GadgetStyleMask);
    SetGadgetVisible(m_Gadget, FALSE);

    HDC ScreenDc = GetDC(NULL);
    m_Palette = CreateHalftonePalette(ScreenDc);
    ReleaseDC(NULL, ScreenDc);

    if (m_Palette)
    {
        ROOT_INFO RootInfo = {0};

        RootInfo.Size = sizeof(RootInfo);
        RootInfo.Mask = s_RootInfoMaskPalette;
        RootInfo.Palette = m_Palette;
        SetGadgetRootInfo(m_Gadget, &RootInfo);
        SetAccRole(ROLE_SYSTEM_CLIENT);
    }

    ShowWindow(m_RenderWindow, SW_SHOWNORMAL);
    return hr;
}

/* True when nothing comes before Target in tab order */
bool
HWNDElement::IsFirstElement(
    _In_ Element* Target)
{
    KeyboardNavigateEvent NavigateEvent = {};

    NavigateEvent.uidType = KeyboardNavigate();
    NavigateEvent.iNavDir = ROSUI_NAV_PREVIOUS;
    NavigateEvent.fSetFocus = false;
    Target->FireEvent(&NavigateEvent, true, false);
    return !NavigateEvent.fHandled;
}

/* True when nothing comes after Target in tab order */
bool
HWNDElement::IsLastElement(
    _In_ Element* Target)
{
    KeyboardNavigateEvent NavigateEvent = {};

    NavigateEvent.uidType = KeyboardNavigate();
    NavigateEvent.iNavDir = ROSUI_NAV_NEXT;
    NavigateEvent.fSetFocus = false;
    Target->FireEvent(&NavigateEvent, true, false);
    return !NavigateEvent.fHandled;
}

long
WINAPI
HWNDElement::Register()
{
    return RosuiClassInfo<HWNDElement, ElementWithHWND, EmptyCreator<HWNDElement>>::Register(
        ROSUI_GLOBAL_CLASS, L"HWNDElement", &properties, s_PropertyCount, true);
}

void
WINAPI
HWNDElement::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

void
HWNDElement::SetFocus(
    _In_ bool Focus)
{
}

void
HWNDElement::SetParentSizeControl(
    _In_ bool Enable)
{
}

void
HWNDElement::SetScreenCenter(
    _In_ bool Enable)
{
}

long
HWNDElement::SetWrapKeyboardNavigate(
    _In_ bool Wrap)
{
    return SetValue(WrapKeyboardNavigateProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Wrap));
}

bool
HWNDElement::ShowAccel()
{
    return !(GetUIState() & UISF_HIDEACCEL);
}

bool
HWNDElement::ShowFocus()
{
    return !(GetUIState() & UISF_HIDEFOCUS);
}

/* Asks the window to stop hiding access keys and/or focus rectangles */
void
HWNDElement::ShowUIState(
    _In_ bool ShowAccelerators,
    _In_ bool ShowFocusRects)
{
    WORD Flags = 0;

    if (ShowAccelerators)
        Flags |= UISF_HIDEACCEL;
    if (ShowFocusRects)
        Flags |= UISF_HIDEFOCUS;

    if (Flags & GetUIState())
        SendMessageW(GetHWND(), WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, Flags), 0);
}

UID
WINAPI
HWNDElement::ThemeChange()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

UID
WINAPI
HWNDElement::ImmersiveColorSchemeChange()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

UID
WINAPI
HWNDElement::WindowDpiChanged()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

/* Flips whether access keys and/or focus rectangles are hidden */
void
HWNDElement::ToggleUIState(
    _In_ bool ShowAccelerators,
    _In_ bool ShowFocusRects)
{
    WORD UIState = GetUIState();

    if (ShowAccelerators)
    {
        SendMessageW(GetHWND(), WM_CHANGEUISTATE,
                     MAKEWPARAM((UIState & UISF_HIDEACCEL) ? UIS_CLEAR : UIS_SET, UISF_HIDEACCEL), 0);
    }

    if (ShowFocusRects)
    {
        SendMessageW(GetHWND(), WM_CHANGEUISTATE,
                     MAKEWPARAM((UIState & UISF_HIDEFOCUS) ? UIS_CLEAR : UIS_SET, UISF_HIDEFOCUS), 0);
    }
}

LRESULT
WINAPI
HWNDElement::StaticWndProc(
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    HWNDElement* Owner = (HWNDElement*)GetWindowLongPtrW(hWnd, s_OwnerWindowLong);

    if (!Owner)
        return DefWindowProc(hWnd, uMsg, wParam, lParam);

    return Owner->WndProc(hWnd, uMsg, wParam, lParam);
}

LRESULT
HWNDElement::WndProc(
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    switch (uMsg)
    {
        case WM_QUERYNEWPALETTE:
        {
            if (m_Palette)
                return RealizeRenderPalette(hWnd, m_Palette);
            break;
        }

        case WM_UPDATEUISTATE:
        {
            RosuiHwndElementState* State = RosuiGetHwndElementStates().Get(this);
            WORD OldState = State->UIState;

            if (LOWORD(wParam) == UIS_SET)
                State->UIState |= HIWORD(wParam);
            else if (LOWORD(wParam) == UIS_CLEAR)
                State->UIState &= ~HIWORD(wParam);

            /* Access key underlines and focus rectangles redraw */
            if (State->UIState != OldState)
                _OnUIStateChanged(OldState, State->UIState);
            break;
        }

        case WM_SETTINGCHANGE:
            OnWmSettingChanged(wParam, lParam);
            break;

        case WM_THEMECHANGED:
            OnWmThemeChanged(wParam, lParam);
            break;

        case WM_DWMCOMPOSITIONCHANGED:
            OnCompositionChanged();
            break;

        case WM_DPICHANGED:
        case s_DpiChangedAfterParentMsg:
            _FireWindowDpiChangeEvent();
            InvalidateGadget(m_Gadget);
            break;

        case WM_SETREDRAW:
        {
            if (lParam)
                InvalidateRect(hWnd, NULL, TRUE);
            break;
        }

        case WM_MENUCOMMAND:
            InvalidateRect(hWnd, NULL, TRUE);
            break;

        /* Alt+Space still opens the window menu, other Alt+keys were the tree's */
        case WM_SYSCHAR:
            if (wParam != L' ')
                return 0;
            break;
    }

    DPRINT("%d\n", uMsg);
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

void
HWNDElement::GetWindowClassNameAndStyle(
    _Out_opt_ const wchar_t** ClassName,
    _Out_opt_ unsigned int* ClassStyle)
{
    if (ClassName)
        *ClassName = (const wchar_t*)s_RenderWindowClass;
    if (ClassStyle)
        *ClassStyle = CS_GLOBALCLASS;
}

void
HWNDElement::_OnUIStateChanged(
    _In_ unsigned short OldState,
    _In_ unsigned short NewState)
{
    InvalidateGadget(m_Gadget);
}

/* Tells every element in the tree that the window moved to another DPI */
void
HWNDElement::_FireWindowDpiChangeEvent()
{
    Element* Root = GetRoot();
    Event DpiEvent = {};

    DpiEvent.uidType = WindowDpiChanged();
    (Root ? Root : this)->BroadcastEvent(&DpiEvent);
}

void
HWNDElement::_HandleImmersiveColorSchemeChange()
{
    Element* Root = GetRoot();
    Event ColorEvent = {};

    ColorEvent.uidType = ImmersiveColorSchemeChange();
    (Root ? Root : this)->BroadcastEvent(&ColorEvent);
}

/*
 * The element an access key on Labeled focuses: Labeled itself or its nearest ancestor that
 * takes key focus, unless the next tab stop after it absorbs shortcuts (a label's edit box).
 */
static
Element*
RosuiShortcutTarget(
    _In_ Element* Labeled)
{
    Element* Target = Labeled;
    bool IsNextTried = false;

    while (Target && !(Target->GetActive() & ROSUI_NAV_ACTIVE_KEYBOARD))
    {
        Target = Target->m_Parent;
        if (!Target || IsNextTried)
            continue;

        NavReference Reference;
        Element* Next;

        Reference.Init(Labeled, NULL);
        Next = Target->GetAdjacent(Labeled, ROSUI_NAV_NEXT, &Reference, ROSUI_GA_KEYBOARD_ONLY);
        IsNextTried = true;
        if (Next && Next->GetAbsorbsShortcut())
            Target = Next;
    }

    /* Nothing above takes focus: the next tab stop after it does */
    if (!Target && Labeled->m_Parent)
    {
        Target = Labeled->m_Parent->GetAdjacent(Labeled, ROSUI_NAV_NEXT, NULL,
                                                ROSUI_GA_KEYBOARD_ONLY);
    }

    return Target;
}

bool
WINAPI
HWNDElement::FindShortcutRecursive(
    _In_ unsigned short Key,
    _In_ Element* Start,
    _Out_ Element** Found,
    _Out_ int* IsMultiple,
    _Out_ int* DidWrap,
    _In_ int SearchFlags)
{
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    bool IsDone = false;
    UINT Index;

    if (SearchFlags && RosuiIsEnabledInTree(Start))
    {
        WCHAR Shortcut = Start->GetShortcutChar();

        if (Shortcut && RosuiCharUpper(Shortcut) == Key)
        {
            Element* Target = RosuiShortcutTarget(Start);

            if (Target && Target != *Found)
            {
                if (*Found)
                    *IsMultiple = TRUE;
                else
                    *Found = Target;

                /* The match after the focused one wins, so repeats cycle through them */
                if (*DidWrap)
                {
                    *Found = Target;
                    return true;
                }
                *DidWrap = Target->GetKeyFocused();
            }
        }
    }

    Children = Start->GetChildren(&ChildrenValue);
    for (Index = 0; Children && Index < Children->GetSize() && !IsDone; Index++)
    {
        IsDone = FindShortcutRecursive(Key, Children->GetItem(Index), Found, IsMultiple, DidWrap,
                                       SearchFlags);
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    return IsDone;
}

} // namespace DirectUI
