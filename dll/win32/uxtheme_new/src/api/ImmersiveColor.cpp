/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Immersive color sets, accent colors and color policy
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "UxImmersive.hpp"

#include <math.h>
#include <stdlib.h>

struct UX_COLOR_NAME
{
    PCWSTR Name;
    ULONG Type;
};

/* How a color type is derived from the start or accent color */
struct UX_COLOR_RULE
{
    UCHAR Flags;
    SHORT Hue;          /* target type when UX_RULE_ALIAS is set */
    SHORT Alpha;
    SHORT Saturation;
    SHORT Luminance;
};

struct UX_COLOR_RANGE_RULE
{
    UCHAR MinHue;
    UCHAR MaxHue;
    ULONG Type;
    UX_COLOR_RULE Rule;
};

#define UX_RULE_RELATIVE_HUE    0x01
#define UX_RULE_RELATIVE_SAT    0x02
#define UX_RULE_RELATIVE_LUM    0x04
#define UX_RULE_FROM_ACCENT     0x08
#define UX_RULE_RANGED          0x20
#define UX_RULE_ALIAS           0x40

#include "ImmersiveColorData.h"

/* Types that resolve through the light/dark theme registry values */
#define UX_TYPE_APP_TEXT            0
#define UX_TYPE_SYSTEM_TEXT         8
#define UX_TYPE_APP_BACKGROUND      210
#define UX_TYPE_SYSTEM_BACKGROUND   215

#define UX_USER_COLOR_SET           100
#define UX_UNKNOWN_COLOR            0xFFFF00FF
#define UX_HLS_MAX                  240
#define UX_HUE_UNDEFINED            160
#define UX_HUE_NEAR_GRAY            241
#define UX_NEAR_GRAY_SPREAD         10

static const UXCOLORPREF g_ClientDefaultPref = { 0xFF9E5A00, 0xFFD77800 };
static const UXCOLORPREF g_ServerDefaultPref = { 0xFF451A09, 0xFFC67500 };

static UXCOLORPREF g_DefaultPref = { 0xFF9E5A00, 0xFFD77800 };

/* Policy state, filled in by RefreshImmersiveColorPolicyState */
static volatile LONG g_fColorPolicy = FALSE;
static volatile LONG g_lStartBackgroundLock = 0;

/* 0 not read yet, 1 high contrast on, 2 off */
static volatile LONG g_lHighContrast = 0;

/* 0 not started, 1 running, 2 done */
static volatile LONG g_lColorDataState = 0;

/* Per process copy of the user's color preference */
static volatile LONG64 g_llUserPref = 0;
static volatile LONG g_fUserPrefValid = FALSE;

static HKEY g_hColorUser = NULL;

static ULONG g_AccentPalette[8];
static ULONG g_LastAccent = 0;

static UXCOLORPREF g_LegacyPref;

static LONG64
PackPref(
    _In_ const UXCOLORPREF* pPref)
{
    return (LONG64)(((ULONG64)pPref->AccentColor << 32) | pPref->StartColor);
}

static void
UnpackPref(
    _In_ LONG64 llValue,
    _Out_ UXCOLORPREF* pPref)
{
    pPref->StartColor = (ULONG)((ULONG64)llValue & 0xFFFFFFFF);
    pPref->AccentColor = (ULONG)((ULONG64)llValue >> 32);
}

static BOOL
IsServerProduct(VOID)
{
    OSVERSIONINFOEXW Info;

    ZeroMemory(&Info, sizeof(Info));
    Info.dwOSVersionInfoSize = sizeof(Info);
    if (!GetVersionExW((OSVERSIONINFOW*)&Info))
        return FALSE;

    return Info.wProductType != VER_NT_WORKSTATION;
}

