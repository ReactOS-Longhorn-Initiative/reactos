/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout base class and the built-in layouts
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Which margin edges a layout has already set */
struct MARGINFLAGS
{
    BYTE bLeft : 1;
    BYTE bTop : 1;
    BYTE bRight : 1;
    BYTE bBottom : 1;
};

class UILIB_API Layout
{
public:
    Layout(_In_ const Layout& Other);
    Layout();
    Layout& operator=(_In_ const Layout& Other);

    static HRESULT WINAPI Create(_Outptr_ Layout** Result);
    static void WINAPI UpdateLayoutRect(_In_ Element* Container, _In_ int ContainerWidth,
                                        _In_ int ContainerHeight, _In_ Element* Child,
                                        _In_ int X, _In_ int Y, _In_ int Width, _In_ int Height);

    void Destroy();
    Element* GetChildFromLayoutIndex(_In_ Element* Container, _In_ int LayoutIndex,
                                     _In_opt_ DynamicArray<Element*, 0>* Children);
    unsigned int GetLayoutChildCount(_In_ Element* Container);
    int GetLayoutIndexFromChild(_In_ Element* Container, _In_ Element* Child);
    void Initialize();

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);
    virtual void OnAdd(_In_ Element* Container, _In_reads_(Count) Element** Added,
                       _In_ unsigned int Count);
    virtual void OnRemove(_In_ Element* Container, _In_reads_(Count) Element** Removed,
                          _In_ unsigned int Count);
    virtual void OnLayoutPosChanged(_In_ Element* Container, _In_ Element* Changed,
                                    _In_ int OldLayoutPos, _In_ int NewLayoutPos);
    virtual void Attach(_In_ Element* Container);
    virtual void Detach(_In_ Element* Container);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual ~Layout();

protected:
    void ClearCacheDirty();
    bool IsCacheDirty();
    void SetCacheDirty();

    Element* _peClient;
    DynamicArray<Element*, 0>* _pdaIgnore;
    bool _fCacheDirty;
};

class UILIB_API FillLayout : public Layout
{
public:
    FillLayout(_In_ FillLayout const& Other);
    FillLayout();
    virtual ~FillLayout();

    FillLayout& operator=(_In_ FillLayout const& Other);

    static HRESULT WINAPI Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static HRESULT WINAPI Create(_Outptr_ Layout** Result);

    void Initialize();

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);
};

class UILIB_API GridLayout : public Layout
{
public:
    GridLayout(_In_ GridLayout const& Other);
    GridLayout();
    virtual ~GridLayout();
    GridLayout& operator=(_In_ GridLayout const& Other);

    static long __stdcall Create(_In_ int Rows, _In_ int Columns, _Outptr_ Layout** Result);
    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    void Initialize(_In_ int Rows, _In_ int Columns);

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);

protected:
    unsigned int GetCurrentCols(_In_ int ChildCount);
    unsigned int GetCurrentCols(_In_ Element* Container);
    unsigned int GetCurrentRows(_In_ int ChildCount);
    unsigned int GetCurrentRows(_In_ Element* Container);
};

class UILIB_API FlowLayout : public Layout
{
public:
    FlowLayout(_In_ FlowLayout const& Other);
    FlowLayout();
    virtual ~FlowLayout();
    FlowLayout& operator=(_In_ FlowLayout const& Other);

    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static long __stdcall Create(_In_ bool Wrap, _In_ unsigned int AlignY,
                                 _In_ unsigned int LineAlignX, _In_ unsigned int LineAlignY,
                                 _Outptr_ Layout** Result);
    int GetLine(_In_ Element* Container, _In_ Element* Child);
    void Initialize(_In_ bool Wrap, _In_ unsigned int AlignY, _In_ unsigned int LineAlignX,
                    _In_ unsigned int LineAlignY);
    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);

protected:
    static SIZE __stdcall SizeZero();
    SIZE BuildCacheInfo(_In_ Element* Container, _In_ int ConstraintWidth,
                        _In_ int ConstraintHeight, _In_ Surface* RenderSurface,
                        _In_ bool IsRealSize);
};

class UILIB_API RowLayout : public Layout
{
public:
    RowLayout(_In_ RowLayout const& Other);
    RowLayout();
    virtual ~RowLayout();
    RowLayout& operator=(_In_ RowLayout const& Other);

    static long __stdcall Create(_In_ int ShareId, _In_ unsigned int AlignX,
                                 _In_ unsigned int AlignY, _Outptr_ Layout** Result);
    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static long __stdcall Create(_In_ unsigned int AlignX, _In_ unsigned int AlignY,
                                 _Outptr_ Layout** Result);

    long Initialize(_In_ int ShareId, _In_ unsigned int AlignX, _In_ unsigned int AlignY);

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);
};

class UILIB_API NineGridLayout : public Layout
{
public:
    NineGridLayout(_In_ NineGridLayout const& Other);
    NineGridLayout();
    virtual ~NineGridLayout();
    NineGridLayout& operator=(_In_ NineGridLayout const& Other);

    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static long __stdcall Create(_Outptr_ Layout** Result);

