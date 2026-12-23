/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that flows children along lines
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include "FlowLayoutData.h"

namespace DirectUI
{

/* Axis helpers: Main is the flow direction, Cross the direction lines stack in */
static
int
RosuiMain(
    _In_ bool IsVertical,
    _In_ SIZE Size)
{
    return IsVertical ? Size.cy : Size.cx;
}

static
int
RosuiCross(
    _In_ bool IsVertical,
    _In_ SIZE Size)
{
    return IsVertical ? Size.cx : Size.cy;
}

static
int
RosuiMainNear(
    _In_ bool IsVertical,
    _In_ const RECT* Margin)
{
    return IsVertical ? Margin->top : Margin->left;
}

static
int
RosuiMainFar(
    _In_ bool IsVertical,
    _In_ const RECT* Margin)
{
    return IsVertical ? Margin->bottom : Margin->right;
}

static
int
RosuiCrossNear(
    _In_ bool IsVertical,
    _In_ const RECT* Margin)
{
    return IsVertical ? Margin->left : Margin->top;
}

static
int
RosuiCrossFar(
    _In_ bool IsVertical,
    _In_ const RECT* Margin)
{
    return IsVertical ? Margin->right : Margin->bottom;
}

static
SIZE
RosuiMeasureAxis(
    _In_ bool IsVertical,
    _In_ Element* Child,
    _In_ int MainConstraint,
    _In_ int CrossConstraint,
    _In_opt_ Surface* RenderSurface)
{
    if (IsVertical)
        return Child->_UpdateDesiredSize(CrossConstraint, MainConstraint, RenderSurface);

    return Child->_UpdateDesiredSize(MainConstraint, CrossConstraint, RenderSurface);
}

/* How far a child's margin reaches past the near cross edge of its line, given its alignment */
static
int
RosuiNearReach(
    _In_ UINT ItemAlign,
    _In_ int CrossMargin,
    _In_ int Thickness)
{
    switch (ItemAlign)
    {
        case ROSUI_FLOW_ALIGN_CENTER:
            return CrossMargin + (Thickness + 1) / 2;

        case ROSUI_FLOW_ALIGN_FAR:
            return CrossMargin + Thickness;

        default:
            return CrossMargin;
    }
}

/* Same for the far cross edge */
static
int
RosuiFarReach(
    _In_ UINT ItemAlign,
    _In_ int CrossMargin,
    _In_ int Thickness)
{
    switch (ItemAlign)
    {
        case ROSUI_FLOW_ALIGN_CENTER:
            return CrossMargin + Thickness / 2;

        case ROSUI_FLOW_ALIGN_NEAR:
            return CrossMargin + Thickness;

        default:
            return CrossMargin;
    }
}

SIZE
RosuiFlowMeasure(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* RenderSurface,
    _Inout_ bool* IsCacheDirty)
{
    int MainConstraint = IsVertical ? ConstraintHeight : ConstraintWidth;
    int CrossConstraint = IsVertical ? ConstraintWidth : ConstraintHeight;
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    UINT Count;
    UINT Index = 0;
    int CrossTotal = 0;
    int MainExtent = 0;
    int NearReach = 0;
    int FarReach = 0;
    int PreviousFarReach = 0;
    int MainSize;
    int CrossSize;

    *IsCacheDirty = true;

    Count = Owner->GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);
    Data->Lines.clear();

