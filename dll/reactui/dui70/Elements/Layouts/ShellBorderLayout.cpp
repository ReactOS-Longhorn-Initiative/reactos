/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Border layout variant with shell tab ordering
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include "BorderLayoutData.h"

namespace DirectUI
{

/* Logical navigation directions; bit 0 marks the logical ones */
static const int ROSUI_NAVIGATE_LOGICAL = 0x1;
static const int ROSUI_NAVIGATE_LAST = 1;
static const int ROSUI_NAVIGATE_FIRST = 3;
static const int ROSUI_NAVIGATE_PREVIOUS = 9;
static const int ROSUI_NAVIGATE_NEXT = 11;

ShellBorderLayout::ShellBorderLayout(
    _In_ ShellBorderLayout const& Other)
{
}

ShellBorderLayout::ShellBorderLayout()
{
}

ShellBorderLayout::~ShellBorderLayout()
{
    _Reset();
}

ShellBorderLayout&
ShellBorderLayout::operator=(
    _In_ ShellBorderLayout const& Other)
{
    return *this;
}

long
WINAPI
ShellBorderLayout::Create(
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

long
WINAPI
ShellBorderLayout::Create(
    _Outptr_ Layout** Result)
{
    ShellBorderLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<ShellBorderLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize();
    *Result = NewLayout;
    return S_OK;
}

/* Tab and shift+tab walk the shell order, everything else is the plain border layout */
Element*
ShellBorderLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    RosuiBorderLayoutData* Data;
    int Count;
    int Start;
    int Step;
    int Found;
    int i;

    if (!(NavigateDirection & ROSUI_NAVIGATE_LOGICAL) || FAILED(_CalcTabOrder(Container)))
        return BorderLayout::GetAdjacent(Container, From, NavigateDirection, Reference, Flags);

    Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    Count = Data ? (int)Data->TabOrder.size() : 0;
    if (!Count)
        return BorderLayout::GetAdjacent(Container, From, NavigateDirection, Reference, Flags);

    Found = -1;
    for (i = 0; i < Count; i++)
    {
        if (Data->TabOrder[i] == From)
        {
            Found = i;
            break;
        }
    }

    switch (NavigateDirection)
    {
        case ROSUI_NAVIGATE_FIRST:
            Start = 0;
            Step = 1;
            break;

        case ROSUI_NAVIGATE_LAST:
            Start = Count - 1;
            Step = -1;
            break;

        case ROSUI_NAVIGATE_NEXT:
            NavigateDirection = ROSUI_NAVIGATE_FIRST;
            Start = (Found >= 0) ? Found + 1 : 0;
            Step = 1;
            break;

        case ROSUI_NAVIGATE_PREVIOUS:
            NavigateDirection = ROSUI_NAVIGATE_LAST;
            Start = (Found >= 0) ? Found - 1 : Count - 1;
            Step = -1;
            break;

        default:
            return BorderLayout::GetAdjacent(Container, From, NavigateDirection, Reference, Flags);
    }

    for (i = Start; i >= 0 && i < Count; i += Step)
    {
        Element* Target = Data->TabOrder[i];
        Element* Result;

        if (!Target)
            continue;

        Result = Target->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
        if (Result)
            return Result;
    }

    return NULL;
}

void
ShellBorderLayout::OnAdd(
    _In_ Element* Container,
    _In_reads_(Count) Element** Added,
    _In_ unsigned int Count)
{
    _Reset();
    BorderLayout::OnAdd(Container, Added, Count);
}

void
ShellBorderLayout::OnLayoutPosChanged(
    _In_ Element* Container,
    _In_ Element* Changed,
    _In_ int OldLayoutPos,
    _In_ int NewLayoutPos)
{
    _Reset();
    BorderLayout::OnLayoutPosChanged(Container, Changed, OldLayoutPos, NewLayoutPos);
}

void
ShellBorderLayout::OnRemove(
    _In_ Element* Container,
    _In_reads_(Count) Element** Removed,
    _In_ unsigned int Count)
{
    _Reset();
    BorderLayout::OnRemove(Container, Removed, Count);
}

/*
 * Tab order reads like the screen: lefts, then a top followed by the rights seen so far
 * (nearest first), the client, then the rest of the rights; bottoms stay after what follows them.
 */
long
ShellBorderLayout::_CalcTabOrder(
    _In_ Element* Container)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    std::vector<Element*> PendingRights;
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    UINT Count;
    UINT Index;
    size_t Insert = 0;

    if (!Data)
        return E_OUTOFMEMORY;

    if (Data->HasTabOrder)
        return S_OK;

    Children = Container->GetChildren(&ChildrenValue);
    if (!Children)
    {
        if (ChildrenValue)
            ChildrenValue->Release();

        _Reset();
        return E_OUTOFMEMORY;
    }

    Data->TabOrder.clear();
    Count = GetLayoutChildCount(Container);
    for (Index = 0; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);

        if (!Child)
            continue;

        switch (Child->GetLayoutPos())
        {
            case ROSUI_LP_LEFT:
                Data->TabOrder.insert(Data->TabOrder.begin() + Insert, Child);
                Insert++;
                break;

            case ROSUI_LP_TOP:
                Data->TabOrder.insert(Data->TabOrder.begin() + Insert, Child);
                Insert++;
                Data->TabOrder.insert(Data->TabOrder.begin() + Insert, PendingRights.begin(),
                                      PendingRights.end());
                Insert += PendingRights.size();
                PendingRights.clear();
                break;

            case ROSUI_LP_RIGHT:
                PendingRights.insert(PendingRights.begin(), Child);
                break;

            case ROSUI_LP_BOTTOM:
                Data->TabOrder.insert(Data->TabOrder.begin() + Insert, Child);
                break;
        }
    }

    if (Data->Client)
    {
        Data->TabOrder.insert(Data->TabOrder.begin() + Insert, Data->Client);
        Insert++;
    }

    Data->TabOrder.insert(Data->TabOrder.begin() + Insert, PendingRights.begin(),
                          PendingRights.end());
    Data->HasTabOrder = true;

    if (ChildrenValue)
        ChildrenValue->Release();

    return S_OK;
}

void
ShellBorderLayout::_Reset()
{
    RosuiBorderLayoutData* Data = static_cast<RosuiBorderLayoutData*>(RosuiFindLayoutData(this));

    if (Data && Data->Kind == RosuiLayoutData_Border)
    {
        Data->TabOrder.clear();
        Data->HasTabOrder = false;
    }
}

} // namespace DirectUI
