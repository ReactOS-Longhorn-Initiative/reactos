/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     DirectUI elements for lists, graphs and processor selection
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "controls.h"
#include "resource.h"

#include <algorithm>
#include <stdio.h>

using namespace DirectUI;

#define BASE_DPI            96
#define ACTIVE_INPUT        3   /* Mouse and keyboard */
#define GRID_COLUMNS        20
#define GRID_ROWS           10
#define CELL_PADDING        6
#define DIVIDER_SLOP        4
#define MIN_COLUMN_WIDTH    30
#define FLEXIBLE_WIDTH      120
#define WHEEL_LINES         3
#define PICKER_CELL_WIDTH   170
#define PICKER_CELL_HEIGHT  44

#define COLOR_TEXT          RGB(0, 0, 0)
#define COLOR_DIM_TEXT      RGB(110, 110, 110)
#define COLOR_GROUP_TEXT    RGB(0, 51, 153)
#define COLOR_EDGE          RGB(229, 229, 229)
#define COLOR_SELECTED      RGB(204, 232, 255)
#define COLOR_HOT           RGB(229, 243, 255)
#define COLOR_ACCENT        RGB(38, 160, 218)

static HFONT TaskFonts[FontCount];
static WCHAR TaskFontFace[LF_FACESIZE];

static const GRAPH_THEME GraphThemes[GraphKindCount] =
{
    { RGB(17, 125, 187), RGB(241, 246, 250), RGB(12, 88, 131), RGB(206, 226, 240),
      RGB(217, 234, 244) },
    { RGB(149, 40, 180), RGB(244, 242, 244), RGB(104, 28, 126), RGB(232, 212, 239),
      RGB(236, 222, 240) },
    { RGB(77, 166, 12), RGB(239, 247, 233), RGB(54, 116, 8), RGB(214, 234, 200),
      RGB(218, 235, 206) },
    { RGB(167, 79, 1), RGB(252, 243, 235), RGB(117, 55, 1), RGB(242, 221, 204),
      RGB(238, 222, 207) }
};

/* DRAWING ********************************************************************/

int
Scale(
    _In_ int Pixels)
{
    return MulDiv(Pixels, GetScreenDPI(), BASE_DPI);
}

BOOL
CreateTaskFonts(VOID)
{
    static const int Heights[FontCount] = { 8, 9, 9, 14 };
    NONCLIENTMETRICSW Metrics = {};
    LOGFONTW Font;

    /* The size before Vista works everywhere */
    Metrics.cbSize = FIELD_OFFSET(NONCLIENTMETRICSW, lfMessageFont) + sizeof(LOGFONTW);
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, Metrics.cbSize, &Metrics, 0))
        GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(Metrics.lfMessageFont),
                   &Metrics.lfMessageFont);

    Font = Metrics.lfMessageFont;
    lstrcpynW(TaskFontFace, Font.lfFaceName, _countof(TaskFontFace));
    for (int i = 0; i < FontCount; i++)
    {
        Font.lfHeight = -MulDiv(Heights[i], GetScreenDPI(), 72);
        Font.lfWeight = (i == BoldFont) ? FW_BOLD : FW_NORMAL;
        TaskFonts[i] = CreateFontIndirectW(&Font);
        if (!TaskFonts[i])
            return FALSE;
    }
    return TRUE;
}

VOID
DeleteTaskFonts(VOID)
{
    for (int i = 0; i < FontCount; i++)
    {
        if (TaskFonts[i])
            DeleteObject(TaskFonts[i]);
        TaskFonts[i] = NULL;
    }
}

PCWSTR
GetTaskFontFace(VOID)
{
    return TaskFontFace;
}

static
VOID
FillBox(
    _In_ HDC Dc,
    _In_ RECT const& Box,
    _In_ COLORREF Color)
{
    COLORREF OldColor = SetBkColor(Dc, Color);

    ExtTextOutW(Dc, 0, 0, ETO_OPAQUE, &Box, NULL, 0, NULL);
    SetBkColor(Dc, OldColor);
}

static
VOID
FrameBox(
    _In_ HDC Dc,
    _In_ RECT const& Box,
    _In_ COLORREF Color)
{
    HBRUSH Brush = CreateSolidBrush(Color);

    if (!Brush)
        return;
    FrameRect(Dc, &Box, Brush);
    DeleteObject(Brush);
}