/* Policy colors are "#RRGGBB" strings */
static HRESULT
ReadPolicyColor(
    _In_ PCWSTR pszValue,
    _Out_ ULONG* pColor)
{
    WCHAR szColor[8];
    DWORD cbColor = sizeof(szColor);
    LSTATUS lStatus;
    ULONG Rgb;

    lStatus = RegGetValueW(HKEY_LOCAL_MACHINE, UX_POLICY_KEY, pszValue, RRF_RT_REG_SZ,
                           NULL, szColor, &cbColor);
    if (lStatus != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(lStatus);

    if (szColor[0] != L'#')
        return E_INVALIDARG;

    Rgb = (ULONG)wcstol(&szColor[1], NULL, 16);
    *pColor = 0xFF000000 | ((Rgb & 0xFF) << 16) | (Rgb & 0xFF00) | ((Rgb >> 16) & 0xFF);
    return S_OK;
}

static HRESULT
ReadPolicyPref(
    _Out_ UXCOLORPREF* pPref)
{
    ULONG Start = 0;
    ULONG Accent = 0;
    HRESULT hr;

    pPref->StartColor = 0;
    pPref->AccentColor = 0;

    hr = ReadPolicyColor(L"PersonalColors_Background", &Start);
    if (SUCCEEDED(hr))
        hr = ReadPolicyColor(L"PersonalColors_Accent", &Accent);

    if (SUCCEEDED(hr))
    {
        pPref->StartColor = Start;
        pPref->AccentColor = Accent;
    }
    return hr;
}

static void
GetDefaultPref(
    _Out_ UXCOLORPREF* pPref)
{
    if (g_fColorPolicy)
        ReadPolicyPref(pPref);
    else
        *pPref = g_DefaultPref;
}

static HKEY
OpenColorUser(
    _In_ REGSAM Access,
    _Out_ HKEY* phOpened)
{
    *phOpened = NULL;
    RegOpenCurrentUser(Access, phOpened);
    return g_hColorUser ? g_hColorUser : *phOpened;
}

static HRESULT
WriteThemeManagerDword(
    _In_ PCWSTR pszValue,
    _In_ DWORD dwData)
{
    HKEY hUser = NULL;
    HKEY hKey = NULL;
    LSTATUS lStatus;

    RegOpenCurrentUser(KEY_READ | KEY_WRITE, &hUser);
    lStatus = RegCreateKeyExW(hUser, L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager",
                              0, NULL, 0, KEY_SET_VALUE, NULL, &hKey, NULL);
    if (lStatus == ERROR_SUCCESS)
    {
        lStatus = RegSetValueExW(hKey, pszValue, 0, REG_DWORD, (const BYTE*)&dwData, sizeof(dwData));
        RegCloseKey(hKey);
    }

    if (hUser)
        RegCloseKey(hUser);
    return HRESULT_FROM_WIN32(lStatus);
}

static void
WritePrefToRegistry(
    _In_ const UXCOLORPREF* pPref)
{
    HKEY hOpened;
    HKEY hUser;
    HKEY hKey = NULL;

    if (g_fColorPolicy)
        return;

    hUser = OpenColorUser(KEY_READ | KEY_WRITE, &hOpened);
    if (RegCreateKeyExW(hUser, UX_ACCENT_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &hKey, NULL) == ERROR_SUCCESS)
    {
        if (RegSetValueExW(hKey, L"StartColorMenu", 0, REG_DWORD,
                           (const BYTE*)&pPref->StartColor, sizeof(pPref->StartColor)) == ERROR_SUCCESS)
        {
            RegSetValueExW(hKey, L"AccentColorMenu", 0, REG_DWORD,
                           (const BYTE*)&pPref->AccentColor, sizeof(pPref->AccentColor));
        }
        RegCloseKey(hKey);
    }

    if (hOpened)
        RegCloseKey(hOpened);
}

static double
LinearChannel(
    _In_ ULONG Value)
{
    double c = (double)Value / 255.0;

    if (c <= 0.03928)
        return c / 12.92;

    return pow((c + 0.055) / 1.055, 2.4);
}

static double
RelativeLuminance(
    _In_ ULONG Color)
{
    return LinearChannel(GetRValue(Color)) * 0.2126 +
           LinearChannel(GetGValue(Color)) * 0.7152 +
           LinearChannel(GetBValue(Color)) * 0.0722;
}

/* Too little contrast against white text counts as an unusable color */
static BOOL
IsLowContrastColor(
    _In_ ULONG Color)
{
    double Lum = RelativeLuminance(Color);
    double White = RelativeLuminance(0xFFFFFFFF);
    double Hi = (Lum > White) ? Lum : White;
    double Lo = (Lum > White) ? White : Lum;

    return (Hi + 0.05) / (Lo + 0.05) < (double)1.45f;
}

static void
ReadUserPrefFromRegistry(
    _Out_ UXCOLORPREF* pPref)
{
    HRESULT hr;
    HKEY hUser = NULL;
    BOOL fAuto = FALSE;

    if (g_fColorPolicy)
    {
        hr = ReadPolicyPref(pPref);
    }
    else
    {
        HKEY hOpened;
        HKEY hColorUser = OpenColorUser(KEY_READ, &hOpened);
        DWORD cbData = sizeof(ULONG);
        LSTATUS lStatus;

        lStatus = RegGetValueW(hColorUser, UX_ACCENT_KEY, L"StartColorMenu", RRF_RT_REG_DWORD,
                               NULL, &pPref->StartColor, &cbData);
        if (lStatus == ERROR_SUCCESS)
        {
            lStatus = RegGetValueW(hColorUser, UX_ACCENT_KEY, L"AccentColorMenu", RRF_RT_REG_DWORD,
                                   NULL, &pPref->AccentColor, &cbData);
        }
        hr = HRESULT_FROM_WIN32(lStatus);

        if (hOpened)
            RegCloseKey(hOpened);
    }

    if (FAILED(hr))
    {
        HKEY hOpened;
        HKEY hColorUser = OpenColorUser(KEY_READ, &hOpened);
        DWORD dwSet = 0;
        DWORD cbData = sizeof(dwSet);

        /* A Windows 8 color set number is carried over into the newer values */
        if (RegGetValueW(hColorUser, UX_ACCENT_KEY, L"ColorSet_Version3", RRF_RT_REG_DWORD,
                         NULL, &dwSet, &cbData) == ERROR_SUCCESS &&
            dwSet < UX_COLOR_PRESET_COUNT)
        {
            *pPref = g_UxColorPresets[dwSet];
            WritePrefToRegistry(pPref);
        }
        else
        {
            GetDefaultPref(pPref);
        }

        if (hOpened)
            RegCloseKey(hOpened);
    }

    RegOpenCurrentUser(KEY_READ, &hUser);
    if (SUCCEEDED(UxRegGetBool(hUser, L"Control Panel\\Desktop", L"AutoColorization", &fAuto)) && fAuto)
    {
        BOOL fBadStart = IsLowContrastColor(pPref->StartColor);
        BOOL fBadAccent = IsLowContrastColor(pPref->AccentColor);
        UXCOLORPREF Fallback;

        if (fBadStart)
            WriteThemeManagerDword(L"InvalidStartColor", pPref->StartColor);
        if (fBadAccent)
            WriteThemeManagerDword(L"InvalidAccentColor", pPref->AccentColor);

        if (fBadStart || fBadAccent)
        {
            GetDefaultPref(&Fallback);
            if (fBadAccent)
                pPref->AccentColor = Fallback.AccentColor;
            if (fBadStart)
                pPref->StartColor = Fallback.StartColor;
        }
    }

    if (hUser)
        RegCloseKey(hUser);
}

static void
StoreUserPref(
    _In_ const UXCOLORPREF* pPref)
{
    LONG64 llNew = PackPref(pPref);
    LONG64 llOld;

    do
    {
        llOld = g_llUserPref;
    } while (InterlockedCompareExchange64(&g_llUserPref, llNew, llOld) != llOld);

    InterlockedExchange(&g_fUserPrefValid, TRUE);
}

static void
LoadUserPref(
    _Out_ UXCOLORPREF* pPref)
{
    if (!g_fUserPrefValid)
    {
        ReadUserPrefFromRegistry(pPref);
        StoreUserPref(pPref);
        return;
    }

    UnpackPref(InterlockedCompareExchange64(&g_llUserPref, 0, 0), pPref);
}

/* One time setup of the default colors and the policy state */
static void
EnsureColorData(VOID)
{
    UXCOLORPREF Pref;
    DWORD cbData;

    if (InterlockedCompareExchange(&g_lColorDataState, 1, 0) != 0)
        return;

    Pref = IsServerProduct() ? g_ServerDefaultPref : g_ClientDefaultPref;

    cbData = sizeof(ULONG);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, UX_ACCENT_KEY, L"DefaultStartColor", RRF_RT_REG_DWORD,
                     NULL, &Pref.StartColor, &cbData) == ERROR_SUCCESS)
    {
        RegGetValueW(HKEY_LOCAL_MACHINE, UX_ACCENT_KEY, L"DefaultAccentColor", RRF_RT_REG_DWORD,
                     NULL, &Pref.AccentColor, &cbData);
    }
    g_DefaultPref = Pref;

    RefreshImmersiveColorPolicyState();
    InterlockedExchange(&g_lColorDataState, 2);
}

