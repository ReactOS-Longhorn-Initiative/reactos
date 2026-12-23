/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Expandable element that clips its content
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "DUser.h"
#include <algorithm>
#include <climits>

namespace DirectUI
{

IClassInfo* Clipper::s_pClassInfo;

/* Element::Initialize flag: the element lays out its own children */
static const unsigned int s_CreateSelfLayout = 0x2;

/* The first child, which is what gets clipped; NULL without children */
static
Element*
RosuiGetClippedChild(
    _In_ Element* Container)
{
    Value* ChildrenValue;
    DynamicArray<Element*, 0>* Children = Container->GetChildren(&ChildrenValue);
    Element* Child = NULL;

    if (Children && Children->GetSize())
        Child = Children->GetItem(0);

    ChildrenValue->Release();
    return Child;
}

Clipper::Clipper(
    _In_ Clipper const& Other)
{
}

Clipper::Clipper()
{
}

Clipper::~Clipper()
{
}

Clipper&
Clipper::operator=(
    _In_ Clipper const& Other)
{
    return *this;
}

long
WINAPI
Clipper::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<Clipper>(Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
Clipper::GetClassInfoPtr()
{
    return s_pClassInfo;
}

long
WINAPI
Clipper::Register()
{
    return S_OK;
}

void
WINAPI
Clipper::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

long
Clipper::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    long hr = Element::Initialize(s_CreateSelfLayout, Parent, DeferCookie);

    if (SUCCEEDED(hr))
        SetGadgetStyle(GetDisplayNode(), GS_CLIPINSIDE, GS_CLIPINSIDE);

    return hr;
}

IClassInfo*
Clipper::GetClassInfoW()
{
    return s_pClassInfo;
}

void
Clipper::_SelfLayoutDoLayout(
    _In_ int Width,
    _In_ int Height)
{
    Element* Child = RosuiGetClippedChild(this);
    int ChildHeight;

    if (!Child)
        return;

    /* Full width, bottom aligned, so a shrinking clipper hides the top first */
    ChildHeight = Child->GetDesiredSize()->cy;
    Child->_UpdateLayoutPosition(0, Height - ChildHeight);
    Child->_UpdateLayoutSize(Width, ChildHeight);
}

SIZE
Clipper::_SelfLayoutUpdateDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    Element* Child = RosuiGetClippedChild(this);
    SIZE Desired = {};

    if (!Child)
        return Desired;

    Desired = Child->_UpdateDesiredSize(ConstraintWidth, INT_MAX, RenderSurface);
    Desired.cx = (std::min)((int)Desired.cx, ConstraintWidth);
    Desired.cy = (std::min)((int)Desired.cy, ConstraintHeight);
    return Desired;
}

} // namespace DirectUI
