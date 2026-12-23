/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Push button element (stubs)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

PushButton::PushButton(
    _In_ const PushButton& Other)
{
}

PushButton::PushButton()
{
}

PushButton::~PushButton()
{
}

PushButton&
PushButton::operator=(
    _In_ const PushButton& Other)
{
    return *this;
}

HRESULT
WINAPI
PushButton::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    /* TODO: initialize the new element */
    *Result = HNewAndZero<PushButton>();
    return *Result ? S_OK : E_OUTOFMEMORY;
}

const PropertyInfo*
WINAPI
PushButton::EnforceSizeProp()
{
    return NULL;
}

IClassInfo*
WINAPI
PushButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

UID
WINAPI
PushButton::Hosted()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

HRESULT
WINAPI
PushButton::Register()
{
    /* TODO: register the EnforceSize property */
    return RosuiClassInfo<PushButton, AutoButton, StandardCreator<PushButton>>::Register(
        ROSUI_GLOBAL_CLASS,
        L"PushButton",
        NULL,
        0,
        TRUE);
}

void
WINAPI
PushButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

bool
PushButton::GetEnforceSize()
{
    return false;
}

HRESULT
PushButton::SetEnforceSize(
    _In_ bool EnforceSize)
{
    return S_OK;
}

IClassInfo*
PushButton::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
PushButton::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

void
PushButton::OnHosted(
    _In_ Element* NewRoot)
{
}

void
PushButton::OnUnHosted(
    _In_ Element* OldRoot)
{
}

void
PushButton::FireHostEvent(
    _In_ Element* Root,
    _In_ bool IsHosted)
{
}

IClassInfo* PushButton::s_pClassInfo;

} // namespace DirectUI