static
VOID
DrawLabel(
    _In_ HDC Dc,
    _In_ const std::wstring& Text,
    _In_ RECT Box,
    _In_ UINT Format,
    _In_ TASK_FONT Font,
    _In_ COLORREF Color)
{
    HGDIOBJ OldFont = SelectObject(Dc, TaskFonts[Font]);

    SetBkMode(Dc, TRANSPARENT);
    SetTextColor(Dc, Color);
    DrawTextW(Dc, Text.c_str(), (int)Text.size(), &Box,
              Format | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(Dc, OldFont);
}

/** Pale yellow for idle, over orange, to a strong orange at full use. */
static
COLORREF
HeatColor(
    _In_ double Heat)
{
    static const BYTE Stops[4][3] =
    {
        { 255, 249, 228 }, { 255, 236, 171 }, { 255, 205, 108 }, { 247, 151, 72 }
    };
    double Position = Least(Most(Heat, 0.0), 1.0) * 3;
    int Stop = Least((int)Position, 2);
    double Part = Position - Stop;
    BYTE Color[3];

    for (int i = 0; i < 3; i++)
        Color[i] = (BYTE)(Stops[Stop][i] + (Stops[Stop + 1][i] - Stops[Stop][i]) * Part);
    return RGB(Color[0], Color[1], Color[2]);
}

/** Moves a point of the host window into the element. */
static
BOOL
ToElementPoint(
    _In_ Element* Target,
    _In_ POINT Point,
    _Out_ POINT* Result)
{
    RECT Area = {};

    *Result = Point;
    if (!Target->m_Gadget || !GetGadgetRect(Target->m_Gadget, &Area, 0))
        return FALSE;

    Result->x -= Area.left;
    Result->y -= Area.top;
    return TRUE;
}

/* TASK LIST ******************************************************************/

IClassInfo* TaskList::Class;

class RowOrder
{
public:
    RowOrder(
        _In_ const LIST_COLUMN& Column,
        _In_ int Index,
        _In_ BOOL IsDescending)
        : m_Index(Index), m_IsNumber(Column.IsNumber), m_IsDescending(IsDescending)
    {
    }

    bool
    operator()(
        _In_ const LIST_ROW& First,
        _In_ const LIST_ROW& Second) const
    {
        const LIST_CELL& Left = First.Cells[m_Index];
        const LIST_CELL& Right = Second.Cells[m_Index];
        int Order;

        if (First.Group != Second.Group)
            return First.Group < Second.Group;

        if (m_IsNumber)
            Order = (Left.Value > Right.Value) - (Left.Value < Right.Value);
        else
            Order = lstrcmpiW(Left.Text.c_str(), Right.Text.c_str());

        if (!Order)
            return First.Key < Second.Key;
        return m_IsDescending ? Order > 0 : Order < 0;
    }

private:
    int m_Index;
    BOOL m_IsNumber;
    BOOL m_IsDescending;
};

TaskList::TaskList()
    : m_Owner(NULL), m_RowHeight(22), m_Top(0), m_HotLine(-1), m_HotColumn(-1), m_SortColumn(-1),
      m_IsDescending(FALSE), m_HasHeader(TRUE), m_HasIcons(FALSE), m_HasSelection(FALSE), m_Selection(0),
      m_DragColumn(-1), m_DragOffset(0), m_IsDraggingThumb(FALSE)
{
    m_Size.cx = 0;
    m_Size.cy = 0;
}

HRESULT
WINAPI
TaskList::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<TaskList>(Parent, DeferCookie, Result);
}

HRESULT
WINAPI
TaskList::Register(
    _In_ HINSTANCE Module)
{
    return ClassInfo<TaskList, Element, StandardCreator<TaskList>>::Register(
        Module, L"TaskList", NULL, 0, false);
}

HRESULT
TaskList::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    HRESULT hr = Element::Initialize(0, Parent, DeferCookie);

    if (SUCCEEDED(hr))
        hr = SetActive(ACTIVE_INPUT);
    return hr;
}

void
TaskList::Refresh()
{
    if (m_Gadget)
        InvalidateGadget(m_Gadget);
}

void
TaskList::AddColumn(
    _In_ UINT TitleId,
    _In_ int Width,
    _In_ BOOL IsNumber,
    _In_ BOOL IsHeat)
{
    LIST_COLUMN Column = LIST_COLUMN();
    WCHAR Title[64] = L"";

    LoadStringW(GetModuleHandleW(NULL), TitleId, Title, _countof(Title));
    Column.Title = Title;
    Column.Width = Width;
    Column.IsNumber = IsNumber;
    Column.IsHeat = IsHeat;
    Column.IsDescending = IsNumber;
    m_Columns.push_back(Column);
}

void
TaskList::SetTotal(
    _In_ size_t Column,
    _In_ const std::wstring& Text)
{
    m_Columns[Column].Total = Text;
}

void
TaskList::SetSort(
    _In_ int Column,
    _In_ BOOL IsDescending)
{
    m_SortColumn = Column;
    m_IsDescending = IsDescending;
    SortRows();
    BuildLines();
    Refresh();
}

void
TaskList::SortRows()
{
    if (m_SortColumn >= 0 && !m_Rows.empty())
        std::sort(m_Rows.begin(), m_Rows.end(),
                  RowOrder(m_Columns[m_SortColumn], m_SortColumn, m_IsDescending));
}

void
TaskList::BuildLines()
{
    int LastGroup = -1;

    m_Lines.clear();
    for (size_t i = 0; i < m_Rows.size(); i++)
    {
        LINE Line = { (int)i, m_Rows[i].Group };

        if (!m_Groups.empty() && Line.Group != LastGroup)
        {
            LINE Title = { -1, Line.Group };

            LastGroup = Line.Group;
            m_Lines.push_back(Title);
        }
        m_Lines.push_back(Line);
    }
}

void
TaskList::SetRows(
    _Inout_ std::vector<LIST_ROW>& Rows)
{
    m_Rows.swap(Rows);
    for (size_t i = 0; i < m_Rows.size(); i++)
        m_HasIcons |= (m_Rows[i].Icon != NULL);
    SortRows();
    BuildLines();
    ScrollTo(m_Top);

    if (m_HasSelection && FindSelectedLine() < 0)
    {
        m_HasSelection = FALSE;
        if (m_Owner)
            m_Owner->OnListSelect(this);
    }
    Refresh();
}

