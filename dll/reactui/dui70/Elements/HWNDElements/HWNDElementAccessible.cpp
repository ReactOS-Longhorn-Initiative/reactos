/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     MSAA object for the root HWNDElement
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "RosuiSideTable.h"

namespace DirectUI
{

/* Accessible object of the window the root element lives in */
static
RosuiSideTable<HWNDElementAccessible, IAccessible*>&
RosuiGetWindowAccessibles()
{
    static RosuiSideTable<HWNDElementAccessible, IAccessible*> s_Table;
    return s_Table;
}

static
void
RosuiReleaseWindowAccessible(
    _In_ HWNDElementAccessible* Accessible)
{
    IAccessible** WindowAccessible = RosuiGetWindowAccessibles().Find(Accessible);

    if (!WindowAccessible)
        return;

    if (*WindowAccessible)
        (*WindowAccessible)->Release();

    RosuiGetWindowAccessibles().Forget(Accessible);
}

HWNDElementAccessible::HWNDElementAccessible()
{
}

HWNDElementAccessible::~HWNDElementAccessible()
{
    RosuiReleaseWindowAccessible(this);
}

long
HWNDElementAccessible::Initialize(
    _In_ HWNDElement* Target)
{
    IAccessible** WindowAccessible;

    DuiAccessible::Initialize(Target);

    WindowAccessible = RosuiGetWindowAccessibles().Get(this);
    *WindowAccessible = NULL;
    return AccessibleObjectFromWindow(Target->GetHWND(),
                                      (DWORD)OBJID_WINDOW,
                                      IID_IAccessible,
                                      (void**)WindowAccessible);
}

HRESULT
WINAPI
HWNDElementAccessible::Create(
    _In_ HWNDElement* Target,
    _Outptr_ DuiAccessible** Accessible)
{
    return E_NOTIMPL;
}

HRESULT
HWNDElementAccessible::Disconnect()
{
    RosuiReleaseWindowAccessible(this);
    return DuiAccessible::Disconnect();
}

HRESULT
WINAPI
HWNDElementAccessible::get_accParent(
    _Outptr_result_maybenull_ IDispatch** Parent)
{
    return E_NOTIMPL;
}

} // namespace DirectUI
