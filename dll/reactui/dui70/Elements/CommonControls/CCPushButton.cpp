/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Push button common control wrapper
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <uxtheme.h>
#include <vssym32.h>

namespace DirectUI
{

IClassInfo* CCPushButton::s_pClassInfo;

/* Room the button keeps beside its text, in 96 DPI pixels */
#define CC_PUSHBUTTON_TEXT_PADDING 24

static PropertyInfoData s_OverrideButtonBackgroundData;
static PropertyInfoData s_HasShieldData;
static PropCapability s_ButtonBoolType = { ValueType::Bool, 0, UINT_MAX };

static PropertyInfo s_OverrideButtonBackgroundProp =
{
    (const wchar_t*)L"OverrideButtonBackground", 6, 0x20000, &s_ButtonBoolType, NULL,
    Value::GetBoolFalse, &s_OverrideButtonBackgroundData
};

static PropertyInfo s_HasShieldProp =
{
    (const wchar_t*)L"HasShield", 0x12, 0x20001, &s_ButtonBoolType, NULL, Value::GetBoolFalse,
    &s_HasShieldData
};

static const PropertyInfo* s_PushButtonProperties[] =
{
    &s_OverrideButtonBackgroundProp,
    &s_HasShieldProp,
};

CCPushButton::CCPushButton(
    _In_ const CCPushButton& Other) :
    CCBase(Other)
{
}

CCPushButton::CCPushButton(
    _In_ DWORD ButtonStyle) :
    CCBase(ButtonStyle, WC_BUTTONW)
{
}

CCPushButton&
CCPushButton::operator=(
    _In_ const CCPushButton& Other)
{
    return *this;
}

CCPushButton::~CCPushButton()
{
}

/* Push buttons do not take a mnemonic from their content */
HRESULT
WINAPI
CCPushButton::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    HRESULT hr = CreateAndInit<CCPushButton, UINT>(ActiveFlags, Parent, DeferCookie, Result);

    if (SUCCEEDED(hr))
        (*Result)->SetShortcut(-1);

    return hr;
}

HRESULT
WINAPI
CCPushButton::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(3, Parent, DeferCookie, Result);
}

const PropertyInfo*
WINAPI
CCPushButton::OverrideButtonBackgroundProp()
{
    return &s_OverrideButtonBackgroundProp;
}

HRESULT
WINAPI
CCPushButton::Register()
{
    return RosuiClassInfo<CCPushButton, CCBase, StandardCreator<CCPushButton>>::Register(
        ROSUI_GLOBAL_CLASS, L"CCPushButton", s_PushButtonProperties,
        _countof(s_PushButtonProperties), true);
}

void
WINAPI
CCPushButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
WINAPI
CCPushButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
CCPushButton::HasShieldProp()
{
    return &s_HasShieldProp;
}

HRESULT
CCPushButton::SetOverrideButtonBackground(
    _In_ bool Override)
{
    return SetValue(OverrideButtonBackgroundProp, ROSUI_PROPERTY_VALUE_LOCAL,
                    Value::CreateBool(Override));
}

bool
CCPushButton::GetHasShield()
{
    Value* ShieldValue = GetValue(HasShieldProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool HasShield = ShieldValue->GetBool();

    ShieldValue->Release();
    return HasShield;
}

bool
CCPushButton::GetOverrideButtonBackground()
{
    Value* OverrideValue = GetValue(OverrideButtonBackgroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED,
                                    NULL);
    bool IsOverridden = OverrideValue->GetBool();

    OverrideValue->Release();
    return IsOverridden;
}

HRESULT
CCPushButton::DefaultAction()
{
    SendMessageW(GetHWND(), BM_CLICK, 0, 0);
    return S_OK;
}

IClassInfo*
CCPushButton::GetClassInfoW()
{
    return s_pClassInfo;
}

/*
 * The text extent grows by the themed button border, the control's text margins and a
 * fixed padding. Margins other than the default edge size are taken as already scaled.
 */
SIZE
CCPushButton::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    SIZE Size = Element::GetContentSize(ConstraintWidth, ConstraintHeight, TargetSurface);
    float Scale = (float)RosuiGetSystemDPI() / 96.0f;

    if (Size.cx == 0x7FFF || Size.cy == 0x7FFF)
    {
        Size.cx = ConstraintWidth;
        Size.cy = ConstraintHeight;
    }
    else
    {
        HTHEME Theme = OpenThemeData(NULL, L"button");
        HWND Control = GetHWND();

        if (Theme)
        {
            HDC Dc = TargetSurface ? static_cast<DCSurface*>(TargetSurface)->GetHDC() : NULL;
            RECT Extent = { 0, 0, 0, 0 };

            GetThemeBackgroundExtent(Theme, Dc, BP_PUSHBUTTON, PBS_NORMAL, &Extent, &Extent);
            Size.cx += (int)((float)(Extent.right - Extent.left) * Scale);
            Size.cy += (int)((float)(Extent.bottom - Extent.top) * Scale);
            CloseThemeData(Theme);
        }

        if (Control)
        {
            RECT Margins = { 0, 0, 0, 0 };
            float MarginScale = Scale;
            int EdgeX = GetSystemMetrics(SM_CXEDGE) / 2;
            int EdgeY = GetSystemMetrics(SM_CYEDGE) / 2;

            SendMessageW(Control, BCM_GETTEXTMARGIN, 0, (LPARAM)&Margins);
            if (Margins.left != EdgeX || Margins.right != EdgeX ||
                Margins.top != EdgeY || Margins.bottom != EdgeY)
            {
                MarginScale = 1.0f;
            }

            Size.cx += (int)((float)(Margins.left + Margins.right) * MarginScale);
            Size.cy += (int)((float)(Margins.top + Margins.bottom) * MarginScale);
        }

        Size.cx += (int)(CC_PUSHBUTTON_TEXT_PADDING * Scale);
    }

    if (Size.cy > ConstraintHeight)
        Size.cy = ConstraintHeight;

    return Size;
}