    while (Index < Count)
    {
        RosuiFlowLine Line;
        Element* Child = Owner->GetChildFromLayoutIndex(Container, Index, Children);
        RECT Margin;
        SIZE ChildSize;
        int Position;
        int PreviousFar;

        if (!Child)
        {
            Index++;
            continue;
        }

        Line.First = Index;
        Line.Offset = CrossTotal;

        ChildSize = RosuiMeasureAxis(IsVertical, Child, MainConstraint, CrossConstraint,
                                     RenderSurface);
        RosuiLayoutGetMargin(Child, &Margin);

        Line.Thickness = RosuiCross(IsVertical, ChildSize);
        Line.Positions.push_back(0);

        /* The first line has nothing before it, so its near reach stays zero */
        if (Data->Wrap)
        {
            if (!Data->Lines.empty())
            {
                NearReach = RosuiNearReach(Data->ItemAlign, RosuiCrossNear(IsVertical, &Margin),
                                           RosuiCross(IsVertical, ChildSize));
            }

            FarReach = RosuiFarReach(Data->ItemAlign, RosuiCrossFar(IsVertical, &Margin),
                                     RosuiCross(IsVertical, ChildSize));
        }

        Position = RosuiMain(IsVertical, ChildSize);
        PreviousFar = RosuiMainFar(IsVertical, &Margin);

        for (Index++; Index < Count; Index++)
        {
            int Gap;

            Child = Owner->GetChildFromLayoutIndex(Container, Index, Children);
            if (!Child)
                break;

            ChildSize = RosuiMeasureAxis(IsVertical, Child, MainConstraint, CrossConstraint,
                                         RenderSurface);
            RosuiLayoutGetMargin(Child, &Margin);

            /* Margins between neighbors collapse into the larger one */
            Gap = RosuiMax(PreviousFar, RosuiMainNear(IsVertical, &Margin));
            if (Position + RosuiMain(IsVertical, ChildSize) + Gap > MainConstraint)
            {
                if (Data->Wrap)
                    break;

                /* One line only: squeeze the child into what is left */
                ChildSize = RosuiMeasureAxis(IsVertical, Child, MainConstraint - Gap - Position,
                                             CrossConstraint, RenderSurface);
            }

            Line.Positions.push_back(Position + Gap);
            Line.Thickness = RosuiMax(Line.Thickness, RosuiCross(IsVertical, ChildSize));
            Position += Gap + RosuiMain(IsVertical, ChildSize);

            if (Data->Wrap)
            {
                if (!Data->Lines.empty())
                {
                    NearReach = RosuiMax(NearReach,
                                         RosuiNearReach(Data->ItemAlign,
                                                        RosuiCrossNear(IsVertical, &Margin),
                                                        RosuiCross(IsVertical, ChildSize)));
                }

                FarReach = RosuiMax(FarReach,
                                    RosuiFarReach(Data->ItemAlign,
                                                  RosuiCrossFar(IsVertical, &Margin),
                                                  RosuiCross(IsVertical, ChildSize)));
            }

            PreviousFar = RosuiMainFar(IsVertical, &Margin);
        }

        MainExtent = RosuiMax(MainExtent, Position);

        if (Data->Wrap)
        {
            /* What reaches past the line itself is what spaces the lines apart */
            switch (Data->ItemAlign)
            {
                case ROSUI_FLOW_ALIGN_CENTER:
                    NearReach = RosuiMax(0, NearReach - (Line.Thickness + 1) / 2);
                    FarReach = RosuiMax(0, FarReach - Line.Thickness / 2);
                    break;

                case ROSUI_FLOW_ALIGN_FAR:
                    NearReach = RosuiMax(0, NearReach - Line.Thickness);
                    break;

                case ROSUI_FLOW_ALIGN_NEAR:
                    FarReach = RosuiMax(0, FarReach - Line.Thickness);
                    break;
            }

            if (!Data->Lines.empty())
            {
                int LineGap = RosuiMax(PreviousFarReach, NearReach);

                Line.Offset += LineGap;
                CrossTotal += LineGap;
            }

            PreviousFarReach = FarReach;
        }

        CrossTotal += Line.Thickness;
        Line.Length = Position;
        Data->Lines.push_back(Line);
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    MainSize = RosuiMin(MainExtent, MainConstraint);
    CrossSize = RosuiMin(CrossTotal, CrossConstraint);
    Data->Desired.cx = IsVertical ? CrossSize : MainSize;
    Data->Desired.cy = IsVertical ? MainSize : CrossSize;

    *IsCacheDirty = false;
    return Data->Desired;
}

void
RosuiFlowArrange(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height,
    _In_ bool IsCacheDirty)
{
    int MainSize = IsVertical ? Height : Width;
    int CrossSize = IsVertical ? Width : Height;
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    UINT LineCount = (UINT)Data->Lines.size();
    UINT Count;
    UINT Index = 0;
    UINT LineIndex;
    int BlockTotal = 0;
    int BlockOffset = 0;

    if (!LineCount || IsCacheDirty)
        return;

    Count = Owner->GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);

