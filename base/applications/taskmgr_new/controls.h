/*
 * PROJECT:     ReactOS Task Manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     DirectUI elements for lists, graphs and processor selection
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <DirectUI.h>
#include <DUser.h>

#include "sysinfo.h"

#define NO_HEAT (-1.0)

/** Converts 96 DPI pixels to device pixels. */
int
Scale(
    _In_ int Pixels);

typedef enum _TASK_FONT
{
    SmallFont,
    BodyFont,
    BoldFont,
    TotalFont,
    FontCount
} TASK_FONT;

BOOL
CreateTaskFonts(VOID);

VOID
DeleteTaskFonts(VOID);

PCWSTR
GetTaskFontFace(VOID);

/* TASK LIST ******************************************************************/

typedef struct _LIST_COLUMN
{
    std::wstring Title;
    std::wstring Total;
    int Width;          /* 0 takes the space that is left */
    BOOL IsNumber;
    BOOL IsHeat;
    BOOL IsDescending;  /* The first click sorts the largest values to the top */
    int PixelWidth;
} LIST_COLUMN, *PLIST_COLUMN;

typedef struct _LIST_CELL
{
    std::wstring Text;
    double Value;
    double Heat;
} LIST_CELL, *PLIST_CELL;

typedef struct _LIST_ROW
{
    ULONG64 Key;
    int Group;
    HICON Icon;
    std::vector<LIST_CELL> Cells;
} LIST_ROW, *PLIST_ROW;

class TaskList;

class ITaskListOwner
{
public:
    virtual void OnListSelect(_In_ TaskList* List) = 0;
    virtual void OnListMenu(_In_ TaskList* List, _In_ POINT Point) = 0;
    virtual void OnListDelete(_In_ TaskList* List) = 0;
};

class TaskList : public DirectUI::Element
{
public:
    TaskList();

    static HRESULT WINAPI Create(_In_opt_ DirectUI::Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ DirectUI::Element** Result);
    static HRESULT WINAPI Register(_In_ HINSTANCE Module);
    HRESULT Initialize(_In_opt_ DirectUI::Element* Parent,
                       _Inout_opt_ unsigned long* DeferCookie);

    void SetOwner(_In_ ITaskListOwner* Owner) { m_Owner = Owner; }
    void AddColumn(_In_ UINT TitleId, _In_ int Width, _In_ BOOL IsNumber, _In_ BOOL IsHeat);
    void SetTotal(_In_ size_t Column, _In_ const std::wstring& Text);
    void SetSort(_In_ int Column, _In_ BOOL IsDescending);
    void SetRowHeight(_In_ int Height) { m_RowHeight = Height; }
    void SetHeaderVisible(_In_ BOOL IsVisible) { m_HasHeader = IsVisible; }
    void SetGroups(_In_ const std::vector<std::wstring>& Groups) { m_Groups = Groups; }

    /** Replaces the rows. The selection and the scroll position stay. */
    void SetRows(_Inout_ std::vector<LIST_ROW>& Rows);
    BOOL GetSelection(_Out_ ULONG64* Key) const;
    void Select(_In_ ULONG64 Key);
    void Wheel(_In_ int Delta);

    virtual void Paint(_In_ HDC Dc, _In_ RECT const* Bounds, _In_opt_ RECT const* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);
    virtual void OnInput(_Inout_ DirectUI::InputEvent* Input);
    virtual void OnMouseFocusMoved(_In_opt_ DirectUI::Element* From,
                                   _In_opt_ DirectUI::Element* To);
    virtual DirectUI::IClassInfo* GetClassInfoW() { return Class; }

    static DirectUI::IClassInfo* Class;

private:
    /* A line is a row, or the title of a group with a negative row */
    typedef struct _LINE
    {
        int Row;
        int Group;
    } LINE;

    void Refresh();
    void BuildLines();
    void SortRows();
    void LayoutColumns(_In_ int Width);
    int GetHeaderHeight() const;
    int GetPageLines() const;
    void ScrollTo(_In_ int Top);
    void ShowLine(_In_ int Line);
    void SelectLine(_In_ int Line);
    int FindSelectedLine() const;
    int HitLine(_In_ POINT Point) const;
    int HitColumn(_In_ int X, _Out_ BOOL* IsDivider) const;
    BOOL GetScrollBar(_Out_ RECT* Track, _Out_ RECT* Thumb) const;
    void OnMouse(_In_ DirectUI::MouseEvent* Mouse);
    void OnKey(_Inout_ DirectUI::KeyboardEvent* Key);
    void PaintHeader(_In_ HDC Dc, _In_ RECT const& Area);
    void PaintRow(_In_ HDC Dc, _In_ RECT const& Area, _In_ LIST_ROW const& Row,
                  _In_ BOOL IsSelected, _In_ BOOL IsHot);