/* The user's current preference, after policy and the override key */
static void
GetCurrentPref(
    _Out_ UXCOLORPREF* pPref)
{
    EnsureColorData();

    if (g_fColorPolicy)
    {
        ReadPolicyPref(pPref);
        return;
    }

    if (g_lStartBackgroundLock)
    {
        *pPref = g_DefaultPref;
        return;
    }

    if (g_hColorUser)
    {
        ReadUserPrefFromRegistry(pPref);
        return;
    }

    LoadUserPref(pPref);
}

static void
ReloadUserPref(VOID)
{
    UXCOLORPREF Pref;

    if (g_fColorPolicy || g_lStartBackgroundLock || g_hColorUser)
        return;

    ReadUserPrefFromRegistry(&Pref);
    StoreUserPref(&Pref);
}

static ULONG
GetAccentPaletteColor(
    _In_ ULONG Index)
{
    UXCOLORPREF Pref;

    GetCurrentPref(&Pref);
    if (Pref.AccentColor != g_LastAccent)
    {
        DWORD cbPalette = sizeof(g_AccentPalette);
        LSTATUS lStatus;

        g_LastAccent = Pref.AccentColor;
        lStatus = RegGetValueW(HKEY_CURRENT_USER, UX_ACCENT_KEY, L"AccentPalette", RRF_RT_REG_BINARY,
                               NULL, g_AccentPalette, &cbPalette);
        if (lStatus != ERROR_SUCCESS || cbPalette != sizeof(g_AccentPalette))
            memcpy(g_AccentPalette, g_UxDefaultAccentPalette, sizeof(g_AccentPalette));
    }

    return g_AccentPalette[Index] | 0xFF000000;
}

