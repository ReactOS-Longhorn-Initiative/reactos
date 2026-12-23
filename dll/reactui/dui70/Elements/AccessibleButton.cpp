/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Button element with an accessibility role (stubs)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

/* Active property value for mouse and keyboard input */
static const UINT s_ActiveMouseKeyboard = 0x3;

AccessibleButton::AccessibleButton(
    _In_ const AccessibleButton& Other)
{
}

AccessibleButton::AccessibleButton()
{
}

AccessibleButton::~AccessibleButton()
{
}

AccessibleButton&
AccessibleButton::operator=(
    _In_ const AccessibleButton& Other)
{
    return *this;
}

HRESULT
WINAPI
AccessibleButton::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<AccessibleButton>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
AccessibleButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

void
AccessibleButton::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

IClassInfo*
AccessibleButton::GetClassInfoW()
{
    return s_pClassInfo;
}

HRESULT
AccessibleButton::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Button::Initialize(s_ActiveMouseKeyboard, Parent, DeferCookie);
}

void
AccessibleButton::Recalc()
{
}

HRESULT
WINAPI
AccessibleButton::Register()
{
    return RosuiClassInfo<AccessibleButton, Button, StandardCreator<AccessibleButton>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"accessiblebutton",
        NULL,
        0,
        TRUE);
}

void
WINAPI
AccessibleButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

AccessibleButton::ACCESSIBLEROLE&
AccessibleButton::ACCESSIBLEROLE::operator=(
    _In_ const ACCESSIBLEROLE& Other)
{
    return *this;
}

const AccessibleButton::ACCESSIBLEROLE*
WINAPI
AccessibleButton::FindAccessibleRole(
    _In_ int Role)
{
    return NULL;
}

const AccessibleButton::ACCESSIBLEROLE* __ptr32 AccessibleButton::c_rgar;
IClassInfo* AccessibleButton::s_pClassInfo;

} // namespace DirectUI