    if (Data->BlockAlign != ROSUI_FLOW_ALIGN_NEAR)
    {
        const RosuiFlowLine& Last = Data->Lines[LineCount - 1];

        BlockTotal = Last.Offset + Last.Thickness;
        if (Data->BlockAlign == ROSUI_FLOW_ALIGN_CENTER)
            BlockOffset = (CrossSize - BlockTotal) / 2;
        else if (Data->BlockAlign == ROSUI_FLOW_ALIGN_FAR)
            BlockOffset = CrossSize - BlockTotal;
    }

    for (LineIndex = 0; LineIndex < LineCount; LineIndex++)
    {
        const RosuiFlowLine& Line = Data->Lines[LineIndex];
        int LineStart = 0;
        int LineOffset = Line.Offset;
        int LineThickness = Line.Thickness;
        UINT Item;

        /* A centered line wider than the container ends up out of view, as on Windows */
        if (Data->LineAlign == ROSUI_FLOW_ALIGN_CENTER)
            LineStart = (int)((UINT)(MainSize - Line.Length) >> 1);
        else if (Data->LineAlign == ROSUI_FLOW_ALIGN_FAR)
            LineStart = MainSize - Line.Length;

        if (Data->BlockAlign == ROSUI_FLOW_ALIGN_JUSTIFY && BlockTotal < CrossSize)
        {
            if (BlockTotal)
            {
                LineThickness = CrossSize * LineThickness / BlockTotal;
                LineOffset = CrossSize * LineOffset / BlockTotal;
            }
            else
            {
                LineOffset = (int)((UINT)(LineIndex * CrossSize) / LineCount);
                LineThickness = (int)((UINT)(LineIndex * CrossSize + CrossSize) / LineCount) -
                                LineOffset;
            }
        }

        for (Item = 0; Item < Line.Positions.size(); Item++, Index++)
        {
            Element* Child = Owner->GetChildFromLayoutIndex(Container, Index, Children);
            SIZE Desired;
            int ItemMain;
            int ItemCross;
            int MainPos = Line.Positions[Item];
            int CrossPos = 0;

            if (!Child)
                continue;

            Desired = *Child->GetDesiredSize();
            ItemMain = RosuiMain(IsVertical, Desired);
            ItemCross = RosuiCross(IsVertical, Desired);

            if (Data->ItemAlign == ROSUI_FLOW_ALIGN_CENTER)
                CrossPos = (LineThickness - ItemCross) / 2;
            else if (Data->ItemAlign == ROSUI_FLOW_ALIGN_FAR)
                CrossPos = LineThickness - ItemCross;
            else if (Data->ItemAlign == ROSUI_FLOW_ALIGN_JUSTIFY)
                ItemCross = LineThickness;

            /* Justified lines stretch their children and the gaps between them */
            if (Data->LineAlign == ROSUI_FLOW_ALIGN_JUSTIFY && (UINT)Line.Length < (UINT)MainSize)
            {
                ItemMain = Line.Length ? (int)((UINT)(ItemMain * MainSize) / (UINT)Line.Length) : 0;
                MainPos = Line.Length ? (int)((UINT)(MainSize * MainPos) / (UINT)Line.Length) : 0;
            }

            MainPos += LineStart;
            CrossPos += BlockOffset + LineOffset;

            if (MainPos < 0)
            {
                ItemMain = RosuiMax(ItemMain + MainPos, 0);
                MainPos = 0;
            }

            if (MainPos + ItemMain > MainSize)
                ItemMain = RosuiMax(0, MainSize - MainPos);

            if (CrossPos < 0)
            {
                ItemCross = RosuiMax(ItemCross + CrossPos, 0);
                CrossPos = 0;
            }

            if (CrossPos + ItemCross > CrossSize)
                ItemCross = RosuiMax(0, CrossSize - CrossPos);

            if (IsVertical)
                Layout::UpdateLayoutRect(Container, Width, Height, Child, CrossPos, MainPos, ItemCross,
                                         ItemMain);
            else
                Layout::UpdateLayoutRect(Container, Width, Height, Child, MainPos, CrossPos, ItemMain,
                                         ItemCross);
        }
    }

