/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     MSAA object for the client area of a hosted window
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

HWNDHostClientAccessible::HWNDHostClientAccessible()
{
}

HWNDHostClientAccessible::~HWNDHostClientAccessible()
{
}

HRESULT
WINAPI
HWNDHostClientAccessible::Create(
    _In_ Element* Target,
    _In_ IAccessible* Inner,
    _Outptr_ DuiAccessible** Accessible)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostClientAccessible::accNavigate(
    _In_ long Direction,
    _In_ VARIANT Start,
    _Out_ LPVARIANT End)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostClientAccessible::get_accParent(
    _Outptr_result_maybenull_ IDispatch** Parent)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostClientAccessible::get_accRole(
    _In_ VARIANT Child,
    _Out_ VARIANT* Role)
{
    return E_NOTIMPL;
}

} // namespace DirectUI
