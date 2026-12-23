/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch-friendly button element
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

const PropertyInfo* TouchButton::properties[6] =
{
    TouchButton::PressedProp(),
    TouchButton::CapturedProp(),
    TouchButton::ShowKeyFocusProp(),
    TouchButton::HandleEnterProp(),
    TouchButton::HandleGlobalEnterProp(),
    TouchButton::TreatRightMouseButtonAsLeftProp()
};

static
UID
MakeEventId(
    _In_ const BYTE* Anchor)
{
    UID EventId;

    EventId.m_Value = (PVOID)Anchor;
    return EventId;
}

TouchButton::TouchButton()
{
}

TouchButton::~TouchButton()
{
}

HRESULT
WINAPI
TouchButton::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    TouchButton* NewButton = new TouchButton();

    *Result = NewButton;
    return NewButton->Initialize(ActiveFlags, Parent, DeferCookie);
}

HRESULT
WINAPI
TouchButton::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(0, Parent, DeferCookie, Result);
}

HRESULT
TouchButton::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* TODO: honor the activation flags; the gadget is always created for now */
    return Element::Initialize(0, Parent, DeferCookie);
}

UID
WINAPI
TouchButton::Click()
{
    /* The address of a private static is a stable unique event id */
    static const BYTE ClickEventId = 0;

    return MakeEventId(&ClickEventId);
}

UID
WINAPI
TouchButton::MultipleClick()
{
    static const BYTE MultipleClickEventId = 0;

    return MakeEventId(&MultipleClickEventId);
}

UID
WINAPI
TouchButton::RightClick()
{
    static const BYTE RightClickEventId = 0;

    return MakeEventId(&RightClickEventId);
}

void
TouchButton::OnInput(
    _Inout_ InputEvent* Input)
{
    bool WasPressed = GetPressed();
    bool WasCaptured = GetCaptured();
    bool IsPressed = WasPressed;
    bool IsCaptured = WasCaptured;
    bool IsClicked;

    /* Same click state machine as Button; touch pointer input is not handled yet */
    IsClicked = CheckClick(Input, &IsPressed, &IsCaptured);

    /* A mouse press also takes key focus */
    if (IsPressed && !WasPressed && Input->nDevice == GINPUT_MOUSE)
        SetKeyFocus();

    /* ENTER clicks right away when the button opted in through HandleEnter */
    if (!IsClicked &&
        !Input->fHandled &&
        Input->nDevice == GINPUT_KEYBOARD &&
        Input->nCode == GKEY_DOWN &&
        ((KeyboardEvent*)Input)->ch == VK_RETURN &&
        RosuiGetLocalBool(this, HandleEnterProp(), false))
    {
        IsClicked = true;
        Input->fHandled = true;
    }

    /* Released states drop the local value instead of storing false */
    if (IsPressed != WasPressed)
    {
        if (IsPressed)
            SetPressed(true);
        else
            _RemoveLocalValue(PressedProp(), false);
    }

    if (IsCaptured != WasCaptured)
    {
        if (IsCaptured)
            SetCaptured(true);
        else
            _RemoveLocalValue(CapturedProp(), false);
    }

    if ((IsPressed != WasPressed || IsCaptured != WasCaptured) && m_Gadget)
        InvalidateGadget(m_Gadget);

    if (IsClicked)
    {
        MouseEvent* Mouse = (MouseEvent*)Input;

        FireClickEvent(1, Input->uModifiers, ClickDevice_Mouse, &Mouse->ptClientPxl);

#ifndef NDEBUG
        Value* ContentValue = NULL;
        LPCWSTR Label = GetContentString(&ContentValue);
        DPRINT("TouchButton clicked: %ws\n", Label ? Label : L"(no content)");
        if (ContentValue)
            ContentValue->Release();
#endif
    }

    if (!Input->fHandled)
        Element::OnInput(Input);
}

void
TouchButton::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    RichText::OnPropertyChanged(Property, Index, OldValue, NewValue);
}

void
TouchButton::OnEvent(
    _In_ Event* EventInfo)
{
    RichText::OnEvent(EventInfo);
}

HRESULT
TouchButton::DefaultAction()
{
    /* The accessibility default action invokes the button like a keyboard click */
    FireClickEvent(1, 0, ClickDevice_Keyboard, NULL);
    return S_OK;
}

void
TouchButton::GetImmersiveFocusRectOffsets(
    _Out_opt_ RECT* Offsets)
{
    if (Offsets)
        *Offsets = RECT{0, 0, 0, 0};
}

HRESULT
TouchButton::GetForegroundColorRef(
    _Out_opt_ ULONG* ForegroundColor)
{
    Value* Foreground;

    if (!ForegroundColor)
        return E_INVALIDARG;

    *ForegroundColor = RGB(0, 0, 0);

    Foreground = GetValue(Element::ForegroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (Foreground->GetType() == (int)ValueType::Color)
        *ForegroundColor = Foreground->GetFill()->ref.cr & 0x00FFFFFF;

    Foreground->Release();
    return S_OK;
}

void
TouchButton::OnHosted(
    _In_ Element* NewRoot)
{
    RichText::OnHosted(NewRoot);
}

void
TouchButton::OnUnHosted(
    _In_ Element* OldRoot)
{
    Element::OnUnHosted(OldRoot);
}

void
TouchButton::FireClickEvent(
    _In_ UINT ClickCount,
    _In_ UINT Modifiers,
    _In_ ClickDevice Device,
    _In_opt_ POINT* Point)
{
    Event ClickEvent = {};

    ClickEvent.peTarget = this;
    ClickEvent.uidType = (ClickCount > 1) ? MultipleClick() : Click();
    ClickEvent.nStage = GMF_EVENT;
    FireEvent(&ClickEvent, true, false);
}

void
TouchButton::FireRightClickEvent(
    _In_ UINT Modifiers,
    _In_opt_ POINT* Point)
{
    Event ClickEvent = {};

    ClickEvent.peTarget = this;
    ClickEvent.uidType = RightClick();
    ClickEvent.nStage = GMF_EVENT;
    FireEvent(&ClickEvent, true, false);
}

IClassInfo*
TouchButton::GetClassInfoW()
{
    return s_pClassInfo;
}

IClassInfo*
WINAPI
TouchButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
WINAPI
TouchButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
WINAPI
TouchButton::Register()
{
    return RosuiClassInfo<TouchButton, RichText, StandardCreator<TouchButton>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"TouchButton",
        properties,
        _countof(properties),
        TRUE);
}

bool
TouchButton::GetPressed()
{
    return RosuiGetLocalBool(this, PressedProp(), false);
}

HRESULT
TouchButton::SetPressed(
    _In_ bool Pressed)
{
    return SetValue(PressedProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Pressed));
}

bool
TouchButton::GetCaptured()
{
    return RosuiGetLocalBool(this, CapturedProp(), false);
}

HRESULT
TouchButton::SetCaptured(
    _In_ bool Captured)
{
    return SetValue(CapturedProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Captured));
}

bool
TouchButton::GetShowKeyFocus()
{
    return RosuiGetLocalBool(this, ShowKeyFocusProp(), false);
}

HRESULT
TouchButton::SetShowKeyFocus(
    _In_ bool ShowKeyFocus)
{
    return SetValue(ShowKeyFocusProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(ShowKeyFocus));
}

IClassInfo* TouchButton::s_pClassInfo;

} // namespace DirectUI
