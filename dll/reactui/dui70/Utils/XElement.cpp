/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Window host element that embeds content from an XProvider
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

unsigned int const XElement::s_uButtonFocusChangeMsg = 0;
unsigned int const XElement::s_uNavigateOutMsg = 0;
unsigned int const XElement::s_uUnhandledSyscharMsg = 0;

IClassInfo* XElement::s_pClassInfo;

/* Active property value for mouse and keyboard input */
static const unsigned int s_ActiveMouseKeyboard = 0x3;

/* Host flags: cached font, Content synced to the window text, painted with the element */
static const unsigned int s_XElementHostFlags = ROSUI_HHC_CACHEFONT | ROSUI_HHC_SYNCTEXT |
                                                ROSUI_HHC_SYNCPAINT;

XElement::XElement(
    _In_ XElement const& Other)
{
}

XElement::XElement()
{
}

XElement::~XElement()
{
}

XElement&
XElement::operator=(
    _In_ XElement const& Other)
{
    return *this;
}

long
WINAPI
XElement::Create(
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    long hr = CreateAndInit<XElement, unsigned int>(CreateFlags, Parent, DeferCookie, Result);

    if (SUCCEEDED(hr))
        (*Result)->SetAccessible(true);

    return hr;
}

long
WINAPI
XElement::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

UID
WINAPI
XElement::UnhandledSyschar()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

IClassInfo*
WINAPI
XElement::GetClassInfoPtr()
{
    return s_pClassInfo;
}

long
WINAPI
XElement::Register()
{
    return S_OK;
}

void
WINAPI
XElement::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

void
XElement::FreeProvider()
{
}

HWND
XElement::GetInnerHWND()
{
    return NULL;
}

IXProvider*
XElement::GetProvider()
{
    return NULL;
}

long
XElement::Initialize(
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    /* CreateFlags holds the active flags, as for the other hosted controls */
    return HWNDHost::Initialize(s_XElementHostFlags, CreateFlags, Parent, DeferCookie);
}

bool
XElement::IsDescendent(
    _In_ Element* Target)
{
    return false;
}

long
XElement::SetProvider(
    _In_opt_ IUnknown* Provider)
{
    return S_OK;
}

HWND
XElement::CreateHWND(
    _In_ HWND Parent)
{
    return NULL;
}

IClassInfo*
XElement::GetClassInfoW()
{
    return s_pClassInfo;
}

void
XElement::OnEvent(
    _In_ Event* EventInfo)
{
}

void
XElement::OnInput(
    _In_ InputEvent* Input)
{
}

bool
XElement::OnMessage(
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    return false;
}

bool
XElement::OnSinkThemeChanged(
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT* Result)
{
    return false;
}

bool
XElement::OnSysChar(
    _In_ unsigned short Char)
{
    return false;
}

void
XElement::SetKeyFocus()
{
}

HWND
XElement::GetNotificationSinkHWND()
{
    return NULL;
}

} // namespace DirectUI