struct UX_HLS
{
    USHORT Hue;
    USHORT Luminance;
    USHORT Saturation;
};

static void
ColorToHls(
    _In_ ULONG Color,
    _Out_ UX_HLS* pHls)
{
    int r = GetRValue(Color);
    int g = GetGValue(Color);
    int b = GetBValue(Color);
    int hi = max(max(r, g), b);
    int lo = min(min(r, g), b);
    int sum = hi + lo;
    int spread = hi - lo;
    int hue;

    pHls->Luminance = (USHORT)((sum * UX_HLS_MAX + 255) / 510);

    if (spread == 0)
    {
        pHls->Saturation = 0;
        pHls->Hue = UX_HUE_UNDEFINED;
        return;
    }

    if (pHls->Luminance <= UX_HLS_MAX / 2)
        pHls->Saturation = (USHORT)((spread * UX_HLS_MAX + sum / 2) / sum);
    else
        pHls->Saturation = (USHORT)((spread * UX_HLS_MAX + (510 - sum) / 2) / (510 - sum));

    /* Distance of each channel from the top, in sixths of the hue circle */
    int dr = (spread / 2 + (hi - r) * (UX_HLS_MAX / 6)) / spread;
    int dg = (spread / 2 + (hi - g) * (UX_HLS_MAX / 6)) / spread;
    int db = (spread / 2 + (hi - b) * (UX_HLS_MAX / 6)) / spread;

    if (r == hi)
        hue = db - dg;
    else if (g == hi)
        hue = dr - db + UX_HLS_MAX / 3;
    else
        hue = dg - dr + 2 * UX_HLS_MAX / 3;

    if (hue < 0)
        hue += UX_HLS_MAX;
    if (hue > UX_HLS_MAX)
        hue -= UX_HLS_MAX;

    pHls->Hue = (USHORT)hue;
}

static USHORT
HueToChannel(
    _In_ USHORT Low,
    _In_ USHORT High,
    _In_ USHORT Hue)
{
    int Span = (int)High - (int)Low;

    if (Hue > UX_HLS_MAX)
        Hue = (USHORT)(Hue - UX_HLS_MAX);

    if (Hue < UX_HLS_MAX / 6)
        return (USHORT)(Low + (Hue * Span + UX_HLS_MAX / 12) / (UX_HLS_MAX / 6));
    if (Hue < UX_HLS_MAX / 2)
        return High;
    if (Hue < 2 * UX_HLS_MAX / 3)
        return (USHORT)(Low + ((2 * UX_HLS_MAX / 3 - Hue) * Span + UX_HLS_MAX / 12) / (UX_HLS_MAX / 6));
    return Low;
}

