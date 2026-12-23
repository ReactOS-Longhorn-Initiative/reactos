/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that hosts a child window inside the element tree
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"
#include <windowsx.h>
#include <strsafe.h>

namespace DirectUI
{

unsigned int const (* __ptr32 HWNDHost::g_rgMouseMap)[3];

IClassInfo* HWNDHost::s_pClassInfo;

/* Parent of the hosted control; it receives the control's notifications */
static const WCHAR s_SinkWindowClass[] = L"CtrlNotifySink";

/* SyncRect flags */
#define ROSUI_SYNCRECT_MOVE         0x1
#define ROSUI_SYNCRECT_SIZE         0x2

/* Window messages for a mouse code, by button (none or left, right, middle) */
static const UINT s_MouseMessages[GMOUSE_MAX + 1][3] =
{
    { WM_MOUSEMOVE, WM_MOUSEMOVE, WM_MOUSEMOVE },
    { WM_LBUTTONDOWN, WM_RBUTTONDOWN, WM_MBUTTONDOWN },
    { WM_LBUTTONUP, WM_RBUTTONUP, WM_MBUTTONUP },
    { WM_MOUSEMOVE, WM_MOUSEMOVE, WM_MOUSEMOVE },
    { WM_MOUSEHOVER, WM_MOUSEHOVER, WM_MOUSEHOVER },
    { WM_MOUSEWHEEL, WM_MOUSEWHEEL, WM_MOUSEWHEEL },
};

/* Window messages for the keyboard codes down, up, char, sys down, sys up, sys char */
static const UINT s_KeyMessages[] =
{
    WM_KEYDOWN, WM_KEYUP, WM_CHAR, WM_SYSKEYDOWN, WM_SYSKEYUP, WM_SYSCHAR
};

static PropertyInfoData s_TransparentData;
static PropertyInfoData s_BackgroundOwnerIDData;
static PropertyInfoData s_OptimizeMoveData;
static PropertyInfoData s_ThemeChangedData;

static PropCapability s_BoolType = { ValueType::Bool, 0, UINT_MAX };
static PropCapability s_AtomType = { ValueType::Atom, 0, UINT_MAX };
static PropCapability s_IntType = { ValueType::Int, 0, UINT_MAX };

static PropertyInfo s_TransparentProp =
{
    (const wchar_t*)L"Transparent", 6, 0x20000, &s_BoolType, NULL, Value::GetBoolFalse,
    &s_TransparentData
};

static PropertyInfo s_BackgroundOwnerIDProp =
{
    (const wchar_t*)L"BackgroundOwnerID", 6, 0, &s_AtomType, NULL, Value::GetAtomZero,
    &s_BackgroundOwnerIDData
};

static PropertyInfo s_OptimizeMoveProp =
{
    (const wchar_t*)L"OptimizeMove", 6, 0, &s_BoolType, NULL, Value::GetBoolTrue,
    &s_OptimizeMoveData
};

static PropertyInfo s_ThemeChangedProp =
{
    (const wchar_t*)L"ThemeChanged", 2, 0x30005, &s_IntType, NULL, Value::GetIntZero,
    &s_ThemeChangedData
};

static const PropertyInfo* s_HostProperties[] =
{
    &s_TransparentProp,
    &s_BackgroundOwnerIDProp,
    &s_OptimizeMoveProp,
    &s_ThemeChangedProp
};

/* A property change counts once, at the store the property is read from */
static
bool
RosuiIsPropertyChange(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_ const PropertyInfo* Wanted)
{
    return Property == Wanted && (int)(Property->Flags & 3) == Index;
}

/* Color of a Background or Foreground value, the way the element itself paints it */
static
bool
RosuiGetValueColor(
    _In_ Value* ColorValue,
    _Out_ COLORREF* Color)
{
    if (ColorValue->GetType() == (int)ValueType::Int)
    {
        *Color = ColorFromEnumI(ColorValue->GetInt()) & 0x00FFFFFF;
        return true;
    }

    if (ColorValue->GetType() == (int)ValueType::Color)
    {
        *Color = ColorValue->GetFill()->ref.cr & 0x00FFFFFF;
        return true;
    }
    return false;
}

static
bool
RosuiRegisterSinkClass()
{
    WNDCLASSEXW WindowClass = { sizeof(WindowClass) };

    if (GetClassInfoExW(GetModuleHandleW(NULL), s_SinkWindowClass, &WindowClass))
        return true;

    ZeroMemory(&WindowClass, sizeof(WindowClass));
    WindowClass.cbSize = sizeof(WindowClass);
    WindowClass.style = CS_GLOBALCLASS;
    WindowClass.hInstance = GetModuleHandleW(NULL);
    WindowClass.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    WindowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    WindowClass.lpszClassName = s_SinkWindowClass;
    WindowClass.lpfnWndProc = DefWindowProcW;
    return RegisterClassExW(&WindowClass) != 0;
}

HWNDHost::HWNDHost(
    _In_ const HWNDHost& Other) :
    m_IsCreatePending(Other.m_IsCreatePending),
    m_IsOptimizeMove(Other.m_IsOptimizeMove),
    m_IsMoveDeferred(Other.m_IsMoveDeferred),
    m_CtrlWindow(Other.m_CtrlWindow),
    m_SinkWindow(Other.m_SinkWindow),
    m_CtrlOrgProc(Other.m_CtrlOrgProc),
    m_AccNameWindow(Other.m_AccNameWindow),
    m_IsCtrlAttached(Other.m_IsCtrlAttached),
    m_Bounds(Other.m_Bounds),
    m_Font(Other.m_Font),
    m_BackColor(Other.m_BackColor),
    m_BackBrush(Other.m_BackBrush),
    m_ForeColor(Other.m_ForeColor),
    m_IsForeColorSet(Other.m_IsForeColorSet),
    m_HostFlags(Other.m_HostFlags),
    m_AnimateCount(Other.m_AnimateCount),
    m_IsSentMouseWheel(Other.m_IsSentMouseWheel),
    m_IsHandledMouseWheel(Other.m_IsHandledMouseWheel),
    m_ClientAccessible(Other.m_ClientAccessible),
    m_WindowAccessible(Other.m_WindowAccessible),
    m_ForwardedMouseMsg(Other.m_ForwardedMouseMsg),
    m_ForwardedMouseWParam(Other.m_ForwardedMouseWParam)
{
}

HWNDHost::HWNDHost() :
    m_IsCreatePending(false),
    m_IsOptimizeMove(false),
    m_IsMoveDeferred(false),
    m_CtrlWindow(NULL),
    m_SinkWindow(NULL),
    m_CtrlOrgProc(NULL),
    m_AccNameWindow(NULL),
    m_IsCtrlAttached(FALSE),
    m_Bounds(),
    m_Font(NULL),
    m_BackColor(0),
    m_BackBrush(NULL),
    m_ForeColor(0),
    m_IsForeColorSet(false),
    m_HostFlags(0),
    m_AnimateCount(0),
    m_IsSentMouseWheel(false),
    m_IsHandledMouseWheel(false),
    m_ClientAccessible(NULL),
    m_WindowAccessible(NULL),
    m_ForwardedMouseMsg(0),
    m_ForwardedMouseWParam(0)
{
}

HWNDHost&
HWNDHost::operator=(
    _In_ const HWNDHost& Other)
{
    return *this;
}

HWNDHost::~HWNDHost()
{
    if (m_ClientAccessible)
    {
        m_ClientAccessible->Disconnect();
        m_ClientAccessible->Release();
        m_ClientAccessible = NULL;
    }

    if (m_WindowAccessible)
    {
        m_WindowAccessible->Disconnect();
        m_WindowAccessible->Release();
        m_WindowAccessible = NULL;
    }
}

long
HWNDHost::Initialize(
    _In_ unsigned int HostFlags,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    long hr = Element::Initialize(0, Parent, DeferCookie);

    if (FAILED(hr))
        return hr;

    SetActive(CreateFlags);

    /* The windows come once the element is hosted, see OnHosted */
    m_HostFlags = HostFlags;
    m_IsCreatePending = true;
    m_IsOptimizeMove = true;
    m_SinkWindow = NULL;
    m_CtrlWindow = NULL;
    m_AccNameWindow = NULL;
    m_CtrlOrgProc = NULL;
    SetRectEmpty(&m_Bounds);
    m_Font = NULL;
    m_BackColor = 0;
    m_BackBrush = NULL;
    m_ForeColor = 0;
    m_IsForeColorSet = false;
    m_ClientAccessible = NULL;
    m_IsSentMouseWheel = false;
    m_IsHandledMouseWheel = false;
    return S_OK;
}

void
HWNDHost::Detach()
{
    if (!m_CtrlWindow)
        return;

    if (m_IsCtrlAttached)
        DetachWndProc(m_CtrlWindow, _CtrlWndProc, this);

    /* The control must not keep a font this element is about to delete */
    if (m_Font)
        SendMessageW(m_CtrlWindow, WM_SETFONT, 0, FALSE);

    m_CtrlWindow = NULL;
    m_CtrlOrgProc = NULL;
}

unsigned short
HWNDHost::GetBackgroundOwnerID()
{
    Value* OwnerValue = GetValue(BackgroundOwnerIDProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    unsigned short OwnerId = 0;

    if (OwnerValue->GetType() == (int)ValueType::Atom)
        OwnerId = OwnerValue->GetAtom();

    OwnerValue->Release();
    return OwnerId;
}

HWND
HWNDHost::GetHWNDParent()
{
    return m_SinkWindow;
}

bool
HWNDHost::GetOptimizeMove()
{
    Value* MoveValue = GetValue(OptimizeMoveProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool IsOptimized = true;

    if (MoveValue->GetType() == (int)ValueType::Bool)
        IsOptimized = MoveValue->GetBool();

    MoveValue->Release();
    return IsOptimized;
}

bool
HWNDHost::GetTransparent()
{
    Value* TransparentValue = GetValue(TransparentProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool IsTransparent = false;

    if (TransparentValue->GetType() == (int)ValueType::Bool)
        IsTransparent = TransparentValue->GetBool();

    TransparentValue->Release();
    return IsTransparent;
}

long
HWNDHost::GetClientAccessibleImpl(
    _Outptr_ IAccessible** Accessible)
{
    return GetAccessibleImpl(Accessible, false);
}

long
HWNDHost::SetBackgroundOwnerID(
    _In_opt_z_ const wchar_t* OwnerId)
{
    Value* OwnerValue = Value::CreateAtom(OwnerId);

    if (!OwnerValue)
        return E_OUTOFMEMORY;

    return SetValue(BackgroundOwnerIDProp, ROSUI_PROPERTY_VALUE_LOCAL, OwnerValue);
}

long
HWNDHost::SetOptimizeMove(
    _In_ bool OptimizeMove)
{
    return SetValue(OptimizeMoveProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(OptimizeMove));
}

long
HWNDHost::SetTransparent(
    _In_ bool Transparent)
{
    return SetValue(TransparentProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Transparent));
}

long
WINAPI
HWNDHost::Create(
    _In_ unsigned int HostFlags,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    HWNDHost* NewHost;
    long hr;

    *Result = NULL;

    NewHost = HNewAndZero<HWNDHost>();
    if (!NewHost)
        return E_OUTOFMEMORY;

    hr = NewHost->Initialize(HostFlags, CreateFlags, Parent, DeferCookie);
    if (FAILED(hr))
    {
        NewHost->Destroy(false);
        return hr;
    }

    *Result = NewHost;
    return S_OK;
}

long
WINAPI
HWNDHost::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(ROSUI_HHC_CACHEFONT, 3, Parent, DeferCookie, Result);
}

const PropertyInfo*
WINAPI
HWNDHost::BackgroundOwnerIDProp()
{
    return &s_BackgroundOwnerIDProp;
}

IClassInfo*
WINAPI
HWNDHost::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
HWNDHost::OptimizeMoveProp()
{
    return &s_OptimizeMoveProp;
}

long
WINAPI
HWNDHost::Register()
{
    return RosuiClassInfo<HWNDHost, ElementWithHWND, StandardCreator<HWNDHost>>::Register(
        ROSUI_GLOBAL_CLASS, L"HWNDHost", s_HostProperties, _countof(s_HostProperties), true);
}

void
WINAPI
HWNDHost::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
HWNDHost::ThemeChangedProp()
{
    return &s_ThemeChangedProp;
}

const PropertyInfo*
WINAPI
HWNDHost::TransparentProp()
{
    return &s_TransparentProp;
}

IClassInfo*
HWNDHost::GetClassInfoW()
{
    return s_pClassInfo;
}

long
HWNDHost::GetAccessibleImpl(
    _Outptr_ IAccessible** Accessible)
{
    return GetAccessibleImpl(Accessible, true);
}

bool
HWNDHost::GetKeyFocused()
{
    /* Focus in the element tree only counts while Win32 focus is inside the control as well */
    return Element::GetKeyFocused() && HaveWin32Focus();
}

unsigned int
HWNDHost::MessageCallback(
    _In_ LPGMSG Message)
{
    UINT Code;

    if (Message->Gadget != GetDisplayNode() || Message->Message != DUSER_SYNCADAPTOR)
        return DUSER_RESULT_UNHANDLED;

    if (!m_SinkWindow || !m_CtrlWindow)
        return DUSER_RESULT_UNHANDLED;

    Code = ((SyncAdaptorMsg*)Message)->Code;
    if (Code < ROSUI_SYNC_RECT || Code > ROSUI_SYNC_PARENT)
        return DUSER_RESULT_UNHANDLED;

    SyncRect(ROSUI_SYNCRECT_MOVE | ROSUI_SYNCRECT_SIZE, false);
    return DUSER_RESULT_HANDLED2;
}

void
HWNDHost::OnDestroy()
{
    Element::OnDestroy();

    _DeleteCtrlWnd();
    if (m_SinkWindow)
        DestroyWindow(m_SinkWindow);

    if (m_Font)
    {
        DeleteObject(m_Font);
        m_Font = NULL;
    }

    if (m_BackBrush)
    {
        DeleteObject(m_BackBrush);
        m_BackBrush = NULL;
    }
}

void
HWNDHost::OnEvent(
    _In_ Event* EventInfo)
{
    UID AnimationId = AnimationChange();

    /* Moves are only deferred while an animation runs; the last one to end puts the window back */
    if (EventInfo->nStage == GMF_DIRECT && AnimationId.m_Value &&
        EventInfo->uidType.m_Value == AnimationId.m_Value)
    {
        if (((AnimationChangeEvent*)EventInfo)->fStart)
            m_AnimateCount++;
        else if (m_AnimateCount-- == 1)
            UnvirtualizePosition();
    }

    Element::OnEvent(EventInfo);
}

void
HWNDHost::OnInput(
    _In_ InputEvent* Input)
{
    if (Input->nStage != GMF_DIRECT || !m_CtrlOrgProc || IsDestroyed())
    {
        Element::OnInput(Input);
        return;
    }

    if (Input->nDevice == GINPUT_MOUSE)
    {
        MouseEvent* Mouse = (MouseEvent*)Input;
        RECT ElementRect;
        RECT Inset;
        RECT CtrlRect;
        POINT Point;
        UINT Message;
        WPARAM WParam;
        int Button;

        if (m_HostFlags & ROSUI_HHC_NOMOUSEFORWARD)
            return;

        if (Input->nCode > GMOUSE_MAX)
        {
            Element::OnInput(Input);
            return;
        }

        Button = Mouse->bButton ? Mouse->bButton - 1 : 0;
        if (Button < 0 || Button > 2)
        {
            Element::OnInput(Input);
            return;
        }
        Message = s_MouseMessages[Input->nCode][Button];

        /* Mouse points are in host window pixels; the control wants its own client pixels */
        GetGadgetRect(GetDisplayNode(), &ElementRect, 0);
        GetSinkRect(&ElementRect, &Inset);
        Point.x = Mouse->ptClientPxl.x - Inset.left;
        Point.y = Mouse->ptClientPxl.y - Inset.top;
        if (IsRTL())
        {
            GetWindowRect(m_CtrlWindow, &CtrlRect);
            Point.x = (CtrlRect.right - CtrlRect.left) - Point.x;
        }

        /* A message the control forwarded goes back as it was, double click and wheel included */
        if (m_ForwardedMouseMsg)
        {
            WParam = m_ForwardedMouseWParam;
            if (Message == m_ForwardedMouseMsg - 2 &&
                (Message == WM_LBUTTONDOWN || Message == WM_RBUTTONDOWN || Message == WM_MBUTTONDOWN) &&
                (GetClassLongPtrW(m_CtrlWindow, GCL_STYLE) & CS_DBLCLKS))
            {
                Message = m_ForwardedMouseMsg;
            }
            m_ForwardedMouseMsg = 0;
        }
        else
        {
            WParam = 0;
            if (Input->uModifiers & GMODIFIER_LBUTTON)
                WParam |= MK_LBUTTON;
            if (Input->uModifiers & GMODIFIER_RBUTTON)
                WParam |= MK_RBUTTON;
            if (Input->uModifiers & GMODIFIER_MBUTTON)
                WParam |= MK_MBUTTON;
            if (Input->uModifiers & GMODIFIER_CONTROL)
                WParam |= MK_CONTROL;
            if (Input->uModifiers & GMODIFIER_SHIFT)
                WParam |= MK_SHIFT;
        }

        if (Input->nCode == GMOUSE_HOVER)
            WParam = 0;

        if (Input->nCode == GMOUSE_WHEEL)
        {
            /* The control may bubble the wheel back up; the sink then reports it unhandled */
            if (!m_IsSentMouseWheel)
            {
                m_IsSentMouseWheel = true;
                m_IsHandledMouseWheel = true;
                CallWindowProcW(m_CtrlOrgProc, m_CtrlWindow, Message, WParam,
                                MAKELPARAM(Point.x, Point.y));
                Input->fHandled = m_IsHandledMouseWheel;
                m_IsSentMouseWheel = false;
            }
            return;
        }

        CallWindowProcW(m_CtrlOrgProc, m_CtrlWindow, Message, WParam, MAKELPARAM(Point.x, Point.y));
        Input->fHandled = true;
        return;
    }

    if (Input->nDevice == GINPUT_KEYBOARD)
    {
        KeyboardEvent* Key = (KeyboardEvent*)Input;

        if (m_HostFlags & ROSUI_HHC_NOKEYBOARDFORWARD)
            return;

        if (Input->nCode >= _countof(s_KeyMessages))
        {
            Element::OnInput(Input);
            return;
        }

        if (!CallWindowProcW(m_CtrlOrgProc, m_CtrlWindow, s_KeyMessages[Input->nCode],
                             (WPARAM)Key->ch, MAKELPARAM(Key->cRep, Key->wFlags)))
        {
            Input->fHandled = true;
        }
        return;
    }

    Element::OnInput(Input);
}

void
HWNDHost::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    if (m_CtrlWindow)
    {
        if (RosuiIsPropertyChange(Property, Index, FontFaceProp()) ||
            RosuiIsPropertyChange(Property, Index, FontSizeProp()) ||
            RosuiIsPropertyChange(Property, Index, FontWeightProp()) ||
            RosuiIsPropertyChange(Property, Index, FontStyleProp()) ||
            RosuiIsPropertyChange(Property, Index, FontQualityProp()))
        {
            SyncFont();
        }
        else if (RosuiIsPropertyChange(Property, Index, BackgroundProp()))
        {
            SyncBackground();
        }
        else if (RosuiIsPropertyChange(Property, Index, ForegroundProp()))
        {
            SyncForeground();
        }
        else if (RosuiIsPropertyChange(Property, Index, ContentProp()))
        {
            SyncText();
        }
        else if (RosuiIsPropertyChange(Property, Index, VisibleProp()) ||
                 RosuiIsPropertyChange(Property, Index, ExtentProp()) ||
                 RosuiIsPropertyChange(Property, Index, LayoutPosProp()))
        {
            SyncVisible();
        }
        else if (RosuiIsPropertyChange(Property, Index, DirectionProp()))
        {
            SyncDirection();
        }
        else if (RosuiIsPropertyChange(Property, Index, AccNameProp()))
        {
            if (m_AccNameWindow)
            {
                Value* NameValue = NULL;
                const wchar_t* Name = GetAccName(&NameValue);

                SetWindowTextW(m_AccNameWindow, Name);
                if (NameValue)
                    NameValue->Release();
            }
        }
        else if (RosuiIsPropertyChange(Property, Index, BorderThicknessProp()) ||
                 RosuiIsPropertyChange(Property, Index, PaddingProp()))
        {
            UnvirtualizePosition();
        }

        /* Key focus set on the element moves Win32 focus into the control */
        if (RosuiIsPropertyChange(Property, Index, KeyFocusedProp()) && NewValue &&
            NewValue->GetType() == (int)ValueType::Bool && NewValue->GetBool())
        {
            HWND Focus = GetFocus();

            if (Focus != m_CtrlWindow && !IsChild(m_CtrlWindow, Focus))
                SetFocus(m_CtrlWindow);
        }
    }

    if (RosuiIsPropertyChange(Property, Index, OptimizeMoveProp()))
    {
        m_IsOptimizeMove = NewValue && NewValue->GetType() == (int)ValueType::Bool &&
                           NewValue->GetBool();
        if (!m_IsOptimizeMove && m_CtrlWindow)
            UnvirtualizePosition();
    }

    if (Property != KeyFocusedProp() || Index != ROSUI_PROPERTY_VALUE_SPECIFIED)
        Element::OnPropertyChanged(Property, Index, OldValue, NewValue);
}

void
HWNDHost::Paint(
    _In_ HDC Dc,
    _In_ LPCRECT Bounds,
    _In_opt_ LPCRECT Invalid,
    _Out_opt_ LPRECT SkipBorder,
    _Out_opt_ LPRECT SkipContent)
{
    RECT Content = *Bounds;
    POINT Origin;

    Element::Paint(Dc, Bounds, Invalid, SkipBorder, &Content);
    if (SkipContent)
        *SkipContent = Content;

    if (!m_CtrlWindow)
        return;

    /* While a move is deferred the window sits off screen, so its image is drawn here instead */
    if (m_IsMoveDeferred)
    {
        if (!RectVisible(Dc, &Content))
            return;

        if (IsRTL())
        {
            HDC BufferDc = CreateCompatibleDC(Dc);
            HBITMAP Buffer;
            HGDIOBJ OldBitmap;

            if (!BufferDc)
                return;

            Buffer = CreateCompatibleBitmap(Dc, Content.right - Content.left,
                                            Content.bottom - Content.top);
            if (Buffer)
            {
                OldBitmap = SelectObject(BufferDc, Buffer);
                PrintRTLControl(Dc, BufferDc, Content);
                SelectObject(BufferDc, OldBitmap);
                DeleteObject(Buffer);
            }
            DeleteDC(BufferDc);
        }
        else
        {
            OffsetWindowOrgEx(Dc, -Content.left, -Content.top, &Origin);
            SendMessageW(m_SinkWindow, WM_PRINT, (WPARAM)Dc,
                         PRF_CHILDREN | PRF_CLIENT | PRF_ERASEBKGND | PRF_NONCLIENT);
            SetWindowOrgEx(Dc, Origin.x, Origin.y, NULL);
        }
    }
    else if (m_HostFlags & ROSUI_HHC_SYNCPAINT)
    {
        UpdateWindow(m_CtrlWindow);
    }
}

void
HWNDHost::SetKeyFocus()
{
    LRESULT Result;

    /* Element focus already here but Win32 focus elsewhere: drop it so it can be set again */
    if (GetKeyWithin() && !HaveWin32Focus())
        ForwardGadgetMessage(GetDisplayNode(), WM_KILLFOCUS, 0, 0, &Result);

    Element::SetKeyFocus();
}

void
HWNDHost::SetWindowDirection(
    _In_ HWND Window)
{
    LONG ExStyle = GetWindowLongW(Window, GWL_EXSTYLE);

    if (IsRTL())
        ExStyle |= WS_EX_LAYOUTRTL;
    else
        ExStyle &= ~WS_EX_LAYOUTRTL;

    SetWindowLongW(Window, GWL_EXSTYLE, ExStyle);
}

HWND
HWNDHost::GetHWND()
{
    return m_CtrlWindow;
}

bool
HWNDHost::OnMessage(
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    return false;
}

bool
HWNDHost::OnNotify(
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    return false;
}

bool
HWNDHost::OnSysChar(
    _In_ wchar_t Char)
{
    return false;
}

bool
HWNDHost::OnSinkThemeChanged(
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    /* Bit 1 of lParam marks the copy this host sends on to the control */
    if (!(lParam & 2))
        return true;

    SyncColorsAndFonts();
    SendMessageW(m_CtrlWindow, uMsg, wParam, lParam | 2);
    SetThemeChanged((int)wParam);
    return false;
}

bool
HWNDHost::OnCtrlThemeChanged(
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    /* Only the copy the sink sent on reaches the control */
    return !(lParam & 2);
}

void
HWNDHost::OnWindowStyleChanged(
    _In_ WPARAM StyleType,
    _In_ const STYLESTRUCT* Style)
{
    bool IsRTLWindow;

    if ((int)StyleType != GWL_EXSTYLE)
        return;

    if (((Style->styleOld & WS_EX_LAYOUTRTL) != 0) == ((Style->styleNew & WS_EX_LAYOUTRTL) != 0))
        return;

    IsRTLWindow = (Style->styleNew & WS_EX_LAYOUTRTL) != 0;
    if (IsRTLWindow != IsRTL())
        SetDirection(IsRTLWindow ? 1 : 0);
}

int
HWNDHost::OnAdjustWindowSize(
    _In_ int Width,
    _In_ int Height,
    _In_ unsigned int Flags)
{
    return SetWindowPos(m_CtrlWindow, NULL, 0, 0, Width, Height, Flags);
}

void
WINAPI
HWNDHost::AttachCtrlSubclassProc(
    _In_ HWND Window)
{
    LONG_PTR OldProc = SetWindowLongPtrW(Window, GWLP_WNDPROC, (LONG_PTR)CtrlSubclassProc);

    SetWindowLongPtrW(Window, GWLP_USERDATA, OldProc);
}

LRESULT
WINAPI
HWNDHost::CtrlSubclassProc(
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    WNDPROC OldProc = (WNDPROC)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    LRESULT Result = CallWindowProcW(OldProc, hWnd, uMsg, wParam, lParam);

    /* The control takes arrows and characters, so dialog navigation leaves it alone */
    if (uMsg == WM_GETDLGCODE)
    {
        Result |= DLGC_WANTARROWS | DLGC_WANTTAB;
        if (lParam && (((MSG*)lParam)->message == WM_CHAR || ((MSG*)lParam)->message == WM_SYSCHAR))
            Result |= DLGC_WANTALLKEYS;
    }
    return Result;
}

void
HWNDHost::PrintRTLControl(
    _In_ HDC TargetDc,
    _In_ HDC ControlDc,
    _In_ const RECT& Bounds)
{
    int Width = Bounds.right - Bounds.left;
    int Height = Bounds.bottom - Bounds.top;
    POINT Origin;
    int OldMode;

    /* Mirrored controls print right to left, so they go through an unmirrored buffer */
    BitBlt(ControlDc, 0, 0, Width, Height, TargetDc, Bounds.left, Bounds.top, SRCCOPY);
    OldMode = SetBkMode(ControlDc, GetBkMode(TargetDc));
    OffsetWindowOrgEx(ControlDc, -Width, 0, &Origin);
    SendMessageW(m_SinkWindow, WM_PRINT, (WPARAM)ControlDc,
                 PRF_CHILDREN | PRF_CLIENT | PRF_ERASEBKGND | PRF_NONCLIENT);
    SetWindowOrgEx(ControlDc, Origin.x, Origin.y, NULL);
    SetBkMode(ControlDc, OldMode);
    BitBlt(TargetDc, Bounds.left, Bounds.top, Width, Height, ControlDc, 0, 0, SRCCOPY);
}

long
HWNDHost::SetThemeChanged(
    _In_ int ThemeChanged)
{
    Value* ThemeValue = Value::CreateInt(ThemeChanged);

    if (!ThemeValue)
        return E_OUTOFMEMORY;

    return SetValue(ThemeChangedProp, ROSUI_PROPERTY_VALUE_LOCAL, ThemeValue);
}

void
HWNDHost::SyncBackground()
{
    Value* BackValue;
    COLORREF Color;

    if (IsDestroyed())
        return;

    m_BackColor = 0;
    if (m_BackBrush)
    {
        DeleteObject(m_BackBrush);
        m_BackBrush = NULL;
    }

    BackValue = GetValue(BackgroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (BackValue)
    {
        if (RosuiGetValueColor(BackValue, &Color))
        {
            m_BackColor = Color;
            m_BackBrush = CreateSolidBrush(Color);
        }
        BackValue->Release();
    }

    if (!GetTransparent())
        RedrawWindow(m_CtrlWindow, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void
HWNDHost::SyncDirection()
{
    if (IsDestroyed())
        return;

    SetWindowDirection(m_SinkWindow);
    SetWindowDirection(m_CtrlWindow);
}

void
HWNDHost::SyncFont()
{
    Value* FaceValue = NULL;
    const wchar_t* Face;
    FontCache* Cache;
    HFONT Font;

    if (IsDestroyed())
        return;

    Face = (const wchar_t*)GetFontFace(&FaceValue);

    if (m_HostFlags & ROSUI_HHC_CACHEFONT)
    {
        /* This host owns its font, the control only borrows it */
        if (m_Font)
        {
            DeleteObject(m_Font);
            m_Font = NULL;
        }
        m_Font = GetFont();
        SendMessageW(m_CtrlWindow, WM_SETFONT, (WPARAM)m_Font, TRUE);
    }
    else
    {
        Cache = GetFontCache();
        if (Cache)
        {
            Font = Cache->CheckOutFont(Face, GetFontSize(), GetFontWeight(), GetFontStyle(),
                                       GetFontQuality(), 0);
            SendMessageW(m_CtrlWindow, WM_SETFONT, (WPARAM)Font, TRUE);
            Cache->CheckInFont();
        }
    }

    if (FaceValue)
        FaceValue->Release();
}

void
HWNDHost::SyncForeground()
{
    Value* ForeValue;
    COLORREF Color;

    if (IsDestroyed())
        return;

    m_IsForeColorSet = false;
    m_ForeColor = 0;

    ForeValue = GetValue(ForegroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (ForeValue)
    {
        if (RosuiGetValueColor(ForeValue, &Color))
        {
            m_IsForeColorSet = true;
            m_ForeColor = Color;
        }
        ForeValue->Release();
    }

    RedrawWindow(m_CtrlWindow, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void
HWNDHost::SyncParent()
{
    SyncRect(ROSUI_SYNCRECT_MOVE | ROSUI_SYNCRECT_SIZE, false);
}

void
HWNDHost::SyncRect(
    _In_ unsigned int Flags,
    _In_ bool ForceSync)
{
    RECT ElementRect;
    RECT Sink;
    UINT PosFlags;
    bool IsResized;
    int Width;
    int Height;

    GetGadgetRect(GetDisplayNode(), &ElementRect, 0);
    GetSinkRect(&ElementRect, &Sink);

    if ((EqualRect(&ElementRect, &m_Bounds) && !ForceSync) || IsDestroyed() || !GetVisible() ||
        !VerifyParentage())
    {
        ApplySinkRegion(&Sink, ForceSync);
        return;
    }

    IsResized = (ElementRect.right - ElementRect.left) != (m_Bounds.right - m_Bounds.left) ||
                (ElementRect.bottom - ElementRect.top) != (m_Bounds.bottom - m_Bounds.top);
    m_Bounds = ElementRect;

    PosFlags = SWP_NOZORDER | SWP_NOACTIVATE;
    if (!(Flags & ROSUI_SYNCRECT_MOVE))
        PosFlags |= SWP_NOMOVE;
    if (!IsResized)
        PosFlags |= SWP_NOSIZE;

    Width = Sink.right - Sink.left;
    Height = Sink.bottom - Sink.top;

    if (!m_IsMoveDeferred)
    {
        /* During an animation a plain move parks the window off screen and paints its image */
        if (!IsResized && m_AnimateCount && m_IsOptimizeMove)
        {
            m_IsMoveDeferred = true;
            SetWindowPos(m_SinkWindow, NULL, 0, -Height, -Width, -Height,
                         PosFlags & ~(SWP_NOMOVE | SWP_NOSIZE));
            ApplySinkRegion(&Sink, ForceSync);
            return;
        }
        SetWindowPos(m_SinkWindow, NULL, Sink.left, Sink.top, Width, Height, PosFlags);
    }

    if (IsResized)
        OnAdjustWindowSize(Width, Height, PosFlags | SWP_NOMOVE);

    ApplySinkRegion(&Sink, ForceSync);
}

void
HWNDHost::SyncStyle()
{
}

void
HWNDHost::SyncText()
{
    Value* ContentValue = NULL;
    const wchar_t* Content;
    wchar_t* WindowText;
    int Length;

    if (IsDestroyed() || !(m_HostFlags & ROSUI_HHC_SYNCTEXT))
        return;

    Length = GetWindowTextLengthW(m_CtrlWindow) + 1;
    WindowText = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, Length * sizeof(*WindowText));
    if (!WindowText)
        return;

    GetWindowTextW(m_CtrlWindow, WindowText, Length);

    Content = GetContentString(&ContentValue);
    if (!Content)
        Content = L"";

    /* Setting the same text again would move the caret and reset the selection */
    if (wcscmp(WindowText, Content) != 0)
        SetWindowTextW(m_CtrlWindow, Content);

    if (ContentValue)
        ContentValue->Release();
    HeapFree(GetProcessHeap(), 0, WindowText);
}

void
HWNDHost::SyncVisible()
{
    Value* ExtentValue = NULL;
    const SIZE* Extent;
    bool IsShown;

    if (IsDestroyed())
        return;

    IsShown = GetVisible() && IsHosted() && GetLayoutPos() != ROSUI_LP_NONE;
    if (IsShown)
    {
        Extent = GetExtent(&ExtentValue);
        if (ExtentValue)
        {
            if (Extent && (!Extent->cx || !Extent->cy) && ExtentValue->GetType() == (int)ValueType::Size)
                IsShown = false;
            ExtentValue->Release();
        }
    }

    if (!IsShown)
    {
        ShowWindow(m_SinkWindow, SW_HIDE);
        return;
    }

    SyncRect(ROSUI_SYNCRECT_MOVE | ROSUI_SYNCRECT_SIZE, false);
    ShowWindow(m_SinkWindow, SW_SHOW);
}

int
HWNDHost::VerifyParentage()
{
    Element* Root;

    /* The window has to sit in the window of the tree it belongs to */
    if (!IsHosted())
        return 0;

    Root = GetRoot();
    return Root && Root->GetClassInfoW() &&
           Root->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr());
}

HWND
HWNDHost::CreateAccNameLabel(
    _In_ HWND Window)
{
    Value* NameValue = NULL;
    const wchar_t* Name = GetAccName(&NameValue);

    /* Screen readers name the control after the static label created before it */
    m_AccNameWindow = CreateWindowExW(WS_EX_TRANSPARENT, L"static", Name,
                                      WS_CHILD | WS_VISIBLE | SS_LEFT | WS_GROUP, 0, 0, 0, 0,
                                      Window, (HMENU)this, NULL, NULL);
    if (NameValue)
        NameValue->Release();
    return m_AccNameWindow;
}

Element*
HWNDHost::GetBackgroundOwner()
{
    Element* Owner = NULL;
    Element* Current = this;
    unsigned short OwnerId = GetBackgroundOwnerID();
    Value* BackValue;
    COLORREF Color;

    if (OwnerId && GetRoot())
    {
        Owner = GetRoot()->FindDescendent(OwnerId);
        if (Owner)
            return Owner;
    }

    /* The nearest element that paints a visible background draws behind the control */
    if (GetTransparent())
        Current = Current->GetParent();

    for (; Current && !Owner; Current = Current->GetParent())
    {
        if (!Current->GetAlpha())
            continue;

        /* Element colors carry no alpha here, so any color or graphic paints */
        BackValue = Current->GetValue(BackgroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
        if (BackValue->GetType() == (int)ValueType::Graphic || RosuiGetValueColor(BackValue, &Color))
            Owner = Current;
        BackValue->Release();
    }
    return Owner;
}

HFONT
HWNDHost::GetFont()
{
    Value* FaceValue = NULL;
    const wchar_t* Face = (const wchar_t*)GetFontFace(&FaceValue);
    int Style = GetFontStyle();
    LOGFONTW Font;

    ZeroMemory(&Font, sizeof(Font));
    Font.lfHeight = GetFontSize();
    Font.lfWeight = GetFontWeight();
    Font.lfItalic = (Style & 1) != 0;
    Font.lfUnderline = (Style & 2) != 0;
    Font.lfStrikeOut = (Style & 4) != 0;
    Font.lfCharSet = DEFAULT_CHARSET;
    Font.lfQuality = (BYTE)GetFontQuality();
    StringCchCopyW(Font.lfFaceName, _countof(Font.lfFaceName), Face ? Face : L"");

    if (FaceValue)
        FaceValue->Release();
    return CreateFontIndirectW(&Font);
}

bool
HWNDHost::GetStaticColor(
    _In_ HDC Dc,
    _Out_ HBRUSH* Brush)
{
    bool IsHandled = false;

    *Brush = NULL;
    if (!Dc)
        return false;

    if (m_IsForeColorSet)
        SetTextColor(Dc, m_ForeColor);

    if (m_BackBrush)
    {
        SetBkColor(Dc, m_BackColor);
        SetBkMode(Dc, TRANSPARENT);
        *Brush = m_BackBrush;
        IsHandled = true;
    }
    return IsHandled;
}

int
HWNDHost::GetThemeChanged()
{
    Value* ThemeValue = GetValue(ThemeChangedProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int ThemeChanged = 0;

    if (ThemeValue->GetType() == (int)ValueType::Int)
        ThemeChanged = ThemeValue->GetInt();

    ThemeValue->Release();
    return ThemeChanged;
}

bool
HWNDHost::IsMoveDeferred()
{
    return m_IsMoveDeferred;
}

void
HWNDHost::OnHosted(
    _In_ Element* NewRoot)
{
    HWND HostWindow = NULL;
    DeferCycle* Cycle;

    Element::OnHosted(NewRoot);

    if (NewRoot && NewRoot->GetClassInfoW() &&
        NewRoot->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr()))
    {
        HostWindow = static_cast<HWNDElement*>(NewRoot)->GetHWND();
    }

    if (!m_IsCreatePending)
    {
        /* Moving between trees only moves the window */
        if (m_SinkWindow)
        {
            SetParent(m_SinkWindow, HostWindow);
            SyncRect(ROSUI_SYNCRECT_MOVE | ROSUI_SYNCRECT_SIZE, false);
        }
    }
    else
    {
        m_IsCreatePending = false;
        if (!RosuiRegisterSinkClass())
            return;

        m_SinkWindow = CreateWindowExW(IsRTL() ? WS_EX_LAYOUTRTL : 0, s_SinkWindowClass, NULL,
                                       WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, 0, 0,
                                       HostWindow, NULL, NULL, NULL);
        if (!m_SinkWindow)
            return;

        AttachWndProcW(m_SinkWindow, _SinkWndProc, this);

        _DeleteCtrlWnd();
        m_CtrlWindow = CreateHWND(m_SinkWindow);
        if (!m_CtrlWindow)
            return;

        m_CtrlOrgProc = (WNDPROC)GetWindowLongPtrW(m_CtrlWindow, GWLP_WNDPROC);
        if (!m_CtrlOrgProc)
            return;

        m_IsCtrlAttached = AttachWndProcW(m_CtrlWindow, _CtrlWndProc, this);

        /* duser now reports every placement change of this gadget, see MessageCallback */
        SetGadgetStyle(GetDisplayNode(), GS_ADAPTOR, GS_ADAPTOR);
        SyncRect(ROSUI_SYNCRECT_MOVE | ROSUI_SYNCRECT_SIZE, false);
        SyncText();
    }

    if (m_SinkWindow && m_CtrlWindow)
    {
        SyncFont();
        SyncBackground();
        SyncForeground();
        SyncVisible();
    }

    Cycle = GetDeferObject();
    if (Cycle)
        _SetGroupChanges(this, 1, Cycle);
}

void
HWNDHost::OnUnHosted(
    _In_ Element* OldRoot)
{
    Element::OnUnHosted(OldRoot);

    if (m_SinkWindow)
    {
        ShowWindow(m_SinkWindow, SW_HIDE);
        SetParent(m_SinkWindow, NULL);
    }
}

HWND
HWNDHost::CreateHWND(
    _In_ HWND Parent)
{
    return NULL;
}

bool
HWNDHost::EraseBkgnd(
    _In_ HDC Dc,
    _Out_ LRESULT* Result)
{
    Element* Owner;
    HWND SinkParent;
    POINT Offset = { 0, 0 };
    POINT Origin;
    RECT Window;
    RECT OwnerBounds;
    RECT HostBounds;
    RECT Content;
    bool IsErased = false;

    if (!Dc)
        return false;

    Owner = GetBackgroundOwner();
    if (!Owner)
        return false;

    /* Paint the owner's background into the control's DC, positioned as the sink sits */
    SinkParent = ::GetParent(m_SinkWindow);
    if (m_IsMoveDeferred)
    {
        GetSinkRect(&m_Bounds, &Window);
        Offset.x = Window.left;
        Offset.y = Window.top;
    }
    else
    {
        if (IsRTL())
        {
            GetWindowRect(m_SinkWindow, &Window);
            Offset.x = Window.right - Window.left;
        }
        MapWindowPoints(m_SinkWindow, SinkParent, &Offset, 1);
    }

    OffsetWindowOrgEx(Dc, Offset.x, Offset.y, &Origin);
    if (SUCCEEDED(Owner->GetRootRelativeBounds(&OwnerBounds)) &&
        SUCCEEDED(GetRootRelativeBounds(&HostBounds)))
    {
        if (Owner == this)
            Element::Paint(Dc, &OwnerBounds, &HostBounds, NULL, &Content);
        else
            Owner->Paint(Dc, &OwnerBounds, &HostBounds, NULL, NULL);

        IsErased = true;
        *Result = TRUE;
    }
    SetWindowOrgEx(Dc, Origin.x, Origin.y, NULL);
    return IsErased;
}

BOOL
__stdcall
HWNDHost::_CtrlWndProc(
    _In_ void* This,
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    HWNDHost* Host = (HWNDHost*)This;
    IAccessible* Accessible;
    POINT Point;

    switch (uMsg)
    {
        case WM_GETOBJECT:
            *Result = 0;
            if (lParam != OBJID_WINDOW && lParam != OBJID_CLIENT)
                return FALSE;

            Accessible = NULL;
            if (FAILED(lParam == OBJID_WINDOW ? Host->GetAccessibleImpl(&Accessible) :
                                                Host->GetAccessibleImpl(&Accessible, false)))
            {
                return FALSE;
            }

            *Result = LresultFromObject(IID_IAccessible, wParam, Accessible);
            Accessible->Release();
            return TRUE;

        case WM_DESTROY:
            Host->m_CtrlWindow = NULL;
            Host->m_CtrlOrgProc = NULL;
            return FALSE;

        case WM_STYLECHANGED:
            Host->OnWindowStyleChanged(wParam, (const STYLESTRUCT*)lParam);
            return FALSE;

        case WM_SETFOCUS:
            if (!(Host->m_HostFlags & ROSUI_HHC_NOKEYBOARDFORWARD))
                Host->SetKeyFocus();
            return FALSE;

        case WM_KILLFOCUS:
        case WM_CAPTURECHANGED:
            if (!(Host->m_HostFlags & ROSUI_HHC_NOKEYBOARDFORWARD))
                ForwardGadgetMessage(Host->GetDisplayNode(), uMsg, wParam, lParam, Result);
            return FALSE;

        case WM_SYSCHAR:
            if (Host->OnSysChar((wchar_t)wParam))
                return FALSE;
            /* Fall through */
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_CHAR:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            /* Keys go through the element tree first and come back in OnInput */
            if (!(Host->m_HostFlags & ROSUI_HHC_NOKEYBOARDFORWARD))
                return ForwardGadgetMessage(Host->GetDisplayNode(), uMsg, wParam, lParam, Result);
            return FALSE;

        case WM_THEMECHANGED:
            return Host->OnCtrlThemeChanged(uMsg, wParam, lParam, Result);
    }

    if ((uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST) || uMsg == WM_MOUSEHOVER ||
        uMsg == WM_MOUSELEAVE)
    {
        if (Host->m_HostFlags & ROSUI_HHC_NOMOUSEFORWARD)
            return FALSE;

        /* Gadget input is in host window pixels */
        Point.x = GET_X_LPARAM(lParam);
        Point.y = GET_Y_LPARAM(lParam);
        MapWindowPoints(hWnd, ::GetParent(Host->m_SinkWindow), &Point, 1);

        Host->m_ForwardedMouseMsg = uMsg;
        Host->m_ForwardedMouseWParam = wParam;
        if (ForwardGadgetMessage(Host->GetDisplayNode(), uMsg, wParam, MAKELPARAM(Point.x, Point.y),
                                 Result))
        {
            return TRUE;
        }

        /* Not routed through the tree, so the control handles it as usual */
        Host->m_ForwardedMouseMsg = 0;
        return FALSE;
    }

    return Host->OnMessage(uMsg, wParam, lParam, Result);
}

BOOL
WINAPI
HWNDHost::_SinkWndProc(
    _In_ void* This,
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    HWNDHost* Host = (HWNDHost*)This;

    /* A wheel the control passed up while OnInput sent it was not used by the control */
    if (Host->m_IsSentMouseWheel && uMsg == WM_MOUSEWHEEL)
    {
        Host->m_IsHandledMouseWheel = false;
        return TRUE;
    }

    if (Host->OnMessage(uMsg, wParam, lParam, Result))
        return TRUE;

    switch (uMsg)
    {
        case WM_NOTIFY:
        case WM_COMMAND:
            return Host->OnNotify(uMsg, wParam, lParam, Result);

        case WM_CTLCOLORSTATIC:
            return Host->GetStaticColor((HDC)wParam, (HBRUSH*)Result);

        case WM_PRINTCLIENT:
            /* The background owner already painted under the control */
            if (Host->GetBackgroundOwner())
            {
                *Result = 1;
                return TRUE;
            }
            return FALSE;

        case WM_THEMECHANGED:
            return Host->OnSinkThemeChanged(uMsg, wParam, lParam, Result);

        case WM_DESTROY:
            UiaOnDestroySink(hWnd);
            Host->m_SinkWindow = NULL;
            return FALSE;

        case WM_ERASEBKGND:
            return Host->EraseBkgnd((HDC)wParam, Result);

        case WM_SYSCOLORCHANGE:
            Host->SyncColorsAndFonts();
            return FALSE;

        case WM_SETTINGCHANGE:
            if (wParam == 0 || wParam == 1)
                return FALSE;

            if (wParam == SPI_SETDESKWALLPAPER)
            {
                /* A transparent host shows whatever is behind it, the wallpaper included */
                if (!Host->IsDestroyed() && Host->GetTransparent())
                {
                    Host->SyncBackground();
                    Host->SyncForeground();
                }
            }
            else
            {
                Host->SyncColorsAndFonts();
            }
            return FALSE;
    }
    return FALSE;
}

void
HWNDHost::ApplySinkRegion(
    _In_ RECT const* Bounds,
    _In_ bool Force)
{
    HRGN Region;
    RECT NewBox;
    RECT OldBox;
    int Kind;

    if (m_IsMoveDeferred)
        return;

    Region = CreateRectRgn(0, 0, 0, 0);
    if (!Region)
        return;

    /* The sink shows only the part of the gadget that is visible */
    if (GetGadgetRgn(GetDisplayNode(), 0, Region, 0))
    {
        OffsetRgn(Region, -Bounds->left, -Bounds->top);
        Kind = GetRgnBox(Region, &NewBox);
        if (Kind == NULLREGION)
        {
            if (GetWindowRgnBox(m_SinkWindow, &OldBox) != NULLREGION && SetWindowRgn(m_SinkWindow, Region, TRUE))
                Region = NULL;
        }
        else if (Kind == SIMPLEREGION && GetWindowRgnBox(m_SinkWindow, &OldBox) == SIMPLEREGION &&
                 EqualRect(&OldBox, &NewBox))
        {
            /* Same region as before */
        }
        else if (SetWindowRgn(m_SinkWindow, Region, TRUE))
        {
            Region = NULL;
        }
    }

    if (Region)
        DeleteObject(Region);
}

long
HWNDHost::GetAccessibleImpl(
    _Outptr_ IAccessible** Accessible,
    _In_ bool IsWindow)
{
    IAccessible* Default;
    LRESULT Object;
    HRESULT hr;

    if (!Accessible)
        return E_INVALIDARG;

    *Accessible = NULL;
    if (!GetAccessible())
        return E_FAIL;

    if (IsWindow)
    {
        if (!m_WindowAccessible)
        {
            hr = CreateStdAccessibleObject(m_CtrlWindow, OBJID_WINDOW, IID_IAccessible,
                                           (void**)&Default);
            if (FAILED(hr))
                return hr;

            hr = HWNDHostAccessible::Create(this, Default, &m_WindowAccessible);
            Default->Release();
            if (FAILED(hr))
                return hr;
        }
        return m_WindowAccessible->QueryInterface(IID_IAccessible, (void**)Accessible);
    }

    if (!m_ClientAccessible)
    {
        /* The control may serve its own client object, otherwise the standard one stands in */
        Object = CallWindowProcW(m_CtrlOrgProc, m_CtrlWindow, WM_GETOBJECT, (WPARAM)-1, OBJID_CLIENT);
        hr = ObjectFromLresult(Object, IID_IAccessible, (WPARAM)-1, (void**)&Default);
        if (FAILED(hr))
        {
            hr = CreateStdAccessibleObject(m_CtrlWindow, OBJID_CLIENT, IID_IAccessible,
                                           (void**)&Default);
            if (FAILED(hr))
                return hr;
        }

        hr = HWNDHostClientAccessible::Create(this, Default, &m_ClientAccessible);
        Default->Release();
        if (FAILED(hr))
            return hr;
    }
    return m_ClientAccessible->QueryInterface(IID_IAccessible, (void**)Accessible);
}

void
HWNDHost::GetSinkRect(
    _In_ RECT const* Bounds,
    _Out_ LPRECT SinkRect)
{
    Value* BorderValue = NULL;
    Value* PaddingValue = NULL;
    const RECT* Border = GetBorderThickness(&BorderValue);
    const RECT* Padding = GetPadding(&PaddingValue);
    RECT Inset;

    Inset.left = Border->left + Padding->left;
    Inset.top = Border->top + Padding->top;
    Inset.right = Border->right + Padding->right;
    Inset.bottom = Border->bottom + Padding->bottom;

    if (BorderValue)
        BorderValue->Release();
    if (PaddingValue)
        PaddingValue->Release();

    /* Mirrored elements keep their left inset on the right */
    if (IsRTL())
    {
        LONG Left = Inset.left;

        Inset.left = Inset.right;
        Inset.right = Left;
    }

    *SinkRect = *Bounds;
    SinkRect->left += Inset.left;
    SinkRect->top += Inset.top;
    SinkRect->right -= Inset.right;
    SinkRect->bottom -= Inset.bottom;

    if (SinkRect->right < SinkRect->left)
        SinkRect->right = SinkRect->left;
    if (SinkRect->bottom < SinkRect->top)
        SinkRect->bottom = SinkRect->top;
}

bool
HWNDHost::HaveWin32Focus()
{
    HWND Focus = GetFocus();

    return Focus == m_SinkWindow || IsChild(m_SinkWindow, Focus);
}

void
HWNDHost::SyncColorsAndFonts()
{
    SyncFont();
    SyncBackground();
    SyncForeground();
}

void
HWNDHost::UnvirtualizePosition()
{
    RECT Sink;

    if (!m_IsMoveDeferred)
        return;

    m_IsMoveDeferred = false;
    GetSinkRect(&m_Bounds, &Sink);
    SetWindowPos(m_SinkWindow, NULL, Sink.left, Sink.top, Sink.right - Sink.left,
                 Sink.bottom - Sink.top, SWP_NOZORDER | SWP_NOACTIVATE);
    ApplySinkRegion(&Sink, false);
}

void
HWNDHost::_DeleteCtrlWnd()
{
    HWND CtrlWindow = m_CtrlWindow;

    if (!CtrlWindow)
        return;

    Detach();
    DestroyWindow(CtrlWindow);
}

} // namespace DirectUI
