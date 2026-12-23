/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Win32 dark mode exports
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "UxImmersive.hpp"

#include <dwmapi.h>

/* Values a process hands to SetPreferredAppMode */
enum UX_APP_MODE
{
    UxAppModeDefault = 0,
    UxAppModeAllowDark = 1,
    UxAppModeForceDark = 2,
    UxAppModeForceLight = 3
};

static volatile LONG g_lAppMode = UxAppModeDefault;

/* Light until the theme hooks read the user setting */
static volatile LONG g_fAppsUseLightTheme = TRUE;

static volatile LONG g_cTextScalingRefs = 0;

HRESULT
UxRegGetBool(
    _In_opt_ HKEY hRoot,
    _In_ PCWSTR pszSubKey,
    _In_ PCWSTR pszValue,
    _Out_ BOOL* pfValue)
{
    union
    {
        DWORD dw;
        WCHAR sz[2];
    } Data;
    DWORD dwType = 0;
    DWORD cbData = sizeof(Data);
    LSTATUS lStatus;

    lStatus = RegGetValueW(hRoot, pszSubKey, pszValue,
                           RRF_RT_REG_DWORD | RRF_RT_REG_SZ | RRF_NOEXPAND,
                           &dwType, &Data, &cbData);
    if (lStatus == ERROR_MORE_DATA)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    if (lStatus != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(lStatus);

    if (dwType == REG_DWORD)
    {
        if (Data.dw > 1)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        *pfValue = (Data.dw == 1);
        return S_OK;
    }

    /* A string has to be exactly "0" or "1" */
    if (cbData != sizeof(Data) || (Data.sz[0] != L'0' && Data.sz[0] != L'1'))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    *pfValue = (Data.sz[0] == L'1');
    return S_OK;
}

static BOOL
IsPersonalEdition(VOID)
{
    OSVERSIONINFOEXW Info;

    ZeroMemory(&Info, sizeof(Info));
    Info.dwOSVersionInfoSize = sizeof(Info);
    if (!GetVersionExW((OSVERSIONINFOW*)&Info))
        return FALSE;

    return Info.dwPlatformId == VER_PLATFORM_WIN32_NT &&
           (Info.wSuiteMask & VER_SUITE_PERSONAL) != 0;
}

static BOOL
ReadAppsUseLightTheme(VOID)
{
    HKEY hUser = NULL;
    BOOL fLight = FALSE;

    RegOpenCurrentUser(KEY_READ, &hUser);
    if (FAILED(UxRegGetBool(hUser, UX_PERSONALIZE_KEY, L"AppsUseLightTheme", &fLight)) &&
        FAILED(UxRegGetBool(HKEY_LOCAL_MACHINE, UX_THEMES_KEY, L"UWPAppsUseLightTheme", &fLight)))
    {
        fLight = TRUE;
    }

    if (hUser)
        RegCloseKey(hUser);
    return fLight;
}

void
UxRefreshSystemAppMode(VOID)
{
    InterlockedExchange(&g_fAppsUseLightTheme, ReadAppsUseLightTheme() ? TRUE : FALSE);
}

/* Swaps the atom named by pszValue into a window property; NULL removes it */
static BOOL
SetAtomProp(
    _In_opt_ HWND hwnd,
    _In_opt_ PCWSTR pszValue,
    _In_ ATOM PropAtom)
{
    PCWSTR pszProp = (LPCWSTR)MAKEINTATOM(PropAtom);
    ATOM OldAtom;
    BOOL fChanged;

    if (!hwnd)
        return FALSE;

    if (pszValue && !*pszValue)
        pszValue = L"$";

    OldAtom = (ATOM)(ULONG_PTR)GetPropW(hwnd, pszProp);
    if (!OldAtom)
    {
        fChanged = (pszValue != NULL);
    }
    else if (!pszValue)
    {
        fChanged = TRUE;
    }
    else
    {
        WCHAR szOld[MAX_PATH];

        if (GetAtomNameW(OldAtom, szOld, ARRAYSIZE(szOld)))
            fChanged = (wcscmp(szOld, pszValue) != 0);
        else
            fChanged = TRUE;
    }

    if (!fChanged)
        return FALSE;

    if (OldAtom)
    {
        DeleteAtom(OldAtom);
        RemovePropW(hwnd, pszProp);
    }

    if (pszValue)
    {
        ATOM NewAtom = AddAtomW(pszValue);

        if (NewAtom)
            SetPropW(hwnd, pszProp, (HANDLE)(ULONG_PTR)NewAtom);
    }

    return TRUE;
}

/* ReactOS turns on the dark dialog feature that newer Windows 11 builds ship */
BOOL
UxIsDarkThemeV7Enabled(VOID)
{
    return TRUE;
}

static BOOL
HasDarkModeActiveProp(
    _In_opt_ HWND hwnd)
{
    return hwnd && GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(UX_PROP_DARKMODE_ACTIVE)) != NULL;
}