    /* Children that never made it into a line are collapsed */
    for (; Index < Count; Index++)
    {
        Element* Child = Owner->GetChildFromLayoutIndex(Container, Index, Children);

        if (Child)
            Layout::UpdateLayoutRect(Container, Width, Height, Child, 0, 0, 0, 0);
    }

    if (ChildrenValue)
        ChildrenValue->Release();
}

int
RosuiFlowFindLine(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_ Element* Child)
{
    int ChildIndex = Owner->GetLayoutIndexFromChild(Container, Child);
    UINT LineIndex;

    if (ChildIndex < 0)
        return -1;

    for (LineIndex = 0; LineIndex < Data->Lines.size(); LineIndex++)
    {
        const RosuiFlowLine& Line = Data->Lines[LineIndex];

        if ((UINT)ChildIndex < Line.First + (UINT)Line.Positions.size())
            return (int)LineIndex;
    }

    return -1;
}

/* Scores the children of one line until one covers most of the reference */
static
void
RosuiFlowScoreLine(
    _In_ Layout* Owner,
    _In_ const RosuiFlowLine& Line,
    _In_ Element* Container,
    _In_opt_ DynamicArray<Element*, 0>* Children,
    _Inout_ NavScoring* Score,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ unsigned long Flags)
{
    UINT Count = (UINT)Line.Positions.size();
    UINT i;

    for (i = 0; i < Count; i++)
    {
        Element* Child = Owner->GetChildFromLayoutIndex(Container, (int)(Line.First + i), Children);

        if (Score->Try(Child, Direction, Reference, Flags))
            break;
    }
}

/*
 * Moves along a line go to the neighbor in that line; moves across lines score the next lines
 * against the reference. Entering scores lines from the side the move comes in through.
 */
