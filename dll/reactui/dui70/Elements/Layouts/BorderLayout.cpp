/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that docks children to the edges around a client
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include "BorderLayoutData.h"

namespace DirectUI
{

/* Sides that already hold a docked child */
static const UINT ROSUI_DOCKED_LEFT = 0x1;
static const UINT ROSUI_DOCKED_TOP = 0x2;
static const UINT ROSUI_DOCKED_RIGHT = 0x4;
static const UINT ROSUI_DOCKED_BOTTOM = 0x8;

/* Margins facing inward from the last child docked on each side; neighbors share the larger one */
struct RosuiDockEdges
{
    UINT Docked;
    int Left;
    int Top;
    int Right;
    int Bottom;
};

static
int
RosuiCollapse(
    _In_ int First,
    _In_ int Second)
{
    return (First > Second) ? First : Second;
}

/* Remembers a docked child's inner margin for whatever docks next to it on that side */
static
void
RosuiNoteDocked(
    _Inout_ RosuiDockEdges* Edges,
    _In_ int LayoutPos,
    _In_ const RECT* Margin)
{
    switch (LayoutPos)
    {
        case ROSUI_LP_LEFT:
            Edges->Docked |= ROSUI_DOCKED_LEFT;
            Edges->Left = Margin->right;
            break;

        case ROSUI_LP_TOP:
            Edges->Docked |= ROSUI_DOCKED_TOP;
            Edges->Top = Margin->bottom;
            break;

        case ROSUI_LP_RIGHT:
            Edges->Docked |= ROSUI_DOCKED_RIGHT;
            Edges->Right = Margin->left;
            break;

        case ROSUI_LP_BOTTOM:
            Edges->Docked |= ROSUI_DOCKED_BOTTOM;
            Edges->Bottom = Margin->top;
            break;
    }
}

/* Space kept between two opposite sides when there is no client to put between them */
static
int
RosuiOppositeGap(
    _In_ bool HasNear,
    _In_ int Near,
    _In_ bool HasFar,
    _In_ int Far)
{
    if (HasNear && HasFar)
        return RosuiCollapse(Near, Far);

    if (HasFar)
        return Far;

    return HasNear ? Near : 0;
}

BorderLayout::BorderLayout(
    _In_ const BorderLayout& Other)
{
}

BorderLayout::BorderLayout()
{
}

BorderLayout::~BorderLayout()
{
}

BorderLayout&
BorderLayout::operator=(
    _In_ const BorderLayout& Other)
{
    return *this;
}

long
WINAPI
BorderLayout::Create(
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
BorderLayout::Create(
    _Outptr_ Layout** Result)
{
    BorderLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<BorderLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize();
    *Result = NewLayout;
    return S_OK;
}

void
BorderLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    UINT Count = GetLayoutChildCount(Container);
    RosuiDockEdges Edges = {};
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    bool IsRTL = Container->IsRTL();
    int RemainingWidth = Width;
    int RemainingHeight = Height;
    int Left = 0;
    int Top = 0;
    UINT Index;

    if (!Data || !Count)
        return;

    Children = Container->GetChildren(&ChildrenValue);

    /* Edge children in order, each taking its desired size off the remaining box */
    for (Index = 0; Index < Count && (RemainingWidth > 0 || RemainingHeight > 0); Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
        int LayoutPos;
        RECT Margin;
        SIZE Desired;
        int ChildX;
        int ChildY;
        int ChildWidth;
        int ChildHeight;
        int Gap;

        if (!Child || Child == Data->Client)
            continue;

        LayoutPos = Child->GetLayoutPos();
        RosuiLayoutGetMargin(Child, &Margin);
        Desired = *Child->GetDesiredSize();

        if (LayoutPos == ROSUI_LP_LEFT || LayoutPos == ROSUI_LP_RIGHT)
        {
            if (LayoutPos == ROSUI_LP_LEFT)
            {
                if (Edges.Docked & ROSUI_DOCKED_LEFT)
                {
                    Gap = RosuiMin(RosuiCollapse(Edges.Left, Margin.left), RemainingWidth);
                    Left += Gap;
                    RemainingWidth -= Gap;
                }
            }
            else if (Edges.Docked & ROSUI_DOCKED_RIGHT)
            {
                RemainingWidth = RosuiMax(RemainingWidth - RosuiCollapse(Edges.Right, Margin.right), 0);
            }

            RosuiNoteDocked(&Edges, LayoutPos, &Margin);

            ChildY = Top;
            ChildHeight = RemainingHeight;
            if (Edges.Docked & ROSUI_DOCKED_TOP)
            {
                Gap = RosuiMin(RosuiCollapse(Edges.Top, Margin.top), RemainingHeight);
                ChildY += Gap;
                ChildHeight -= Gap;
            }

            if (Edges.Docked & ROSUI_DOCKED_BOTTOM)
                ChildHeight = RosuiMax(ChildHeight - RosuiCollapse(Edges.Bottom, Margin.bottom), 0);

            ChildWidth = RosuiMin(Desired.cx, RemainingWidth);
            RemainingWidth -= ChildWidth;

            if (LayoutPos == ROSUI_LP_LEFT)
            {
                ChildX = Left;
                Left += ChildWidth;
            }
            else
            {
                ChildX = Left + RemainingWidth;
            }
        }
        else
        {
            /* Anything that is not left, right or top stacks from the bottom */
            if (LayoutPos == ROSUI_LP_TOP)
            {
                if (Edges.Docked & ROSUI_DOCKED_TOP)
                {
                    Gap = RosuiMin(RosuiCollapse(Edges.Top, Margin.top), RemainingHeight);
                    Top += Gap;
                    RemainingHeight -= Gap;
                }

                RosuiNoteDocked(&Edges, ROSUI_LP_TOP, &Margin);
            }
            else
            {
                if (Edges.Docked & ROSUI_DOCKED_BOTTOM)
                {
                    RemainingHeight = RosuiMax(RemainingHeight - RosuiCollapse(Edges.Bottom, Margin.bottom),
                                          0);
                }

                RosuiNoteDocked(&Edges, ROSUI_LP_BOTTOM, &Margin);
            }

            ChildX = Left;
            ChildWidth = RemainingWidth;
            if (Edges.Docked & ROSUI_DOCKED_LEFT)
            {
                Gap = RosuiMin(RosuiCollapse(Edges.Left, Margin.left), RemainingWidth);
                ChildX += Gap;
                ChildWidth -= Gap;
            }

            if (Edges.Docked & ROSUI_DOCKED_RIGHT)
                ChildWidth = RosuiMax(ChildWidth - RosuiCollapse(Edges.Right, Margin.right), 0);

            ChildHeight = RosuiMin(Desired.cy, RemainingHeight);
            RemainingHeight -= ChildHeight;

            if (LayoutPos == ROSUI_LP_TOP)
            {
                ChildY = Top;
                Top += ChildHeight;
            }
            else
            {
                ChildY = Top + RemainingHeight;
            }
        }

        if (IsRTL)
            ChildX = Width - ChildWidth - ChildX;

        Child->_UpdateLayoutPosition(ChildX, ChildY);
        Child->_UpdateLayoutSize(ChildWidth, ChildHeight);
    }

    /* Out of room: whatever is left gets the empty remainder */
    for (; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);

        if (!Child)
            continue;

        Child->_UpdateLayoutPosition(IsRTL ? Width - Left - RemainingWidth : Left, Top);
        Child->_UpdateLayoutSize(RemainingWidth, RemainingHeight);
    }

