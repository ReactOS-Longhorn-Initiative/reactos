/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout that aligns children across rows sharing an id
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include <algorithm>
#include <vector>

namespace DirectUI
{

/* Alignment of each child within its cell */
static const UINT ROSUI_ROW_ALIGN_NEAR = 0;
static const UINT ROSUI_ROW_ALIGN_FAR = 1;
static const UINT ROSUI_ROW_ALIGN_FILL = 3;

static const int ROSUI_ROW_UNBOUNDED = 0x7FFFFFFF;
static const int ROSUI_ROW_UNSET = -0x7FFFFFFF;

/* Rows with a negative id share with nobody */
static const int ROSUI_ROW_PRIVATE = -1;

/* Column edges shared by every row with the same id on a thread */
struct RosuiRowShare
{
    int Id;
    DWORD ThreadId;
    LONG References;
    bool IsStale;
    bool IsUpdating;

    /* End of each column including the gap after it, and that gap */
    std::vector<int> ColumnEnds;
    std::vector<int> ColumnGaps;

    std::vector<RowLayout*> Rows;
};

class RosuiRowLayoutData : public RosuiLayoutData
{
public:
    static const RosuiLayoutDataKind DataKind = RosuiLayoutData_Row;

    RosuiRowLayoutData()
        : RosuiLayoutData(DataKind),
          Share(NULL),
          AlignX(ROSUI_ROW_ALIGN_NEAR),
          AlignY(ROSUI_ROW_ALIGN_NEAR),
          TallestChild(0),
          LastHeight(0),
          MeasureCount(0),
          MeasureChildren(NULL),
          MeasureChildrenValue(NULL),
          MeasureCurrent(NULL)
    {
    }

    ~RosuiRowLayoutData();

    RosuiRowShare* Share;
    UINT AlignX;
    UINT AlignY;

    /* Tallest child at unbounded height, and the height the children were last fitted to */
    int TallestChild;
    int LastHeight;

    /* Scratch state while the shared columns are measured */
    UINT MeasureCount;
    DynamicArray<Element*, 0>* MeasureChildren;
    Value* MeasureChildrenValue;
    Element* MeasureCurrent;
};

/* The shared column tables of all threads */
class RosuiRowShareTable
{
public:
    RosuiRowShareTable()
    {
        InitializeCriticalSection(&m_Lock);
    }

    RosuiRowShare*
    Acquire(
        _In_ int Id)
    {
        RosuiRowShare* Share = NULL;
        DWORD ThreadId = GetCurrentThreadId();

        EnterCriticalSection(&m_Lock);
        if (Id >= 0)
        {
            for (RosuiRowShare* Entry : m_Shares)
            {
                if (Entry->Id == Id && Entry->ThreadId == ThreadId)
                {
                    Share = Entry;
                    Share->References++;
                    break;
                }
            }
        }

        if (!Share)
        {
            Share = new (std::nothrow) RosuiRowShare();
            if (Share)
            {
                Share->Id = Id;
                Share->ThreadId = ThreadId;
                Share->References = 1;
                Share->IsStale = false;
                Share->IsUpdating = false;

                if (Id >= 0)
                    m_Shares.push_back(Share);
            }
        }
        LeaveCriticalSection(&m_Lock);

        return Share;
    }

