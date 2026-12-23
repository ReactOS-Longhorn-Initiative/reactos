/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     SysLink common control wrapper
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* CCSysLink::s_pClassInfo;

CCSysLink::CCSysLink(
    _In_ const CCSysLink& Other) :
    CCBase(Other)
{
}

CCSysLink::CCSysLink() :
    CCBase(LWS_TRANSPARENT, WC_LINK)
{
}

CCSysLink::~CCSysLink()
{
}

CCSysLink&
CCSysLink::operator=(
    _In_ const CCSysLink& Other)
{
    return *this;
}

/* Links draw over whatever is behind them */
HRESULT
WINAPI
CCSysLink::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    HRESULT hr = CreateAndInit<CCSysLink, UINT>(ActiveFlags, Parent, DeferCookie, Result);

    if (SUCCEEDED(hr))
        static_cast<CCSysLink*>(*Result)->SetTransparent(true);

    return hr;
}

HRESULT
WINAPI
CCSysLink::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(3, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
CCSysLink::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCSysLink::Register()
{
    return RosuiClassInfo<CCSysLink, CCBase, StandardCreator<CCSysLink>>::Register(
        ROSUI_GLOBAL_CLASS, L"CCSysLink", NULL, 0, true);
}

void
WINAPI
CCSysLink::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
CCSysLink::GetClassInfoW()
{
    return s_pClassInfo;
}

/* The control reports the size its text needs within the given width */
SIZE
CCSysLink::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    SIZE Size = { ConstraintWidth, ConstraintHeight };
    HWND Control = GetHWND();

    if (Control)
        SendMessageW(Control, LM_GETIDEALSIZE, ConstraintWidth, (LPARAM)&Size);

    if (Size.cx > ConstraintWidth)
        Size.cx = ConstraintWidth;

    if (Size.cy > ConstraintHeight)
        Size.cy = ConstraintHeight;

    return Size;
}

/*
 * Tab without Ctrl first goes to the control so it can move between its links. Space and
 * Enter activate a link in the control; other keys travel through the element tree.
 */
void
CCSysLink::OnInput(
    _Inout_ InputEvent* Input)
{
    bool ToElement = false;

    if (Input->nStage == GMF_DIRECT && Input->nDevice == GINPUT_KEYBOARD)
    {
        bool IsPlainTab = false;

        if (Input->nCode <= GKEY_CHAR)
        {
            wchar_t Key = ((KeyboardEvent*)Input)->ch;

            IsPlainTab = (Key == VK_TAB && !(Input->uModifiers & GMODIFIER_CONTROL));
            ToElement = (Key != VK_SPACE && Key != VK_RETURN);
        }

        if (IsPlainTab)
            HWNDHost::OnInput(Input);
    }

    if (Input->fHandled)
        return;

    if (ToElement)
        Element::OnInput(Input);
    else
        CCBase::OnInput(Input);
}

bool
CCSysLink::OnLostDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    SetSelected(false);
    return true;
}

bool
CCSysLink::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    SetSelected(true);
    return true;
}

} // namespace DirectUI