    if (Data->Client)
    {
        if (RemainingWidth || RemainingHeight)
        {
            RECT Margin;
            int ChildX = Left;
            int ChildY = Top;
            int ChildWidth = RemainingWidth;
            int ChildHeight = RemainingHeight;
            int Gap;

            RosuiLayoutGetMargin(Data->Client, &Margin);

            if (Edges.Docked & ROSUI_DOCKED_LEFT)
            {
                Gap = RosuiMin(RosuiCollapse(Edges.Left, Margin.left), ChildWidth);
                ChildX += Gap;
                ChildWidth -= Gap;
            }

            if (Edges.Docked & ROSUI_DOCKED_TOP)
            {
                Gap = RosuiMin(RosuiCollapse(Edges.Top, Margin.top), ChildHeight);
                ChildY += Gap;
                ChildHeight -= Gap;
            }

            if (Edges.Docked & ROSUI_DOCKED_RIGHT)
                ChildWidth = RosuiMax(ChildWidth - RosuiCollapse(Edges.Right, Margin.right), 0);

            if (Edges.Docked & ROSUI_DOCKED_BOTTOM)
                ChildHeight = RosuiMax(ChildHeight - RosuiCollapse(Edges.Bottom, Margin.bottom), 0);

            if (IsRTL)
                ChildX = Width - ChildWidth - ChildX;

            Data->Client->_UpdateLayoutPosition(ChildX, ChildY);
            Data->Client->_UpdateLayoutSize(ChildWidth, ChildHeight);
        }
        else
        {
            UpdateLayoutRect(Container, Width, Height, Data->Client, Left, Top, 0, 0);
        }
    }