/* The opt in is stored on the top level window and covers its children */
static BOOL
IsDarkModeAllowedForWindowV7(
    _In_opt_ HWND hwnd)
{
    return HasDarkModeActiveProp(hwnd) || HasDarkModeActiveProp(GetAncestor(hwnd, GA_ROOT));
}

BOOL
UxIsDarkModeActiveForWindowV7(
    _In_opt_ HWND hwnd)
{
    return ShouldAppsUseDarkMode() &&
           !GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE) &&
           IsDarkModeAllowedForWindowV7(hwnd);
}

/* wParam values WM_THEMECHANGED carries for a dark mode switch */
#define UX_THEMECHANGED_LIGHT   ((WPARAM)(LONG_PTR)-3)
#define UX_THEMECHANGED_DARK    ((WPARAM)(LONG_PTR)-4)

static VOID
SendDarkModeThemeChanged(
    _In_ HWND hwnd,
    _In_ BOOL fDark)
{
    BOOL fUseDark = ShouldAppsUseDarkMode() &&
                    !GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE) &&
                    fDark;

#ifdef UXTHEME_USE_DWM
    /* DWMWA_USE_IMMERSIVE_DARK_MODE */
    DwmSetWindowAttribute(hwnd, 20, &fUseDark, sizeof(fUseDark));
#endif
    SendMessageW(hwnd, WM_THEMECHANGED, fUseDark ? UX_THEMECHANGED_DARK : UX_THEMECHANGED_LIGHT, 3);
}

static BOOL
CALLBACK
SendDarkModeToChild(
    _In_ HWND hwnd,
    _In_ LPARAM lParam)
{
    SendDarkModeThemeChanged(hwnd, (BOOL)lParam);
    return TRUE;
}

static VOID
UpdateWindowForDarkMode(
    _In_ HWND hwnd,
    _In_ BOOL fDark)
{
    SendDarkModeThemeChanged(hwnd, fDark);
    EnumChildWindows(hwnd, SendDarkModeToChild, (LPARAM)fDark);
    InvalidateRect(hwnd, NULL, TRUE);
}

extern "C" ATOM atDialogThemeEnabled;

/* Brushes a dark dialog hands its controls, filled in on first use */
enum UX_DARK_BRUSH
{
    UxDarkBrushStatic = 0,
    UxDarkBrushEdit,
    UxDarkBrushListbox,
    UxDarkBrushScrollBar,
    UxDarkBrushTab,
    UxDarkBrushDialog,
    UxDarkBrushMax
};

struct UX_DARK_BRUSH_SOURCE
{
    PCWSTR pszClass;
    int iPartId;
    int iStateId;
};

/* The fill color of each class; the dialog itself uses a fixed color */
static const UX_DARK_BRUSH_SOURCE g_DarkBrushSource[UxDarkBrushDialog] =
{
    { L"DarkMode_DarkTheme::Static", 0, 0 },
    { L"DarkMode_DarkTheme::Edit", EP_BACKGROUND, EBS_NORMAL },
    { L"DarkMode_DarkTheme::Listbox", 0, 0 },
    { L"DarkMode_DarkTheme::ScrollBar", SBP_ARROWBTN, 0 },
    { L"DarkMode_DarkTheme::Tab", 0, 0 }
};

#define UX_DARK_DIALOG_COLOR    RGB(0x20, 0x20, 0x20)

/* EnableThemeDialogTexture flags for an aero wizard page */
#define UX_ETDT_ENABLEAEROWIZARDTAB 0x0000000A
#define UX_DARK_TEXT_COLOR      RGB(0xFF, 0xFF, 0xFF)

static HBRUSH volatile g_hbrDark[UxDarkBrushMax];
static COLORREF g_crDark[UxDarkBrushMax];

static HBRUSH
GetDarkBrush(
    _In_ UX_DARK_BRUSH Index,
    _Out_opt_ COLORREF* pcr)
{
    HBRUSH hbr = g_hbrDark[Index];
    COLORREF cr = UX_DARK_DIALOG_COLOR;

    if (!hbr)
    {
        if (Index != UxDarkBrushDialog)
        {
            const UX_DARK_BRUSH_SOURCE* pSource = &g_DarkBrushSource[Index];
            HTHEME hTheme = OpenThemeData(NULL, pSource->pszClass);
            HRESULT hr = E_FAIL;

            if (hTheme)
            {
                hr = GetThemeColor(hTheme, pSource->iPartId, pSource->iStateId, TMT_FILLCOLOR, &cr);
                CloseThemeData(hTheme);
            }

            if (FAILED(hr))
            {
                if (pcr)
                    *pcr = CLR_INVALID;
                return NULL;
            }
        }

        hbr = CreateSolidBrush(cr);
        if (!hbr)
        {
            if (pcr)
                *pcr = CLR_INVALID;
            return NULL;
        }

        g_crDark[Index] = cr;
        if (InterlockedCompareExchangePointer((PVOID volatile*)&g_hbrDark[Index], hbr, NULL) != NULL)
        {
            DeleteObject(hbr);
            hbr = g_hbrDark[Index];
        }
    }

    if (pcr)
        *pcr = g_crDark[Index];
    return hbr;
}

