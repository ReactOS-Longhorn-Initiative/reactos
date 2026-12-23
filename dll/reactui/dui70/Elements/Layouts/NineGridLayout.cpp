/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that places children in a three by three grid
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"

namespace DirectUI
{

/*
 * Children pick a cell with layoutpos 0 to 8, row by row from the top left. Position 4 is
 * the middle cell; position 9 also takes the middle but covers the whole container.
 */
static const int ROSUI_NINEGRID_TILES = 9;
static const int ROSUI_NINEGRID_CENTER = 4;
static const int ROSUI_NINEGRID_CENTER_FILL = 9;

/* Per axis: margin, column, margin, column, margin, column, margin */
static const int ROSUI_NINEGRID_SLOTS = 7;

static const int ROSUI_NINEGRID_UNSET = -0x7FFFFFFF;

/* Edges are measured before corners, the middle last */
static const int s_NineGridMeasureOrder[ROSUI_NINEGRID_TILES] = { 1, 3, 7, 5, 0, 2, 6, 8, 4 };

class RosuiNineGridLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_NineGrid;

    RosuiNineGridLayoutData()
        : RosuiLayoutData(DataKind),
          IsCenterFilling(false)
    {
        ZeroMemory(Tiles, sizeof(Tiles));
        ZeroMemory(Slots, sizeof(Slots));
        Desired.cx = 0;
        Desired.cy = 0;
    }

    Element* Tiles[ROSUI_NINEGRID_TILES];
    SIZE Desired;

    /* [0] is x, [1] is y; even slots are margins, odd ones the three column or row sizes */
    int Slots[2][ROSUI_NINEGRID_SLOTS];
    bool IsCenterFilling;
};

NineGridLayout::NineGridLayout(
    _In_ NineGridLayout const& Other)
{
}

NineGridLayout::NineGridLayout()
{
}

NineGridLayout::~NineGridLayout()
{
}

NineGridLayout&
NineGridLayout::operator=(
    _In_ NineGridLayout const& Other)
{
    return *this;
}

long
WINAPI
NineGridLayout::Create(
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
NineGridLayout::Create(
    _Outptr_ Layout** Result)
{
    NineGridLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<NineGridLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize();
    *Result = NewLayout;
    return S_OK;
}

void
NineGridLayout::Initialize()
{
    RosuiNineGridLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiNineGridLayoutData>(this);
    if (!Data)
        return;

    ZeroMemory(Data->Tiles, sizeof(Data->Tiles));
    Data->Desired.cx = 0;
    Data->Desired.cy = 0;
    Data->IsCenterFilling = false;
}

void
NineGridLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiNineGridLayoutData* Data = RosuiGetLayoutData<RosuiNineGridLayoutData>(this);
    int Starts[2][ROSUI_NINEGRID_SLOTS];
    int Axis;
    int Slot;
    int Tile;

    if (!Data || _fCacheDirty)
        return;

    /* The middle column and row take whatever the edges and margins leave */
    for (Axis = 0; Axis < 2; Axis++)
    {
        int Remaining = Axis ? Height : Width;

        for (Slot = 0; Slot < ROSUI_NINEGRID_SLOTS; Slot++)
        {
            if (Slot != 3)
                Remaining -= Data->Slots[Axis][Slot];
        }

        Data->Slots[Axis][3] = RosuiMax(Remaining, 0);

        Starts[Axis][0] = 0;
        for (Slot = 1; Slot < ROSUI_NINEGRID_SLOTS; Slot++)
            Starts[Axis][Slot] = Starts[Axis][Slot - 1] + Data->Slots[Axis][Slot - 1];
    }

    for (Tile = 0; Tile < ROSUI_NINEGRID_TILES; Tile++)
    {
        Element* Child = Data->Tiles[Tile];
        int ColumnSlot = 2 * (Tile % 3) + 1;
        int RowSlot = 2 * (Tile / 3) + 1;

        if (!Child)
            continue;

        if (Tile == ROSUI_NINEGRID_CENTER && Data->IsCenterFilling)
        {
            UpdateLayoutRect(Container, Width, Height, Child, 0, 0, Width, Height);
            continue;
        }

        UpdateLayoutRect(Container, Width, Height, Child, Starts[0][ColumnSlot],
                         Starts[1][RowSlot], Data->Slots[0][ColumnSlot],
                         Data->Slots[1][RowSlot]);
    }
}

/*
 * Tiles tried when moving from the tile at Pos in Direction, nearest first (Attempt 0, then 1).
 * Tiles are numbered row by row from the top left; -1 means there is no such tile.
 */