BOOL
TaskList::GetSelection(
    _Out_ ULONG64* Key) const
{
    *Key = m_Selection;
    return m_HasSelection;
}

void
TaskList::Select(
    _In_ ULONG64 Key)
{
    m_Selection = Key;
    m_HasSelection = TRUE;
    ShowLine(FindSelectedLine());
    if (m_Owner)
        m_Owner->OnListSelect(this);
    Refresh();
}

int
TaskList::FindSelectedLine() const
{
    if (!m_HasSelection)
        return -1;

    for (size_t i = 0; i < m_Lines.size(); i++)
    {
        if (m_Lines[i].Row >= 0 && m_Rows[m_Lines[i].Row].Key == m_Selection)
            return (int)i;
    }
    return -1;
}

int
TaskList::GetHeaderHeight() const
{
    if (!m_HasHeader)
        return 0;

    for (size_t i = 0; i < m_Columns.size(); i++)
    {
        if (!m_Columns[i].Total.empty())
            return Scale(46);
    }
    return Scale(26);
}

int
TaskList::GetPageLines() const
{
    return Most((m_Size.cy - GetHeaderHeight()) / Scale(m_RowHeight), 1);
}

void
TaskList::ScrollTo(
    _In_ int Top)
{
    int Last = Most((int)m_Lines.size() - GetPageLines(), 0);

    m_Top = Least(Most(Top, 0), Last);
    Refresh();
}

void
TaskList::ShowLine(
    _In_ int Line)
{
    if (Line < 0)
        return;

    if (Line < m_Top)
        ScrollTo(Line);
    else if (Line >= m_Top + GetPageLines())
        ScrollTo(Line - GetPageLines() + 1);
}

void
TaskList::SelectLine(
    _In_ int Line)
{
    if (Line < 0 || Line >= (int)m_Lines.size() || m_Lines[Line].Row < 0)
        return;
    Select(m_Rows[m_Lines[Line].Row].Key);
}

void
TaskList::Wheel(
    _In_ int Delta)
{
    ScrollTo(m_Top - MulDiv(Delta, WHEEL_LINES, WHEEL_DELTA));
}

BOOL
TaskList::GetScrollBar(
    _Out_ RECT* Track,
    _Out_ RECT* Thumb) const
{
    int Page = GetPageLines(), Count = (int)m_Lines.size();
    int Height, Length;

    SetRect(Track, m_Size.cx - GetSystemMetrics(SM_CXVSCROLL), GetHeaderHeight(), m_Size.cx,
            m_Size.cy);
    *Thumb = *Track;
    Height = Track->bottom - Track->top;
    if (Count <= Page || Height <= 0)
        return FALSE;

    Length = Least(Most(MulDiv(Height, Page, Count), Scale(20)), Height);
    Thumb->top += MulDiv(Height - Length, m_Top, Count - Page);
    Thumb->bottom = Thumb->top + Length;
    return TRUE;
}

/** Gives the columns their width, and shrinks them together when the list is too narrow. */
void
TaskList::LayoutColumns(
    _In_ int Width)
{
    int Fixed = 0, Flexible = 0, Wanted, Used = 0;

    for (size_t i = 0; i < m_Columns.size(); i++)
    {
        Fixed += Scale(m_Columns[i].Width);
        Flexible += !m_Columns[i].Width;
    }

    Wanted = Fixed + Flexible * Scale(FLEXIBLE_WIDTH);
    for (size_t i = 0; i < m_Columns.size(); i++)
    {
        LIST_COLUMN& Column = m_Columns[i];

        if (Wanted > Width)
            Column.PixelWidth = MulDiv(Scale(Column.Width ? Column.Width : FLEXIBLE_WIDTH),
                                       Width, Wanted);
        else
            Column.PixelWidth = Column.Width ? Scale(Column.Width) : (Width - Fixed) / Flexible;
        Used += Column.PixelWidth;
    }

    if (!m_Columns.empty() && Used < Width && Wanted <= Width && !Flexible)
        return;
    if (!m_Columns.empty())
        m_Columns.back().PixelWidth += Width - Used;
}

int
TaskList::HitLine(
    _In_ POINT Point) const
{
    int Line;

    if (Point.x < 0 || Point.x >= m_Size.cx || Point.y < GetHeaderHeight() || Point.y >= m_Size.cy)
        return -1;

    Line = m_Top + (Point.y - GetHeaderHeight()) / Scale(m_RowHeight);
    return (Line < (int)m_Lines.size()) ? Line : -1;
}

int
TaskList::HitColumn(
    _In_ int X,
    _Out_ BOOL* IsDivider) const
{
    int Right = 0;

    *IsDivider = FALSE;
    for (size_t i = 0; i < m_Columns.size(); i++)
    {
        Right += m_Columns[i].PixelWidth;
        if (abs(X - Right) <= Scale(DIVIDER_SLOP) && m_Columns[i].Width)
        {
            *IsDivider = TRUE;
            return (int)i;
        }
        if (X < Right)
            return (int)i;
    }
    return -1;
}

void
TaskList::OnMouseFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
    if (To != this)
    {
        m_HotLine = -1;
        m_HotColumn = -1;
        Refresh();
    }
    Element::OnMouseFocusMoved(From, To);
}

