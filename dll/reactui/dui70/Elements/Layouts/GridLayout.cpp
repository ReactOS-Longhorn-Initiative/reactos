/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that arranges children in equal rows and columns
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include <vector>

namespace DirectUI
{

/* -1 rows or columns means the count follows the number of children */
static const int ROSUI_GRID_AUTO = -1;

/* Margin slot nobody has written yet */
static const int ROSUI_GRID_UNSET = -0x7FFFFFFF;

class RosuiGridLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_Grid;

    RosuiGridLayoutData()
        : RosuiLayoutData(DataKind),
          Rows(0),
          Columns(0),
          AutoRows(false),
          AutoColumns(false),
          HasGaps(false)
    {
    }

    UINT Rows;
    UINT Columns;
    bool AutoRows;
    bool AutoColumns;

    /* Collapsed margins between neighboring columns and rows, from the last measure */
    std::vector<int> ColumnGaps;
    std::vector<int> RowGaps;
    bool HasGaps;
};

/* Takes the gaps off Total, stopping at zero */
static
int
RosuiGridRemoveGaps(
    _In_ int Total,
    _In_ const std::vector<int>& Gaps)
{
    size_t i;

    for (i = 0; i < Gaps.size(); i++)
    {
        Total -= Gaps[i];
        if (Total < 0)
            return 0;
    }

    return Total;
}

/*
 * Smallest total that, split evenly over Count slots the way the layout splits space,
 * gives every one of the largest slots at least its size.
 */
static
int
RosuiGridFitTotal(
    _In_ const std::vector<int>& Sizes)
{
    int Count = (int)Sizes.size();
    int Largest = 0;
    int LargestCount = 0;
    int Total;
    int Limit;
    int i;

    for (i = 0; i < Count; i++)
    {
        if (Sizes[i] > Largest)
        {
            Largest = Sizes[i];
            LargestCount = 1;
        }
        else if (Sizes[i] == Largest)
        {
            LargestCount++;
        }
    }

    Total = LargestCount + Count * (Largest - 1);
    Limit = Count * Largest;

    for (; Total < Limit; Total++)
    {
        int Remaining = LargestCount;
        bool IsFit = false;

        for (i = 0; i < Count; i++)
        {
            if (Sizes[i] != Largest)
                continue;

            if (RosuiLayoutShare(Total, Count, i) < Largest)
                break;

            Remaining -= 1;
            if (Remaining == 0)
            {
                IsFit = true;
                break;
            }
        }

        if (IsFit)
            break;
    }

    return Total;
}

GridLayout::GridLayout(
    _In_ GridLayout const& Other)
{
}

GridLayout::GridLayout()
{
}

GridLayout::~GridLayout()
{
}

GridLayout&
GridLayout::operator=(
    _In_ GridLayout const& Other)
{
    return *this;
}

long
WINAPI
GridLayout::Create(
    _In_ int Rows,
    _In_ int Columns,
    _Outptr_ Layout** Result)
{
    GridLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<GridLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize(Rows, Columns);
    *Result = NewLayout;
    return S_OK;
}

long
WINAPI
GridLayout::Create(
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Value** Result)
{
    Layout* NewLayout;
    HRESULT hr;

    *Result = NULL;

    /* gridlayout(rows, columns); anything else is a single cell */
    if (ParamCount == 2)
        hr = Create(Params[0], Params[1], &NewLayout);
    else
        hr = Create(1, 1, &NewLayout);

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

void
GridLayout::Initialize(
    _In_ int Rows,
    _In_ int Columns)
{
    RosuiGridLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);
    if (!Data)
        return;

    Data->AutoRows = (Rows == ROSUI_GRID_AUTO);
    Data->AutoColumns = (Columns == ROSUI_GRID_AUTO);
    Data->ColumnGaps.clear();
    Data->RowGaps.clear();
    Data->HasGaps = false;

    /* Fixed counts are at least one; an auto count keeps its stored value at zero */
    if (Data->AutoRows)
        Data->Rows = Data->AutoColumns ? 1 : 0;
    else
        Data->Rows = (Rows > 0) ? Rows : 1;

    if (Data->AutoColumns)
        Data->Columns = 0;
    else
        Data->Columns = (Columns > 0) ? Columns : 1;
}

