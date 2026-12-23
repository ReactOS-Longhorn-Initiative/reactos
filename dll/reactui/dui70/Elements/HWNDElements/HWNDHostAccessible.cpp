/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     MSAA object that wraps the accessible object of a hosted window
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "RosuiSideTable.h"

namespace DirectUI
{

/* Interfaces of the hosted window's own accessible object */
struct RosuiHostAccessibleState
{
    IAccessible* Inner;
    IEnumVARIANT* InnerEnum;
    IOleWindow* InnerWindow;
};

static
RosuiSideTable<HWNDHostAccessible, RosuiHostAccessibleState>&
RosuiGetHostAccessibleStates()
{
    static RosuiSideTable<HWNDHostAccessible, RosuiHostAccessibleState> s_Table;
    return s_Table;
}

/* Drops every interface Initialize took from the inner object */
static
void
RosuiReleaseHostAccessible(
    _In_ HWNDHostAccessible* Accessible)
{
    RosuiHostAccessibleState* State = RosuiGetHostAccessibleStates().Find(Accessible);

    if (!State)
        return;

    if (State->Inner)
        State->Inner->Release();
    if (State->InnerEnum)
        State->InnerEnum->Release();
    if (State->InnerWindow)
        State->InnerWindow->Release();

    RosuiGetHostAccessibleStates().Forget(Accessible);
}

HWNDHostAccessible::HWNDHostAccessible()
{
}

HWNDHostAccessible::~HWNDHostAccessible()
{
    RosuiReleaseHostAccessible(this);
}

long
HWNDHostAccessible::Initialize(
    _In_ Element* Target,
    _In_ IAccessible* Inner)
{
    RosuiHostAccessibleState* State;

    DuiAccessible::Initialize(Target);

    State = RosuiGetHostAccessibleStates().Get(this);
    State->Inner = NULL;
    State->InnerEnum = NULL;
    State->InnerWindow = NULL;

    if (!Inner)
        return E_FAIL;

    Inner->AddRef();
    State->Inner = Inner;

    /* Both are optional on the inner object */
    Inner->QueryInterface(IID_IEnumVARIANT, (void**)&State->InnerEnum);
    Inner->QueryInterface(IID_IOleWindow, (void**)&State->InnerWindow);
    return S_OK;
}

HRESULT
WINAPI
HWNDHostAccessible::Create(
    _In_ Element* Target,
    _In_ IAccessible* Inner,
    _Outptr_ DuiAccessible** Accessible)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::GetIdentityString(
    _In_ unsigned long ChildId,
    _Outptr_ unsigned char** IdentityString,
    _Out_ unsigned long* IdentityLength)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::Clone(
    _Outptr_ IEnumVARIANT** Enum)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::ContextSensitiveHelp(
    _In_ int EnterMode)
{
    return E_NOTIMPL;
}

HRESULT
HWNDHostAccessible::Disconnect()
{
    RosuiReleaseHostAccessible(this);
    return DuiAccessible::Disconnect();
}

HRESULT
WINAPI
HWNDHostAccessible::GetWindow(
    _Out_ HWND* Window)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::Next(
    _In_ unsigned long Count,
    _Out_writes_(Count) VARIANT* Items,
    _Out_opt_ unsigned long* Fetched)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::QueryInterface(
    _In_ const IID& Riid,
    _Outptr_ void** Object)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::QueryService(
    _In_ const IID& Service,
    _In_ const IID& Riid,
    _Outptr_ void** Object)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::Reset()
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::Skip(
    _In_ unsigned long Count)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::accDoDefaultAction(
    _In_ VARIANT Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::accHitTest(
    _In_ long X,
    _In_ long Y,
    _Out_ VARIANT* Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::accLocation(
    _Out_ long* Left,
    _Out_ long* Top,
    _Out_ long* Width,
    _Out_ long* Height,
    _In_ VARIANT Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::accNavigate(
    _In_ long Direction,
    _In_ VARIANT Start,
    _Out_ VARIANT* End)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::accSelect(
    _In_ long SelectFlags,
    _In_ VARIANT Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accChild(
    _In_ VARIANT Child,
    _Outptr_result_maybenull_ IDispatch** Dispatch)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accChildCount(
    _Out_ long* Count)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accDefaultAction(
    _In_ VARIANT Child,
    _Out_ BSTR* Action)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accDescription(
    _In_ VARIANT Child,
    _Out_ BSTR* Description)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accFocus(
    _Out_ VARIANT* Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accHelp(
    _In_ VARIANT Child,
    _Out_ BSTR* Help)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accHelpTopic(
    _Out_ BSTR* HelpFile,
    _In_ VARIANT Child,
    _Out_ long* TopicId)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accKeyboardShortcut(
    _In_ VARIANT Child,
    _Out_ BSTR* Shortcut)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accName(
    _In_ VARIANT Child,
    _Out_ BSTR* Name)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accParent(
    _Outptr_result_maybenull_ IDispatch** Parent)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accRole(
    _In_ VARIANT Child,
    _Out_ VARIANT* Role)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accSelection(
    _Out_ VARIANT* Children)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accState(
    _In_ VARIANT Child,
    _Out_ VARIANT* State)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::get_accValue(
    _In_ VARIANT Child,
    _Out_ BSTR* ValueText)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::put_accName(
    _In_ VARIANT Child,
    _In_ BSTR Name)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
HWNDHostAccessible::put_accValue(
    _In_ VARIANT Child,
    _In_ BSTR ValueText)
{
    return E_NOTIMPL;
}

} // namespace DirectUI