void
TaskList::OnMouse(
    _In_ MouseEvent* Mouse)
{
    RECT Track, Thumb;
    BOOL IsDivider, HasBar;
    POINT Point;
    int Line, Column;

    if (!ToElementPoint(this, Mouse->ptClientPxl, &Point))
        return;

    HasBar = GetScrollBar(&Track, &Thumb);
    switch (Mouse->nCode)
    {
        case GMOUSE_MOVE:
        {
            Line = (HasBar && Point.x >= Track.left) ? -1 : HitLine(Point);
            Column = (Point.y >= 0 && Point.y < GetHeaderHeight()) ?
                     HitColumn(Point.x, &IsDivider) : -1;
            if (Line != m_HotLine || Column != m_HotColumn)
            {
                m_HotLine = Line;
                m_HotColumn = Column;
                Refresh();
            }
            break;
        }

        case GMOUSE_DRAG:
        {
            if (m_IsDraggingThumb)
            {
                int Range = (Track.bottom - Track.top) - (Thumb.bottom - Thumb.top);

                if (Range > 0)
                    ScrollTo(MulDiv(Point.y - m_DragOffset - Track.top,
                                    (int)m_Lines.size() - GetPageLines(), Range));
            }
            else if (m_DragColumn >= 0)
            {
                int Pixels = Most(Point.x - m_DragOffset, Scale(MIN_COLUMN_WIDTH));

                m_Columns[m_DragColumn].Width = MulDiv(Pixels, BASE_DPI, GetScreenDPI());
                Refresh();
            }
            break;
        }

        case GMOUSE_UP:
        {
            /* Take a menu request on release, like everywhere else */
            if (Mouse->bButton == GBUTTON_RIGHT && m_Owner)
            {
                Line = HitLine(Point);
                if (Line >= 0 && m_Lines[Line].Row >= 0)
                    m_Owner->OnListMenu(this, Mouse->ptClientPxl);
            }
            m_IsDraggingThumb = FALSE;
            m_DragColumn = -1;
            break;
        }

        case GMOUSE_DOWN:
        {
            if (Point.y < GetHeaderHeight())
            {
                Column = HitColumn(Point.x, &IsDivider);
                if (Mouse->bButton != GBUTTON_LEFT || Column < 0)
                    break;

                if (IsDivider)
                {
                    m_DragColumn = Column;
                    m_DragOffset = Point.x - m_Columns[Column].PixelWidth;
                }
                else
                {
                    SetSort(Column, (Column == m_SortColumn) ? !m_IsDescending :
                                                               m_Columns[Column].IsDescending);
                }
            }
            else if (HasBar && Point.x >= Track.left)
            {
                if (Point.y < Thumb.top)
                {
                    ScrollTo(m_Top - GetPageLines());
                }
                else if (Point.y >= Thumb.bottom)
                {
                    ScrollTo(m_Top + GetPageLines());
                }
                else
                {
                    m_IsDraggingThumb = TRUE;
                    m_DragOffset = Point.y - Thumb.top;
                }
            }
            else
            {
                SelectLine(HitLine(Point));
            }
            break;
        }
    }
}

void
TaskList::OnKey(
    _Inout_ KeyboardEvent* Key)
{
    int Line = FindSelectedLine(), Step = 1, Target;

    if (Key->nCode != GKEY_DOWN)
        return;

    switch (Key->ch)
    {
        case VK_UP:
            Target = Line - 1;
            Step = -1;
            break;

        case VK_DOWN:
            Target = Line + 1;
            break;

        case VK_PRIOR:
            Target = Most(Line - GetPageLines(), 0);
            break;

        case VK_NEXT:
            Target = Least(Line + GetPageLines(), (int)m_Lines.size() - 1);
            Step = -1;
            break;

        case VK_HOME:
            Target = 0;
            break;

        case VK_END:
            Target = (int)m_Lines.size() - 1;
            Step = -1;
            break;

        case VK_DELETE:
            if (Line >= 0 && m_Owner)
                m_Owner->OnListDelete(this);
            Key->fHandled = true;
            return;

        case VK_APPS:
        {
            RECT Area;
            POINT Point;

            if (Line >= 0 && m_Owner && GetGadgetRect(m_Gadget, &Area, 0))
            {
                ShowLine(Line);
                Point.x = Area.left + Scale(24);
                Point.y = Area.top + GetHeaderHeight() +
                          (Line - m_Top + 1) * Scale(m_RowHeight);
                m_Owner->OnListMenu(this, Point);
            }
            Key->fHandled = true;
            return;
        }

        default:
            return;
    }

    /* Step over the titles of the groups */
    while (Target >= 0 && Target < (int)m_Lines.size() && m_Lines[Target].Row < 0)
        Target += Step;

    if (Target < 0)
        ScrollTo(0);
    else
        SelectLine(Target);
    Key->fHandled = true;
}

void
TaskList::OnInput(
    _Inout_ InputEvent* Input)
{
    if (Input->nStage == GMF_DIRECT)
    {
        if (Input->nDevice == GINPUT_MOUSE)
            OnMouse((MouseEvent*)Input);
        else if (Input->nDevice == GINPUT_KEYBOARD)
            OnKey((KeyboardEvent*)Input);
    }

    if (!Input->fHandled)
        Element::OnInput(Input);
}

