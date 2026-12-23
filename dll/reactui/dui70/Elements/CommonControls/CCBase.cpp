/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Base class for hosted Win32 common controls
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* CCBase::s_pClassInfo;

static PropertyInfoData s_WinStyleData;
static PropCapability s_WinStyleType = { ValueType::Int, 0, UINT_MAX };

static PropertyInfo s_WinStyleProp =
{
    (const wchar_t*)L"WinStyle", 2, 0, &s_WinStyleType, NULL, Value::GetIntZero,
    &s_WinStyleData
};

static const PropertyInfo* s_BaseProperties[] =
{
    &s_WinStyleProp,
};

/* True when the notification is for the store the property is read from */
static
bool
CCIsPropertyChange(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_ const PropertyInfo* Wanted)
{
    return Property == Wanted && (int)(Property->Flags & 3) == Index;
}

CCBase::CCBase(
    _In_ const CCBase& Other) :
    HWNDHost(Other),
    m_Style(Other.m_Style),
    m_WindowClass(Other.m_WindowClass),
    m_NotifyHandler(Other.m_NotifyHandler),
    m_NotifyContext(Other.m_NotifyContext)
{
}

/* Every hosted control is a visible child of the sink window */
CCBase::CCBase(
    _In_ DWORD Style,
    _In_opt_ LPCWSTR ClassName) :
    m_Style(Style | WS_CHILD | WS_VISIBLE),
    m_WindowClass(ClassName),
    m_NotifyHandler(NULL),
    m_NotifyContext(NULL)
{
}

CCBase&
CCBase::operator=(
    _In_ const CCBase& Other)
{
    return *this;
}

CCBase::~CCBase()
{
}

HRESULT
WINAPI
CCBase::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<CCBase, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CCBase::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(3, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CCBase::Register()
{
    return RosuiClassInfo<CCBase, HWNDHost, StandardCreator<CCBase>>::Register(
        ROSUI_GLOBAL_CLASS, L"CCBase", s_BaseProperties, _countof(s_BaseProperties), true);
}

void
WINAPI
CCBase::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
WINAPI
CCBase::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
CCBase::WinStyleProp()
{
    return &s_WinStyleProp;
}

int
CCBase::GetWinStyle()
{
    Value* StyleValue = GetValue(WinStyleProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Style = StyleValue->GetInt();

    StyleValue->Release();
    return Style;
}

HRESULT
CCBase::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return HWNDHost::Initialize(ROSUI_HHC_CACHEFONT | ROSUI_HHC_SYNCTEXT | ROSUI_HHC_SYNCPAINT,
                                ActiveFlags, Parent, DeferCookie);
}

void
CCBase::SetNotifyHandler(
    _In_opt_ PFN_CC_NOTIFY_HANDLER Handler,
    _In_opt_ PVOID UserData)
{
    m_NotifyHandler = Handler;
    m_NotifyContext = UserData;
}

HRESULT
CCBase::SetWinStyle(
    _In_ int Style)
{
    Value* StyleValue = Value::CreateInt(Style);

    if (!StyleValue)
        return E_OUTOFMEMORY;

    return SetValue(WinStyleProp, ROSUI_PROPERTY_VALUE_LOCAL, StyleValue);
}

/* WS_DISABLED follows Enabled so a control created later starts in the right state */
void
CCBase::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    if (CCIsPropertyChange(Property, Index, EnabledProp()))
    {
        bool IsEnabled = NewValue->GetBool();

        if (IsEnabled)
            m_Style &= ~WS_DISABLED;
        else
            m_Style |= WS_DISABLED;

        EnableWindow(GetHWND(), IsEnabled);
    }

    HWNDHost::OnPropertyChanged(Property, Index, OldValue, NewValue);
}

HWND
CCBase::CreateHWND(
    _In_ HWND Parent)
{
    HWND Control;

    Control = CreateWindowExW(0, m_WindowClass, NULL, m_Style | GetWinStyle(), 0, 0, 0, 0,
                              Parent, NULL, NULL, NULL);
    if (!Control)
        return NULL;

    AttachCtrlSubclassProc(Control);
    PostCreate(Control);
    return Control;
}

HRESULT
CCBase::DefaultAction()
{
    return Element::DefaultAction();
}

IClassInfo*
CCBase::GetClassInfoW()
{
    return s_pClassInfo;
}

/* An unset Width or Height takes the whole constraint; neither may exceed it */
SIZE
CCBase::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    SIZE Size;

    Size.cx = GetWidth();
    if (Size.cx == -1)
        Size.cx = ConstraintWidth;

    Size.cy = GetHeight();
    if (Size.cy == -1)
        Size.cy = ConstraintHeight;

    if (Size.cx > ConstraintWidth)
        Size.cx = ConstraintWidth;

    if (Size.cy > ConstraintHeight)
        Size.cy = ConstraintHeight;

    return Size;
}

/* Tab moves focus through the element tree; every other key goes to the control */
void
CCBase::OnInput(
    _Inout_ InputEvent* Input)
{
    if (Input->nStage == GMF_DIRECT && Input->nDevice == GINPUT_KEYBOARD &&
        Input->nCode <= GKEY_CHAR && ((KeyboardEvent*)Input)->ch == VK_TAB)
    {
        Element::OnInput(Input);
        return;
    }

    HWNDHost::OnInput(Input);
}

/* The notify handler sees every notification first; custom draw of the control follows */
bool
CCBase::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    NMHDR* Header;

    if (m_NotifyHandler && m_NotifyHandler(Message, WParam, LParam, Result, m_NotifyContext))
        return true;

    if (Message != WM_NOTIFY)
        return false;

    Header = (NMHDR*)LParam;
    if (Header->hwndFrom != GetHWND() || Header->code != NM_CUSTOMDRAW)
        return false;

    return OnCustomDraw((NMCUSTOMDRAW*)LParam, Result);
}

bool
CCBase::OnCustomDraw(
    _In_ NMCUSTOMDRAW* CustomDraw,
    _Out_ LRESULT* Result)
{
    return false;
}

bool
CCBase::OnLostDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

bool
CCBase::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

void
CCBase::PostCreate(
    _In_ HWND Control)
{
}

} // namespace DirectUI
