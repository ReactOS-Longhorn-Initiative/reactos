/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that arranges children in table columns
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include <vector>

namespace DirectUI
{

/* Cell alignment; any other value centers */
static const UINT ROSUI_TABLE_ALIGN_NEAR = 0;
static const UINT ROSUI_TABLE_ALIGN_FAR = 1;
static const UINT ROSUI_TABLE_ALIGN_FILL = 3;

/* Each column is described by three values: x alignment, y alignment and width */
static const int ROSUI_TABLE_COLUMN_VALUES = 3;

/*
 * Column width encoding: negative is a percentage, up to 0xFFFF is pixels, above that the
 * high word holds a percentage and the low word a minimum width.
 */
static const int ROSUI_TABLE_MAX_PIXELS = 0xFFFF;
static const int ROSUI_TABLE_MAX_PERCENT = 100;

class RosuiTableLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_Table;

    RosuiTableLayoutData()
        : RosuiLayoutData(DataKind),
          Flags(0),
          FixedDesiredWidth(0),
          PixelColumnsWidth(0)
    {
    }

    int Flags;

    /* Desired width of the table, zero takes the constraint */
    int FixedDesiredWidth;

    /* Sum of the columns given in pixels */
    int PixelColumnsWidth;

    std::vector<CellInfo> Cells;
};

/* Hands out column widths in order; percentages are of the room the pixel columns leave */
class RosuiTableColumns
{
public:
    RosuiTableColumns(
        _In_ RosuiTableLayoutData* Data,
        _In_ int Total)
        : m_Data(Data),
          m_PercentBase(RosuiMax(Total - Data->PixelColumnsWidth, 0)),
          m_PercentLeft(RosuiMax(Total - Data->PixelColumnsWidth, 0)),
          m_Remaining(Total)
    {
    }

    int
    Next(
        _In_ UINT Column)
    {
        int Width = (Column < m_Data->Cells.size()) ? m_Data->Cells[Column].Width : 0;

        if (!m_Remaining)
            return 0;

        if (Width < 0)
        {
            Width = RosuiMin(MulDiv(m_PercentBase, -Width, 100), m_PercentLeft);
            m_PercentLeft -= Width;
        }
        else if (Width > ROSUI_TABLE_MAX_PIXELS)
        {
            int Percent = RosuiMin((Width >> 16) & 0xFF, ROSUI_TABLE_MAX_PERCENT);
            int Minimum = Width & ROSUI_TABLE_MAX_PIXELS;

            /* A column held at its minimum does not use up the percentage room */
            Width = RosuiMin(MulDiv(m_PercentBase, Percent, 100), m_PercentLeft);
            if (Width < Minimum)
                Width = Minimum;
            else
                m_PercentLeft -= Width;
        }

        Width = RosuiMin(Width, m_Remaining);
        m_Remaining -= Width;
        return Width;
    }

private:
    RosuiTableLayoutData* m_Data;
    int m_PercentBase;
    int m_PercentLeft;
    int m_Remaining;
};

TableLayout::TableLayout(
    _In_ TableLayout const& Other)
{
}

TableLayout::TableLayout()
{
}

TableLayout::~TableLayout()
{
}

TableLayout&
TableLayout::operator=(
    _In_ TableLayout const& Other)
{
    return *this;
}