Element*
RosuiFlowGetAdjacent(
    _In_ Layout* Owner,
    _In_ RosuiFlowLayoutData* Data,
    _In_ bool IsVertical,
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ unsigned long Flags,
    _In_ bool IsCacheDirty)
{
    bool IsForward = (Direction & ROSUI_NAV_FORWARD) != 0;
    bool IsAcross = ((Direction & ROSUI_NAV_VERTICAL) != 0) != IsVertical;
    int LineCount = (int)Data->Lines.size();
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    Element* Result = NULL;
    NavScoring Score;
    int Line;

    if (!LineCount || IsCacheDirty || From == Container)
        return NULL;

    Children = Container->GetChildren(&ChildrenValue);
    Score.Init(Container, Direction, Reference);

    if (!From && IsAcross)
    {
        for (Line = IsForward ? 0 : LineCount - 1;
             Line >= 0 && Line < LineCount && !Score.peWinner;
             Line += IsForward ? 1 : -1)
        {
            RosuiFlowScoreLine(Owner, Data->Lines[Line], Container, Children, &Score, Direction,
                               Reference, Flags);
        }
        Result = Score.peWinner;
    }
    else if (!From)
    {
        /* Each line's first (or last) child, then each line's second, and so on */
        UINT Position;
        bool IsAnyLeft = true;
        bool IsMajority = false;

        for (Position = 0; IsAnyLeft && !IsMajority && !Score.peWinner; Position++)
        {
            IsAnyLeft = false;
            for (Line = 0; Line < LineCount && !IsMajority; Line++)
            {
                const RosuiFlowLine& Current = Data->Lines[Line];
                UINT Count = (UINT)Current.Positions.size();
                UINT Index;

                if (Position >= Count)
                    continue;

                IsAnyLeft = true;
                Index = Current.First + (IsForward ? Position : Count - Position - 1);
                IsMajority = Score.Try(Owner->GetChildFromLayoutIndex(Container, (int)Index, Children),
                                       Direction, Reference, Flags) != FALSE;
            }
        }
        Result = Score.peWinner;
    }
    else
    {
        int FromLine = RosuiFlowFindLine(Owner, Data, IsVertical, Container, From);

        if (FromLine >= 0 && IsAcross)
        {
            for (Line = FromLine + (IsForward ? 1 : -1);
                 Line >= 0 && Line < LineCount && !Score.peWinner;
                 Line += IsForward ? 1 : -1)
            {
                RosuiFlowScoreLine(Owner, Data->Lines[Line], Container, Children, &Score,
                                   Direction, Reference, Flags);
            }
            Result = Score.peWinner;
        }
        else if (FromLine >= 0)
        {
            const RosuiFlowLine& Current = Data->Lines[FromLine];
            int First = (int)Current.First;
            int Last = First + (int)Current.Positions.size() - 1;
            int Index = Owner->GetLayoutIndexFromChild(Container, From);

            while (!Result && (IsForward ? Index < Last : Index > First))
            {
                Element* Child;

                Index += IsForward ? 1 : -1;
                Child = Owner->GetChildFromLayoutIndex(Container, Index, Children);
                if (Child)
                    Result = Child->GetAdjacent(NULL, Direction, Reference, Flags);
            }
        }
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    return Result;
}

FlowLayout::FlowLayout(
    _In_ FlowLayout const& Other)
{
}

FlowLayout::FlowLayout()
{
}

FlowLayout::~FlowLayout()
{
}

FlowLayout&
FlowLayout::operator=(
    _In_ FlowLayout const& Other)
{
    return *this;
}

long
WINAPI
FlowLayout::Create(
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Value** Result)
{
    /* wrap, block alignment, line alignment, item alignment; missing ones keep these */
    int Settings[4] = { 1, ROSUI_FLOW_ALIGN_NEAR, ROSUI_FLOW_ALIGN_NEAR, ROSUI_FLOW_ALIGN_CENTER };
    Layout* NewLayout;
    HRESULT hr;
    int i;

    *Result = NULL;

    if (ParamCount >= 1 && ParamCount <= (int)_countof(Settings))
    {
        for (i = 0; i < ParamCount; i++)
            Settings[i] = Params[i];
    }

    hr = Create(Settings[0] != 0, Settings[1], Settings[2], Settings[3], &NewLayout);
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
FlowLayout::Create(
    _In_ bool Wrap,
    _In_ unsigned int AlignY,
    _In_ unsigned int LineAlignX,
    _In_ unsigned int LineAlignY,
    _Outptr_ Layout** Result)
{
    FlowLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<FlowLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize(Wrap, AlignY, LineAlignX, LineAlignY);
    *Result = NewLayout;
    return S_OK;
}

int
FlowLayout::GetLine(
    _In_ Element* Container,
    _In_ Element* Child)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    return Data ? RosuiFlowFindLine(this, Data, false, Container, Child) : -1;
}

void
FlowLayout::Initialize(
    _In_ bool Wrap,
    _In_ unsigned int AlignY,
    _In_ unsigned int LineAlignX,
    _In_ unsigned int LineAlignY)
{
    RosuiFlowLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);
    if (!Data)
        return;

    Data->Wrap = Wrap;
    Data->BlockAlign = AlignY;
    Data->LineAlign = LineAlignX;
    Data->ItemAlign = LineAlignY;
    Data->Desired.cx = 0;
    Data->Desired.cy = 0;
    Data->Lines.clear();
}

void
FlowLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    if (Data)
        RosuiFlowArrange(this, Data, false, Container, Width, Height, _fCacheDirty);
}

Element*
FlowLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    if (!Data)
        return NULL;

    return RosuiFlowGetAdjacent(this, Data, false, Container, From, NavigateDirection, Reference,
                                Flags, _fCacheDirty);
}

SIZE
FlowLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    return BuildCacheInfo(Container, ConstraintWidth, ConstraintHeight, RenderSurface, false);
}

SIZE
WINAPI
FlowLayout::SizeZero()
{
    SIZE Zero = { 0, 0 };
    return Zero;
}

SIZE
FlowLayout::BuildCacheInfo(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface,
    _In_ bool IsRealSize)
{
    RosuiFlowLayoutData* Data = RosuiGetLayoutData<RosuiFlowLayoutData>(this);

    if (!Data)
        return SizeZero();

    return RosuiFlowMeasure(this, Data, false, Container, ConstraintWidth, ConstraintHeight,
                            RenderSurface, &_fCacheDirty);
}

} // namespace DirectUI
