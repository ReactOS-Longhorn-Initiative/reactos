/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Hosted Win32 edit control element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "DUser.h"

namespace DirectUI
{

/* Host flags: cached font, Content synced to the window text, painted with the element */
static const UINT s_EditHostFlags = ROSUI_HHC_CACHEFONT | ROSUI_HHC_SYNCTEXT | ROSUI_HHC_SYNCPAINT;

/* Element activation flags */
static const UINT ROSUI_ACTIVE_MOUSE = 0x1;
static const UINT ROSUI_ACTIVE_KEYBOARD = 0x2;

Edit::Edit(
    _In_ const Edit& Other)
{
}

Edit::Edit()
{
}

Edit::~Edit()
{
}

Edit&
Edit::operator=(
    _In_ const Edit& Other)
{
    return *this;
}

HRESULT
WINAPI
Edit::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    HRESULT hr = CreateAndInit<Edit, UINT>(ActiveFlags, Parent, DeferCookie, Result);

    if (SUCCEEDED(hr))
    {
        hr = (*Result)->SetAbsorbsShortcut(true);
        (*Result)->SetContentString(L"");
    }

    return hr;
}

HRESULT
WINAPI
Edit::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Edit::Create(ROSUI_ACTIVE_MOUSE | ROSUI_ACTIVE_KEYBOARD, Parent, DeferCookie, Result);
}

const PropertyInfo*
WINAPI
Edit::DirtyProp()
{
    return NULL;
}

UID
WINAPI
Edit::Enter()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

IClassInfo*
WINAPI
Edit::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
Edit::MultilineProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Edit::MaxLengthProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Edit::PasswordCharacterProp()
{
    return NULL;
}

HRESULT
WINAPI
Edit::Register()
{
    return S_OK;
}

void
WINAPI
Edit::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
Edit::ThemedBorderProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
Edit::WantTabsProp()
{
    return NULL;
}

bool
Edit::GetDirty()
{
    return false;
}

int
Edit::GetMaxLength()
{
    return 0;
}

bool
Edit::GetMultiline()
{
    return false;
}

int
Edit::GetPasswordCharacter()
{
    return 0;
}

bool
Edit::GetThemedBorder()
{
    return false;
}

bool
Edit::GetWantTabs()
{
    return false;
}

HRESULT
Edit::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return HWNDHost::Initialize(s_EditHostFlags, ActiveFlags, Parent, DeferCookie);
}

HRESULT
Edit::SetDirty(
    _In_ bool Dirty)
{
    return S_OK;
}

HRESULT
Edit::SetMaxLength(
    _In_ int MaxLength)
{
    return S_OK;
}

HRESULT
Edit::SetMultiline(
    _In_ bool Multiline)
{
    return S_OK;
}

HRESULT
Edit::SetPasswordCharacter(
    _In_ int PasswordCharacter)
{
    return S_OK;
}

HRESULT
Edit::SetThemedBorder(
    _In_ bool ThemedBorder)
{
    return S_OK;
}

HRESULT
Edit::SetWantTabs(
    _In_ bool WantTabs)
{
    return S_OK;
}

IClassInfo*
Edit::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
Edit::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

LPCWSTR
Edit::GetContentStringAsDisplayed(
    _Outptr_opt_ Value** ContentValue)
{
    return NULL;
}

bool
Edit::IsContentProtected()
{
    return false;
}

UINT
Edit::MessageCallback(
    _In_ LPGMSG Message)
{
    return 0;
}

void
Edit::OnInput(
    _Inout_ InputEvent* Input)
{
    HWNDHost::OnInput(Input);
}

bool
Edit::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

void
Edit::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

HWND
Edit::CreateHWND(
    _In_ HWND Parent)
{
    return NULL;
}

HWND
Edit::CreateHWND(
    _In_ HWND Parent,
    _In_ bool IsMultiline)
{
    return NULL;
}

UINT
Edit::GetTextHeight()
{
    HFONT Font = HWNDHost::GetFont();
    UINT TextHeight = 0;
    HDC ScreenDc;
    HGDIOBJ OldFont;
    TEXTMETRICW Metrics;

    if (!Font)
        return 0;

    ScreenDc = GetDC(NULL);
    if (ScreenDc)
    {
        OldFont = SelectObject(ScreenDc, Font);
        if (GetTextMetricsW(ScreenDc, &Metrics))
        {
            TextHeight = Metrics.tmHeight;
            SelectObject(ScreenDc, OldFont);

            /* FIXME: releases the DC twice, and never when GetTextMetricsW fails */
            ReleaseDC(NULL, ScreenDc);
            ReleaseDC(NULL, ScreenDc);
        }
    }

    DeleteObject(Font);
    return TextHeight;
}

void
Edit::PropertyChangedCore(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* NewValue,
    _In_ HWND Control)
{
}

IClassInfo* Edit::s_pClassInfo;

} // namespace DirectUI
