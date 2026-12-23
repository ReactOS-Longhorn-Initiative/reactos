/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Dark mode and immersive color internals
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"

/* Window properties Windows keeps under fixed integer atoms */
#define UX_PROP_DARKMODE_ALLOWED    0xA91E
#define UX_PROP_TEXT_SCALING        0xA922
#define UX_PROP_DARKMODE_ACTIVE     0xA923

/* High contrast cache modes */
#define UX_HC_USE_CACHE             0
#define UX_HC_REFRESH               1

#define UX_PERSONALIZE_KEY  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"
#define UX_THEMES_KEY       L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes"
#define UX_ACCENT_KEY       L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent"
#define UX_POLICY_KEY       L"Software\\Policies\\Microsoft\\Windows\\Personalization"

/* Start and accent color pair that a color set is derived from */
struct UXCOLORPREF
{
    ULONG StartColor;
    ULONG AccentColor;
};

/* Reads a 0/1 DWORD or "0"/"1" string, the way the shell BOOL readers do */
HRESULT
UxRegGetBool(
    _In_opt_ HKEY hRoot,
    _In_ PCWSTR pszSubKey,
    _In_ PCWSTR pszValue,
    _Out_ BOOL* pfValue);

/* Re-reads AppsUseLightTheme into the per process cache */
void
UxRefreshSystemAppMode(void);

/* Drops the cached dark dialog brushes */
void
UxFlushDarkDialogBrushes(void);

/* DarkMode_DarkTheme lookups for trees opted in through their root */
BOOL
UxIsDarkThemeV7Enabled(void);

BOOL
UxIsDarkModeActiveForWindowV7(
    _In_opt_ HWND hwnd);

extern "C" {
BOOL WINAPI ShouldAppsUseDarkMode(void);
BOOL WINAPI IsDarkModeAllowedForWindow(_In_opt_ HWND hwnd);
BOOL WINAPI IsDarkModeAllowedForApp(void);
void WINAPI FlushMenuThemes(void);
void WINAPI RefreshImmersiveColorPolicyState(void);
BOOL WINAPI GetIsImmersiveColorUsingHighContrast(_In_ ULONG CacheMode);

/* Called from the C theme hooks */
void UxDarkModeHookInit(void);
BOOL UxDarkModeSettingChange(_In_ HWND hwnd, _In_ LPARAM lParam);
HBRUSH UxDarkDialogCtlColor(_In_ HWND hwndDlg, _In_ UINT uMsg, _In_ HDC hdc);
BOOL UxDarkDialogActive(_In_ HWND hwndDlg);
}
