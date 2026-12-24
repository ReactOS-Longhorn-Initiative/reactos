/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element base class, its UI Automation proxy and provider
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "DUserStructures.h"
#include "Default.h"
#include <map>
#include <list>

namespace Gdiplus
{
class Graphics;
class RectF;
}

namespace DirectUI
{

struct UpdateCache
{
};

#define ROSUI_PROPERTY_VALUE_LOCAL 1
#define ROSUI_PROPERTY_VALUE_SPECIFIED 2
#define ROSUI_PROPERTY_VALUE_COMPUTED 3

/* LayoutPos values; apps pass these raw (e.g. -2 places an element at its X/Y) */
#define ROSUI_LP_NONE     (-3)
#define ROSUI_LP_ABSOLUTE (-2)
#define ROSUI_LP_AUTO     (-1)
#define ROSUI_LP_LEFT     0
#define ROSUI_LP_TOP      1
#define ROSUI_LP_RIGHT    2
#define ROSUI_LP_BOTTOM   3
#define ROSUI_LP_CLIENT   4

#define ROSUI_PROPERTY_WINDOWACTIVE 0x3b

#define DEFINE_PROP_TYPE(ValueKind) PropCapability type = { ValueKind, 0, UINT_MAX }

/* Property comparisons use the address of the descriptor in dui70. */
#ifdef DIRECTUI_EXPORTS
#ifdef __GNUC__
#define ROSUI_PROPERTY_EXPORT __declspec(dllexport)
#else
#define ROSUI_PROPERTY_EXPORT
#endif
#define DEFINE_PROPERTY(Name, Id, ValueKind, DefaultValue, Flags, Flags2)                     \
    static ROSUI_PROPERTY_EXPORT const PropertyInfo* WINAPI Name##Prop()                     \
    {                                                                                        \
        static PropertyInfoData Name##data = {};                                             \
        static DEFINE_PROP_TYPE(ValueKind);                                                  \
        static PropertyInfo propInfo = {_CRT_WIDE(#Name), Flags, Flags2, &type, NULL,        \
                                        DefaultValue, &Name##data};                          \
        return &propInfo;                                                                    \
    }
#else
#define DEFINE_PROPERTY(Name, Id, ValueKind, DefaultValue, Flags, Flags2) \
    static const PropertyInfo* WINAPI Name##Prop()
#endif

/* Reads a bool property's local value; interaction states are only stored locally and
   stylesheet matching relies on this not recursing into the sheet. */
UILIB_API
bool
RosuiGetLocalBool(
    _In_ class Element* Target,
    _In_opt_ const PropertyInfo* Property,
    _In_ bool DefaultValue);

class UILIB_API Element
{
public:
    Element();
    Element(_In_ const Element& Other);
    virtual ~Element();

    Element& operator=(_In_ const Element& Other);

    long Initialize(_In_ unsigned int Flags, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);
    static long WINAPI Create(_In_ unsigned int Flags, _In_opt_ Element* Parent,
                              _Inout_opt_ unsigned long* DeferCookie, _Outptr_ Element** Result);
    static long WINAPI UnRegister(_Inout_opt_ struct IClassInfo** ClassInfo);

    Element* GetParent();
    RECT const* GetPadding(_Outptr_opt_ Value** Result);
    bool GetOverhang();
    Element* GetMouseWithinChild();
    bool GetMouseWithin();
    bool GetMouseFocused();
    SIZE const* GetMinSize(_Outptr_opt_ Value** Result);
    RECT const* GetMargin(_Outptr_opt_ Value** Result);
    POINT const* GetLocation(_Outptr_ Value** Result);
    int GetLayoutPos();
    Layout* GetLayout(_Outptr_opt_ Value** Result);
    Element* GetKeyWithinChild();
    bool GetKeyWithin();
    int GetIndex();
    Element* GetImmediateChild(_In_opt_ Element* Descendant);
    unsigned short GetID();
    bool GetHighDPI();
    int GetHeight();
    int GetForegroundStdColor();
    struct DirectUI::Fill const* GetForegroundColor(_Outptr_opt_ Value** Result);
    int GetFontWeight();
    int GetFontStyle();
    int GetFontSize();
    int GetFontQuality();
    unsigned short const* GetFontFace(_Outptr_opt_ Value** Result);
    unsigned short const* GetFont(_Outptr_opt_ Value** Result);
    static CRITICAL_SECTION* __stdcall GetFactoryLock();
    SIZE const* GetExtent(_Outptr_ Value** Result);
    long GetEncodedContentString(_Out_writes_(BufferLength) unsigned short* Buffer,
                                 _In_ UINT_PTR BufferLength);
    bool GetEnabled();

    int GetDPI();
    HGADGET GetDisplayNode();
    int GetDirection();
    SIZE const* GetDesiredSize();
    DeferCycle* GetDeferObject();
    const wchar_t* GetContentString(_Outptr_opt_ Value** Result);
    int GetContentAlign();
    int GetColorize();
    bool GetClickablePoint(_Out_ POINT* Point);
    static IClassInfo* __stdcall GetClassInfoPtr();
    unsigned short const* GetClass(_Outptr_opt_ Value** Result);
    DynamicArray<Element*, 0>* GetChildren(_Outptr_opt_ Value** Result);
    RECT const* GetBorderThickness(_Outptr_opt_ Value** Result);
    int GetBorderStyle();
    int GetBorderStdColor();

    long AddListener(_In_ IElementListener* Listener);

    unsigned long WINAPI AddRef();
    static UID WINAPI AnimationChange();

    void BroadcastEvent(_In_ struct Event* EventToSend);
    void Detach(_In_opt_ class DeferCycle* Cycle);

    virtual bool IsRTLReading();
    virtual bool IsContentProtected();
    virtual const wchar_t* GetContentStringAsDisplayed(_Outptr_opt_ class Value** Result);

    virtual bool OnPropertyChanging(_In_ PropertyInfo* Property, _In_ int Store,
                                    _In_ class Value* OldValue, _In_ class Value* NewValue);
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int Store,
                                    _In_ class Value* OldValue, _In_ class Value* NewValue);
    virtual void OnPropertyChanged(_In_ PropertyInfo* Property, _In_ int Store,
                                   _In_ Value* OldValue, _In_ Value* NewValue);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Store,
                                   _In_ class Value* OldValue, _In_ class Value* NewValue);
    virtual void OnGroupChanged(_In_ int Groups, _In_ bool IsLowPriority);
    virtual void OnInput(_Inout_ struct InputEvent* Input);
    virtual void OnKeyFocusMoved(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual void OnMouseFocusMoved(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual void OnDestroy();
    virtual void OnEvent(_In_ Event* EventToHandle);
    virtual void Paint(_In_ HDC Dc, _In_ RECT const* Bounds, _In_opt_ RECT const* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);
    /* Win8+ slot; declared after the HDC overload so the vtable puts it first, as Windows does */
    virtual void Paint(_In_ Gdiplus::Graphics* Context, _In_ Gdiplus::RectF const* Bounds,
                       _In_opt_ Gdiplus::RectF const* Invalid, _Out_opt_ Gdiplus::RectF* SkipBorder,
                       _Out_opt_ Gdiplus::RectF* SkipContent);

    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ class Surface* TargetSurface);

    virtual long Add(_In_reads_(Count) Element** Children, _In_ unsigned int Count);

    long Add(_In_ Element* Child);
    long Add(_In_ Element* Child, _In_opt_ int(__cdecl* Compare)(const void*, const void*));

    virtual long Insert(_In_reads_(Count) Element** Children, _In_ unsigned int Count,
                        _In_ unsigned int Index);
    virtual long Remove(_In_reads_(Count) Element** Children, _In_ unsigned int Count);

    virtual Element* GetAdjacent(_In_opt_ Element* From, _In_ int Direction,
                                 _In_opt_ const struct NavReference* Reference,
                                 _In_ unsigned long Flags);

    virtual bool EnsureVisible(_In_ int X, _In_ int Y, _In_ int Width, _In_ int Height);
    virtual void SetKeyFocus();

    virtual long AddBehavior(_In_ IDuiBehavior* Behavior);
    virtual long RemoveBehavior(_In_ IDuiBehavior* Behavior);

    virtual unsigned int MessageCallback(_In_ GMSG* Message);

    virtual long WINAPI QueryInterface(_In_ GUID const& InterfaceId, _Outptr_ void** Object);

    virtual void GetImmersiveFocusRectOffsets(_Out_ RECT* Offsets);

    long Destroy(_In_ bool IsDelayed);
    long DestroyAll(_In_ bool IsDelayed);
    void DoubleBuffered(_In_ bool IsDoubleBuffered);
    void EnableUiaEvents(_In_ bool IsEnabled);
    void EndDefer(_In_ unsigned long DeferCookie);
    bool EnsureVisible(_In_ unsigned int Flags);
    bool EnsureVisible();
    Element* FindDescendent(_In_ ATOM Id);
    void FireEvent(_In_ struct Event* EventToFire, _In_ bool IsHandledFirst,
                   _In_ bool IsFullRoute);

    bool GetAbsorbsShortcut();
    const wchar_t* GetAccDefAction(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccDesc(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccHelp(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccItemStatus(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccItemType(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccName(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccNameAsDisplayed(_Outptr_opt_ Value** Result);
    const wchar_t* GetAccValue(_Outptr_opt_ Value** Result);

    int GetAccRole();
    int GetAccState();
    bool GetAccessible();
    int GetActive();
    Element* GetRoot();

    static const PropertyInfo* WINAPI AbsorbsShortcutProp();
    DEFINE_PROPERTY(AccDefAction, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    DEFINE_PROPERTY(AccDesc, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    DEFINE_PROPERTY(AccHelp, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    DEFINE_PROPERTY(AccItemStatus, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    DEFINE_PROPERTY(AccItemType, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    DEFINE_PROPERTY(AccName, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    DEFINE_PROPERTY(AccRole, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(AccState, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(AccValue, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    /* Win8+ behavior list: parsed, but there is no behavior engine yet */
    DEFINE_PROPERTY(Behaviors, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    /* Win10+ focus edge highlight and per-monitor scale properties */
    DEFINE_PROPERTY(EdgeHighlightThickness, 0, ValueType::Rect, Value::GetRectZero, 0x26, 0);
    DEFINE_PROPERTY(EdgeHighlightColor, 0, ValueType::Color, Value::GetColorTrans, 0x26, 0);
    DEFINE_PROPERTY(ScaleFactor, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(UsesDesktopPerMonitorScaling, 0, ValueType::Bool, Value::GetBoolFalse,
                    0x26, 0);
    DEFINE_PROPERTY(Accessible, 0, ValueType::Bool, Value::GetBoolFalse, 26, 0);
    DEFINE_PROPERTY(Active, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(Alpha, 26, ValueType::Int, DirectUI::svDefaultAlpha, 26, 0x20000);
    // TODO: enum map
    DEFINE_PROPERTY(Animation, 27, ValueType::Int, Value::GetIntZero, 0x26, 0);
    // TODO: fix the property capability
    DEFINE_PROPERTY(Background, 0, ValueType::Int, DirectUI::svDefaultBackground, 0x6e,
                    0x20000);
    DEFINE_PROPERTY(BorderColor, 0, ValueType::Color, Value::GetColorTrans, 0x26, 0);
    DEFINE_PROPERTY(BorderStyle, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(BorderThickness, 11, ValueType::Rect, Value::GetRectZero, 0x26, 0x20001);
    static const PropertyInfo* WINAPI ChildrenProp();
    DEFINE_PROPERTY(Class, 0, ValueType::String, Value::GetStringNull, 0x22, 0);
    DEFINE_PROPERTY(CompositedText, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(ContentAlign, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);

    // TODO: fix the property capability
    DEFINE_PROPERTY(Content, 0, ValueType::String, Value::GetStringNull, 0x26, 0x20001);
    DEFINE_PROPERTY(Cursor, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    static const PropertyInfo* WINAPI CustomProp();
    static const PropertyInfo* WINAPI DPIProp();
    DEFINE_PROPERTY(Direction, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    static const PropertyInfo* WINAPI DesiredSizeProp();
    DEFINE_PROPERTY(Extent, 6, ValueType::Size, Value::GetSizeZero, 0x11, 0x10004);
    // TODO: fix the property capability
    DEFINE_PROPERTY(Foreground, 0, ValueType::Int, DirectUI::svDefaultForeground, 0x6e,
                    0x20000);
    DEFINE_PROPERTY(FontFace, 0, ValueType::String, Value::GetStringNull, 0x26, 0);
    // TODO: default value
    DEFINE_PROPERTY(Font, 0x3a, ValueType::String, Value::GetStringNull, 6, 0x20001);
    DEFINE_PROPERTY(FontQuality, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(FontSize, 0, ValueType::Int, DirectUI::svDefaultFontSize, 6, 0);
    DEFINE_PROPERTY(FontStyle, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(FontWeight, 0, ValueType::Int, DirectUI::svDefaultFontWeight, 0x26, 0);
    DEFINE_PROPERTY(KeyFocused, 0, ValueType::Bool, Value::GetBoolFalse, 0xA, 0);
    DEFINE_PROPERTY(KeyWithin, 0, ValueType::Bool, Value::GetBoolFalse, 0xA, 0);
    static const PropertyInfo* WINAPI LastDSConstProp();
    DEFINE_PROPERTY(LayoutPos, 0, ValueType::Int, DirectUI::svDefaultSelection, 0x26, 9);
    // TODO: property capability value
    DEFINE_PROPERTY(Layout, 0, ValueType::Layout, Value::GetLayoutNull, 0x22, 5);
    static const PropertyInfo* WINAPI LocationProp();
    DEFINE_PROPERTY(Height, 0, ValueType::Int, DirectUI::svDefaultSelection, 6, 1);
    static const PropertyInfo* WINAPI HighDPIProp();
    DEFINE_PROPERTY(ID, 0, ValueType::Atom, Value::GetAtomZero, 0x22, 0);
    DEFINE_PROPERTY(MinSize, 0, ValueType::Size, Value::GetSizeZero, 0x26, 0x20001);
    DEFINE_PROPERTY(MouseFocused, 0, ValueType::Bool, Value::GetBoolFalse, 0xA, 0);
    DEFINE_PROPERTY(MouseWithin, 0, ValueType::Bool, Value::GetBoolFalse, 0xA, 0);
    DEFINE_PROPERTY(Overhang, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(Padding, 0, ValueType::Rect, DirectUI::svDefaultSelection, 0x26, 0x20001);
    static const PropertyInfo* WINAPI ParentProp();
    static const PropertyInfo* WINAPI PosInLayoutProp();
    DEFINE_PROPERTY(Selected, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    static const PropertyInfo* WINAPI ShadowIntensityProp();
    DEFINE_PROPERTY(Sheet, 0, ValueType::Sheet, Value::GetSheetNull, 0x22, 0);
    DEFINE_PROPERTY(Shortcut, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    static const PropertyInfo* WINAPI SizeInLayoutProp();
    DEFINE_PROPERTY(TextGlowSize, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(TooltipMaxWidth, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(Tooltip, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(Visible, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(Width, 0, ValueType::Int, DirectUI::svDefaultSelection, 6, 1);
    DEFINE_PROPERTY(WindowActive, ROSUI_PROPERTY_WINDOWACTIVE, ValueType::Bool,
                    Value::GetBoolFalse, 0x4a, 0x20000);
    DEFINE_PROPERTY(X, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(Y, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(Margin, 0, ValueType::Rect, Value::GetRectZero, 0x26, 0xA);

    long GetRootRelativeBounds(_Out_ LPRECT Bounds);
    bool GetSelected();
    int GetShadowIntensity();
    StyleSheet* GetSheet();
    int GetShortcut();
    wchar_t GetShortcutChar();
    int GetTextGlowSize();
    bool GetTooltip();
    int GetTooltipMaxWidth();
    Element* GetTopLevel();
    float GetTreeAlphaLevel();
    Value* GetValue(_In_ const PropertyInfo* (WINAPI* PropertyGetter)(), _In_ int Store,
                    _In_opt_ UpdateCache* Cache);
    Value* GetValue(_In_opt_ const PropertyInfo* Property, _In_ int Store,
                    _In_opt_ UpdateCache* Cache);
    bool GetVisible();
    int GetWidth();
    bool GetWindowActive();
    int GetX();
    int GetY();

    bool HasAnimation();
    bool HasBorder();
    bool HasChildren();
    bool HasContent();
    bool HasLayout();
    bool HasMargin();
    bool HasPadding();
    static void WINAPI InitDefaultFontSize();
    static UID WINAPI KeyboardNavigate();

    long Insert(_In_opt_ Element* Child, _In_ unsigned int Index);

    void InvokeAnimation(_In_ int AnimationType, _In_ unsigned int Flags);
    void InvokeAnimation(_In_ unsigned int AnimationType, _In_ unsigned int Flags,
                         _In_ float Duration, _In_ float Delay, _In_ bool IsPushed);
    bool IsCompositedText();

    bool IsDefaultCAlign();
    bool IsDefaultCursor();
    bool IsDescendent(_In_opt_ Element* Other);
    bool IsDestroyed();
    bool IsHosted();
    bool IsRTL();

    int IsRoot();
    bool IsSelfLayout();
    bool IsValidAccessor(_In_ const PropertyInfo* Property, _In_ int Store, _In_ bool IsSet);
    static bool WINAPI IsValidValue(_In_ const PropertyInfo* Property, _In_ Value* CheckValue);
    bool IsWordWrap();
    void MapElementPoint(_In_ Element* From, _In_ POINT const* Point, _Out_ LPPOINT Result);

    void MarkNeedsDSUpdate();
    bool NeedsDSUpdate();

    void PaintBackground(_In_ HDC Dc, _In_ Value* Background, _In_ RECT const& Bounds,
                         _In_ RECT const& Invalid, _In_ RECT const& Border,
                         _In_ RECT const& Padding);
    void PaintBorder(_In_ HDC Dc, _In_ Value* BorderColor, _Inout_ RECT* Bounds,
                     _In_ RECT const& Border);
    void PaintContent(_In_ HDC Dc, _In_ RECT const* Bounds);
    void PaintFocusRect(_In_ HDC Dc, _In_ RECT const* Bounds, _In_ RECT const* Invalid);
    void PaintStringContent(_In_ HDC Dc, _In_ RECT const* Bounds, _In_ Value* Content,
                            _In_ int Flags);

    void PostEvent(_In_ Event* EventToPost);
    long QueueDefaultAction();
    static long WINAPI Register();
    unsigned long WINAPI Release();
    long Remove(_In_ Element* Child);
    long RemoveAll();
    void RemoveListener(_In_ struct IElementListener* Listener);
    long RemoveLocalValue(_In_ const PropertyInfo* (WINAPI* PropertyGetter)());
    long RemoveLocalValue(_In_ const PropertyInfo* Property);

    long SetAbsorbsShortcut(_In_ bool IsAbsorbing);
    long SetAccDefAction(_In_opt_ const wchar_t* Text);
    long SetAccDesc(_In_opt_ const wchar_t* Text);
    long SetAccHelp(_In_opt_ const wchar_t* Text);
    long SetAccItemStatus(_In_opt_ const wchar_t* Text);
    long SetAccItemType(_In_opt_ const wchar_t* Text);
    long SetAccName(_In_opt_ const wchar_t* Text);
    long SetAccRole(_In_ int Role);
    long SetAccState(_In_ int State);
    long SetAccValue(_In_opt_ const wchar_t* Text);
    long SetAccessible(_In_ bool IsAccessible);
    long SetActive(_In_ int Active);
    long SetAlpha(_In_ int Alpha);
    long SetAnimation(_In_ int Animation);
    long SetBackgroundColor(_In_ Fill const& Color);
    long SetBackgroundColor(_In_ unsigned long Color);
    long SetBackgroundColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                            _In_ unsigned char GradientType);
    long SetBackgroundColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                            _In_ unsigned long Color2, _In_ unsigned char GradientType);
    long SetBackgroundColor(_In_opt_ const wchar_t* ThemeClass, _In_ int Part, _In_ int State);
    long SetBackgroundStdColor(_In_ int StdColor);
    long SetBorderColor(_In_ unsigned long Color);
    long SetBorderGradientColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                                _In_ unsigned char GradientType);
    long SetBorderStdColor(_In_ int StdColor);
    long SetBorderStyle(_In_ int Style);
    long SetBorderThickness(_In_ int Left, _In_ int Top, _In_ int Right, _In_ int Bottom);
    long SetClass(_In_opt_ const wchar_t* ClassName);
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    long SetCompositedText(_In_ bool IsComposited);
    long SetContentAlign(_In_ int Align);
    long SetContentGraphic(_In_opt_ const wchar_t* Resource, _In_ unsigned char BlendMode,
                           _In_ unsigned int BlendValue);
    long SetContentGraphic(_In_opt_ const wchar_t* Resource, _In_ unsigned short Width,
                           _In_ unsigned short Height);
    long SetContentString(_In_opt_ const wchar_t* Text);
    long SetCursor(_In_opt_ const wchar_t* CursorName);
    long SetCursorHandle(_In_opt_ HICON Cursor);
    long SetDirection(_In_ int Direction);
    long SetEnabled(_In_ bool IsEnabled);
    long SetEncodedContentString(_In_opt_ const wchar_t* Text);
    long SetFont(_In_opt_ const wchar_t* Font);
    long SetFontFace(_In_opt_ const wchar_t* FontFace);
    long SetFontQuality(_In_ int Quality);
    long SetFontSize(_In_ int Size);
    long SetFontStyle(_In_ int Style);
    long SetFontWeight(_In_ int Weight);
    long SetForegroundColor(_In_ unsigned long Color);
    long SetForegroundColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                            _In_ unsigned char GradientType);
    long SetForegroundColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                            _In_ unsigned long Color2, _In_ unsigned char GradientType);
    long SetForegroundStdColor(_In_ int StdColor);
    long SetHeight(_In_ int Height);
    long SetID(_In_opt_ const wchar_t* Id);
    long SetLayout(_In_opt_ class Layout* NewLayout);
    long SetLayoutPos(_In_ int LayoutPos);
    long SetMargin(_In_ int Left, _In_ int Top, _In_ int Right, _In_ int Bottom);
    long SetMinSize(_In_ int Width, _In_ int Height);
    long SetOverhang(_In_ bool IsOverhang);
    long SetPadding(_In_ int Left, _In_ int Top, _In_ int Right, _In_ int Bottom);
    long SetSelected(_In_ bool IsSelected);
    long SetShadowIntensity(_In_ int Intensity);
    long SetSheet(_In_opt_ StyleSheet* Sheet);
    long SetShortcut(_In_ int Shortcut);
    long SetStdCursor(_In_ int StdCursor);
    long SetTextGlowSize(_In_ int Size);
    long SetTooltip(_In_ bool HasTooltip);
    long SetTooltipMaxWidth(_In_ int Width);
    long SetValue(_In_ const PropertyInfo* (WINAPI* PropertyGetter)(), _In_ int Store,
                  _In_ Value* NewValue);
    long SetValue(_In_ const PropertyInfo* Property, _In_ int Store, _In_ Value* NewValue);
    long SetVisible(_In_ bool IsVisible);
    long SetWidth(_In_ int Width);
    long SetWindowActive(_In_ bool IsActive);
    long SetX(_In_ int X);
    long SetY(_In_ int Y);

    /* Win8+ relative pixel setters: the value is in 96 DPI units and scaled to the system DPI */
    long SetRelPixWidth(_In_ int RelPixWidth);
    long SetRelPixHeight(_In_ int RelPixHeight);

    void GetRenderPadding(_Out_opt_ RECT* Padding);
    void GetRenderBorderThickness(_Out_opt_ RECT* Border);

    long SortChildren(_In_ int (*Compare)(void const*, void const*));
    void StartDefer(_Out_opt_ unsigned long* DeferCookie);
    void StopAnimation(_In_ unsigned int AnimationType);
    DeferCycle* TestDeferObject();
    bool UiaEvents();
    void UpdateLayout();
    static void WINAPI _AddDependency(_In_ Element* Target, _In_ const PropertyInfo* Property,
                                      _In_ int Store, _Inout_ struct DepRecs* Records,
                                      _In_opt_ DeferCycle* Cycle, _Out_opt_ long* Result);
    void _ClearNeedsLayout();
    static long WINAPI _DisplayNodeCallback(_In_ HGADGET Gadget, _In_ void* Context,
                                            _In_ EventMsg* Message);
    void _EndOptimizedLayoutQ();
    int _GetChangesUpdatePass();
    unsigned int _GetNeedsLayout();
    static int WINAPI _MarkElementForDS(_In_ Element* Target);
    static int WINAPI _MarkElementForLayout(_In_ Element* Target, _In_ unsigned int Flags);
    static bool WINAPI _SetGroupChanges(_In_ Element* Target, _In_ int Groups,
                                        _In_opt_ DeferCycle* Cycle);
    int _SetNeedsLayout(_In_ unsigned int Flags);
    void _StartOptimizedLayoutQ();
    static void WINAPI _TransferGroupFlags(_In_ Element* Target, _In_ int Groups);
    SIZE _UpdateDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                            _In_opt_ Surface* TargetSurface);
    void _UpdateLayoutPosition(_In_ int X, _In_ int Y);
    void _UpdateLayoutSize(_In_ int Width, _In_ int Height);
    DEFINE_PROPERTY(Enabled, 0, ValueType::Bool, Value::GetBoolTrue, 0x26, 0);
    int GetAlpha();
    int GetAnimation();
    Fill const* GetBackgroundColor(_Outptr_opt_ Value** Result);
    int GetBackgroundStdColor();
    Fill const* GetBorderColor(_Outptr_opt_ Value** Result);

protected:
    virtual void _SelfLayoutDoLayout(_In_ int Width, _In_ int Height);
    virtual SIZE _SelfLayoutUpdateDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                              _In_opt_ Surface* TargetSurface);
    virtual void OnHosted(_In_ Element* NewHost);
    virtual void OnUnHosted(_In_ Element* OldHost);
    virtual void UpdateTooltip(_In_ Element* Target);
    virtual void ActivateTooltip(_In_ Element* Target, _In_ unsigned long Flags);
    virtual void RemoveTooltip(_In_ Element* Target);

public:
    virtual bool GetKeyFocused();

    virtual IClassInfo* GetClassInfoW()
    {
        return s_pClassInfo;
    }

    virtual long GetAccessibleImpl(_Outptr_ IAccessible** Accessible);

    virtual long DefaultAction();
    virtual long GetUIAElementProvider(_In_ GUID const& InterfaceId, _Outptr_ void** Provider);
    virtual HRESULT GetElementProviderImpl(_In_opt_ class InvokeHelper* Helper,
                                           _Outptr_ ElementProvider** Provider);

    virtual void HandleUiaDestroyListener();
    virtual void HandleUiaPropertyListener(_In_ const PropertyInfo* Property, _In_ int Store,
                                           _In_ Value* OldValue, _In_ Value* NewValue);
    virtual void HandleUiaPropertyChangingListener(_In_ const PropertyInfo* Property);
    virtual void HandleUiaEventListener(_In_ Event* EventToHandle);

    virtual Element* GetUiaFocusDelegate();

    HGADGET m_Gadget;
    static IClassInfo* s_pClassInfo;
    std::map<const PropertyInfo*, Value*> m_PropertyValues;

    /* Children in document order, mirrored from the gadget tree for layout and painting */
    std::list<Element*> m_Children;
    Element* m_Parent;

    /* DUIXML type name (e.g. "edit", "TouchButton"); kept when the class falls back to
       UnknownElement so Paint can draw the right control look */
    const wchar_t* m_TypeName;

    /* Gives the element Width x Height, measures its subtree and runs the layout objects */
    void PerformLayout(_In_ int Width, _In_ int Height);

    /* Set on the tree root when children or geometry change; the next paint relayouts */
    bool m_IsLayoutDirty;

    /* Tracked on the tree root: the element holding key focus */
    Element* m_KeyFocusHolder;

    /* In a tree rooted at a window, and past OnDestroy */
    bool m_IsHosted;
    bool m_IsDestroyed;

    static void WINAPI _FlushLayout(_In_ Element* Target, _In_opt_ DeferCycle* Cycle);

protected:
    void MarkHosted();
    void MarkSelfLayout();
    static void WINAPI _InvalidateCachedDSConstraints(_In_ Element* Target);
    void _OnFontPropChanged(_In_opt_ Value* NewValue);
    long _RemoveLocalValue(_In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
                           _In_ bool IsInternalCall);
    long _RemoveLocalValue(_In_ const PropertyInfo* Property, _In_ bool IsInternalCall);
    long _SetValue(_In_ const PropertyInfo* (WINAPI* PropertyGetter)(), _In_ int Store,
                   _In_ Value* NewValue, _In_ bool IsInternalCall);
    long _SetValue(_In_ const PropertyInfo* Property, _In_ int Store, _In_ Value* NewValue,
                   _In_ bool IsInternalCall);

private:
    Element* FindDescendentWorker(_In_ unsigned short Id);
    void _SyncBackground();
    void _SyncRedrawStyle();
    void _SyncVisible();
    bool IsPointValid(_In_ double X, _In_ double Y);
    unsigned short* RemoveShortcutFromName(_In_opt_ const wchar_t* Name);
    bool TryLinePattern(_Out_ LPPOINT Point, _In_ const RECT& Bounds);
    bool TryPattern(_In_ double X, _In_ double Y, _Out_ LPPOINT Point, _In_ const RECT& Bounds);
    bool TrySparsePattern(_Out_ LPPOINT Point, _In_ const RECT& Bounds);
    void _BroadcastEventWorker(_In_ Event* EventToSend);
    void _PostEvent(_In_ Event* EventToPost, _In_ int MessageId);
    int _CachedValueIsEqual(_In_ const PropertyInfo* Property, _In_ Element* Other);
    void _GetBuriedSheetDependencies(_In_ const PropertyInfo* Property, _In_ Element* Target,
                                     _Inout_ struct DepRecs* Records, _In_opt_ DeferCycle* Cycle,
                                     _Out_opt_ long* Result);
    void _UpdatePropertyInCache(_In_ const PropertyInfo* Property);
    static void WINAPI _VoidPCNotifyTree(_In_ int Index, _In_opt_ DeferCycle* Cycle);

    void _FlushDS(_In_opt_ DeferCycle* Cycle);
    Value* _GetComputedValue(_In_opt_ const PropertyInfo* Property, _In_opt_ UpdateCache* Cache);
    long _GetDependencies(_In_ const PropertyInfo* Property, _In_ int Store,
                          _Inout_ struct DepRecs* Records, _In_ int Index, _In_opt_ Value* NewValue,
                          _In_opt_ DeferCycle* Cycle);
    Value* _GetLocalValue(_In_opt_ const PropertyInfo* Property);
    Value* _GetLocalValueFromVM(_In_ const PropertyInfo* Property);
    Value* _GetSpecifiedValue(_In_opt_ const PropertyInfo* Property, _In_opt_ UpdateCache* Cache);
    Value* _GetSpecifiedValueIgnoreCache(_In_ const PropertyInfo* Property);
    void _InheritProperties();
    long _PostSourceChange();
    long _PreSourceChange(_In_ const PropertyInfo* (WINAPI* PropertyGetter)(), _In_ int Store,
                          _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    long _PreSourceChange(_In_ const PropertyInfo* Property, _In_ int Store,
                          _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);

    unsigned int GetCommonDrawTextFlags(_In_ int ContentAlign);

    static CRITICAL_SECTION m_criticalSection;
};

class UILIB_API ElementProxy : public ProviderProxy
{
public:
    ElementProxy(_In_ ElementProxy const& Other);
    ElementProxy& operator=(_In_ ElementProxy const& Other);

    static ElementProxy* __stdcall Create(_In_ Element* Target);
    virtual long DoMethod(_In_ int MethodId, _In_opt_ char* Arguments);

protected:
    ElementProxy();

    long GetAutomationId(_Out_ VARIANT* Result);
    long GetBoundingRect(_Out_ UiaRect* Result);
    long GetContent(_Out_ VARIANT* Result, _In_opt_ IAccessible* Accessible);
    void GetControlType(_Out_ VARIANT* Result, _In_opt_ IAccessible* Accessible);
    long GetFragmentRoot(_Outptr_ IRawElementProviderFragmentRoot** Result);
    long GetHwnd(_Out_ HWND* Result);
    long GetLabel(_Out_ VARIANT* Result);
    long GetProperty(_Out_ VARIANT* Result, _In_ int PropertyIndex);
    long GetProviderOptions(_Out_ ProviderOptions* Result);
    long GetRuntimeId(_Outptr_ SAFEARRAY** Result);
    long IsPatternSupported(_In_ Schema::Pattern Pattern, _Out_ bool* IsSupported);
    long Navigate(_In_ NavigateDirection Direction,
                  _Outptr_ IRawElementProviderFragment** Result);
    long SetString(_Out_ VARIANT* Result, _In_ const wchar_t* (Element::*Getter)(Value**));
    int _UsesUIAProxies();

    virtual void Init(_In_ Element* Target);
};

class UILIB_API ElementProvider
    : public RefcountBase
    , public IRawElementProviderSimple2
    , public IRawElementProviderFragment
    , public IRawElementProviderAdviseEvents
{
public:
    ElementProvider();
    ElementProvider(const ElementProvider&) = delete;
    virtual ~ElementProvider();

    static long WINAPI Create(_In_ Element* Target, _In_opt_ class InvokeHelper* Helper,
                              _Outptr_ ElementProvider** Result);

    long DoInvokeArgs(_In_ int MethodId, _In_opt_ ProviderProxyCall ProxyCall,
                      _In_opt_ char* Arguments);
    const Element* GetElementKey();
    void TossPatternProvider(_In_ Schema::Pattern Pattern);

    /* IUnknown */
    virtual unsigned long WINAPI AddRef();
    virtual unsigned long WINAPI Release();
    virtual long WINAPI QueryInterface(_In_ const GUID& InterfaceId, _Outptr_ void** Object);

    /* IRawElementProviderSimple */
    virtual HRESULT STDMETHODCALLTYPE get_ProviderOptions(_Out_ enum ProviderOptions* RetVal);
    virtual HRESULT STDMETHODCALLTYPE GetPatternProvider(
        _In_ PATTERNID PatternId,
        _Outptr_result_maybenull_ IUnknown** RetVal);
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(_In_ PROPERTYID PropertyId,
                                                       _Out_ VARIANT* RetVal);
    virtual HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(
        _Outptr_result_maybenull_ IRawElementProviderSimple** RetVal);

    /* IRawElementProviderSimple2 */
    virtual HRESULT STDMETHODCALLTYPE ShowContextMenu();

    /* IRawElementProviderFragment */
    virtual HRESULT STDMETHODCALLTYPE Navigate(
        _In_ enum NavigateDirection Direction,
        _Outptr_result_maybenull_ IRawElementProviderFragment** RetVal);
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeId(_Outptr_result_maybenull_ SAFEARRAY** RetVal);
    virtual HRESULT STDMETHODCALLTYPE get_BoundingRectangle(_Out_ UiaRect* RetVal);
    virtual HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(
        _Outptr_result_maybenull_ SAFEARRAY** RetVal);
    virtual HRESULT STDMETHODCALLTYPE SetFocus();
    virtual HRESULT STDMETHODCALLTYPE get_FragmentRoot(
        _Outptr_result_maybenull_ IRawElementProviderFragmentRoot** RetVal);

    /* IRawElementProviderAdviseEvents */
    virtual HRESULT STDMETHODCALLTYPE AdviseEventAdded(_In_ EVENTID EventId,
                                                       _In_opt_ SAFEARRAY* PropertyIds);
    virtual HRESULT STDMETHODCALLTYPE AdviseEventRemoved(_In_ EVENTID EventId,
                                                         _In_opt_ SAFEARRAY* PropertyIds);

    virtual ProviderProxyCall GetProxyCreator();
    virtual volatile const Element* GetElement();
    virtual void TossElement();

protected:
    virtual long Init(_In_ Element* Target, _In_opt_ InvokeHelper* Helper);
    long DoInvoke(_In_ int MethodId, ...);

    const volatile Element* _pe;
    InvokeHelper* _pih;
    IUnknown* _patternProviders[Schema::PatternCount];
    CRITICAL_SECTION _cs;
    bool _fDeleteCS;
    const Element* _peKey;
};

class UILIB_API ElementProviderManager
{
public:
    ElementProviderManager& operator=(_In_ ElementProviderManager const& Other);

    static long WINAPI Add(_In_ ElementProvider* Provider);
    static void WINAPI Close();
    static ElementProvider* WINAPI Find(_In_ Element* Target);
    static long WINAPI Init();
    static void WINAPI Remove(_In_ ElementProvider* Provider);

    /* Defined in InvokeHelper.h, after InvokeManager */
    template <class T>
    static HRESULT WINAPI GetProvider(_In_ Element* Target, _Outptr_result_maybenull_ T** Result);
    template <class T>
    static HRESULT WINAPI GetProvider(_In_ Element* Target, _In_opt_ InvokeHelper* Helper,
                                      _Outptr_result_maybenull_ T** Result);

    static CRITICAL_SECTION g_cs;

private:
    static bool WINAPI FindProviderCallback(_In_ ElementProvider* Provider, _In_opt_ void* Context);

    static UiaArray<ElementProvider*>* g_pArrayPprv;
};

template <class ProviderClass, class PatternInterface, int PatternIndex>
PatternProvider<ProviderClass, PatternInterface, PatternIndex>::~PatternProvider()
{
    if (_pprv._pt)
        _pprv._pt->TossPatternProvider((Schema::Pattern)PatternIndex);
}

template <class ProviderClass, class PatternInterface, int PatternIndex>
long
WINAPI
PatternProvider<ProviderClass, PatternInterface, PatternIndex>::Create(
    _In_ ElementProvider* Provider,
    _Outptr_ IUnknown** Result)
{
    ProviderClass* NewProvider;

    *Result = NULL;

    NewProvider = AccHNew<ProviderClass>();
    if (!NewProvider)
        return E_OUTOFMEMORY;

    NewProvider->Init(Provider);
    *Result = static_cast<PatternInterface*>(NewProvider);
    return S_OK;
}

template <class ProviderClass, class PatternInterface, int PatternIndex>
void
PatternProvider<ProviderClass, PatternInterface, PatternIndex>::Init(
    _In_ ElementProvider* Provider)
{
    _pprv._pt = Provider;
    Provider->AddRef();
}

template <class ProviderClass, class PatternInterface, int PatternIndex>
long
PatternProvider<ProviderClass, PatternInterface, PatternIndex>::DoInvoke(
    _In_ int MethodId,
    ...)
{
    va_list Args;
    long hr;

    if (!_pprv._pt->GetElement())
        return UIA_E_ELEMENTNOTAVAILABLE;

    va_start(Args, MethodId);
    hr = _pprv._pt->DoInvokeArgs(MethodId, GetProxyCreator(), Args);
    va_end(Args);
    return hr;
}

/* Keeps an element's layout deferred for as long as the object lives */
class AutoDefer
{
public:
    AutoDefer(
        _In_ Element* Target)
        : _pe(Target),
          _dwDeferCookie(0)
    {
        _pe->StartDefer(&_dwDeferCookie);
    }

    ~AutoDefer()
    {
        EndDefer();
    }

    void EndDefer()
    {
        if (_dwDeferCookie)
        {
            _pe->EndDefer(_dwDeferCookie);
            _dwDeferCookie = 0;
        }
    }

private:
    Element* _pe;
    unsigned long _dwDeferCookie;
};

inline
bool
WINAPI
ArePropertiesEqual(
    _In_ const PropertyInfo* Property,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)())
{
    return Property == PropertyGetter();
}

} // namespace DirectUI