void
TaskList::PaintHeader(
    _In_ HDC Dc,
    _In_ RECT const& Area)
{
    int Left = Area.left;

    FillBox(Dc, Area, RGB(255, 255, 255));
    for (size_t i = 0; i < m_Columns.size(); i++)
    {
        const LIST_COLUMN& Column = m_Columns[i];
        RECT Cell = { Left, Area.top, Left + Column.PixelWidth, Area.bottom };
        RECT Edge = { Cell.right - 1, Cell.top, Cell.right, Cell.bottom };
        RECT Label = Cell;
        UINT Format = Column.IsNumber ? DT_RIGHT : DT_LEFT;

        if ((int)i == m_HotColumn)
            FillBox(Dc, Cell, COLOR_HOT);
        FillBox(Dc, Edge, COLOR_EDGE);

        InflateRect(&Label, -Scale(CELL_PADDING), 0);
        Label.top = Label.bottom - Scale(22);
        DrawLabel(Dc, Column.Title, Label, Format, BodyFont, COLOR_DIM_TEXT);
        if (!Column.Total.empty())
        {
            Label.top = Cell.top + Scale(2);
            Label.bottom = Cell.bottom - Scale(20);
            DrawLabel(Dc, Column.Total, Label, Format, TotalFont, COLOR_TEXT);
        }

        if ((int)i == m_SortColumn)
        {
            int Middle = (Cell.left + Cell.right) / 2, Half = Scale(4), Tip = Cell.top + 1;

            for (int Row = 0; Row < Half; Row++)
            {
                int Reach = m_IsDescending ? Half - 1 - Row : Row;
                RECT Span = { Middle - Reach, Tip + Row, Middle + Reach + 1, Tip + Row + 1 };

                FillBox(Dc, Span, COLOR_DIM_TEXT);
            }
        }
        Left = Cell.right;
    }

    RECT Bottom = { Area.left, Area.bottom - 1, Area.right, Area.bottom };
    FillBox(Dc, Bottom, COLOR_EDGE);
}

void
TaskList::PaintRow(
    _In_ HDC Dc,
    _In_ RECT const& Area,
    _In_ LIST_ROW const& Row,
    _In_ BOOL IsSelected,
    _In_ BOOL IsHot)
{
    int Left = Area.left, IconSize = Scale(16);

    if (IsSelected || IsHot)
        FillBox(Dc, Area, IsSelected ? COLOR_SELECTED : COLOR_HOT);

    for (size_t i = 0; i < m_Columns.size() && i < Row.Cells.size(); i++)
    {
        const LIST_COLUMN& Column = m_Columns[i];
        const LIST_CELL& Cell = Row.Cells[i];
        RECT Box = { Left, Area.top, Left + Column.PixelWidth, Area.bottom };

        Left = Box.right;
        if (Column.IsHeat && Cell.Heat >= 0 && !IsSelected)
        {
            RECT Edge = { Box.right - 1, Box.top, Box.right, Box.bottom };

            FillBox(Dc, Box, HeatColor(Cell.Heat));
            FillBox(Dc, Edge, RGB(255, 255, 255));
        }

        InflateRect(&Box, -Scale(CELL_PADDING), 0);
        if (!i && Row.Icon)
        {
            DrawIconEx(Dc, Box.left, (Box.top + Box.bottom - IconSize) / 2, Row.Icon, IconSize,
                       IconSize, 0, NULL, DI_NORMAL);
        }
        if (!i && m_HasIcons)
            Box.left += IconSize + Scale(CELL_PADDING);
        if (Box.left < Box.right)
            DrawLabel(Dc, Cell.Text, Box, Column.IsNumber ? DT_RIGHT : DT_LEFT, BodyFont,
                      COLOR_TEXT);
    }

    if (IsSelected && GetKeyFocused())
        FrameBox(Dc, Area, COLOR_ACCENT);
}

void
TaskList::Paint(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_opt_ RECT const* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    int SavedDc = SaveDC(Dc), RowHeight = Scale(m_RowHeight), Right, Selected;
    RECT Area = *Bounds, Track, Thumb, Line;

    m_Size.cx = Area.right - Area.left;
    m_Size.cy = Area.bottom - Area.top;
    m_Top = Least(m_Top, Most((int)m_Lines.size() - GetPageLines(), 0));

    IntersectClipRect(Dc, Area.left, Area.top, Area.right, Area.bottom);
    FillBox(Dc, Area, RGB(255, 255, 255));

    Right = Area.right;
    if (GetScrollBar(&Track, &Thumb))
    {
        OffsetRect(&Track, Area.left, Area.top);
        OffsetRect(&Thumb, Area.left, Area.top);
        FillBox(Dc, Track, RGB(240, 240, 240));
        InflateRect(&Thumb, -Scale(2), 0);
        FillBox(Dc, Thumb, m_IsDraggingThumb ? RGB(96, 96, 96) : RGB(205, 205, 205));
        Right = Track.left;
    }
    LayoutColumns(Right - Area.left);

    SetRect(&Line, Area.left, Area.top + GetHeaderHeight(), Right, 0);
    Selected = FindSelectedLine();
    for (int i = m_Top; i < (int)m_Lines.size() && Line.top < Area.bottom; i++)
    {
        Line.bottom = Line.top + RowHeight;
        if (m_Lines[i].Row >= 0)
        {
            PaintRow(Dc, Line, m_Rows[m_Lines[i].Row], i == Selected, i == m_HotLine);
        }
        else if (m_Lines[i].Group < (int)m_Groups.size())
        {
            RECT Label = Line;

            Label.left += Scale(CELL_PADDING);
            DrawLabel(Dc, m_Groups[m_Lines[i].Group], Label, DT_LEFT, TotalFont, COLOR_GROUP_TEXT);
        }
        Line.top = Line.bottom;
    }

    if (m_HasHeader)
    {
        SetRect(&Line, Area.left, Area.top, Area.right, Area.top + GetHeaderHeight());
        PaintHeader(Dc, Line);
    }
    RestoreDC(Dc, SavedDc);
}