    void
    Release(
        _In_ RosuiRowShare* Share)
    {
        bool IsLast;

        EnterCriticalSection(&m_Lock);
        Share->References -= 1;
        IsLast = (Share->References == 0);
        if (IsLast)
            m_Shares.erase(std::remove(m_Shares.begin(), m_Shares.end(), Share), m_Shares.end());
        LeaveCriticalSection(&m_Lock);

        if (IsLast)
            delete Share;
    }

private:
    CRITICAL_SECTION m_Lock;
    std::vector<RosuiRowShare*> m_Shares;
};

static
RosuiRowShareTable&
RosuiGetRowShareTable()
{
    static RosuiRowShareTable s_Table;
    return s_Table;
}

/* Leaves the share the row was in */
static
void
RosuiRowLeaveShare(
    _In_ RowLayout* Row,
    _Inout_ RosuiRowLayoutData* Data)
{
    RosuiRowShare* Share = Data->Share;

    if (!Share)
        return;

    Share->IsStale = true;
    Share->Rows.erase(std::remove(Share->Rows.begin(), Share->Rows.end(), Row), Share->Rows.end());
    Data->Share = NULL;
    RosuiGetRowShareTable().Release(Share);
}

RosuiRowLayoutData::~RosuiRowLayoutData()
{
    if (MeasureChildrenValue)
        MeasureChildrenValue->Release();
}

/* Gives the protected client pointer to code that works on several rows at once */
struct RosuiRowLayoutAccess : public Layout
{
    static
    Element*
    GetClient(
        _In_ Layout* Target)
    {
        Element* Layout::* const ClientMember = &RosuiRowLayoutAccess::_peClient;
        return Target->*ClientMember;
    }
};

/*
 * Measures column by column across every row of the share: each column is as wide as its
 * widest child, and the gap before it is the larger of the margins facing it on either side.
 */
static
void
RosuiRowMeasureShare(
    _Inout_ RosuiRowShare* Share,
    _In_ int ConstraintWidth,
    _In_opt_ Surface* RenderSurface)
{
    UINT ColumnCount = 0;
    UINT Column;
    int Remaining = ConstraintWidth;
    int Position = 0;
    int PreviousRight = ROSUI_ROW_UNSET;
    int CurrentRight = ROSUI_ROW_UNSET;

    Share->IsUpdating = true;

    for (RowLayout* Row : Share->Rows)
    {
        RosuiRowLayoutData* Data = RosuiGetLayoutData<RosuiRowLayoutData>(Row);
        Element* Client = RosuiRowLayoutAccess::GetClient(Row);

        if (!Data)
            continue;

        if (Data->MeasureChildrenValue)
            Data->MeasureChildrenValue->Release();

        Data->MeasureCount = Client ? Row->GetLayoutChildCount(Client) : 0;
        Data->MeasureChildrenValue = NULL;
        Data->MeasureChildren = Client ? Client->GetChildren(&Data->MeasureChildrenValue) : NULL;
        Data->TallestChild = 0;
        Data->LastHeight = ROSUI_ROW_UNBOUNDED;

        if (Data->MeasureCount > ColumnCount)
            ColumnCount = Data->MeasureCount;
    }

    if (ColumnCount)
    {
        Share->ColumnEnds.assign(ColumnCount, 0);
        Share->ColumnGaps.assign(ColumnCount, 0);

        for (Column = 0; Column < ColumnCount; Column++)
        {
            int LeftMost = PreviousRight;
            int Widest = 0;

            for (RowLayout* Row : Share->Rows)
            {
                RosuiRowLayoutData* Data = RosuiGetLayoutData<RosuiRowLayoutData>(Row);
                RECT Margin;

                if (!Data)
                    continue;

                Data->MeasureCurrent = NULL;
                if (Column >= Data->MeasureCount)
                    continue;

                Data->MeasureCurrent = Row->GetChildFromLayoutIndex(RosuiRowLayoutAccess::GetClient(Row),
                                                                    (int)Column,
                                                                    Data->MeasureChildren);
                if (!Data->MeasureCurrent)
                    continue;

                RosuiLayoutGetMargin(Data->MeasureCurrent, &Margin);
                LeftMost = RosuiMax(LeftMost, Margin.left);
                CurrentRight = RosuiMax(CurrentRight, Margin.right);
            }

            /* The first column's outer margin is not counted */
            if (Column)
            {
                LeftMost = RosuiMin(LeftMost, Remaining);
                Remaining -= LeftMost;
                Position += LeftMost;
                Share->ColumnEnds[Column - 1] = Position;
                Share->ColumnGaps[Column - 1] = LeftMost;
            }

            for (RowLayout* Row : Share->Rows)
            {
                RosuiRowLayoutData* Data = RosuiGetLayoutData<RosuiRowLayoutData>(Row);
                SIZE ChildSize;

                if (!Data || !Data->MeasureCurrent)
                    continue;

                ChildSize = Data->MeasureCurrent->_UpdateDesiredSize(Remaining, ROSUI_ROW_UNBOUNDED,
                                                                     RenderSurface);
                Data->TallestChild = RosuiMax(Data->TallestChild, ChildSize.cy);
                Widest = RosuiMax(Widest, ChildSize.cx);
            }

            Widest = RosuiMin(Widest, Remaining);
            Position += Widest;
            Remaining -= Widest;

            PreviousRight = CurrentRight;
            CurrentRight = ROSUI_ROW_UNSET;
        }

        Share->ColumnEnds[ColumnCount - 1] = Position;
        Share->ColumnGaps[ColumnCount - 1] = 0;
        Share->IsStale = false;
    }

    for (RowLayout* Row : Share->Rows)
    {
        RosuiRowLayoutData* Data = RosuiGetLayoutData<RosuiRowLayoutData>(Row);

        if (!Data)
            continue;

        if (Data->MeasureChildrenValue)
            Data->MeasureChildrenValue->Release();

        Data->MeasureChildrenValue = NULL;
        Data->MeasureChildren = NULL;
    }

    Share->IsUpdating = false;
}

RowLayout::RowLayout(
    _In_ RowLayout const& Other)
{
}

RowLayout::RowLayout()
{
}

RowLayout::~RowLayout()
{
    RosuiRowLayoutData* Data = static_cast<RosuiRowLayoutData*>(RosuiFindLayoutData(this));

    if (Data && Data->Kind == RosuiLayoutData_Row)
        RosuiRowLeaveShare(this, Data);
}

RowLayout&
RowLayout::operator=(
    _In_ RowLayout const& Other)
{
    return *this;
}

long
WINAPI
RowLayout::Create(
    _In_ int ShareId,
    _In_ unsigned int AlignX,
    _In_ unsigned int AlignY,
    _Outptr_ Layout** Result)
{
    RowLayout* NewLayout;
    HRESULT hr;

    *Result = NULL;

    NewLayout = HNew<RowLayout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    hr = NewLayout->Initialize(ShareId, AlignX, AlignY);
    if (FAILED(hr))
    {
        NewLayout->Destroy();
        return hr;
    }

    *Result = NewLayout;
    return S_OK;
}

long
WINAPI
RowLayout::Create(
    _In_ int ParamCount,
    _In_reads_(ParamCount) int* Params,
    _Outptr_ Value** Result)
{
    Layout* NewLayout;
    HRESULT hr;

    *Result = NULL;

    /* rowlayout(share id, x alignment, y alignment); extra values are ignored */
    hr = Create((ParamCount > 0) ? Params[0] : ROSUI_ROW_PRIVATE,
                (ParamCount > 1) ? Params[1] : ROSUI_ROW_ALIGN_NEAR,
                (ParamCount > 2) ? Params[2] : ROSUI_ROW_ALIGN_NEAR,
                &NewLayout);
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
RowLayout::Create(
    _In_ unsigned int AlignX,
    _In_ unsigned int AlignY,
    _Outptr_ Layout** Result)
{
    return Create(ROSUI_ROW_PRIVATE, AlignX, AlignY, Result);
}

long
RowLayout::Initialize(
    _In_ int ShareId,
    _In_ unsigned int AlignX,
    _In_ unsigned int AlignY)
{
    RosuiRowLayoutData* Data;

    Layout::Initialize();

    Data = RosuiGetLayoutData<RosuiRowLayoutData>(this);
    if (!Data)
        return E_OUTOFMEMORY;

    RosuiRowLeaveShare(this, Data);
    Data->AlignX = AlignX;
    Data->AlignY = AlignY;

    Data->Share = RosuiGetRowShareTable().Acquire(ShareId);
    if (!Data->Share)
        return E_OUTOFMEMORY;

    Data->Share->IsStale = true;
    Data->Share->Rows.push_back(this);
    return S_OK;
}

void
RowLayout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
    RosuiRowLayoutData* Data = RosuiGetLayoutData<RosuiRowLayoutData>(this);
    RosuiRowShare* Share;
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children;
    UINT Count;
    UINT Index;
    int Left = 0;
    int Remaining = Width;

    if (!Data || !Data->Share || _fCacheDirty)
        return;

    Share = Data->Share;
    Share->IsStale = true;

    Count = GetLayoutChildCount(Container);
    if (Count > Share->ColumnEnds.size())
        return;

    Children = Container->GetChildren(&ChildrenValue);
    for (Index = 0; Index < Count; Index++)
    {
        Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
        int CellWidth = RosuiMin(Share->ColumnEnds[Index] - Left, Remaining);
        int NextLeft = Left + CellWidth;
        int ChildX = Left;
        int ChildY = 0;
        int ChildWidth;
        int ChildHeight;
        SIZE Desired;

        Remaining -= CellWidth;
        Left = NextLeft;

        if (!Child)
            continue;

        /* The cell runs to the next column, so it includes the gap after it */
        Desired = *Child->GetDesiredSize();
        ChildWidth = Desired.cx;
        ChildHeight = Desired.cy;

        if (Data->AlignX == ROSUI_ROW_ALIGN_FILL)
            ChildWidth = CellWidth;
        else if (Data->AlignX == ROSUI_ROW_ALIGN_FAR)
            ChildX += CellWidth - Desired.cx;
        else if (Data->AlignX != ROSUI_ROW_ALIGN_NEAR)
            ChildX += (CellWidth - Desired.cx) / 2;

        if (Data->AlignY == ROSUI_ROW_ALIGN_FILL)
            ChildHeight = Height;
        else if (Data->AlignY == ROSUI_ROW_ALIGN_FAR)
            ChildY = Height - Desired.cy;
        else if (Data->AlignY != ROSUI_ROW_ALIGN_NEAR)
            ChildY = (Height - Desired.cy) / 2;

        UpdateLayoutRect(Container, Width, Height, Child, ChildX, ChildY, ChildWidth, ChildHeight);
    }

    if (ChildrenValue)
        ChildrenValue->Release();
}

Element*
RowLayout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    /* Tab order follows the children; arrows do not move between rows */
    if (NavigateDirection & ROSUI_NAV_LOGICAL)
        return ROSUI_GA_NOT_HANDLED;

