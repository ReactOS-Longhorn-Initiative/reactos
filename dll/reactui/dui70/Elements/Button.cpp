/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Clickable button element and the shared click state machine
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

/* Active value of buttons created without one: mouse and keyboard */
static const UINT BUTTON_DEFAULT_ACTIVE = 0x3;

const PropertyInfo* Button::properties[2] =
{
    Button::PressedProp(),
    Button::CapturedProp()
};

/* SPACE presses and releases the button, ESC cancels a pending press */
static
bool
CheckKeyboardClick(
    _Inout_ KeyboardEvent* Key,
    _Inout_ bool* Pressed,
    _Inout_ bool* Captured)
{
    if (Key->ch == VK_SPACE)
    {
        if (Key->nCode == GKEY_DOWN)
        {
            *Pressed = true;
            *Captured = true;
            Key->fHandled = true;
            return false;
        }

        if (Key->nCode == GKEY_UP)
        {
            bool WasPressed = *Pressed;

            *Pressed = false;
            *Captured = false;
            Key->fHandled = true;
            return WasPressed;
        }

        return false;
    }

    if (Key->ch == VK_ESCAPE && Key->nCode == GKEY_DOWN && *Pressed)
    {
        *Pressed = false;
        *Captured = false;
        Key->fHandled = true;
    }

    return false;
}

/* Only the left button clicks; a release counts when it lands on the gadget that got the press */
static
bool
CheckMouseClick(
    _Inout_ MouseEvent* Mouse,
    _Inout_ bool* Pressed,
    _Inout_ bool* Captured)
{
    bool WasPressed;

    if (Mouse->bButton != GBUTTON_LEFT)
        return false;

    switch (Mouse->nCode)
    {
        case GMOUSE_DOWN:
            *Pressed = true;
            *Captured = true;
            Mouse->fHandled = true;
            return false;

        case GMOUSE_DRAG:
        {
            /* flags is set while over the captured gadget, so sliding off unpresses */
            *Pressed = (Mouse->nFlags != 0);
            Mouse->fHandled = true;
            return false;
        }

        case GMOUSE_UP:
            WasPressed = *Pressed;
            *Pressed = false;
            *Captured = false;
            Mouse->fHandled = true;
            return WasPressed && Mouse->nFlags != 0;

        default:
            return false;
    }
}

/**
 * @brief Updates the pressed and captured state of a button from one input event.
 * @return true when the event completed a click.
 */
bool
WINAPI
CheckClick(
    _Inout_ InputEvent* Input,
    _Inout_ bool* Pressed,
    _Inout_ bool* Captured)
{
    if (Input->nStage != GMF_DIRECT && Input->nStage != GMF_BUBBLED)
        return false;

    if (Input->nDevice == GINPUT_KEYBOARD)
        return CheckKeyboardClick((KeyboardEvent*)Input, Pressed, Captured);

    if (Input->nDevice != GINPUT_MOUSE)
        return false;

    return CheckMouseClick((MouseEvent*)Input, Pressed, Captured);
}

/* Sends Button::Click from the button through its ancestors */
static
void
FireClick(
    _In_ Button* Target,
    _In_ UINT Modifiers,
    _In_ POINT Point)
{
    ButtonClickEvent ClickEvent = {};

    ClickEvent.uidType = Button::Click();
    ClickEvent.nCount = 1;
    ClickEvent.uModifiers = Modifiers;
    ClickEvent.pt = Point;
    Target->FireEvent(&ClickEvent, true, false);
}

Button::Button(
    _In_ const Button& Other)
{
}

Button::Button()
{
}

Button::~Button()
{
}

Button&
Button::operator=(
    _In_ const Button& Other)
{
    return *this;
}

HRESULT
Button::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    /* A plain element whose active flags come from the caller */
    HRESULT hr = Element::Initialize(0, Parent, DeferCookie);
    if (SUCCEEDED(hr))
        SetActive((int)ActiveFlags);

    return hr;
}

HRESULT
WINAPI
Button::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    Button* NewButton = HNewAndZero<Button>();

    if (!NewButton)
        return E_OUTOFMEMORY;
    *Result = NewButton;
    return NewButton->Initialize(ActiveFlags, Parent, DeferCookie);
}

HRESULT
WINAPI
Button::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    Button* NewButton = HNewAndZero<Button>();

    if (!NewButton)
        return E_OUTOFMEMORY;

    /* Buttons made from markup take mouse and keyboard input unless the markup says otherwise */
    *Result = NewButton;
    return NewButton->Initialize(BUTTON_DEFAULT_ACTIVE, Parent, DeferCookie);
}

UID
WINAPI
Button::Click()
{
    /* The address of a private static is a stable unique event id */
    static const BYTE ClickEventId = 0;
    UID EventId;

    EventId.m_Value = (PVOID)&ClickEventId;
    return EventId;
}

UID
WINAPI
Button::Context()
{
    static const BYTE ContextEventId = 0;
    UID EventId;

    EventId.m_Value = (PVOID)&ContextEventId;
    return EventId;
}

void
Button::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

void
Button::OnInput(
    _Inout_ InputEvent* Input)
{
    bool WasPressed = GetPressed();
    bool WasCaptured = GetCaptured();
    bool IsPressed = WasPressed;
    bool IsCaptured = WasCaptured;
    bool IsClicked;

    IsClicked = CheckClick(Input, &IsPressed, &IsCaptured);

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
        POINT Point = { -1, -1 };

        if (Input->nDevice == GINPUT_MOUSE)
            Point = ((MouseEvent*)Input)->ptClientPxl;
        FireClick(this, Input->uModifiers, Point);

#ifndef NDEBUG
        Value* ContentValue = NULL;
        LPCWSTR Label = GetContentString(&ContentValue);
        DPRINT("Button clicked: %ws\n", Label ? Label : L"(no content)");
        if (ContentValue)
            ContentValue->Release();
#endif
    }

    if (!Input->fHandled)
        Element::OnInput(Input);
}

IClassInfo*
Button::GetClassInfoW()
{
    return s_pClassInfo;
}

HRESULT
Button::DefaultAction()
{
    POINT Point = { -1, -1 };

    /* Keyboard and accessibility presses click like the mouse does */
    FireClick(this, 0, Point);
    return S_OK;
}

bool
Button::GetCaptured()
{
    return RosuiGetLocalBool(this, CapturedProp(), false);
}

IClassInfo*
WINAPI
Button::GetClassInfoPtr()
{
    return s_pClassInfo;
}

bool
Button::GetPressed()
{
    return RosuiGetLocalBool(this, PressedProp(), false);
}

bool
Button::OnLostDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

bool
Button::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

HRESULT
WINAPI
Button::Register()
{
    return RosuiClassInfo<Button, Element, StandardCreator<Button>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"Button",
        properties,
        _countof(properties),
        TRUE);
}

HRESULT
Button::SetCaptured(
    _In_ bool Captured)
{
    return SetValue(CapturedProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Captured));
}

void
WINAPI
Button::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
Button::SetPressed(
    _In_ bool Pressed)
{
    return SetValue(PressedProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(Pressed));
}

IClassInfo* Button::s_pClassInfo;

} // namespace DirectUI