/* GRAPH **********************************************************************/

IClassInfo* TaskGraph::Class;

static
VOID
DrawCurve(
    _In_ HDC Dc,
    _In_ RECT const& Area,
    _In_ const History* Values,
    _In_ double Maximum,
    _In_ COLORREF Line,
    _In_ COLORREF Fill)
{
    POINT Points[HISTORY_LENGTH + 2];
    int Width = Area.right - Area.left - 1, Height = Area.bottom - Area.top - 1;
    HPEN Pen = CreatePen(PS_SOLID, 1, Line);
    HBRUSH Brush = CreateSolidBrush(Fill);
    HGDIOBJ OldPen, OldBrush;

    for (int i = 0; i < HISTORY_LENGTH; i++)
    {
        double Part = (Maximum > 0) ? Values->Get(HISTORY_LENGTH - 1 - i) / Maximum : 0;

        Points[i].x = Area.left + MulDiv(Width, i, HISTORY_LENGTH - 1);
        Points[i].y = Area.bottom - 1 - (int)(Least(Most(Part, 0.0), 1.0) * Height + 0.5);
    }
    Points[HISTORY_LENGTH].x = Area.right - 1;
    Points[HISTORY_LENGTH].y = Area.bottom - 1;
    Points[HISTORY_LENGTH + 1].x = Area.left;
    Points[HISTORY_LENGTH + 1].y = Area.bottom - 1;

    OldBrush = SelectObject(Dc, Brush);
    OldPen = SelectObject(Dc, GetStockObject(NULL_PEN));
    Polygon(Dc, Points, _countof(Points));
    SelectObject(Dc, Pen);
    Polyline(Dc, Points, HISTORY_LENGTH);
    SelectObject(Dc, OldPen);
    SelectObject(Dc, OldBrush);
    DeleteObject(Pen);
    DeleteObject(Brush);
}

VOID
DrawGraph(
    _In_ HDC Dc,
    _In_ RECT const& Area,
    _In_ GRAPH_CELL const& Cell,
    _In_ GRAPH_KIND Kind,
    _In_ int GridPhase)
{
    const GRAPH_THEME& Theme = GraphThemes[Kind];
    int Width = Area.right - Area.left, Height = Area.bottom - Area.top;

    if (Width < 4 || Height < 4)
        return;

    FillBox(Dc, Area, RGB(255, 255, 255));

    /* The columns of the grid move with the samples. Small graphs have no grid. */
    if (GridPhase >= 0)
    {
        for (int i = 1; i <= GRID_COLUMNS; i++)
        {
            int Sample = i * HISTORY_LENGTH / GRID_COLUMNS - GridPhase;
            int X = Area.left + MulDiv(Width - 1, Sample, HISTORY_LENGTH - 1);
            RECT Line = { X, Area.top, X + 1, Area.bottom };

            if (X < Area.right)
                FillBox(Dc, Line, Theme.Grid);
        }
        for (int i = 1; i < GRID_ROWS && Height > GRID_ROWS * 6; i++)
        {
            int Y = Area.top + MulDiv(Height, i, GRID_ROWS);
            RECT Line = { Area.left, Y, Area.right, Y + 1 };

            FillBox(Dc, Line, Theme.Grid);
        }
    }

    if (Cell.Values)
        DrawCurve(Dc, Area, Cell.Values, Cell.Maximum, Theme.Line, Theme.Fill);
    if (Cell.Second)
        DrawCurve(Dc, Area, Cell.Second, Cell.Maximum, Theme.SecondLine, Theme.SecondFill);
    FrameBox(Dc, Area, Theme.Line);

    if (!Cell.Caption.empty())
    {
        RECT Label = Area;

        Label.left += Scale(5);
        Label.bottom = Label.top + Scale(18);
        DrawLabel(Dc, Cell.Caption, Label, DT_LEFT, SmallFont, COLOR_DIM_TEXT);
    }
}

TaskGraph::TaskGraph()
    : m_Kind(CpuGraph), m_Phase(0)
{
}

HRESULT
WINAPI
TaskGraph::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<TaskGraph>(Parent, DeferCookie, Result);
}

HRESULT
WINAPI
TaskGraph::Register(
    _In_ HINSTANCE Module)
{
    return ClassInfo<TaskGraph, Element, StandardCreator<TaskGraph>>::Register(
        Module, L"TaskGraph", NULL, 0, false);
}

HRESULT
TaskGraph::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    return Element::Initialize(0, Parent, DeferCookie);
}

void
TaskGraph::SetCells(
    _In_ GRAPH_KIND Kind,
    _In_ const std::vector<GRAPH_CELL>& Cells)
{
    m_Kind = Kind;
    m_Cells = Cells;
    if (m_Gadget)
        InvalidateGadget(m_Gadget);
}

void
TaskGraph::Advance()
{
    m_Phase = (m_Phase + 1) % (HISTORY_LENGTH / GRID_COLUMNS);
}

