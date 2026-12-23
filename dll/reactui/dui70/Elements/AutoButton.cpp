/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Toggling accessible button element (stubs)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

AutoButton::AutoButton(
    _In_ const AutoButton& Other)
{
}

AutoButton::AutoButton()
{
}

AutoButton&
AutoButton::operator=(
    _In_ const AutoButton& Other)
{
    return *this;
}

AutoButton::~AutoButton()
{
}

HRESULT
WINAPI
AutoButton::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<AutoButton>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
AutoButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
AutoButton::Register()
{
    return RosuiClassInfo<AutoButton, AccessibleButton, StandardCreator<AutoButton>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"autobutton",
        NULL,
        0,
        TRUE);
}

void
WINAPI
AutoButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

UID
WINAPI
AutoButton::Toggle()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

IClassInfo*
AutoButton::GetClassInfoW()
{
    return s_pClassInfo;
}

void
AutoButton::OnEvent(
    _In_ Event* EventInfo)
{
}

HRESULT
AutoButton::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return AccessibleButton::Initialize(Parent, DeferCookie);
}

IClassInfo* AutoButton::s_pClassInfo;

} // namespace DirectUI