static BYTE
ScaleChannel(
    _In_ USHORT Value)
{
    return (BYTE)((USHORT)(Value * 255 + UX_HLS_MAX / 2) / UX_HLS_MAX);
}

static ULONG
HlsToColor(
    _In_ USHORT Hue,
    _In_ USHORT Luminance,
    _In_ USHORT Saturation)
{
    USHORT High;
    USHORT Low;

    if (Saturation == 0)
    {
        BYTE Gray = (BYTE)(Luminance * 255 / UX_HLS_MAX);

        return RGB(Gray, Gray, Gray);
    }

    if (Luminance <= UX_HLS_MAX / 2)
        High = (USHORT)((Luminance * (Saturation + UX_HLS_MAX) + UX_HLS_MAX / 2) / UX_HLS_MAX);
    else
        High = (USHORT)(Luminance + Saturation - (Luminance * Saturation + UX_HLS_MAX / 2) / UX_HLS_MAX);
    Low = (USHORT)(2 * Luminance - High);

    return RGB(ScaleChannel(HueToChannel(Low, High, (USHORT)(Hue + UX_HLS_MAX / 3))),
               ScaleChannel(HueToChannel(Low, High, Hue)),
               ScaleChannel(HueToChannel(Low, High, (USHORT)(Hue - UX_HLS_MAX / 3))));
}

static BOOL
IsNearGray(
    _In_ ULONG Color)
{
    int r = GetRValue(Color);
    int g = GetGValue(Color);
    int b = GetBValue(Color);

    return max(max(r, g), b) - min(min(r, g), b) <= UX_NEAR_GRAY_SPREAD;
}

static SHORT
ClampHls(
    _In_ int Value)
{
    SHORT s = (SHORT)Value;

    if (s > UX_HLS_MAX)
        return UX_HLS_MAX;
    if (s < 0)
        return 0;
    return s;
}

static ULONG
ResolveRuleColor(
    _In_ const UXCOLORPREF* pPref,
    _In_ ULONG Type)
{
    UX_COLOR_RULE Rule = g_UxColorRules[Type];
    ULONG Source = (Rule.Flags & UX_RULE_FROM_ACCENT) ? pPref->AccentColor : pPref->StartColor;
    UX_HLS Hls;
    BOOL fGray;
    SHORT Hue;
    SHORT Sat;
    SHORT Lum;

    ColorToHls(Source, &Hls);
    fGray = IsNearGray(Source);

    if (Rule.Flags & UX_RULE_RANGED)
    {
        USHORT Probe = fGray ? UX_HUE_NEAR_GRAY : Hls.Hue;
        ULONG NewSource;

        for (SIZE_T i = 0; i < ARRAYSIZE(g_UxColorRangeRules); i++)
        {
            const UX_COLOR_RANGE_RULE* pRange = &g_UxColorRangeRules[i];

            if (pRange->Type > Type)
                break;
            if (pRange->Type == Type && pRange->MinHue <= Probe && Probe <= pRange->MaxHue)
            {
                Rule = pRange->Rule;
                break;
            }
        }

        NewSource = (Rule.Flags & UX_RULE_FROM_ACCENT) ? pPref->AccentColor : pPref->StartColor;
        if (NewSource != Source)
        {
            Source = NewSource;
            ColorToHls(Source, &Hls);
            fGray = IsNearGray(Source);
        }
    }

    Hue = Rule.Hue;
    if (Rule.Flags & UX_RULE_RELATIVE_HUE)
        Hue = (SHORT)(Hue + Hls.Hue);

    /* A gray source has no hue worth keeping, so its saturation stays as is */
    Sat = (SHORT)Hls.Saturation;
    if (!fGray || !(Rule.Flags & UX_RULE_RELATIVE_HUE))
    {
        if (Rule.Flags & UX_RULE_RELATIVE_SAT)
            Sat = (SHORT)(Rule.Saturation + Hls.Saturation);
        else
            Sat = Rule.Saturation;
    }

    if (Rule.Flags & UX_RULE_RELATIVE_LUM)
        Lum = (SHORT)(Rule.Luminance + Hls.Luminance);
    else
        Lum = Rule.Luminance;

    if (Hue < 0)
        Hue = 0;

    return ((ULONG)(LONG)Rule.Alpha << 24) |
           HlsToColor((USHORT)Hue, (USHORT)ClampHls(Lum), (USHORT)ClampHls(Sat));
}