void
TaskGraph::Paint(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_opt_ RECT const* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    int Width = Bounds->right - Bounds->left, Height = Bounds->bottom - Bounds->top;
    int Count = (int)m_Cells.size(), Columns = 1, Rows, Gap = (Count > 1) ? Scale(4) : 0;
    int SavedDc;

    FillBox(Dc, *Bounds, RGB(255, 255, 255));
    if (!Count || Width <= 0 || Height <= 0)
        return;

    /* Add columns until the graphs are not wider than two times their height */
    while (Columns < Count &&
           Width / Columns > 2 * (Height / ((Count + Columns - 1) / Columns)))
    {
        Columns++;
    }

    /* A few more columns are fine when they fill the last row */
    for (int Even = Columns; Even <= Columns + Columns / 3 && Even <= Count; Even++)
    {
        if (Count % Even == 0)
        {
            Columns = Even;
            break;
        }
    }
    Rows = (Count + Columns - 1) / Columns;

    SavedDc = SaveDC(Dc);
    IntersectClipRect(Dc, Bounds->left, Bounds->top, Bounds->right, Bounds->bottom);
    for (int i = 0; i < Count; i++)
    {
        int Column = i % Columns, Row = i / Columns;
        RECT Area;

        Area.left = Bounds->left + MulDiv(Width + Gap, Column, Columns);
        Area.right = Bounds->left + MulDiv(Width + Gap, Column + 1, Columns) - Gap;
        Area.top = Bounds->top + MulDiv(Height + Gap, Row, Rows);
        Area.bottom = Bounds->top + MulDiv(Height + Gap, Row + 1, Rows) - Gap;
        DrawGraph(Dc, Area, m_Cells[i], m_Kind, m_Phase);
    }
    RestoreDC(Dc, SavedDc);
}

/* TILE ***********************************************************************/

IClassInfo* TaskTile::Class;

TaskTile::TaskTile()
    : m_Kind(CpuGraph), m_Cell()
{
}

HRESULT
WINAPI
TaskTile::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<TaskTile>(Parent, DeferCookie, Result);
}

HRESULT
WINAPI
TaskTile::Register(
    _In_ HINSTANCE Module)
{
    return ClassInfo<TaskTile, Button, StandardCreator<TaskTile>>::Register(
        Module, L"TaskTile", NULL, 0, false);
}

HRESULT
TaskTile::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    return Button::Initialize(ACTIVE_INPUT, Parent, DeferCookie);
}

void
TaskTile::Update(
    _In_ GRAPH_KIND Kind,
    _In_ const std::wstring& Title,
    _In_ const std::wstring& Text,
    _In_ const History* Values,
    _In_ double Maximum)
{
    m_Kind = Kind;
    m_Cell.Values = Values;
    m_Cell.Maximum = Maximum;
    m_Text = Text;
    SetAccName(Title.c_str());
    SetAccValue(Text.c_str());
    if (m_Gadget)
        InvalidateGadget(m_Gadget);
}

void
TaskTile::Paint(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_opt_ RECT const* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    RECT Area = *Bounds, Graph, Label;
    Value* TitleValue = NULL;
    PCWSTR Title;

    FillBox(Dc, Area, GetSelected() ? COLOR_SELECTED :
                      GetMouseWithin() ? COLOR_HOT : RGB(255, 255, 255));

    SetRect(&Graph, Area.left + Scale(8), Area.top + Scale(8), Area.left + Scale(72),
            Area.bottom - Scale(8));
    DrawGraph(Dc, Graph, m_Cell, m_Kind, -1);

    SetRect(&Label, Graph.right + Scale(8), Area.top + Scale(7), Area.right - Scale(4),
            Area.top + Scale(29));
    Title = GetAccName(&TitleValue);
    DrawLabel(Dc, Title ? Title : L"", Label, DT_LEFT, TotalFont, COLOR_TEXT);
    if (TitleValue)
        TitleValue->Release();

    OffsetRect(&Label, 0, Scale(22));
    DrawLabel(Dc, m_Text, Label, DT_LEFT, BodyFont, COLOR_DIM_TEXT);
    if (GetKeyFocused())
        FrameBox(Dc, Area, COLOR_ACCENT);
}

/* PROCESSOR PICKER ***********************************************************/

IClassInfo* ProcessorPicker::Class;

ProcessorPicker::ProcessorPicker()
    : m_Cpus(NULL), m_Allowed(0), m_Selected(0), m_Columns(1), m_Focus(0)
{
}

HRESULT
WINAPI
ProcessorPicker::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<ProcessorPicker>(Parent, DeferCookie, Result);
}

HRESULT
WINAPI
ProcessorPicker::Register(
    _In_ HINSTANCE Module)
{
    return ClassInfo<ProcessorPicker, Element, StandardCreator<ProcessorPicker>>::Register(
        Module, L"ProcessorPicker", NULL, 0, false);
}

HRESULT
ProcessorPicker::Initialize(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    HRESULT hr = Element::Initialize(0, Parent, DeferCookie);

    if (SUCCEEDED(hr))
        hr = SetActive(ACTIVE_INPUT);
    return hr;
}

void
ProcessorPicker::SetProcessors(
    _In_ const std::vector<CPU_STATE>* Cpus,
    _In_ ULONG_PTR Allowed,
    _In_ ULONG_PTR Selected)
{
    m_Cpus = Cpus;
    m_Allowed = Allowed;
    m_Selected = Selected & Allowed;
    m_Focus = 0;
    Refresh();
}