long
WINAPI
TableLayout::Create(
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Value** Result)
{
    Layout* NewLayout;
    HRESULT hr;

    *Result = NULL;

    /* tablelayout(flags, desired width, then three values per column) */
    if (ParamCount <= 0)
        hr = InternalCreate(0, 0, 0, NULL, &NewLayout);
    else if (ParamCount == 1)
        hr = InternalCreate(Params[0], 0, 0, NULL, &NewLayout);
    else
        hr = InternalCreate(Params[0], Params[1], ParamCount - 2, Params + 2, &NewLayout);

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
TableLayout::InternalCreate(
    _In_ int Flags,
    _In_ int MinWidth,
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Layout** Result)
{
    TableLayout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<TableLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize(Flags, MinWidth, ParamCount, Params);
    *Result = NewLayout;
    return S_OK;
}

CellInfo*
TableLayout::GetCellInfo(
    _In_ int Column)
{
    RosuiTableLayoutData* Data = RosuiGetLayoutData<RosuiTableLayoutData>(this);

    if (!Data || Column < 0 || (size_t)Column >= Data->Cells.size())
        return NULL;

    return &Data->Cells[Column];
}

void
TableLayout::Initialize(
    _In_ int Flags,
    _In_ int MinWidth,
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params)
{
    RosuiTableLayoutData* Data;
    int Column;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiTableLayoutData>(this);
    if (!Data)
        return;

    Data->Flags = Flags;
    Data->FixedDesiredWidth = MinWidth;
    Data->PixelColumnsWidth = 0;
    Data->Cells.clear();

    /* A column list that does not come in whole triples is dropped */
    if (ParamCount <= 0 || ParamCount % ROSUI_TABLE_COLUMN_VALUES || !Params)
        return;

    Data->Cells.resize(ParamCount / ROSUI_TABLE_COLUMN_VALUES);
    for (Column = 0; Column < (int)Data->Cells.size(); Column++)
    {
        const int* Values = Params + Column * ROSUI_TABLE_COLUMN_VALUES;

        Data->Cells[Column].XAlign = (UINT)Values[0];
        Data->Cells[Column].YAlign = (UINT)Values[1];
        Data->Cells[Column].Width = Values[2];

        if (Values[2] > 0 && Values[2] <= ROSUI_TABLE_MAX_PIXELS)
            Data->PixelColumnsWidth += Values[2];
    }
}

void
TableLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiTableLayoutData* Data = RosuiGetLayoutData<RosuiTableLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    UINT Count;
    UINT Column;
    int Left = 0;

    if (!Data || _fCacheDirty)
        return;

    RosuiTableColumns Columns(Data, Width);
    Count = GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);
    for (Column = 0; Column < Count; Column++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Column, Children);
        CellInfo* Cell = GetCellInfo((int)Column);
        UINT XAlign = Cell ? Cell->XAlign : ROSUI_TABLE_ALIGN_NEAR;
        UINT YAlign = Cell ? Cell->YAlign : ROSUI_TABLE_ALIGN_NEAR;
        int CellWidth = Columns.Next(Column);
        int ChildX = Left;
        int ChildY = 0;
        int ChildWidth;
        int ChildHeight;
        SIZE Desired;

        Left += CellWidth;
        if (!Child)
            continue;

        Desired = *Child->GetDesiredSize();
        ChildWidth = RosuiMin(Desired.cx, CellWidth);
        ChildHeight = RosuiMin(Desired.cy, Height);

        if (XAlign == ROSUI_TABLE_ALIGN_FILL)
            ChildWidth = CellWidth;
        else if (XAlign == ROSUI_TABLE_ALIGN_FAR)
            ChildX += CellWidth - ChildWidth;
        else if (XAlign != ROSUI_TABLE_ALIGN_NEAR)
            ChildX += (CellWidth - ChildWidth) / 2;

        if (YAlign == ROSUI_TABLE_ALIGN_FILL)
            ChildHeight = Height;
        else if (YAlign == ROSUI_TABLE_ALIGN_FAR)
            ChildY = Height - ChildHeight;
        else if (YAlign != ROSUI_TABLE_ALIGN_NEAR)
            ChildY = (Height - ChildHeight) / 2;

        UpdateLayoutRect(Container, Width, Height, Child, ChildX, ChildY, ChildWidth, ChildHeight);
    }

    if (ChildrenValue)
        ChildrenValue->Release();
}

Element*
TableLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    RosuiTableLayoutData* Data = RosuiGetLayoutData<RosuiTableLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    NavScoring Score;
    int Count;
    int Index;

    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    if (!Data || _fCacheDirty)
        return NULL;

    Children = Container->GetChildren(&ChildrenValue);
    Score.Init(Container, NavigateDirection, Reference);
    Count = (int)GetLayoutChildCount(Container);

    if (!From)
    {
        /* Entering: the cell that covers the most of the reference wins */
        for (Index = 0; Index < Count; Index++)
        {
            Score.Try(GetChildFromLayoutIndex(Container, Index, Children), NavigateDirection,
                      Reference, Flags);
        }
    }
    else if (From != Container &&
             (NavigateDirection == ROSUI_NAV_LEFT || NavigateDirection == ROSUI_NAV_RIGHT))
    {
        int Step = (NavigateDirection == ROSUI_NAV_RIGHT) ? 1 : -1;

        Index = GetLayoutIndexFromChild(Container, From);
        if (Index >= 0)
        {
            for (Index += Step; Index >= 0 && Index < Count && !Score.peWinner; Index += Step)
            {
                Score.Try(GetChildFromLayoutIndex(Container, Index, Children), NavigateDirection,
                          Reference, Flags);
            }
        }
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    return Score.peWinner;
}

SIZE
TableLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    RosuiTableLayoutData* Data = RosuiGetLayoutData<RosuiTableLayoutData>(this);
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    SIZE Result = { 0, 0 };
    UINT Count;
    UINT Column;

    _fCacheDirty = true;
    if (!Data)
        return Result;

    RosuiTableColumns Columns(Data, ConstraintWidth);
    Count = GetLayoutChildCount(Container);
    Children = Container->GetChildren(&ChildrenValue);
    for (Column = 0; Children && Column < Count; Column++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Column, Children);
        int CellWidth = Columns.Next(Column);
        SIZE ChildSize;

        if (!Child)
            continue;

        ChildSize = Child->_UpdateDesiredSize(CellWidth, ConstraintHeight, RenderSurface);
        Result.cy = RosuiMax(Result.cy, ChildSize.cy);
    }

    if (ChildrenValue)
        ChildrenValue->Release();

    Result.cx = Data->FixedDesiredWidth ? Data->FixedDesiredWidth : ConstraintWidth;
    Result.cx = RosuiMax(RosuiMin(Result.cx, ConstraintWidth), 0);
    Result.cy = RosuiMax(RosuiMin(Result.cy, ConstraintHeight), 0);

    _fCacheDirty = false;
    return Result;
}

} // namespace DirectUI
