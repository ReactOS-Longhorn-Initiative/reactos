/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Rich text element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

#include <dwrite.h>

namespace DirectUI
{

enum StringRunStyles : int;

struct UILIB_API RichText : public Element
{
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* s_pClassInfo;

    static PropertyInfo* WINAPI BaselineProp();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static PropertyInfo* WINAPI LineSpacingProp();
    static PropertyInfo* WINAPI OverhangOffsetProp();
    virtual HRESULT SetMaxLineCount(_In_ UINT MaxLineCount);
    static PropertyInfo* WINAPI TypographyProp();
    static PropertyInfo* WINAPI AliasedRenderingProp();
    static PropertyInfo* WINAPI ColorFontPaletteIndexProp();
    static PropertyInfo* WINAPI ConstrainLayoutProp();
    static PropertyInfo* WINAPI DisableAccTextExtendProp();
    static PropertyInfo* WINAPI FontColorRunsProp();
    static PropertyInfo* WINAPI FontSizeRunsProp();
    static PropertyInfo* WINAPI FontWeightRunsProp();
    virtual HRESULT GetColorFontPaletteIndex();
    virtual HRESULT GetConstrainLayout();
    static PropertyInfo* WINAPI LocaleProp();
    static PropertyInfo* WINAPI MapRunsToClustersProp();
    virtual void OnEvent(_In_ Event* EventData);
    virtual void Paint(_In_ HDC DeviceContext, _In_ const RECT* Bounds,
                       _In_opt_ const RECT* Invalid, _Out_opt_ RECT* SkipBorder,
                       _Out_opt_ RECT* SkipContent);
    static PropertyInfo* WINAPI TypographyRunsProp();
    static PropertyInfo* WINAPI VerticalScriptProp();
    HRESULT _EnsureLeadDrawOffsetIsSet();
    HRESULT _FlushDWrite();
    HRESULT _PrepareTextRender();
    HRESULT _SetAcceleratorAccentIfAppropriate();
    HRESULT _SetTypographyInternal();
    HRESULT SetConstrainLayout(_In_ int ConstrainLayout);
    HRESULT GetShortcutChar();
    HRESULT SetAliasedRendering(_In_ bool Aliased);
    HRESULT SetBaseline(_In_ int Baseline);
    HRESULT SetColorFontPaletteIndex(_In_ int PaletteIndex);
    HRESULT SetDisableAccTextExtend(_In_ bool DisableExtend);
    HRESULT SetFontColorRuns(_In_z_ LPCWSTR Runs);
    HRESULT SetFontSizeRuns(_In_z_ LPCWSTR Runs);
    HRESULT SetFontWeightRuns(_In_z_ LPCWSTR Runs);
    HRESULT SetLineSpacing(_In_ int LineSpacing);
    HRESULT SetLocale(_In_z_ LPCWSTR Locale);
    HRESULT SetMapRunsToClusters(_In_ bool MapRuns);
    HRESULT SetOverhangOffset(_In_ int Offset);
    HRESULT SetTypography(_In_z_ LPCWSTR Typography);
    HRESULT SetTypographyRuns(_In_z_ LPCWSTR Runs);
    HRESULT SetVerticalScript(_In_ bool VerticalScript);
    RichText();
    static HRESULT WINAPI Register();
    virtual HRESULT CreateCache(_In_ UINT CacheSize, _Outptr_ struct IDUIRichTextCache** Cache);
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual HRESULT GetFactory();
    virtual HRESULT GetFontColorRuns(_Outptr_ Value** ValueOut);
    virtual HRESULT GetForegroundColorRef(_Out_ DWORD* ColorRef);
    virtual HRESULT GetLineCount();
    virtual HRESULT GetTrimmedLineCount();
    virtual HRESULT GetVerticalScript();
    /* Non-virtual in the original export, unlike most RichText methods */
    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    virtual void OnHosted(_In_ Element* NewHost);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);
    virtual HRESULT SetCache(_In_ ULONG CacheId, _In_opt_ struct IDUIRichTextCache* Cache);
    virtual HRESULT SetDWriteFontCollection(_In_opt_ IDWriteFontCollection* FontCollection);
    virtual HRESULT SetDWriteTextLayout(_In_opt_ IDWriteTextLayout* TextLayout);
    virtual HRESULT StopUsingCache();
    virtual HRESULT _AdjustRangeForPathJoinCharacters(_Inout_ DWRITE_TEXT_RANGE* Range);
    virtual HRESULT _ApplyDrawTextFlags();
    virtual HRESULT _ApplyIntratextFormatting();
    virtual HRESULT _BuildRenderStringForDWrite(_In_z_ LPCWSTR Text, _In_ USHORT Shortcut,
                                                _In_ bool HidePrefix);
    virtual HRESULT _CreateDWriteLayout(_In_ const RECT* Bounds, _In_ Value* Content);
    virtual HRESULT _EnsureTextFormat();
    virtual HRESULT _GetDWFontSize(_In_ float PointSize, _In_ bool ApplyScale);
    virtual HRESULT _GetDWFontWeight();
    virtual HRESULT _GetDWMetrics(_Out_ DWRITE_TEXT_METRICS* Metrics);
    virtual HRESULT _GetDWOverhangMetrics(_Out_ DWRITE_OVERHANG_METRICS* Metrics);
    virtual HRESULT _GetDefaultOverhang();
    virtual HRESULT _GetMinSizeWidth();
    virtual HRESULT _GetScaledOverhangOffset();
    virtual HRESULT _InitDWrite();
    virtual HRESULT _PaintStringContentDWrite(_In_ HDC DeviceContext, _In_ const RECT* Bounds,
                                              _In_opt_ const RECT* Invalid, _In_ Value* Content);
    virtual HRESULT _SetFontColorRun(_In_z_ LPCWSTR Run, _In_ DWRITE_TEXT_RANGE Range);
    virtual HRESULT _SetFontSizeRun(_In_z_ LPCWSTR Run, _In_ DWRITE_TEXT_RANGE Range);
    virtual HRESULT _SetFontSizeRunsInternal();
    virtual HRESULT _SetFontWeightRun(_In_z_ LPCWSTR Run, _In_ DWRITE_TEXT_RANGE Range);
    virtual HRESULT _SetFontWeightRunsInternal();
    virtual HRESULT _SetLineSpacingInternal();
    virtual HRESULT _SetRangedStringRunsWithValue(_In_z_ LPCWSTR Runs,
                                                  _In_ enum StringRunStyles Style);
    virtual HRESULT _SetStrikethrough();
    virtual HRESULT _SetTypographyRun(_In_z_ LPCWSTR Run, _In_ DWRITE_TEXT_RANGE Range);
    virtual HRESULT _SetTypographyRunsInternal();
    virtual HRESULT _SetUnderline();
    virtual HRESULT _UpdateRangeForClusterMetrics(_Inout_ DWRITE_TEXT_RANGE* Range);
};

} // namespace DirectUI