    if (ChildrenValue)
        ChildrenValue->Release();
}

/* Edge an entering move starts from: moving left enters through the right edge, and so on */
static
int
RosuiBorderEntryEdge(
    _In_ int Direction)
{
    switch (Direction)
    {
        case ROSUI_NAV_LEFT:
            return ROSUI_LP_RIGHT;
        case ROSUI_NAV_UP:
            return ROSUI_LP_BOTTOM;
        case ROSUI_NAV_DOWN:
            return ROSUI_LP_TOP;
    }

    return ROSUI_LP_LEFT;
}

static
int
RosuiBorderOppositeEdge(
    _In_ int Edge)
{
    switch (Edge)
    {
        case ROSUI_LP_LEFT:
            return ROSUI_LP_RIGHT;
        case ROSUI_LP_TOP:
            return ROSUI_LP_BOTTOM;
        case ROSUI_LP_RIGHT:
            return ROSUI_LP_LEFT;
    }

    return ROSUI_LP_TOP;
}

/* True when Direction leads from a piece docked on Edge toward the middle */
static
bool
RosuiBorderFacesInward(
    _In_ int Edge,
    _In_ int Direction)
{
    switch (Edge)
    {
        case ROSUI_LP_LEFT:
            return Direction == ROSUI_NAV_RIGHT;
        case ROSUI_LP_TOP:
            return Direction == ROSUI_NAV_DOWN;
        case ROSUI_LP_RIGHT:
            return Direction == ROSUI_NAV_LEFT;
        case ROSUI_LP_BOTTOM:
            return Direction == ROSUI_NAV_UP;
    }

    return false;
}

/* True when Direction leads toward the side a piece is docked on */
static
bool
RosuiBorderFacesOutward(
    _In_ int Edge,
    _In_ int Direction)
{
    switch (Edge)
    {
        case ROSUI_LP_LEFT:
            return Direction == ROSUI_NAV_LEFT;
        case ROSUI_LP_TOP:
            return Direction == ROSUI_NAV_UP;
        case ROSUI_LP_RIGHT:
            return Direction == ROSUI_NAV_RIGHT;
        case ROSUI_LP_BOTTOM:
            return Direction == ROSUI_NAV_DOWN;
    }

    return false;
}

Element*
BorderLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ const NavReference* Reference,
    _In_ unsigned long Flags)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    Element* Result = NULL;
    int FromPos = ROSUI_LP_LEFT;
    int FromIndex = -1;
    int Count;
    int Index;

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    if (From == Container)
        return NULL;

    Count = (int)GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);

    if (!From)
    {
        /* Entering: start from the edge the move comes in through */
        FromPos = RosuiBorderEntryEdge(NavigateDirection);
    }
    else
    {
        FromPos = From->GetLayoutPos();
        FromIndex = (FromPos == ROSUI_LP_CLIENT) ? Count : GetLayoutIndexFromChild(Container, From);
    }

    if (!From || (FromPos != ROSUI_LP_CLIENT && RosuiBorderFacesInward(FromPos, NavigateDirection)))
    {
        /* Toward the middle: the pieces docked inside From compete, the client last */
        int OppositePos = RosuiBorderOppositeEdge(FromPos);
        bool IsPastSameEdge = false;
        Element* Fallback = NULL;
        bool IsDone = false;
        NavScoring Score;

        Score.Init(Container, NavigateDirection, Reference);
        for (Index = FromIndex + 1; Index < Count && !IsDone; Index++)
        {
            Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
            Element* Landing;
            int ChildPos;

            if (!Child || Child == Data->Client)
                continue;

            Landing = Child->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
            if (!Landing)
                continue;

            ChildPos = Child->GetLayoutPos();

            /* The next piece on the same edge is the obvious next stop */
            if (!IsPastSameEdge && ChildPos == FromPos)
            {
                Result = Landing;
                IsDone = true;
                break;
            }

            if (ChildPos == OppositePos)
            {
                Fallback = Landing;
            }
            else
            {
                if (Score.TrackScore(Child, Landing))
                {
                    Result = Score.peWinner;
                    IsDone = true;
                    break;
                }
                IsPastSameEdge = true;
            }

            /* A later piece on From's edge closes off everything inside it */
            if (ChildPos == FromPos)
            {
                Result = Score.peWinner;
                IsDone = true;
            }
        }

        if (!IsDone)
        {
            if (Data->Client)
            {
                Element* Landing = Data->Client->GetAdjacent(NULL, NavigateDirection, Reference,
                                                             Flags);

                if (Landing)
                    Score.TrackScore(Data->Client, Landing);
            }

            Result = Score.peWinner;
            if (!Result)
                Result = Fallback;

            /* Nothing inside: the opposite edge outside From is next */
            for (Index = FromIndex - 1; Index >= 0 && !Result; Index -= 1)
            {
                Element* Child = GetChildFromLayoutIndex(Container, Index, Children);

                if (Child && Child->GetLayoutPos() == OppositePos)
                    Result = Child->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
            }
        }
    }
    else
    {
        /* Away from the middle: the first piece outside From docked on that side */
        for (Index = FromIndex - 1; Index >= 0 && !Result; Index -= 1)
        {
            Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
            Element* Landing;

            if (!Child)
                continue;

            Landing = Child->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
            if (Landing && RosuiBorderFacesOutward(Child->GetLayoutPos(), NavigateDirection))
                Result = Landing;
        }
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    return Result;
}

