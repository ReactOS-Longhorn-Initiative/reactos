/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared scroll viewer logic used by the scroll viewer elements
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "RosuiSideTable.h"

namespace DirectUI
{

IClassInfo* BaseScrollViewer::s_pClassInfo;

/* Viewer and scroll bookkeeping BaseScrollViewer has no members for */
struct RosuiScrollViewerState
{
    Viewer* View;
    Element* Content;
    int LastLayoutPassShown;
    int LastLayoutPassShownCount;
    int WheelDeltaCarryOver;
};

static
RosuiSideTable<BaseScrollViewer, RosuiScrollViewerState>&
RosuiGetScrollViewerStates()
{
    static RosuiSideTable<BaseScrollViewer, RosuiScrollViewerState> s_Table;
    return s_Table;
}

BaseScrollViewer::BaseScrollViewer(
    _In_ BaseScrollViewer const& Other)
{
}

BaseScrollViewer::BaseScrollViewer()
{
}

BaseScrollViewer::~BaseScrollViewer()
{
    RosuiGetScrollViewerStates().Forget(this);
}

BaseScrollViewer&
BaseScrollViewer::operator=(
    _In_ BaseScrollViewer const& Other)
{
    return *this;
}

long
BaseScrollViewer::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    RosuiScrollViewerState* State = RosuiGetScrollViewerStates().Get(this);
    Layout* NineGrid = NULL;
    Element* NewViewer = NULL;
    unsigned long Cookie;
    long hr;

    State->View = NULL;
    State->Content = NULL;
    State->LastLayoutPassShown = -1;
    State->LastLayoutPassShownCount = 0;
    State->WheelDeltaCarryOver = 0;

    /*
     * FIXME: the scroll bars come from CreateScrollBars and AddChildren of the derived
     * class, which this class has no virtual slots for yet, so only the viewer is built.
     */
    hr = Element::Initialize(0, Parent, DeferCookie);
    if (SUCCEEDED(hr))
        hr = CreateAndInit<Viewer>(this, NULL, &NewViewer);

    if (SUCCEEDED(hr))
    {
        State->View = static_cast<Viewer*>(NewViewer);
        hr = NineGridLayout::Create(&NineGrid);
    }

    if (FAILED(hr))
    {
        if (NewViewer)
            NewViewer->Destroy(false);
        State->View = NULL;
        return hr;
    }

    StartDefer(&Cookie);
    SetActive(0);

    hr = SetLayout(NineGrid);
    if (FAILED(hr))
    {
        EndDefer(Cookie);
        NineGrid->Destroy();
        NewViewer->Destroy(false);
        State->View = NULL;
        return hr;
    }

    /* Viewer and bars share the class sheets select scroll viewer parts by */
    NewViewer->SetClass(L"ScrollViewer");

    /* Stands in for AddChildren, which would also add the bars */
    hr = Element::Add(&NewViewer, 1);
    if (FAILED(hr))
    {
        EndDefer(Cookie);
        NewViewer->Destroy(false);
        State->View = NULL;
        return hr;
    }

    SetActive(1);
    EndDefer(Cookie);
    return S_OK;
}

bool
BaseScrollViewer::OnListenedPropertyChanging(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return false;
}

void
BaseScrollViewer::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

void
BaseScrollViewer::OnInput(
    _In_ InputEvent* Input)
{
    /* Navigation keys nothing inside used stop here instead of scrolling an outer viewer */
    if ((Input->nStage == GMF_DIRECT || Input->nStage == GMF_BUBBLED) &&
        Input->nDevice == GINPUT_KEYBOARD && Input->nCode == GKEY_DOWN)
    {
        WCHAR Key = ((KeyboardEvent*)Input)->ch;

        if (Key >= VK_END && Key <= VK_DOWN)
        {
            Input->fHandled = true;
            return;
        }
    }

    // TODO: wheel scrolling once the viewer has scroll bars
    Element::OnInput(Input);
}