void
GridLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiGridLayoutData* Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    std::vector<int> ColumnStarts;
    UINT Count;
    UINT Rows;
    UINT Columns;
    UINT Row;
    UINT Column;
    UINT Index = 0;
    int InnerWidth;
    int InnerHeight;
    int RowTop = 0;
    int RowOffset = 0;

    if (!Data || _fCacheDirty || !Data->HasGaps)
        return;

    Count = GetLayoutChildCount(Container);
    Rows = GetCurrentRows((int)Count);
    Columns = GetCurrentCols((int)Count);
    if (!Rows || !Columns)
        return;

    if (Data->RowGaps.size() != Rows - 1 || Data->ColumnGaps.size() != Columns - 1)
        return;

    InnerHeight = RosuiGridRemoveGaps(Height, Data->RowGaps);
    InnerWidth = RosuiGridRemoveGaps(Width, Data->ColumnGaps);

    ColumnStarts.resize(Columns + 1);
    for (Column = 0; Column <= Columns; Column++)
        ColumnStarts[Column] = (int)((LONGLONG)Column * InnerWidth / Columns);

    Children = Container->GetChildren(&ChildrenValue);
    for (Row = 0; Row < Rows; Row++)
    {
        int RowBottom = (int)((LONGLONG)(Row + 1) * InnerHeight / Rows);
        int ColumnOffset = 0;

        for (Column = 0; Column < Columns; Column++, Index++)
        {
            Element* Child;

            if (Index >= Count)
                continue;

            Child = GetChildFromLayoutIndex(Container, Index, Children);
            if (Child)
            {
                UpdateLayoutRect(Container, Width, Height, Child,
                                 ColumnStarts[Column] + ColumnOffset, RowTop + RowOffset,
                                 ColumnStarts[Column + 1] - ColumnStarts[Column],
                                 RowBottom - RowTop);
            }

            if (Column < Columns - 1)
                ColumnOffset += Data->ColumnGaps[Column];
        }

        RowTop = RowBottom;
        if (Row < Rows - 1)
            RowOffset += Data->RowGaps[Row];
    }

    if (ChildrenValue)
        ChildrenValue->Release();
}

Element*
GridLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    bool IsForward = (NavigateDirection & ROSUI_NAV_FORWARD) != 0;
    bool IsVertical = (NavigateDirection & ROSUI_NAV_VERTICAL) != 0;
    Element* Result = NULL;
    int Count;
    int Columns;

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    Count = (int)GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);
    if (!ChildrenValue)
        return NULL;

    if (!From)
    {
        /* Entering: score the first row (or column) met, then the next, until one wins */
        NavScoring Score;
        int Rows = GetCurrentRows(Count);
        int Sign = IsForward ? 1 : -1;
        int LineStart;
        int LineCount;
        int CellCount;
        int CellStep;
        int LineStep;
        int Line;

        Columns = GetCurrentCols(Count);
        Score.Init(Container, NavigateDirection, Reference);
        LineStart = IsForward ? 0 : Columns * Rows - 1;

        if (IsVertical)
        {
            LineCount = Rows;
            CellCount = Columns;
            CellStep = Sign;
            LineStep = Sign * Columns;
        }
        else
        {
            LineCount = Columns;
            CellCount = Rows;
            CellStep = Sign * Columns;
            LineStep = Sign;
        }

        for (Line = 0; Line < LineCount && !Score.peWinner; Line++, LineStart += LineStep)
        {
            int Cell = LineStart;
            int i;

            for (i = 0; i < CellCount; i++, Cell += CellStep)
            {
                if (Cell >= 0 && Cell < Count &&
                    Score.Try(GetChildFromLayoutIndex(Container, Cell, Children),
                              NavigateDirection, Reference, Flags))
                {
                    break;
                }
            }
        }

        Result = Score.peWinner;
    }
    else if (From != Container)
    {
        /* Moving: the cells after From in its row (or column), up to the edge */
        int Index = GetLayoutIndexFromChild(Container, From);
        int Last;
        int Step;

        Columns = GetCurrentCols(Count);
        if (Columns && Index >= 0)
        {
            if (IsVertical)
            {
                Step = Columns;
                if (IsForward)
                    Last = Index + Columns * (GetCurrentRows(Count) - Index / Columns - 1);
                else
                    Last = Index % Columns;
            }
            else
            {
                Step = 1;
                Last = Index - Index % Columns;
                if (IsForward)
                    Last += Columns - 1;
            }

            if (!IsForward)
                Step = -Step;

            while (Index != Last && !Result)
            {
                Element* Child;

                Index += Step;
                Child = GetChildFromLayoutIndex(Container, Index, Children);
                if (Child)
                    Result = Child->GetAdjacent(NULL, NavigateDirection, Reference, Flags);
            }
        }
    }

    ChildrenValue->Release();
    return Result;
}