    ITaskListOwner* m_Owner;
    std::vector<LIST_COLUMN> m_Columns;
    std::vector<LIST_ROW> m_Rows;
    std::vector<LINE> m_Lines;
    std::vector<std::wstring> m_Groups;
    SIZE m_Size;
    int m_RowHeight;
    int m_Top;
    int m_HotLine;
    int m_HotColumn;
    int m_SortColumn;
    BOOL m_IsDescending;
    BOOL m_HasHeader;
    BOOL m_HasIcons;
    BOOL m_HasSelection;
    ULONG64 m_Selection;
    int m_DragColumn;
    int m_DragOffset;
    BOOL m_IsDraggingThumb;
};

/* GRAPH **********************************************************************/

typedef struct _GRAPH_THEME
{
    COLORREF Line;
    COLORREF Fill;
    COLORREF SecondLine;
    COLORREF SecondFill;
    COLORREF Grid;
} GRAPH_THEME, *PGRAPH_THEME;

typedef enum _GRAPH_KIND
{
    CpuGraph,
    MemoryGraph,
    IoGraph,
    KernelGraph,
    GraphKindCount
} GRAPH_KIND;

typedef struct _GRAPH_CELL
{
    const History* Values;
    const History* Second;  /* Drawn over the first one, like the kernel times */
    double Maximum;
    std::wstring Caption;
} GRAPH_CELL, *PGRAPH_CELL;

VOID
DrawGraph(
    _In_ HDC Dc,
    _In_ RECT const& Area,
    _In_ GRAPH_CELL const& Cell,
    _In_ GRAPH_KIND Kind,
    _In_ int GridPhase);

class TaskGraph : public DirectUI::Element
{
public:
    TaskGraph();

    static HRESULT WINAPI Create(_In_opt_ DirectUI::Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ DirectUI::Element** Result);
    static HRESULT WINAPI Register(_In_ HINSTANCE Module);
    HRESULT Initialize(_In_opt_ DirectUI::Element* Parent,
                       _Inout_opt_ unsigned long* DeferCookie);

    /** Shows one graph for each cell, arranged in a grid. */
    void SetCells(_In_ GRAPH_KIND Kind, _In_ const std::vector<GRAPH_CELL>& Cells);
    void Advance();

    virtual void Paint(_In_ HDC Dc, _In_ RECT const* Bounds, _In_opt_ RECT const* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);
    virtual DirectUI::IClassInfo* GetClassInfoW() { return Class; }

    static DirectUI::IClassInfo* Class;

private:
    std::vector<GRAPH_CELL> m_Cells;
    GRAPH_KIND m_Kind;
    int m_Phase;
};

/* TILE ***********************************************************************/

class TaskTile : public DirectUI::Button
{
public:
    TaskTile();

    static HRESULT WINAPI Create(_In_opt_ DirectUI::Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ DirectUI::Element** Result);
    static HRESULT WINAPI Register(_In_ HINSTANCE Module);
    HRESULT Initialize(_In_opt_ DirectUI::Element* Parent,
                       _Inout_opt_ unsigned long* DeferCookie);

    void Update(_In_ GRAPH_KIND Kind, _In_ const std::wstring& Title,
                _In_ const std::wstring& Text, _In_ const History* Values, _In_ double Maximum);

    virtual void Paint(_In_ HDC Dc, _In_ RECT const* Bounds, _In_opt_ RECT const* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);
    virtual DirectUI::IClassInfo* GetClassInfoW() { return Class; }

    static DirectUI::IClassInfo* Class;

private:
    GRAPH_KIND m_Kind;
    GRAPH_CELL m_Cell;
    std::wstring m_Text;
};

/* PROCESSOR PICKER ***********************************************************/

class ProcessorPicker : public DirectUI::Element
{
public:
    ProcessorPicker();

    static HRESULT WINAPI Create(_In_opt_ DirectUI::Element* Parent,
                                 _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ DirectUI::Element** Result);
    static HRESULT WINAPI Register(_In_ HINSTANCE Module);
    HRESULT Initialize(_In_opt_ DirectUI::Element* Parent,
                       _Inout_opt_ unsigned long* DeferCookie);

    void SetProcessors(_In_ const std::vector<CPU_STATE>* Cpus, _In_ ULONG_PTR Allowed,
                       _In_ ULONG_PTR Selected);
    ULONG_PTR GetSelected() const { return m_Selected; }
    void SelectAll();
    void Refresh();

    virtual void Paint(_In_ HDC Dc, _In_ RECT const* Bounds, _In_opt_ RECT const* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);
    virtual void OnInput(_Inout_ DirectUI::InputEvent* Input);
    virtual DirectUI::IClassInfo* GetClassInfoW() { return Class; }

    static DirectUI::IClassInfo* Class;

private:
    void GetCell(_In_ int Index, _Out_ RECT* Cell) const;
    void Toggle(_In_ int Index);

    const std::vector<CPU_STATE>* m_Cpus;
    ULONG_PTR m_Allowed;
    ULONG_PTR m_Selected;
    int m_Columns;
    int m_Focus;
};