    void Initialize();

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual void OnAdd(_In_ Element* Container, _In_reads_(Count) Element** Added,
                       _In_ unsigned int Count);
    virtual void OnLayoutPosChanged(_In_ Element* Container, _In_ Element* Changed,
                                    _In_ int OldLayoutPos, _In_ int NewLayoutPos);
    virtual void OnRemove(_In_ Element* Container, _In_reads_(Count) Element** Removed,
                          _In_ unsigned int Count);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);

private:
    void _UpdateTileList(_In_ int Tile, _In_opt_ Element* Child);
};

class UILIB_API BorderLayout : public Layout
{
public:
    BorderLayout(_In_ const BorderLayout& Other);
    BorderLayout();
    virtual ~BorderLayout();
    BorderLayout& operator=(_In_ const BorderLayout& Other);

    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static long __stdcall Create(_Outptr_ Layout** Result);

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ const NavReference* Reference,
                                 _In_ unsigned long Flags);
    void Initialize();
    virtual void OnAdd(_In_ Element* Container, _In_reads_(Count) Element** Added,
                       _In_ unsigned int Count);
    virtual void OnLayoutPosChanged(_In_ Element* Container, _In_ Element* Changed,
                                    _In_ int OldLayoutPos, _In_ int NewLayoutPos);
    virtual void OnRemove(_In_ Element* Container, _In_reads_(Count) Element** Removed,
                          _In_ unsigned int Count);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);

private:
    void SetClient(_In_opt_ Element* Client);
};

class UILIB_API ShellBorderLayout : public BorderLayout
{
public:
    ShellBorderLayout(_In_ ShellBorderLayout const& Other);
    ShellBorderLayout();
    virtual ~ShellBorderLayout();
    ShellBorderLayout& operator=(_In_ ShellBorderLayout const& Other);

    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static long __stdcall Create(_Outptr_ Layout** Result);

    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual void OnAdd(_In_ Element* Container, _In_reads_(Count) Element** Added,
                       _In_ unsigned int Count);
    virtual void OnLayoutPosChanged(_In_ Element* Container, _In_ Element* Changed,
                                    _In_ int OldLayoutPos, _In_ int NewLayoutPos);
    virtual void OnRemove(_In_ Element* Container, _In_reads_(Count) Element** Removed,
                          _In_ unsigned int Count);

private:
    long _CalcTabOrder(_In_ Element* Container);
    void _Reset();
};

class UILIB_API TableLayout : public Layout
{
public:
    TableLayout(_In_ TableLayout const& Other);
    TableLayout();
    virtual ~TableLayout();
    TableLayout& operator=(_In_ TableLayout const& Other);

    static long __stdcall Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static long __stdcall InternalCreate(_In_ int Flags, _In_ int MinWidth, _In_ int ParamCount,
                                         _In_reads_(ParamCount) int* Params,
                                         _Outptr_ Layout** Result);
    CellInfo* GetCellInfo(_In_ int Column);
    void Initialize(_In_ int Flags, _In_ int MinWidth, _In_ int ParamCount,
                    _In_reads_(ParamCount) int* Params);

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);
};

class UILIB_API VerticalFlowLayout : public Layout
{
public:
    enum Align
    {
        LAYOUT_LEFT = 0,
        LAYOUT_RIGHT = 1,
        LAYOUT_CENTER = 2,
        LAYOUT_TOP = 0,
        LAYOUT_BOTTOM = 1,
        LAYOUT_MIDDLE = 2
    };

    VerticalFlowLayout(_In_ VerticalFlowLayout const& Other);
    VerticalFlowLayout();
    virtual ~VerticalFlowLayout();
    VerticalFlowLayout& operator=(_In_ VerticalFlowLayout const& Other);

    static HRESULT WINAPI Create(_In_ int ParamCount, _In_reads_(ParamCount) int* Params,
                                 _Outptr_ Value** Result);
    static HRESULT WINAPI Create(_In_ bool Wrap, _In_ unsigned int HorizontalAlign,
                                 _In_ unsigned int LineAlign, _In_ unsigned int VerticalAlign,
                                 _Outptr_ Layout** Result);

    int GetLine(_In_ Element* Container, _In_ Element* Child);
    void Initialize(_In_ bool Wrap, _In_ unsigned int HorizontalAlign,
                    _In_ unsigned int LineAlign, _In_ unsigned int VerticalAlign);

    virtual void DoLayout(_In_ Element* Container, _In_ int Width, _In_ int Height);
    virtual Element* GetAdjacent(_In_ Element* Container, _In_opt_ Element* From,
                                 _In_ int NavigateDirection, _In_opt_ NavReference const* Reference,
                                 _In_ unsigned long Flags);
    virtual SIZE UpdateDesiredSize(_In_ Element* Container, _In_ int ConstraintWidth,
                                   _In_ int ConstraintHeight, _In_ Surface* RenderSurface);

protected:
    SIZE BuildCacheInfo(_In_ Element* Container, _In_ int ConstraintWidth,
                        _In_ int ConstraintHeight, _In_ Surface* RenderSurface,
                        _In_ bool IsRealSize);
    static SIZE WINAPI SizeZero();
};

} // namespace DirectUI