static
int
RosuiNineGridNextTile(
    _In_ int Pos,
    _In_ int Direction,
    _In_ int Attempt)
{
    static const struct
    {
        signed char Left[2];
        signed char Right[2];
        signed char Up[2];
        signed char Down[2];
    } s_Moves[ROSUI_NINEGRID_TILES] =
    {
        { { -1, -1 }, {  1,  2 }, { -1, -1 }, {  3,  6 } },
        { {  0, -1 }, {  2, -1 }, { -1, -1 }, {  4,  7 } },
        { {  1,  0 }, { -1, -1 }, { -1, -1 }, {  5,  8 } },
        { { -1, -1 }, {  4,  5 }, {  0, -1 }, {  6, -1 } },
        { {  3, -1 }, {  5, -1 }, {  1, -1 }, {  7, -1 } },
        { {  4,  3 }, { -1, -1 }, {  2, -1 }, {  8, -1 } },
        { { -1, -1 }, {  7,  8 }, {  3,  0 }, { -1, -1 } },
        { {  6, -1 }, {  8, -1 }, {  4,  1 }, { -1, -1 } },
        { {  7,  6 }, { -1, -1 }, {  5,  2 }, { -1, -1 } },
    };

    if (Pos == ROSUI_NINEGRID_CENTER_FILL)
        Pos = ROSUI_NINEGRID_CENTER;

    if (Pos < 0 || Pos >= ROSUI_NINEGRID_TILES)
        return -1;

    switch (Direction)
    {
        case ROSUI_NAV_LEFT:
            return s_Moves[Pos].Left[Attempt];
        case ROSUI_NAV_RIGHT:
            return s_Moves[Pos].Right[Attempt];
        case ROSUI_NAV_UP:
            return s_Moves[Pos].Up[Attempt];
        case ROSUI_NAV_DOWN:
            return s_Moves[Pos].Down[Attempt];
    }

    return -1;
}

Element*
NineGridLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    RosuiNineGridLayoutData* Data = RosuiGetLayoutData<RosuiNineGridLayoutData>(this);
    bool IsForward = (NavigateDirection & ROSUI_NAV_FORWARD) != 0;
    bool IsVertical = (NavigateDirection & ROSUI_NAV_VERTICAL) != 0;

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    if (From == Container || !Data)
        return NULL;

    if (From)
    {
        int Tile = RosuiNineGridNextTile(From->GetLayoutPos(), NavigateDirection, 0);
        int Attempt;

        for (Attempt = 0; Attempt < 2 && Tile >= 0; Attempt++)
        {
            Element* Target = Data->Tiles[Tile];

            if (Target)
            {
                Element* Result = Target->GetAdjacent(NULL, NavigateDirection, Reference, Flags);

                if (Result)
                    return Result;
            }

            Tile = RosuiNineGridNextTile(From->GetLayoutPos(), NavigateDirection, 1);
        }

        return NULL;
    }

    /* Entering: score the first row (or column) of tiles met, then the next */
    NavScoring Score;
    int Sign = IsForward ? 1 : -1;
    int CellStep = IsVertical ? Sign : 3 * Sign;
    int LineStep = IsVertical ? 3 * Sign : Sign;
    int LineStart = IsForward ? 0 : ROSUI_NINEGRID_TILES - 1;
    int Line;

    Score.Init(Container, NavigateDirection, Reference);
    for (Line = 0; Line < 3; Line++, LineStart += LineStep)
    {
        int Tile = LineStart;
        int i;

        for (i = 0; i < 3; i++, Tile += CellStep)
        {
            Element* Target = Data->Tiles[Tile];
            Element* Landing;

            if (!Target)
                continue;

            Landing = Target->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
            if (Landing && Score.TrackScore(Target, Landing))
                break;
        }

        if (Score.peWinner)
            return Score.peWinner;
    }

    return NULL;
}

void
NineGridLayout::OnAdd(
    _In_ Element* Container,
    _In_reads_(Count) Element** Added,
    _In_ unsigned int Count)
{
    unsigned int i;

    for (i = 0; i < Count; i++)
    {
        if (Added[i])
            _UpdateTileList(Added[i]->GetLayoutPos(), Added[i]);
    }

    Layout::OnAdd(Container, Added, Count);
}

void
NineGridLayout::OnLayoutPosChanged(
    _In_ Element* Container,
    _In_ Element* Changed,
    _In_ int OldLayoutPos,
    _In_ int NewLayoutPos)
{
    _UpdateTileList(OldLayoutPos, NULL);
    _UpdateTileList(NewLayoutPos, Changed);
    Layout::OnLayoutPosChanged(Container, Changed, OldLayoutPos, NewLayoutPos);
}

void
NineGridLayout::OnRemove(
    _In_ Element* Container,
    _In_reads_(Count) Element** Removed,
    _In_ unsigned int Count)
{
    unsigned int i;

    for (i = 0; i < Count; i++)
    {
        if (Removed[i])
            _UpdateTileList(Removed[i]->GetLayoutPos(), NULL);
    }

    Layout::OnRemove(Container, Removed, Count);
}