/* Theme or mode changed; the colors are read again on next use */
void
UxFlushDarkDialogBrushes(VOID)
{
    int i;

    for (i = 0; i < UxDarkBrushMax; i++)
    {
        HBRUSH hbr = (HBRUSH)InterlockedExchangePointer((PVOID volatile*)&g_hbrDark[i], NULL);

        if (hbr)
            DeleteObject(hbr);
    }
}

/* EnableThemeDialogTexture flags, or 0 when the texture is off */
static DWORD
GetDialogTextureFlags(
    _In_ HWND hwnd)
{
    DWORD dwFlags;

    if (!atDialogThemeEnabled)
        return 0;

    dwFlags = HandleToUlong(GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atDialogThemeEnabled))) & ~0x80000000;
    if (!(dwFlags & ETDT_ENABLE) || (dwFlags & ETDT_DISABLE))
        return 0;

    return dwFlags;
}

extern "C" {

/* Whether a dialog's tree is dark, so its unanswered WM_CTLCOLOR* get the dark colors */
BOOL
UxDarkDialogActive(
    _In_ HWND hwndDlg)
{
    return UxIsDarkThemeV7Enabled() && UxIsDarkModeActiveForWindowV7(hwndDlg);
}

/*
 * WM_CTLCOLOR* and WM_PRINTCLIENT for a dialog in a dark opted in tree.
 * Returns NULL when the dialog is not dark so the light path runs.
 */
HBRUSH
UxDarkDialogCtlColor(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ HDC hdc)
{
    DWORD dwTexture;
    BOOL fTabTexture;
    COLORREF cr;
    HBRUSH hbr;

    if (!UxIsDarkThemeV7Enabled() || !UxIsDarkModeActiveForWindowV7(hwndDlg))
        return NULL;

    dwTexture = GetDialogTextureFlags(hwndDlg);
    fTabTexture = (dwTexture == ETDT_ENABLETAB || dwTexture == UX_ETDT_ENABLEAEROWIZARDTAB);

    switch (uMsg)
    {
        case WM_CTLCOLORMSGBOX:
        case WM_CTLCOLORDLG:
        case WM_CTLCOLORBTN:
            SetTextColor(hdc, UX_DARK_TEXT_COLOR);
            return GetDarkBrush(dwTexture ? UxDarkBrushTab : UxDarkBrushDialog, NULL);

        case WM_CTLCOLOREDIT:
            hbr = GetDarkBrush(UxDarkBrushEdit, &cr);
            if (cr != CLR_INVALID)
                SetBkColor(hdc, cr);
            SetTextColor(hdc, UX_DARK_TEXT_COLOR);
            return hbr;

        case WM_CTLCOLORLISTBOX:
            SetTextColor(hdc, UX_DARK_TEXT_COLOR);
            return GetDarkBrush(UxDarkBrushListbox, NULL);

        case WM_CTLCOLORSCROLLBAR:
            return GetDarkBrush(UxDarkBrushScrollBar, NULL);

        case WM_CTLCOLORSTATIC:
            SetTextColor(hdc, UX_DARK_TEXT_COLOR);
            hbr = GetDarkBrush(fTabTexture ? UxDarkBrushTab : UxDarkBrushStatic, &cr);
            if (cr != CLR_INVALID)
                SetBkColor(hdc, cr);
            return hbr;

        case WM_PRINTCLIENT:
            return GetDarkBrush(fTabTexture ? UxDarkBrushTab : UxDarkBrushDialog, NULL);
    }

    return NULL;
}

void
UxDarkModeHookInit(VOID)
{
    UxRefreshSystemAppMode();
}

/* Returns TRUE when the message announces a color scheme change */
BOOL
UxDarkModeSettingChange(
    _In_ HWND hwnd,
    _In_ LPARAM lParam)
{
    PCWSTR pszArea = (PCWSTR)lParam;
    BOOL fColorChange = FALSE;

    if (pszArea && CompareStringOrdinal(pszArea, -1, L"ImmersiveColorSet", -1, TRUE) == CSTR_EQUAL)
    {
        RefreshImmersiveColorPolicyState();
        fColorChange = TRUE;
    }

    GetIsImmersiveColorUsingHighContrast(UX_HC_REFRESH);

    if (fColorChange && UxIsDarkThemeV7Enabled() && IsDarkModeAllowedForWindowV7(hwnd))
        UpdateWindowForDarkMode(hwnd, ShouldAppsUseDarkMode());

    return fColorChange;
}

BOOL
WINAPI
ShouldAppsUseDarkMode(VOID)
{
    LONG lMode = g_lAppMode;

    if (lMode == UxAppModeForceLight)
        return FALSE;

    return !g_fAppsUseLightTheme || lMode == UxAppModeForceDark;
}

BOOL
WINAPI
ShouldSystemUseDarkMode(VOID)
{
    HKEY hUser = NULL;
    BOOL fLight = FALSE;

    RegOpenCurrentUser(KEY_READ, &hUser);
    if (FAILED(UxRegGetBool(hUser, UX_PERSONALIZE_KEY, L"SystemUsesLightTheme", &fLight)) &&
        FAILED(UxRegGetBool(HKEY_LOCAL_MACHINE, UX_THEMES_KEY, L"SystemUsesLightTheme", &fLight)))
    {
        fLight = IsPersonalEdition();
    }

    if (hUser)
        RegCloseKey(hUser);
    return !fLight;
}

/* Returns the mode that was in effect; the 1809 AllowDarkModeForApp(BOOL) maps onto it */
LONG
WINAPI
SetPreferredAppMode(
    _In_ LONG lMode)
{
    return InterlockedExchange(&g_lAppMode, lMode);
}

BOOL
WINAPI
IsDarkModeAllowedForApp(VOID)
{
    LONG lMode = g_lAppMode;

    return lMode == UxAppModeAllowDark || lMode == UxAppModeForceDark;
}

BOOL
WINAPI
IsDarkModeAllowedForWindow(
    _In_opt_ HWND hwnd)
{
    if (!IsDarkModeAllowedForApp())
        return FALSE;

    if (!hwnd)
        return TRUE;

    if (GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(UX_PROP_DARKMODE_ALLOWED)))
        return TRUE;

    /* A tree opted in through its root covers every child */
    return UxIsDarkThemeV7Enabled() && IsDarkModeAllowedForWindowV7(hwnd);
}