void
BorderLayout::Initialize()
{
    RosuiBorderLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    if (Data)
    {
        Data->Client = NULL;
        Data->Desired.cx = 0;
        Data->Desired.cy = 0;
    }
}

void
BorderLayout::OnAdd(
    _In_ Element* Container,
    _In_reads_(Count) Element** Added,
    _In_ unsigned int Count)
{
    unsigned int i;

    /* The last client added wins */
    for (i = 0; i < Count; i++)
    {
        if (Added[i] && Added[i]->GetLayoutPos() == ROSUI_LP_CLIENT)
            SetClient(Added[i]);
    }

    Layout::OnAdd(Container, Added, Count);
}

void
BorderLayout::OnLayoutPosChanged(
    _In_ Element* Container,
    _In_ Element* Changed,
    _In_ int OldLayoutPos,
    _In_ int NewLayoutPos)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);

    if (Data && Data->Client == Changed)
        Data->Client = NULL;

    if (NewLayoutPos == ROSUI_LP_CLIENT)
        SetClient(Changed);

    Layout::OnLayoutPosChanged(Container, Changed, OldLayoutPos, NewLayoutPos);
}

void
BorderLayout::OnRemove(
    _In_ Element* Container,
    _In_reads_(Count) Element** Removed,
    _In_ unsigned int Count)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    unsigned int i;

    for (i = 0; Data && i < Count; i++)
    {
        if (Removed[i] == Data->Client)
            Data->Client = NULL;
    }

    Layout::OnRemove(Container, Removed, Count);
}