SIZE
NineGridLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    RosuiNineGridLayoutData* Data = RosuiGetLayoutData<RosuiNineGridLayoutData>(this);
    SIZE Result = { 0, 0 };
    int Remaining[2] = { ConstraintWidth, ConstraintHeight };
    int Axis;
    int Slot;
    int Tile;
    int i;

    if (!Data)
        return Result;

    for (Axis = 0; Axis < 2; Axis++)
    {
        for (Slot = 0; Slot < ROSUI_NINEGRID_SLOTS; Slot++)
            Data->Slots[Axis][Slot] = (Slot & 1) ? 0 : ROSUI_NINEGRID_UNSET;
    }

    /* Margins collapse: each margin slot is the largest margin of the tiles that touch it */
    for (Tile = 0; Tile < ROSUI_NINEGRID_TILES; Tile++)
    {
        int Column = Tile % 3;
        int Row = Tile / 3;
        RECT Margin;

        if (!Data->Tiles[Tile])
            continue;

        RosuiLayoutGetMargin(Data->Tiles[Tile], &Margin);
        Data->Slots[0][2 * Column] = RosuiMax(Data->Slots[0][2 * Column], Margin.left);
        Data->Slots[0][2 * Column + 2] = RosuiMax(Data->Slots[0][2 * Column + 2], Margin.right);
        Data->Slots[1][2 * Row] = RosuiMax(Data->Slots[1][2 * Row], Margin.top);
        Data->Slots[1][2 * Row + 2] = RosuiMax(Data->Slots[1][2 * Row + 2], Margin.bottom);
    }

    for (Axis = 0; Axis < 2; Axis++)
    {
        for (Slot = 0; Slot < ROSUI_NINEGRID_SLOTS; Slot += 2)
        {
            if (Data->Slots[Axis][Slot] == ROSUI_NINEGRID_UNSET)
                Data->Slots[Axis][Slot] = 0;
            else
                Remaining[Axis] -= Data->Slots[Axis][Slot];
        }
    }

    /* Each tile is offered its column and row so far plus the space nobody has claimed yet */
    for (i = 0; i < ROSUI_NINEGRID_TILES; i++)
    {
        int ColumnSlot;
        int RowSlot;
        int OfferX;
        int OfferY;
        SIZE ChildSize;

        Tile = s_NineGridMeasureOrder[i];
        if (!Data->Tiles[Tile])
            continue;

        ColumnSlot = 2 * (Tile % 3) + 1;
        RowSlot = 2 * (Tile / 3) + 1;
        OfferX = Data->Slots[0][ColumnSlot] + Remaining[0];
        OfferY = Data->Slots[1][RowSlot] + Remaining[1];

        if (Tile == ROSUI_NINEGRID_CENTER && Data->IsCenterFilling)
        {
            ChildSize = Data->Tiles[Tile]->_UpdateDesiredSize(ConstraintWidth, ConstraintHeight,
                                                              RenderSurface);
        }
        else
        {
            ChildSize = Data->Tiles[Tile]->_UpdateDesiredSize(OfferX, OfferY, RenderSurface);
        }

        Data->Slots[0][ColumnSlot] = RosuiMax(Data->Slots[0][ColumnSlot], ChildSize.cx);
        Data->Slots[1][RowSlot] = RosuiMax(Data->Slots[1][RowSlot], ChildSize.cy);
        Remaining[0] = OfferX - Data->Slots[0][ColumnSlot];
        Remaining[1] = OfferY - Data->Slots[1][RowSlot];
    }

    for (Slot = 0; Slot < ROSUI_NINEGRID_SLOTS; Slot++)
    {
        Result.cx += Data->Slots[0][Slot];
        Result.cy += Data->Slots[1][Slot];
    }

    Result.cx = RosuiMin(Result.cx, ConstraintWidth);
    Result.cy = RosuiMin(Result.cy, ConstraintHeight);
    Data->Desired = Result;

    _fCacheDirty = false;
    return Result;
}

void
NineGridLayout::_UpdateTileList(
    _In_ int Tile,
    _In_opt_ Element* Child)
{
    RosuiNineGridLayoutData* Data = RosuiGetLayoutData<RosuiNineGridLayoutData>(this);

    if (!Data)
        return;

    if (Tile == ROSUI_NINEGRID_CENTER_FILL)
    {
        Data->IsCenterFilling = true;
        Data->Tiles[ROSUI_NINEGRID_CENTER] = Child;
        return;
    }

    if (Tile == ROSUI_NINEGRID_CENTER)
        Data->IsCenterFilling = false;

    if (Tile >= 0 && Tile < ROSUI_NINEGRID_TILES)
        Data->Tiles[Tile] = Child;
}

} // namespace DirectUI