/* Returns whether the window was opted in before this call */
BOOL
WINAPI
AllowDarkModeForWindowWithTelemetryId(
    _In_ HWND hwnd,
    _In_ BOOL fAllow,
    _In_ ULONG TelemetryId)
{
    BOOL fWasAllowed;

    UNREFERENCED_PARAMETER(TelemetryId);

    fWasAllowed = GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(UX_PROP_DARKMODE_ALLOWED)) != NULL;
    SetAtomProp(hwnd, fAllow ? L"Enabled" : NULL, UX_PROP_DARKMODE_ALLOWED);
    return fWasAllowed;
}

BOOL
WINAPI
AllowDarkModeForWindow(
    _In_ HWND hwnd,
    _In_ BOOL fAllow)
{
    return AllowDarkModeForWindowWithTelemetryId(hwnd, fAllow, 0);
}

/*
 * The parent fallback rides on a feature Windows ships switched off. When on,
 * the opt in lands on the root window and the whole tree is told to repaint.
 */
BOOL
WINAPI
AllowDarkModeForWindowWithParentFallback(
    _In_ HWND hwnd,
    _In_ BOOL fAllow)
{
    HWND hwndRoot;
    BOOL fWasActive;

    if (!UxIsDarkThemeV7Enabled())
        return FALSE;

    hwndRoot = GetAncestor(hwnd, GA_ROOT);
    fWasActive = HasDarkModeActiveProp(hwndRoot);
    fAllow = fAllow ? TRUE : FALSE;

    if (IsWindow(hwnd) && IsWindow(hwndRoot) && (hwnd == hwndRoot || fAllow) && fWasActive != fAllow)
    {
        SetAtomProp(hwndRoot, fAllow ? L"Enabled" : NULL, UX_PROP_DARKMODE_ACTIVE);
        UpdateWindowForDarkMode(hwndRoot, fAllow);
    }

    return fWasActive;
}

extern "C" void UxFlushMenuThemes(void);

/* Drops the cached menu themes so the next menu paint picks the light or dark class again */
void
WINAPI
FlushMenuThemes(VOID)
{
    UxFlushMenuThemes();
}

void
WINAPI
EnableTextScalingForCurrentProcess(VOID)
{
    InterlockedIncrement(&g_cTextScalingRefs);
}

void
WINAPI
DisableTextScalingForCurrentProcess(VOID)
{
    InterlockedDecrement(&g_cTextScalingRefs);
}

BOOL
WINAPI
EnableTextScalingForWindow(
    _In_ HWND hwnd)
{
    return SetPropW(hwnd, (LPCWSTR)MAKEINTATOM(UX_PROP_TEXT_SCALING), (HANDLE)1);
}

}