static ULONG
ColorFromPreference(
    _In_ const UXCOLORPREF* pPref,
    _In_ ULONG Type,
    _In_ BOOL fIgnoreHighContrast,
    _In_ ULONG CacheMode);

/* Light or dark variant of the application or system colors */
static ULONG
ThemeVariantColor(
    _In_ BOOL fApps,
    _In_ BOOL fText)
{
    HKEY hOpened;
    HKEY hUser = OpenColorUser(KEY_READ, &hOpened);
    DWORD dwLight = fApps;
    DWORD cbData = sizeof(dwLight);
    UXCOLORPREF Pref;
    ULONG Type;

    RegGetValueW(hUser, UX_PERSONALIZE_KEY, fApps ? L"AppsUseLightTheme" : L"SystemUsesLightTheme",
                 RRF_RT_REG_DWORD, NULL, &dwLight, &cbData);
    if (hOpened)
        RegCloseKey(hOpened);

    if (fApps)
        Type = fText ? (dwLight ? 213 : 214) : (dwLight ? 211 : 212);
    else
        Type = fText ? (dwLight ? 218 : 219) : (dwLight ? 216 : 217);

    GetCurrentPref(&Pref);
    return ColorFromPreference(&Pref, Type, FALSE, UX_HC_REFRESH);
}

static ULONG
ColorFromPreference(
    _In_ const UXCOLORPREF* pPref,
    _In_ ULONG Type,
    _In_ BOOL fIgnoreHighContrast,
    _In_ ULONG CacheMode)
{
    if (!fIgnoreHighContrast &&
        GetIsImmersiveColorUsingHighContrast(CacheMode) &&
        Type <= UX_IMMERSIVE_LAST_TYPE)
    {
        UCHAR SysColor = g_UxHighContrastColors[Type];

        if (SysColor == UX_HC_NO_SYSCOLOR)
            return 0;
        return GetSysColor(SysColor) | 0xFF000000;
    }

    /* Follow aliases among the derived types, at most ten steps */
    for (int Steps = 0; Steps < 10 && Type < UX_IMMERSIVE_RULE_COUNT; Steps++)
    {
        if (!(g_UxColorRules[Type].Flags & UX_RULE_ALIAS))
            break;

        Type = (USHORT)g_UxColorRules[Type].Hue;
        if (Type >= UX_IMMERSIVE_LAST_TYPE)
        {
            Type = UX_IMMERSIVE_LAST_TYPE;
            break;
        }
    }

    if (Type >= 1 && Type <= 7)
        return GetAccentPaletteColor(Type - 1);

    switch (Type)
    {
        case UX_TYPE_APP_TEXT:
            return ThemeVariantColor(TRUE, TRUE);
        case UX_TYPE_APP_BACKGROUND:
            return ThemeVariantColor(TRUE, FALSE);
        case UX_TYPE_SYSTEM_TEXT:
            return ThemeVariantColor(FALSE, TRUE);
        case UX_TYPE_SYSTEM_BACKGROUND:
            return ThemeVariantColor(FALSE, FALSE);
    }

    if (Type < UX_IMMERSIVE_RULE_COUNT)
        return ResolveRuleColor(pPref, Type);

    if (Type <= UX_IMMERSIVE_LAST_TYPE)
        return g_UxFixedColors[Type - UX_IMMERSIVE_RULE_COUNT];

    return UX_UNKNOWN_COLOR;
}

extern "C" {

BOOL
WINAPI
GetIsImmersiveColorUsingHighContrast(
    _In_ ULONG CacheMode)
{
    if (g_lHighContrast == 0 || CacheMode == UX_HC_REFRESH)
    {
        HIGHCONTRASTW Info;

        ZeroMemory(&Info, sizeof(Info));
        Info.cbSize = sizeof(Info);
        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Info), &Info, 0))
            InterlockedExchange(&g_lHighContrast, (Info.dwFlags & HCF_HIGHCONTRASTON) ? 1 : 2);
    }

    return g_lHighContrast == 1;
}