SIZE
GridLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    RosuiGridLayoutData* Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);
    SIZE Result = { 0, 0 };
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    std::vector<int> ColumnWidths;
    std::vector<int> RowHeights;
    std::vector<int> ColumnConstraints;
    UINT Count;
    UINT Rows;
    UINT Columns;
    UINT Row;
    UINT Column;
    UINT Index;
    UINT i;
    int AvailableWidth;
    int AvailableHeight;
    int GapWidth = 0;
    int GapHeight = 0;

    _fCacheDirty = true;
    if (!Data)
        return Result;

    Count = GetLayoutChildCount(Container);
    Rows = GetCurrentRows((int)Count);
    Columns = GetCurrentCols((int)Count);

    Data->ColumnGaps.clear();
    Data->RowGaps.clear();
    Data->HasGaps = false;
    if (!Rows || !Columns)
        return Result;

    Data->ColumnGaps.assign(Columns - 1, 0);
    Data->RowGaps.assign(Rows - 1, 0);
    Data->HasGaps = true;

    Children = Container->GetChildren(&ChildrenValue);

    /* Each gap is the largest margin facing it from either side, over the whole row or column */
    if (Count)
    {
        for (i = 0; i < Columns - 1; i++)
            Data->ColumnGaps[i] = ROSUI_GRID_UNSET;

        Index = 0;
        for (Row = 0; Row < Rows && Index < Count; Row++)
        {
            if (Row < Rows - 1)
                Data->RowGaps[Row] = ROSUI_GRID_UNSET;

            for (Column = 0; Column < Columns; Column++)
            {
                Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
                RECT Margin = { 0, 0, 0, 0 };

                if (Child)
                    RosuiLayoutGetMargin(Child, &Margin);

                if (Column > 0)
                    Data->ColumnGaps[Column - 1] = RosuiMax(Data->ColumnGaps[Column - 1], Margin.left);

                if (Column < Columns - 1)
                    Data->ColumnGaps[Column] = RosuiMax(Data->ColumnGaps[Column], Margin.right);

                if (Row > 0)
                    Data->RowGaps[Row - 1] = RosuiMax(Data->RowGaps[Row - 1], Margin.top);

                if (Row < Rows - 1)
                    Data->RowGaps[Row] = RosuiMax(Data->RowGaps[Row], Margin.bottom);

                if (++Index == Count)
                {
                    /* A short first row has no neighbors past its last child */
                    if (Row == 0)
                    {
                        for (i = Column; i < Columns - 1; i++)
                            Data->ColumnGaps[i] = 0;
                    }

                    break;
                }
            }
        }
    }

    /* Gap totals; Windows counts an overflowing row gap twice and caps the column gaps */
    AvailableHeight = ConstraintHeight;
    for (i = 0; i < Data->RowGaps.size(); i++)
    {
        GapHeight += Data->RowGaps[i];
        AvailableHeight -= Data->RowGaps[i];
        if (AvailableHeight < 0)
        {
            GapHeight -= AvailableHeight;
            AvailableHeight = 0;
            break;
        }
    }

    AvailableWidth = ConstraintWidth;
    for (i = 0; i < Data->ColumnGaps.size(); i++)
    {
        GapWidth += Data->ColumnGaps[i];
        AvailableWidth -= Data->ColumnGaps[i];
        if (AvailableWidth < 0)
        {
            GapWidth += AvailableWidth;
            AvailableWidth = 0;
            break;
        }
    }

    ColumnWidths.assign(Columns, 0);
    RowHeights.assign(Rows, 0);
    ColumnConstraints.resize(Columns);
    for (Column = 0; Column < Columns; Column++)
        ColumnConstraints[Column] = RosuiLayoutShare(AvailableWidth, (int)Columns, (int)Column);

    Index = 0;
    for (Row = 0; Row < Rows && Index < Count; Row++)
    {
        int RowConstraint = RosuiLayoutShare(AvailableHeight, (int)Rows, (int)Row);

        for (Column = 0; Column < Columns && Index < Count; Column++, Index++)
        {
            Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
            SIZE ChildSize;

            if (!Child)
                continue;

            ChildSize = Child->_UpdateDesiredSize(ColumnConstraints[Column], RowConstraint,
                                                  RenderSurface);
            ColumnWidths[Column] = RosuiMax(ColumnWidths[Column], ChildSize.cx);
            RowHeights[Row] = RosuiMax(RowHeights[Row], ChildSize.cy);
        }
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    Result.cx = RosuiGridFitTotal(ColumnWidths) + GapWidth;
    Result.cy = RosuiGridFitTotal(RowHeights) + GapHeight;

    _fCacheDirty = false;
    return Result;
}

unsigned int
GridLayout::GetCurrentCols(
    _In_ int ChildCount)
{
    RosuiGridLayoutData* Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);

    if (!Data)
        return 0;

    if (!Data->AutoColumns)
        return Data->Columns;

    return (Data->Rows > 1) ? (Data->Rows + ChildCount - 1) / Data->Rows : (UINT)ChildCount;
}

unsigned int
GridLayout::GetCurrentCols(
    _In_ Element* Container)
{
    RosuiGridLayoutData* Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);

    if (Data && !Data->AutoColumns)
        return Data->Columns;

    return GetCurrentCols((int)GetLayoutChildCount(Container));
}

unsigned int
GridLayout::GetCurrentRows(
    _In_ int ChildCount)
{
    RosuiGridLayoutData* Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);

    if (!Data)
        return 0;

    if (!Data->AutoRows)
        return Data->Rows;

    return (Data->Columns > 1) ? (Data->Columns + ChildCount - 1) / Data->Columns : (UINT)ChildCount;
}

unsigned int
GridLayout::GetCurrentRows(
    _In_ Element* Container)
{
    RosuiGridLayoutData* Data = RosuiGetLayoutData<RosuiGridLayoutData>(this);

    if (Data && !Data->AutoRows)
        return Data->Rows;

    return GetCurrentRows((int)GetLayoutChildCount(Container));
}

} // namespace DirectUI