    return NULL;
}

SIZE
RowLayout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    RosuiRowLayoutData* Data = RosuiGetLayoutData<RosuiRowLayoutData>(this);
    RosuiRowShare* Share;
    SIZE Result = { 0, 0 };
    int Height;

    _fCacheDirty = true;
    if (!Data || !Data->Share)
        return Result;

    /* Every row of the share is measured again, so the columns line up */
    Share = Data->Share;
    if (!Share->IsUpdating)
        RosuiRowMeasureShare(Share, ConstraintWidth, RenderSurface);

    _fCacheDirty = false;

    if (Share->IsStale ||
        std::find(Share->Rows.begin(), Share->Rows.end(), this) == Share->Rows.end())
    {
        return Result;
    }

    Result.cx = Share->ColumnEnds.empty() ? 0 : Share->ColumnEnds.back();
    Height = RosuiMin(Data->TallestChild, ConstraintHeight);

    /* Fit the children to the row height, each to its own column */
    if (Height != Data->LastHeight)
    {
        Value* ChildrenValue = NULL;
        DynamicArray<Element*, 0>* Children = Container->GetChildren(&ChildrenValue);
        UINT Count = GetLayoutChildCount(Container);
        UINT Index;
        int Previous = 0;

        Data->LastHeight = Height;
        for (Index = 0; Index < Count && Index < Share->ColumnEnds.size(); Index++)
        {
            Element* Child = GetChildFromLayoutIndex(Container, Index, Children);
            int ColumnWidth = Share->ColumnEnds[Index] - Share->ColumnGaps[Index] - Previous;

            if (Child)
                Child->_UpdateDesiredSize(ColumnWidth, Height, RenderSurface);

            Previous = Share->ColumnEnds[Index];
        }

        if (ChildrenValue)
            ChildrenValue->Release();
    }

    Result.cy = Height;
    return Result;
}

} // namespace DirectUI