void
WINAPI
RefreshImmersiveColorPolicyState(VOID)
{
    WCHAR szPolicy[8];
    DWORD cbData = sizeof(szPolicy);
    DWORD dwLock = 0;
    LSTATUS lStatus;

    lStatus = RegGetValueW(HKEY_LOCAL_MACHINE, UX_POLICY_KEY, L"PersonalColors_Background",
                           RRF_RT_REG_SZ, NULL, szPolicy, &cbData);
    InterlockedExchange(&g_fColorPolicy, lStatus == ERROR_SUCCESS);

    cbData = sizeof(dwLock);
    lStatus = RegGetValueW(HKEY_LOCAL_MACHINE, UX_POLICY_KEY, L"NoChangingStartMenuBackground",
                           RRF_RT_REG_DWORD, NULL, &dwLock, &cbData);
    if (lStatus == ERROR_SUCCESS)
        InterlockedExchange(&g_lStartBackgroundLock, (LONG)dwLock);

    GetIsImmersiveColorUsingHighContrast(UX_HC_REFRESH);
    UxRefreshSystemAppMode();
    UxFlushDarkDialogBrushes();

    if (IsDarkModeAllowedForApp())
        FlushMenuThemes();

    /* Another process changed the colors; read them again on next use */
    InterlockedExchange(&g_fUserPrefValid, FALSE);
}

HRESULT
WINAPI
GetGroupPolicyColors(
    _Out_ ULONG* pStartColor,
    _Out_ ULONG* pAccentColor)
{
    UXCOLORPREF Pref;
    HRESULT hr = ReadPolicyPref(&Pref);

    *pStartColor = Pref.StartColor;
    *pAccentColor = Pref.AccentColor;
    return hr;
}

HRESULT
WINAPI
GetDefaultColorPreference(
    _Out_ UXCOLORPREF* pPref)
{
    GetDefaultPref(pPref);
    return S_OK;
}

ULONG
WINAPI
GetColorPreferencePresetCount(VOID)
{
    return UX_COLOR_PRESET_COUNT;
}

HRESULT
WINAPI
GetColorPreferencePreset(
    _Out_ UXCOLORPREF* pPref,
    _In_ ULONG Index)
{
    if (Index < UX_COLOR_PRESET_COUNT)
        *pPref = g_UxColorPresets[Index];
    else
        GetDefaultPref(pPref);
    return S_OK;
}

ULONG
WINAPI
GetImmersiveDefaultColorSet(VOID)
{
    return UX_USER_COLOR_SET;
}

HRESULT
WINAPI
GetUserColorPreference(
    _Out_ UXCOLORPREF* pPref,
    _In_ BOOL fForceReload)
{
    EnsureColorData();

    if (fForceReload)
        ReloadUserPref();

    GetCurrentPref(pPref);
    return S_OK;
}

ULONG
WINAPI
GetImmersiveUserColorSetPreference(
    _In_ BOOL fForceReload,
    _In_ BOOL fSkipCheckOnFail)
{
    UNREFERENCED_PARAMETER(fSkipCheckOnFail);

    EnsureColorData();

    if (fForceReload)
        ReloadUserPref();

    return UX_USER_COLOR_SET;
}

ULONG
WINAPI
GetColorFromPreference(
    _In_ const UXCOLORPREF* pPref,
    _In_ ULONG Type,
    _In_ BOOL fIgnoreHighContrast,
    _In_ ULONG CacheMode)
{
    return ColorFromPreference(pPref, Type, fIgnoreHighContrast, CacheMode);
}

ULONG
WINAPI
GetImmersiveColorFromColorSetEx(
    _In_ ULONG ColorSet,
    _In_ ULONG Type,
    _In_ BOOL fIgnoreHighContrast,
    _In_ ULONG CacheMode)
{
    UXCOLORPREF Pref;

    if (ColorSet < UX_COLOR_PRESET_COUNT)
        Pref = g_UxColorPresets[ColorSet];
    else
        GetCurrentPref(&Pref);

    return ColorFromPreference(&Pref, Type, fIgnoreHighContrast, CacheMode);
}

/* Names are passed with their "Immersive" prefix, which is not compared */
ULONG
WINAPI
GetImmersiveColorTypeFromName(
    _In_ PCWSTR pszName)
{
    PCWSTR pszKey;
    int lo = 0;
    int hi = UX_IMMERSIVE_COLOR_COUNT - 1;

    if (wcslen(pszName) <= 9)
        return (ULONG)-1;

    pszKey = pszName + 9;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        int cmp = _wcsicmp(pszKey, g_UxColorNames[mid].Name);

        if (cmp == 0)
            return g_UxColorNames[mid].Type;
        if (cmp < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }

    return (ULONG)-1;
}

