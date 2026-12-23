/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Small flat exports: color lookup, layout helper and unload hook
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUser.h"

/* Color codes: system colors, then standard colors, then immersive color types */
static const int s_SysColorBase = 10000;
static const int s_SysColorCount = 10000;
static const int s_ImmersiveBase = 20000;

/* Code s_ImmersiveBase itself names this fixed color */
static const DWORD s_ImmersiveBaseColor = 0xFF00FF7C;

/* uxtheme exports the immersive color calls by ordinal only */
static const WORD s_ImmersiveColorFromSetOrdinal = 95;
static const WORD s_UserColorSetPreferenceOrdinal = 98;

typedef DWORD (WINAPI* ROSUI_IMMERSIVE_COLOR_FROM_SET)(DWORD, DWORD, BOOL, DWORD);
typedef DWORD (WINAPI* ROSUI_USER_COLOR_SET_PREFERENCE)(BOOL, BOOL);

/* Present for compatibility; there are no unload checks to skip */
EXTERN_C
UILIB_API
VOID
WINAPI
SkipDLLUnloadInitChecks(VOID)
{
}

/* Maps a color code from markup to an opaque ARGB value */
EXTERN_C
UILIB_API
DWORD
WINAPI
ARGBColorFromEnumI(
    _In_ int ColorCode)
{
    static ROSUI_IMMERSIVE_COLOR_FROM_SET s_ColorFromSet;
    static ROSUI_USER_COLOR_SET_PREFERENCE s_UserColorSet;
    HMODULE Theme;

    if (ColorCode >= s_SysColorBase && ColorCode < s_SysColorBase + s_SysColorCount)
        return GetSysColor(ColorCode - s_SysColorBase) | 0xFF000000;

    if (ColorCode < s_ImmersiveBase)
        return GetStdColorI((UINT)ColorCode) | 0xFF000000;

    if (ColorCode == s_ImmersiveBase)
        return s_ImmersiveBaseColor;

    if (!s_ColorFromSet || !s_UserColorSet)
    {
        Theme = GetModuleHandleW(L"uxtheme.dll");
        if (!Theme)
            return 0;

        s_ColorFromSet = (ROSUI_IMMERSIVE_COLOR_FROM_SET)GetProcAddress(
            Theme, MAKEINTRESOURCEA(s_ImmersiveColorFromSetOrdinal));
        s_UserColorSet = (ROSUI_USER_COLOR_SET_PREFERENCE)GetProcAddress(
            Theme, MAKEINTRESOURCEA(s_UserColorSetPreferenceOrdinal));
        if (!s_ColorFromSet || !s_UserColorSet)
            return 0;
    }

    return s_ColorFromSet(s_UserColorSet(FALSE, TRUE),
                          (DWORD)(ColorCode - s_ImmersiveBase - 1),
                          FALSE,
                          0);
}

namespace DirectUI
{

/* Builds a layout from its creator and parameters and makes it Target's layout */
UILIB_API
long
_CreateAndSetLayout(
    _In_ Element* Target,
    _In_ long (*LayoutCreator)(int ParamCount, int* Params, Value** Result),
    _In_ int ParamCount,
    _In_reads_opt_(ParamCount) int* Params)
{
    Value* NewLayout = NULL;
    long hr;

    hr = LayoutCreator(ParamCount, Params, &NewLayout);
    if (FAILED(hr))
        return hr;

    return Target->SetValue(Element::LayoutProp, ROSUI_PROPERTY_VALUE_LOCAL, NewLayout);
}

} // namespace DirectUI
