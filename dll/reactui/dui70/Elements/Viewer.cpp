/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scrollable viewport element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"
#include <algorithm>
#include <climits>

namespace DirectUI
{

IClassInfo* Viewer::s_pClassInfo;

/* Element::Initialize flag: the element lays out its own children */
static const unsigned int s_CreateSelfLayout = 0x2;

/* Constraint for an axis the content may scroll along */
static const int s_Unconstrained = INT_MAX;

Viewer::Viewer(
    _In_ Viewer const& Other)
{
}

Viewer::Viewer()
{
}

Viewer::~Viewer()
{
}

Viewer&
Viewer::operator=(
    _In_ Viewer const& Other)
{
    return *this;
}

long
WINAPI
Viewer::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Viewer>(Parent, DeferCookie, Result);
}

long
WINAPI
Viewer::Register()
{
    return RosuiClassInfo<Viewer, Element, StandardCreator<Viewer>>::Register(
        ROSUI_GLOBAL_CLASS, L"Viewer", NULL, 0, true);
}

void
WINAPI
Viewer::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

PropertyInfo const*
WINAPI
Viewer::XOffsetProp()
{
    return NULL;
}

PropertyInfo const*
WINAPI
Viewer::XScrollableProp()
{
    return NULL;
}

PropertyInfo const*
WINAPI
Viewer::YOffsetProp()
{
    return NULL;
}

PropertyInfo const*
WINAPI
Viewer::YScrollableProp()
{
    return NULL;
}

IClassInfo*
WINAPI
Viewer::GetClassInfoPtr()
{
    return s_pClassInfo;
}

int
Viewer::GetXOffset()
{
    return 0;
}

bool
Viewer::GetXScrollable()
{
    return false;
}

int
Viewer::GetYOffset()
{
    return 0;
}

bool
Viewer::GetYScrollable()
{
    return false;
}

long
Viewer::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    long hr = Element::Initialize(s_CreateSelfLayout, Parent, DeferCookie);

    if (FAILED(hr))
        return hr;

    /* The content is clipped to the viewport */
    SetGadgetStyle(GetDisplayNode(), GS_CLIPINSIDE, GS_CLIPINSIDE);
    SetActive(0);
    return S_OK;
}

long
Viewer::SetXOffset(
    _In_ int Offset)
{
    return S_OK;
}

long
Viewer::SetXScrollable(
    _In_ bool Scrollable)
{
    return S_OK;
}

long
Viewer::SetYOffset(
    _In_ int Offset)
{
    return S_OK;
}

long
Viewer::SetYScrollable(
    _In_ bool Scrollable)
{
    return S_OK;
}

bool
Viewer::EnsureVisible(
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height)
{
    return false;
}

IClassInfo*
Viewer::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Viewer::OnEvent(
    _In_ Event* EventInfo)
{
    Element::OnEvent(EventInfo);
}

void
Viewer::OnInput(
    _In_ InputEvent* Input)
{
    Element::OnInput(Input);
}

void
Viewer::OnPropertyChanged(
    _In_ PropertyInfo const* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

bool
Viewer::OnPropertyChanging(
    _In_ PropertyInfo const* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return false;
}

void
Viewer::_SelfLayoutDoLayout(
    _In_ int Width,
    _In_ int Height)
{
    Element* Content = GetContent();
    int ContentWidth;
    int ContentHeight;
    int MaxX;
    int MaxY;
    int X;
    int Y;

    if (!Content)
        return;

    /* The content never gets smaller than the viewport */
    ContentWidth = (std::max)((int)Content->GetDesiredSize()->cx, Width);
    ContentHeight = (std::max)((int)Content->GetDesiredSize()->cy, Height);
    Content->_UpdateLayoutSize(ContentWidth, ContentHeight);

    /* Offsets are kept inside the scrollable range, measured from the far edge when mirrored */
    MaxX = ContentWidth - Width;
    MaxY = ContentHeight - Height;
    X = IsRTL() ? MaxX - GetXOffset() : GetXOffset();
    Y = GetYOffset();
    Content->_UpdateLayoutPosition(-(std::min)(X, MaxX), -(std::min)(Y, MaxY));
}

SIZE
Viewer::_SelfLayoutUpdateDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    Element* Content = GetContent();
    SIZE Desired = {};

    if (!Content)
        return Desired;

    /* A scrollable axis lets the content ask for as much as it likes */
    Desired = Content->_UpdateDesiredSize(GetXScrollable() ? s_Unconstrained : ConstraintWidth,
                                          GetYScrollable() ? s_Unconstrained : ConstraintHeight,
                                          RenderSurface);
    Desired.cx = (std::min)((int)Desired.cx, ConstraintWidth);
    Desired.cy = (std::min)((int)Desired.cy, ConstraintHeight);
    return Desired;
}

/* The first child is the scrolled content */
Element*
Viewer::GetContent()
{
    Value* ChildrenValue;
    DynamicArray<Element*, 0>* Children = GetChildren(&ChildrenValue);
    Element* Content = NULL;

    if (Children && Children->GetSize())
        Content = Children->GetItem(0);

    ChildrenValue->Release();
    return Content;
}

bool
Viewer::InternalEnsureVisible(
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height)
{
    return false;
}

} // namespace DirectUI
