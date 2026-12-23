/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Hosted Win32 combo box element (stubs)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

/* Active property value for mouse and keyboard input */
static const UINT s_ActiveMouseKeyboard = 0x3;

/* Host flags: cached font, Content synced to the window text, painted with the element */
static const UINT s_ComboboxHostFlags = ROSUI_HHC_CACHEFONT | ROSUI_HHC_SYNCTEXT | ROSUI_HHC_SYNCPAINT;

Combobox::Combobox(
    _In_ const Combobox& Other)
{
}

Combobox::Combobox()
{
}

Combobox::~Combobox()
{
}

Combobox&
Combobox::operator=(
    _In_ const Combobox& Other)
{
    return *this;
}

HRESULT
WINAPI
Combobox::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    HRESULT hr = CreateAndInit<Combobox, UINT>(ActiveFlags, Parent, DeferCookie, Result);

    if (SUCCEEDED(hr))
        hr = (*Result)->SetAbsorbsShortcut(true);

    return hr;
}

HRESULT
WINAPI
Combobox::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Combobox::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
Combobox::Register()
{
    return S_OK;
}

UID
WINAPI
Combobox::SelectionChange()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

const PropertyInfo*
WINAPI
Combobox::SelectionProp()
{
    return NULL;
}

void
WINAPI
Combobox::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
Combobox::SetSelection(
    _In_ int Selection)
{
    return S_OK;
}

int
Combobox::AddString(
    _In_z_ LPCWSTR String)
{
    return 0;
}

int
Combobox::GetSelection()
{
    return 0;
}

HRESULT
Combobox::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return HWNDHost::Initialize(s_ComboboxHostFlags, ActiveFlags, Parent, DeferCookie);
}

HWND
Combobox::CreateHWND(
    _In_ HWND Parent)
{
    return NULL;
}

IClassInfo*
Combobox::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
Combobox::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

int
Combobox::OnAdjustWindowSize(
    _In_ int Width,
    _In_ int Height,
    _In_ UINT Flags)
{
    return 0;
}

void
Combobox::OnHosted(
    _In_ Element* NewRoot)
{
}

void
Combobox::OnInput(
    _Inout_ InputEvent* Input)
{
    HWNDHost::OnInput(Input);
}

bool
Combobox::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

void
Combobox::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

IClassInfo* Combobox::s_pClassInfo;

} // namespace DirectUI
