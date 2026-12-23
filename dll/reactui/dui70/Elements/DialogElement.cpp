/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Root element with dialog keyboard handling and a default button
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* DialogElement::s_pClassInfo;

DialogElement::DialogElement(
    _In_ DialogElement const& Other)
{
}

DialogElement::DialogElement()
{
}

DialogElement::~DialogElement()
{
}

DialogElement&
DialogElement::operator=(
    _In_ DialogElement const& Other)
{
    return *this;
}

const PropertyInfo*
WINAPI
DialogElement::ButtonClassAcceptsEnterKeyProp()
{
    return NULL;
}

long
WINAPI
DialogElement::Create(
    _In_ HWND ParentWindow,
    _In_ bool IsDoubleBuffered,
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

const PropertyInfo*
WINAPI
DialogElement::DefaultButtonTrackingProp()
{
    return NULL;
}

IClassInfo*
WINAPI
DialogElement::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
DialogElement::HandleEnterKeyProp()
{
    return NULL;
}

long
WINAPI
DialogElement::Register()
{
    return S_OK;
}

const PropertyInfo*
WINAPI
DialogElement::RegisteredDefaultButtonProp()
{
    return NULL;
}

void
WINAPI
DialogElement::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

bool
DialogElement::GetButtonClassAcceptsEnterKey()
{
    return false;
}

bool
DialogElement::GetDefaultButtonTracking()
{
    return false;
}

bool
DialogElement::GetHandleEnterKey()
{
    return false;
}

Element*
DialogElement::GetRegisteredDefaultButton()
{
    return NULL;
}

long
DialogElement::SetButtonClassAcceptsEnterKey(
    _In_ bool Accepts)
{
    return S_OK;
}

long
DialogElement::SetDefaultButtonTracking(
    _In_ bool Tracking)
{
    return S_OK;
}

long
DialogElement::SetHandleEnterKey(
    _In_ bool Handle)
{
    return S_OK;
}

long
DialogElement::SetRegisteredDefaultButton(
    _In_opt_ Element* Button)
{
    return S_OK;
}

void
DialogElement::OnDestroy()
{
    HWNDElement::OnDestroy();
}

void
DialogElement::OnGetDlgCode(
    _In_ MSG* Message,
    _Out_ LRESULT* Result)
{
}

void
DialogElement::OnInput(
    _In_ InputEvent* Input)
{
    HWNDElement::OnInput(Input);
}

void
DialogElement::OnKeyFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
    HWNDElement::OnKeyFocusMoved(From, To);
}

void
DialogElement::OnListenedEvent(
    _In_ Element* Source,
    _In_ Event* EventInfo)
{
}

void
DialogElement::OnListenedInput(
    _In_ Element* Source,
    _In_ InputEvent* Input)
{
}

void
DialogElement::OnListenedPropertyChanged(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

bool
DialogElement::OnListenedPropertyChanging(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return false;
}

void
DialogElement::OnListenerAttach(
    _In_ Element* Source)
{
}

void
DialogElement::OnListenerDetach(
    _In_ Element* Source)
{
}

void
DialogElement::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

IClassInfo*
DialogElement::GetClassInfoW()
{
    return s_pClassInfo;
}

Element*
DialogElement::GetDefaultButton()
{
    return NULL;
}

bool
DialogElement::ClickDefaultButton()
{
    return false;
}

void
DialogElement::UpdateChildFocus(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
}

bool
DialogElement::OnChildLostFocus(
    _In_ Element* Child)
{
    return false;
}

bool
DialogElement::OnChildReceivedFocus(
    _In_ Element* Child)
{
    return false;
}

void
DialogElement::SetRegisteredDefaultButtonSelectedState(
    _In_ bool Selected)
{
}

bool
WINAPI
DialogElement::IsButtonEnabledAndVisible(
    _In_ Element* Button)
{
    return false;
}

} // namespace DirectUI
