/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that navigates between a set of pages
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* Browser::s_pClassInfo;

Browser::Browser(
    _In_ const Browser& Other)
{
}

Browser::Browser()
{
}

Browser&
Browser::operator=(
    _In_ const Browser& Other)
{
    return *this;
}

Browser::~Browser()
{
}

long
WINAPI
Browser::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Browser>(Parent, DeferCookie, Result);
}

UID
WINAPI
Browser::Entered()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

IClassInfo*
WINAPI
Browser::GetClassInfoPtr()
{
    return s_pClassInfo;
}

UID
WINAPI
Browser::Leaving()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

long
WINAPI
Browser::Register()
{
    return S_OK;
}

void
WINAPI
Browser::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

UID
WINAPI
Browser::StartNavigate()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

Element*
Browser::GetCurrentPage()
{
    return NULL;
}

unsigned short
Browser::GetCurrentPageID()
{
    return 0;
}

Pages*
Browser::GetPages()
{
    return NULL;
}

long
Browser::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

IClassInfo*
Browser::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Browser::OnEvent(
    _In_ Event* EventInfo)
{
}

void
Browser::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

int
Browser::FireNavigate(
    _In_ unsigned short PageId)
{
    return 0;
}

} // namespace DirectUI
