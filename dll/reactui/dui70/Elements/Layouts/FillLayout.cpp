/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that stretches every child over the container
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"

namespace DirectUI
{

/* FillLayout also takes this layoutpos: the child keeps its desired size and is centered */
static const int ROSUI_FILL_LP_CENTER = 10;

class RosuiFillLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_Fill;

    RosuiFillLayoutData()
        : RosuiLayoutData(DataKind)
    {
        SetRectEmpty(&Inset);
    }

    /* Largest margin of any child on each side, every child is inset by it */
    RECT Inset;
};

FillLayout::FillLayout(
    _In_ FillLayout const& Other)
{
}

FillLayout::FillLayout()
{
}

FillLayout::~FillLayout()
{
}

FillLayout&
FillLayout::operator=(
    _In_ FillLayout const& Other)
{
    return *this;
}

HRESULT
WINAPI
FillLayout::Create(
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Value** Result)
{
    Layout* NewLayout;
    HRESULT hr;

    *Result = NULL;

    hr = Create(&NewLayout);
    if (FAILED(hr))
        return hr;

    *Result = Value::CreateLayout(NewLayout);
    if (!*Result)
    {
        NewLayout->Destroy();
        return E_OUTOFMEMORY;
    }

    return S_OK;
}

HRESULT
WINAPI
FillLayout::Create(
    _Outptr_ Layout** Result)
{
    FillLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<FillLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize();
    *Result = NewLayout;
    return S_OK;
}

void
FillLayout::Initialize()
{
    RosuiFillLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiFillLayoutData>(this);
    if (Data)
        SetRectEmpty(&Data->Inset);
}

void
FillLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiFillLayoutData* Data = RosuiGetLayoutData<RosuiFillLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    bool IsRTL = Container->IsRTL();
    int InnerWidth;
    int InnerHeight;
    UINT Count;
    UINT Index;

    if (!Data)
        return;

    InnerWidth = Width - (Data->Inset.left + Data->Inset.right);
    InnerHeight = Height - (Data->Inset.top + Data->Inset.bottom);

    Count = GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);
    for (Index = 0; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
        SIZE Desired;
        int ChildX = Data->Inset.left;
        int ChildY = Data->Inset.top;
        int ChildWidth = InnerWidth;
        int ChildHeight = InnerHeight;

        if (!Child)
            continue;

        Desired = *Child->GetDesiredSize();

        /* Edge positions keep the desired size across the edge, the rest fill the inset box */
        switch (Child->GetLayoutPos())
        {
            case ROSUI_LP_LEFT:
                ChildWidth = Desired.cx;
                break;

            case ROSUI_LP_TOP:
                ChildHeight = Desired.cy;
                break;

            case ROSUI_LP_RIGHT:
                ChildX += InnerWidth - Desired.cx;
                ChildWidth = Desired.cx;
                break;

            case ROSUI_LP_BOTTOM:
                ChildY += InnerHeight - Desired.cy;
                ChildHeight = Desired.cy;
                break;

            case ROSUI_FILL_LP_CENTER:
                ChildWidth = Desired.cx;
                ChildHeight = Desired.cy;
                ChildX += (InnerWidth - ChildWidth) / 2;
                ChildY += (InnerHeight - ChildHeight) / 2;
                break;
        }

        ChildX = RosuiMax(ChildX, 0);
        ChildY = RosuiMax(ChildY, 0);
        ChildWidth = RosuiMax(ChildWidth, 0);
        ChildHeight = RosuiMax(ChildHeight, 0);

        if (IsRTL)
            ChildX = Width - ChildWidth - ChildX;

        Child->_UpdateLayoutPosition(ChildX, ChildY);
        Child->_UpdateLayoutSize(ChildWidth, ChildHeight);
    }

    if (ChildrenValue)
        ChildrenValue->Release();
}

Element*
FillLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    Element* Result = NULL;
    UINT Count;
    UINT Index;

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    /* The children are stacked, so there is nothing beside one of them */
    if (From)
        return NULL;

    Count = GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);
    for (Index = 0; Index < Count && !Result; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, (int)Index, Children);

        if (Child)
            Result = Child->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    return Result;
}

SIZE
FillLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    RosuiFillLayoutData* Data = RosuiGetLayoutData<RosuiFillLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    SIZE Result = { 0, 0 };
    RECT Inset = { 0, 0, 0, 0 };
    int InnerWidth;
    int InnerHeight;
    UINT Count;
    UINT Index;

    if (!Data)
        return Result;

    Count = GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);

    /* The inset is the largest margin per side, never negative */
    for (Index = 0; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
        RECT Margin;

        if (!Child)
            continue;

        RosuiLayoutGetMargin(Child, &Margin);
        Inset.left = RosuiMax(Inset.left, Margin.left);
        Inset.top = RosuiMax(Inset.top, Margin.top);
        Inset.right = RosuiMax(Inset.right, Margin.right);
        Inset.bottom = RosuiMax(Inset.bottom, Margin.bottom);
    }

    Data->Inset = Inset;
    InnerWidth = ConstraintWidth - (Inset.left + Inset.right);
    InnerHeight = ConstraintHeight - (Inset.top + Inset.bottom);

    for (Index = 0; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
        SIZE ChildSize;

        if (!Child)
            continue;

        ChildSize = Child->_UpdateDesiredSize(InnerWidth, InnerHeight, RenderSurface);
        Result.cx = RosuiMax(Result.cx, ChildSize.cx);
        Result.cy = RosuiMax(Result.cy, ChildSize.cy);
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    Result.cx += Inset.left + Inset.right;
    Result.cy += Inset.top + Inset.bottom;
    return Result;
}

} // namespace DirectUI