void
ProcessorPicker::SelectAll()
{
    m_Selected = m_Allowed;
    Refresh();
}

void
ProcessorPicker::Refresh()
{
    if (m_Gadget)
        InvalidateGadget(m_Gadget);
}

void
ProcessorPicker::GetCell(
    _In_ int Index,
    _Out_ RECT* Cell) const
{
    int Width = Scale(PICKER_CELL_WIDTH), Height = Scale(PICKER_CELL_HEIGHT);

    SetRect(Cell, 0, 0, Width - Scale(6), Height - Scale(6));
    OffsetRect(Cell, (Index % m_Columns) * Width, (Index / m_Columns) * Height);
}

void
ProcessorPicker::Toggle(
    _In_ int Index)
{
    if (Index < (int)sizeof(m_Allowed) * 8)
        m_Selected ^= ((ULONG_PTR)1 << Index) & m_Allowed;
    m_Focus = Index;
    Refresh();
}

void
ProcessorPicker::OnInput(
    _Inout_ InputEvent* Input)
{
    int Count = m_Cpus ? (int)m_Cpus->size() : 0;
    POINT Point;
    RECT Cell;

    if (Input->nStage == GMF_DIRECT && Input->nDevice == GINPUT_MOUSE &&
        Input->nCode == GMOUSE_DOWN && ((MouseEvent*)Input)->bButton == GBUTTON_LEFT &&
        ToElementPoint(this, ((MouseEvent*)Input)->ptClientPxl, &Point))
    {
        for (int i = 0; i < Count; i++)
        {
            GetCell(i, &Cell);
            if (PtInRect(&Cell, Point))
                Toggle(i);
        }
    }
    else if (Input->nStage == GMF_DIRECT && Input->nDevice == GINPUT_KEYBOARD &&
             Input->nCode == GKEY_DOWN && Count)
    {
        int Focus = m_Focus;

        switch (((KeyboardEvent*)Input)->ch)
        {
            case VK_LEFT:
                Focus--;
                break;

            case VK_RIGHT:
                Focus++;
                break;

            case VK_UP:
                Focus -= m_Columns;
                break;

            case VK_DOWN:
                Focus += m_Columns;
                break;

            case VK_SPACE:
                Toggle(m_Focus);
                break;

            default:
                Element::OnInput(Input);
                return;
        }
        if (Focus >= 0 && Focus < Count)
            m_Focus = Focus;
        Input->fHandled = true;
        Refresh();
    }

    if (!Input->fHandled)
        Element::OnInput(Input);
}

void
ProcessorPicker::Paint(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_opt_ RECT const* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    int Count = m_Cpus ? (int)m_Cpus->size() : 0, SavedDc = SaveDC(Dc), Side = Scale(15);
    WCHAR Text[128], Format[64] = L"";

    m_Columns = Most((int)(Bounds->right - Bounds->left) / Scale(PICKER_CELL_WIDTH), 1);
    LoadStringW(GetModuleHandleW(NULL), IDS_CPU_PLACE, Format, _countof(Format));

    IntersectClipRect(Dc, Bounds->left, Bounds->top, Bounds->right, Bounds->bottom);
    FillBox(Dc, *Bounds, RGB(255, 255, 255));
    for (int i = 0; i < Count; i++)
    {
        const CPU_STATE& Cpu = (*m_Cpus)[i];
        ULONG_PTR Bit = (i < (int)sizeof(Bit) * 8) ? (ULONG_PTR)1 << i : 0;
        COLORREF Color = (m_Allowed & Bit) ? COLOR_TEXT : COLOR_DIM_TEXT;
        RECT Cell, Box, Label;

        GetCell(i, &Cell);
        OffsetRect(&Cell, Bounds->left, Bounds->top);
        FillBox(Dc, Cell, (m_Selected & Bit) ? COLOR_HOT : RGB(245, 245, 245));
        if (i == m_Focus && GetKeyFocused())
            FrameBox(Dc, Cell, COLOR_ACCENT);

        SetRect(&Box, Cell.left + Scale(10), (Cell.top + Cell.bottom - Side) / 2,
                Cell.left + Scale(10) + Side, (Cell.top + Cell.bottom + Side) / 2);
        DrawFrameControl(Dc, &Box, DFC_BUTTON,
                         DFCS_BUTTONCHECK | DFCS_FLAT | ((m_Selected & Bit) ? DFCS_CHECKED : 0) |
                         ((m_Allowed & Bit) ? 0 : DFCS_INACTIVE));

        SetRect(&Label, Box.right + Scale(8), Cell.top + Scale(2), Cell.right - Scale(4),
                (Cell.top + Cell.bottom) / 2 + Scale(1));
        _snwprintf(Text, _countof(Text) - 1, L"CPU %d", i);
        Text[_countof(Text) - 1] = UNICODE_NULL;
        DrawLabel(Dc, Text, Label, DT_LEFT, BodyFont, Color);

        Label.top = Label.bottom;
        Label.bottom = Cell.bottom - Scale(2);
        _snwprintf(Text, _countof(Text) - 1, Format, Cpu.Core, Cpu.Node, (int)(Cpu.Load + 0.5));
        Text[_countof(Text) - 1] = UNICODE_NULL;
        DrawLabel(Dc, Text, Label, DT_LEFT, SmallFont, COLOR_DIM_TEXT);
    }
    RestoreDC(Dc, SavedDc);
}