void
BaseScrollViewer::OnEvent(
    _In_ Event* EventInfo)
{
    // TODO: page the scroll bars on directional navigation once the viewer has them
    Element::OnEvent(EventInfo);
}

long
BaseScrollViewer::Add(
    _In_reads_(Count) Element** Children,
    _In_ unsigned int Count)
{
    RosuiScrollViewerState* State = RosuiGetScrollViewerStates().Find(this);
    Viewer* View = State ? State->View : NULL;
    unsigned int Index;
    long hr;

    if (!View)
        return Element::Add(Children, Count);

    /* The viewer itself stays a direct child, everything else goes into the viewer */
    for (Index = 0; Index < Count; Index++)
    {
        if (Children[Index] == View)
            hr = Element::Add(&Children[Index], 1);
        else
            hr = View->Add(Children[Index]);

        if (FAILED(hr))
            return hr;
    }

    return S_OK;
}

IClassInfo*
WINAPI
BaseScrollViewer::GetClassInfoPtr()
{
    return NULL;
}

IClassInfo*
BaseScrollViewer::GetClassInfoW()
{
    return NULL;
}

int
BaseScrollViewer::GetPinning()
{
    return 0;
}

int
BaseScrollViewer::GetXBarVisibility()
{
    return 0;
}

int
BaseScrollViewer::GetXOffset()
{
    return 0;
}

bool
BaseScrollViewer::GetXScrollable()
{
    return false;
}

int
BaseScrollViewer::GetYBarVisibility()
{
    return 0;
}

int
BaseScrollViewer::GetYOffset()
{
    return 0;
}

bool
BaseScrollViewer::GetYScrollable()
{
    return false;
}

void
BaseScrollViewer::OnListenerAttach(
    _In_ Element* Source)
{
}

void
BaseScrollViewer::OnListenerDetach(
    _In_ Element* Source)
{
}

bool
BaseScrollViewer::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return false;
}

void
BaseScrollViewer::OnListenedPropertyChanged(
    _In_ Element* Source,
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

void
BaseScrollViewer::OnListenedEvent(
    _In_ Element* Source,
    _In_ Event* EventInfo)
{
}

void
BaseScrollViewer::OnListenedInput(
    _In_ Element* Source,
    _In_ InputEvent* Input)
{
}

long
WINAPI
BaseScrollViewer::Register()
{
    /* TODO: properties. The count stays 0 while the table is NULL. */
    return RosuiClassInfo<BaseScrollViewer, Element, EmptyCreator<BaseScrollViewer>>::Register(
        ROSUI_GLOBAL_CLASS, L"BaseScrollViewer", NULL, 0, true);
}

void
WINAPI
BaseScrollViewer::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

long
BaseScrollViewer::SetPinning(
    _In_ int Pinning)
{
    return S_OK;
}

long
BaseScrollViewer::SetXBarVisibility(
    _In_ int Visibility)
{
    return S_OK;
}

long
BaseScrollViewer::SetXOffset(
    _In_ int Offset)
{
    return S_OK;
}

long
BaseScrollViewer::SetXScrollable(
    _In_ bool Scrollable)
{
    return S_OK;
}

long
BaseScrollViewer::SetYBarVisibility(
    _In_ int Visibility)
{
    return S_OK;
}

long
BaseScrollViewer::SetYOffset(
    _In_ int Offset)
{
    return S_OK;
}

long
BaseScrollViewer::SetYScrollable(
    _In_ bool Scrollable)
{
    return S_OK;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::PinningProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::XBarVisibilityProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::XOffsetProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::XScrollableProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::YBarVisibilityProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::YOffsetProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
BaseScrollViewer::YScrollableProp()
{
    return NULL;
}

void
BaseScrollViewer::FireAnimationChangeEvent(
    _In_ bool IsAnimating)
{
}

void
BaseScrollViewer::CheckScroll(
    _In_ BaseScrollBar* ScrollBar,
    _In_ int Pinning,
    _In_ int OldPosition,
    _In_ int NewPosition)
{
}

} // namespace DirectUI