SIZE
BorderLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);
    UINT Count = GetLayoutChildCount(Container);
    RosuiDockEdges Edges = {};
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    SIZE Result = { 0, 0 };
    int RemainingWidth = ConstraintWidth;
    int RemainingHeight = ConstraintHeight;
    int SpareWidth = 0;
    int SpareHeight = 0;
    UINT Index;

    if (!Data)
        return Result;

    Data->Desired = Result;
    if (!Count)
        return Result;

    Children = Container->GetChildren(&ChildrenValue);
    if (!Children)
        goto Done;

    /*
     * Side children add their width and stand next to each other; top and bottom children add
     * their height. Each axis keeps the size the other kind already covers as spare room.
     */
    for (Index = 0; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
        int LayoutPos;
        RECT Margin;
        SIZE ChildSize;
        int GapX = 0;
        int GapY = 0;
        int ChildWidth;
        int ChildHeight;

        if (!Child || Child == Data->Client)
            continue;

        LayoutPos = Child->GetLayoutPos();
        RosuiLayoutGetMargin(Child, &Margin);

        if (LayoutPos != ROSUI_LP_RIGHT && (Edges.Docked & ROSUI_DOCKED_LEFT))
            GapX = RosuiCollapse(Edges.Left, Margin.left);

        if (LayoutPos != ROSUI_LP_LEFT && (Edges.Docked & ROSUI_DOCKED_RIGHT))
            GapX += RosuiCollapse(Edges.Right, Margin.right);

        if (LayoutPos != ROSUI_LP_BOTTOM && (Edges.Docked & ROSUI_DOCKED_TOP))
            GapY = RosuiCollapse(Edges.Top, Margin.top);

        if (LayoutPos != ROSUI_LP_TOP && (Edges.Docked & ROSUI_DOCKED_BOTTOM))
            GapY += RosuiCollapse(Edges.Bottom, Margin.bottom);

        RosuiNoteDocked(&Edges, LayoutPos, &Margin);

        ChildSize = Child->_UpdateDesiredSize(RemainingWidth - GapX, RemainingHeight - GapY,
                                              RenderSurface);
        ChildWidth = ChildSize.cx + GapX;
        ChildHeight = ChildSize.cy + GapY;

        if (LayoutPos == ROSUI_LP_LEFT || LayoutPos == ROSUI_LP_RIGHT)
        {
            ChildWidth = RosuiMin(ChildWidth, RemainingWidth);
            RemainingWidth -= ChildWidth;

            SpareWidth -= ChildWidth;
            if (SpareWidth < 0)
            {
                Data->Desired.cx -= SpareWidth;
                SpareWidth = 0;
            }

            if (ChildHeight > SpareHeight)
            {
                Data->Desired.cy += ChildHeight - SpareHeight;
                SpareHeight = ChildHeight;
            }
        }
        else
        {
            ChildHeight = RosuiMin(ChildHeight, RemainingHeight);
            RemainingHeight -= ChildHeight;

            SpareHeight -= ChildHeight;
            if (SpareHeight < 0)
            {
                Data->Desired.cy -= SpareHeight;
                SpareHeight = 0;
            }

            if (ChildWidth > SpareWidth)
            {
                Data->Desired.cx += ChildWidth - SpareWidth;
                SpareWidth = ChildWidth;
            }
        }

        if (!RemainingWidth && !RemainingHeight)
            break;
    }

    /* The client, or the margin between opposite sides, only counts when everything else fit */
    if (Index == Count)
    {
        int EdgeWidth;
        int EdgeHeight;

        if (Data->Client)
        {
            RECT Margin;
            SIZE ClientSize;
            int GapX = 0;
            int GapY = 0;

            RosuiLayoutGetMargin(Data->Client, &Margin);

            if (Edges.Docked & ROSUI_DOCKED_LEFT)
                GapX = RosuiCollapse(Edges.Left, Margin.left);

            if (Edges.Docked & ROSUI_DOCKED_TOP)
                GapY = RosuiCollapse(Edges.Top, Margin.top);

            if (Edges.Docked & ROSUI_DOCKED_RIGHT)
                GapX += RosuiCollapse(Edges.Right, Margin.right);

            if (Edges.Docked & ROSUI_DOCKED_BOTTOM)
                GapY += RosuiCollapse(Edges.Bottom, Margin.bottom);

            ClientSize = Data->Client->_UpdateDesiredSize(RemainingWidth - GapX,
                                                          RemainingHeight - GapY,
                                                          RenderSurface);
            EdgeWidth = GapX + ClientSize.cx;
            EdgeHeight = GapY + ClientSize.cy;
        }
        else
        {
            EdgeWidth = RosuiOppositeGap((Edges.Docked & ROSUI_DOCKED_LEFT) != 0, Edges.Left,
                                         (Edges.Docked & ROSUI_DOCKED_RIGHT) != 0, Edges.Right);
            EdgeHeight = RosuiOppositeGap((Edges.Docked & ROSUI_DOCKED_TOP) != 0, Edges.Top,
                                          (Edges.Docked & ROSUI_DOCKED_BOTTOM) != 0, Edges.Bottom);
        }

        if (EdgeWidth > SpareWidth)
            Data->Desired.cx += EdgeWidth - SpareWidth;

        if (EdgeHeight > SpareHeight)
            Data->Desired.cy += EdgeHeight - SpareHeight;
    }

Done:
    if (ChildrenValue)
        ChildrenValue->Release();

    if (Data->Desired.cx > ConstraintWidth)
        Data->Desired.cx = ConstraintWidth;

    if (Data->Desired.cy > ConstraintHeight)
        Data->Desired.cy = ConstraintHeight;

    return Data->Desired;
}

void
BorderLayout::SetClient(
    _In_opt_ Element* Client)
{
    RosuiBorderLayoutData* Data = RosuiGetLayoutData<RosuiBorderLayoutData>(this);

    if (Data)
        Data->Client = Client;
}

} // namespace DirectUI