/* Space belongs to the control; other keys travel through the element tree */
void
CCPushButton::OnInput(
    _Inout_ InputEvent* Input)
{
    if (Input->nStage == GMF_DIRECT && Input->nDevice == GINPUT_KEYBOARD &&
        Input->nCode <= GKEY_CHAR && ((KeyboardEvent*)Input)->ch != VK_SPACE)
    {
        Element::OnInput(Input);
        return;
    }

    CCBase::OnInput(Input);
}

bool
CCPushButton::OnLostDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    SetSelected(false);
    return true;
}

/* Tracks BCM_SETSHIELD so HasShield reflects what the control shows */
bool
CCPushButton::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    if (Message == WM_CTLCOLORBTN)
        return GetButtonColor((HDC)WParam, (HBRUSH*)Result);

    if (Message == BCM_SETSHIELD)
    {
        bool WantShield = (LParam != 0);

        if (GetHasShield() != WantShield)
            _SetValue(HasShieldProp(), ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(WantShield),
                      true);
    }

    return false;
}

/* A click or double click of the control becomes a Button::Click event */
bool
CCPushButton::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    ButtonClickEvent ClickEvent = {};
    WORD Code = HIWORD(WParam);

    if (Message != WM_COMMAND || (Code != BN_CLICKED && Code != BN_DOUBLECLICKED))
        return CCBase::OnNotify(Message, WParam, LParam, Result);

    ClickEvent.peTarget = this;
    ClickEvent.uidType = Button::Click();
    ClickEvent.nCount = (Code == BN_DOUBLECLICKED) ? 2 : 1;
    ClickEvent.uModifiers = 0;
    ClickEvent.pt.x = -1;
    ClickEvent.pt.y = -1;
    FireEvent(&ClickEvent, true, false);
    return true;
}

void
CCPushButton::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    CCBase::OnPropertyChanged(Property, Index, OldValue, NewValue);

    if (Property == SelectedProp() && (int)(Property->Flags & 3) == Index)
        OnSelectedPropertyChanged();
}

bool
CCPushButton::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    SetSelected(true);
    return true;
}

/* The control paints on the host background only when asked to */
bool
CCPushButton::GetButtonColor(
    _In_ HDC Dc,
    _Out_ HBRUSH* Brush)
{
    *Brush = NULL;

    if (!GetOverrideButtonBackground())
        return false;

    return GetStaticColor(Dc, Brush);
}

void
CCPushButton::OnSelectedPropertyChanged()
{
    SetDefaultState(BS_PUSHBUTTON, BS_DEFPUSHBUTTON);
}

SIZE
CCPushButton::EstimateContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    SIZE Size = Element::GetContentSize(ConstraintWidth, ConstraintHeight, TargetSurface);

    if (Size.cx != ConstraintWidth && Size.cy != ConstraintHeight)
    {
        Size.cx += 2 * GetSystemMetrics(SM_CXEDGE);
        Size.cy += 2 * GetSystemMetrics(SM_CYEDGE);
    }

    return Size;
}

/* A selected button is the default one; other button types keep their style */
void
CCPushButton::SetDefaultState(
    _In_ DWORD NormalType,
    _In_ DWORD DefaultType)
{
    DWORD Type = m_Style & BS_TYPEMASK;
    DWORD NewStyle;

    if (Type != NormalType && Type != DefaultType)
        return;

    NewStyle = (m_Style & ~BS_TYPEMASK) | (GetSelected() ? DefaultType : NormalType);
    if (NewStyle == m_Style)
        return;

    m_Style = NewStyle;
    SendMessageW(GetHWND(), BM_SETSTYLE, NewStyle, TRUE);
}

} // namespace DirectUI
