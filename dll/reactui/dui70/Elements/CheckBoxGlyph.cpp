/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Check box glyph button element (stubs)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

/* Active property value for mouse and keyboard input */
static const UINT s_ActiveMouseKeyboard = 0x3;

CheckBoxGlyph::CheckBoxGlyph(
    _In_ const CheckBoxGlyph& Other)
{
}

CheckBoxGlyph::CheckBoxGlyph()
{
}

CheckBoxGlyph::~CheckBoxGlyph()
{
}

CheckBoxGlyph&
CheckBoxGlyph::operator=(
    _In_ const CheckBoxGlyph& Other)
{
    return *this;
}

HRESULT
WINAPI
CheckBoxGlyph::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<CheckBoxGlyph, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CheckBoxGlyph::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
CheckBoxGlyph::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CheckBoxGlyph::Register()
{
    return S_OK;
}

void
WINAPI
CheckBoxGlyph::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
CheckBoxGlyph::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return Button::Initialize(ActiveFlags, Parent, DeferCookie);
}

IClassInfo*
CheckBoxGlyph::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
CheckBoxGlyph::OnLostDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

bool
CheckBoxGlyph::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

IClassInfo* CheckBoxGlyph::s_pClassInfo;

} // namespace DirectUI
