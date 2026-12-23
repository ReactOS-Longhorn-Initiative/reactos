/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Dialog root hosted inside an XElement through an XProvider
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "RosuiNavigate.h"
#include "RosuiSideTable.h"

namespace DirectUI
{

IClassInfo* XBaby::s_pClassInfo;

/* The callback and provider an XBaby was made for */
struct RosuiXBabyState
{
    IXElementCP* ElementCallback;
    XProvider* Provider;
};

static
RosuiSideTable<XBaby, RosuiXBabyState>&
RosuiGetXBabyStates()
{
    static RosuiSideTable<XBaby, RosuiXBabyState> s_Table;
    return s_Table;
}

XBaby::XBaby(
    _In_ XBaby const& Other)
{
}

XBaby::XBaby()
{
}

XBaby::~XBaby()
{
    RosuiGetXBabyStates().Forget(this);
}

XBaby&
XBaby::operator=(
    _In_ XBaby const& Other)
{
    return *this;
}

void
XBaby::CacheParser(
    _In_opt_ DUIXmlParser* Parser)
{
}

long
WINAPI
XBaby::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

long
WINAPI
XBaby::Create(
    _In_ IXElementCP* ElementCallback,
    _In_ XProvider* Provider,
    _In_ HWND ParentWindow,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    XBaby* NewBaby = HNewAndZero<XBaby>();
    long hr;

    if (!NewBaby)
        return E_OUTOFMEMORY;

    hr = NewBaby->Initialize(ElementCallback, Provider, ParentWindow, Parent, DeferCookie);
    if (FAILED(hr))
        NewBaby->Destroy(true);
    else
        *Result = NewBaby;

    return hr;
}

IClassInfo*
WINAPI
XBaby::GetClassInfoPtr()
{
    return s_pClassInfo;
}

long
WINAPI
XBaby::Register()
{
    return S_OK;
}

void
WINAPI
XBaby::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

void
XBaby::ForceThemeChange(
    _In_ UINT_PTR wParam,
    _In_ LONG_PTR lParam)
{
}

SIZE
XBaby::GetContentDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight)
{
    return SIZE();
}

long
XBaby::GetHostedElementID(
    _Out_ unsigned short* Id)
{
    return S_OK;
}

long
XBaby::SetToHost(
    _In_opt_ Element* Hosted)
{
    return S_OK;
}

bool
XBaby::CanSetFocus()
{
    return false;
}

long
XBaby::CreateStyleParser(
    _Outptr_result_maybenull_ DUIXmlParser** Parser)
{
    return S_OK;
}

Element*
XBaby::GetAdjacent(
    _In_opt_ Element* From,
    _In_ int Direction,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    Element* Result = Element::GetAdjacent(From, Direction, Reference, Flags);

    /* Tab order wraps inside the hosted tree instead of running off its ends */
    if (!Result || Result == this)
    {
        if (Direction == ROSUI_NAV_NEXT)
            Result = Element::GetAdjacent(this, ROSUI_NAV_NEXT, Reference, Flags);
        else if (Direction == ROSUI_NAV_PREVIOUS)
            Result = Element::GetAdjacent(NULL, ROSUI_NAV_LAST, Reference, Flags);
    }

    return Result;
}

IClassInfo*
XBaby::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
XBaby::OnChildLostFocus(
    _In_ Element* Child)
{
    return false;
}

bool
XBaby::OnChildReceivedFocus(
    _In_ Element* Child)
{
    return false;
}

void
XBaby::OnEvent(
    _In_ Event* EventInfo)
{
}

void
XBaby::OnNoChildWithShortcutFound(
    _In_ KeyboardEvent* KeyEvent)
{
}

void
XBaby::OnThemeChanged(
    _In_ ThemeChangedEvent* ThemeEvent)
{
}

void
XBaby::OnWmThemeChanged(
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
}

void
XBaby::SetKeyFocus()
{
}

Element*
XBaby::GetFocusableElement()
{
    return NULL;
}

long
XBaby::Initialize(
    _In_ IXElementCP* ElementCallback,
    _In_ XProvider* Provider,
    _In_ HWND ParentWindow,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    RosuiXBabyState* State = RosuiGetXBabyStates().Get(this);

    State->ElementCallback = ElementCallback;
    State->Provider = Provider;

    /* FIXME: IXElementCP has no GetCreationFlags yet, so no creation flags are passed */
    return HWNDElement::Initialize(ParentWindow, true, 0, Parent, DeferCookie);
}

} // namespace DirectUI