/* The first field of each entry is the name, so callers read a PCWSTR from it */
PCWSTR*
WINAPI
GetImmersiveColorNamedTypeByIndex(
    _In_ ULONG Index)
{
    if (Index >= UX_IMMERSIVE_COLOR_COUNT)
        return NULL;

    return (PCWSTR*)&g_UxColorNames[Index].Name;
}

void
WINAPI
OverrideColorCurrentUser(
    _In_opt_ HKEY hUser)
{
    g_hColorUser = hUser;
}

UXCOLORPREF*
WINAPI
InitializeImmersiveColorSetSharedMemory(VOID)
{
    EnsureColorData();
    LoadUserPref(&g_LegacyPref);
    return &g_LegacyPref;
}

/* The writers need the cross session color mapping, which is not created here */
HRESULT
WINAPI
SetUserColorPreference(
    _In_ const UXCOLORPREF* pPref,
    _In_ BOOL fForceCommit)
{
    UNREFERENCED_PARAMETER(pPref);
    UNREFERENCED_PARAMETER(fForceCommit);
    UXGAP("color preference writes");
    return E_FAIL;
}

HRESULT
WINAPI
SetImmersiveUserColorSetPreferenceEx(
    _In_ ULONG ColorSet,
    _In_ BOOL fForceCommit)
{
    UNREFERENCED_PARAMETER(ColorSet);
    UNREFERENCED_PARAMETER(fForceCommit);
    UXGAP("color preference writes");
    return E_FAIL;
}

HRESULT
WINAPI
SetImmersiveColorSetInSharedMemory(
    _In_ ULONG ColorSet)
{
    UNREFERENCED_PARAMETER(ColorSet);
    UXGAP("color preference writes");
    return E_FAIL;
}

HRESULT
WINAPI
SetImmersiveColorPreferenceInSharedMemory(
    _In_ const UXCOLORPREF* pPref)
{
    UNREFERENCED_PARAMETER(pPref);
    UXGAP("color preference writes");
    return E_FAIL;
}

HRESULT
WINAPI
SetImmersiveColorSetSharedMemoryACLforUser(
    _In_ PCWSTR pszUserSid)
{
    UNREFERENCED_PARAMETER(pszUserSid);
    return E_INVALIDARG;
}

PVOID
WINAPI
GetImmersiveColorXamlInfoByIndex(
    _In_ ULONG Index)
{
    UNREFERENCED_PARAMETER(Index);
    return NULL;
}

/* Custom accents and expressions are not supported on Windows either */
HRESULT
WINAPI
GetCustomColorSet(
    _In_ ULONG ColorSet,
    _Out_writes_bytes_(840) PVOID pColors)
{
    UNREFERENCED_PARAMETER(ColorSet);
    ZeroMemory(pColors, 840);
    return E_NOTIMPL;
}

HRESULT
WINAPI
GetCustomAccentPath(
    _In_ ULONG ColorSet,
    _Out_writes_(cchPath) PWSTR pszPath,
    _In_ ULONG cchPath)
{
    UNREFERENCED_PARAMETER(ColorSet);
    if (cchPath)
        pszPath[0] = L'\0';
    return E_NOTIMPL;
}

BOOL
WINAPI
GetIsImmersiveExpression(
    _In_ ULONG ColorSet)
{
    UNREFERENCED_PARAMETER(ColorSet);
    return FALSE;
}

HRESULT
WINAPI
GetCurrentExpressionId(
    _Out_writes_(cchId) PWSTR pszId,
    _In_ ULONG cchId)
{
    if (cchId)
        pszId[0] = L'\0';
    return E_NOTIMPL;
}

HRESULT
WINAPI
GetCustomAccentTopRatio(
    _Out_ ULONG* pRatio)
{
    *pRatio = 0;
    return E_NOTIMPL;
}

HRESULT
WINAPI
GetCustomAccentLoadStatus(
    _In_ ULONG ColorSet,
    _Out_ ULONG* pStatus)
{
    UNREFERENCED_PARAMETER(ColorSet);
    *pStatus = 0;
    return E_NOTIMPL;
}

}
