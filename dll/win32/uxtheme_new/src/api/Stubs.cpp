/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Unimplemented exports
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"

#include <uxundoc.h>

extern "C" {

/* Windows ignores the request and reports success */
HRESULT
WINAPI
EnableTheming(
    _In_ BOOL fEnable)
{
    UNREFERENCED_PARAMETER(fEnable);
    return S_OK;
}

/* Answer of a process that has no theme service connection */
DWORD
WINAPI
QueryThemeServices(VOID)
{
    SetLastError(HRESULT_FROM_WIN32(ERROR_SERVICE_REQUEST_TIMEOUT));
    return 0;
}

HRESULT
WINAPI
ParseThemeIniFile(
    _In_ LPCWSTR pszIniFileName,
    _In_opt_ LPWSTR pszUnknown,
    _In_ PARSETHEMEINIFILEPROC callback,
    _In_opt_ LPVOID lpData)
{
    UXSTUB();
    (void)pszIniFileName; (void)pszUnknown; (void)callback; (void)lpData;
    return E_NOTIMPL;
}

/* No parse errors are recorded, which Windows reports as a missing message */
HRESULT
WINAPI
GetThemeParseErrorInfo(
    _Inout_ PPARSE_ERROR_INFO pInfo)
{
    if (!pInfo)
        return E_POINTER;

    if (pInfo->cbSize != sizeof(*pInfo))
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_RESOURCE_NAME_NOT_FOUND);
}

}

static volatile LONG g_ulAppCompatFlags = 0;
static volatile LONG g_ulAppCompatFlagsEx = 0;
static volatile LONG g_fServiceConnection = TRUE;
static HINSTANCE g_hUxControlLibrary = NULL;

#define UX_PROP_SHAKE_WINDOW    0xA91A

/* Writes "LMVersion" style values, which are decimal strings */
static HRESULT
WriteDecimalValue(
    _In_ HKEY hKey,
    _In_ PCWSTR pszValue,
    _In_ int nData)
{
    WCHAR szData[16];
    LSTATUS lStatus;

    StringCchPrintfW(szData, ARRAYSIZE(szData), L"%d", nData);
    lStatus = RegSetValueExW(hKey, pszValue, 0, REG_SZ, (const BYTE*)szData,
                             (DWORD)((wcslen(szData) + 1) * sizeof(WCHAR)));
    return HRESULT_FROM_WIN32(lStatus);
}

/* Stores the path with %SystemRoot% in front when it lives under the Windows directory */
static HRESULT
WriteThemeDllName(
    _In_ HKEY hKey,
    _In_ PCWSTR pszPath)
{
    WCHAR szRoot[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    PCWSTR pszData = pszPath;
    UINT cchRoot;
    LSTATUS lStatus;

    cchRoot = GetEnvironmentVariableW(L"SystemRoot", szRoot, ARRAYSIZE(szRoot));
    if (cchRoot && cchRoot < ARRAYSIZE(szRoot) &&
        _wcsnicmp(pszPath, szRoot, cchRoot) == 0 &&
        (pszPath[cchRoot] == L'\\' || pszPath[cchRoot] == L'\0') &&
        SUCCEEDED(StringCchPrintfW(szPath, ARRAYSIZE(szPath), L"%%SystemRoot%%%s", pszPath + cchRoot)))
    {
        pszData = szPath;
    }

    lStatus = RegSetValueExW(hKey, L"DllName", 0, REG_EXPAND_SZ, (const BYTE*)pszData,
                             (DWORD)((wcslen(pszData) + 1) * sizeof(WCHAR)));
    return HRESULT_FROM_WIN32(lStatus);
}

extern "C" {

HRESULT
WINAPI
RegisterDefaultTheme(
    _In_ PCWSTR pszFileName,
    _In_ BOOL fOverride)
{
    HKEY hKey = NULL;
    WCHAR szVersion[16];
    DWORD cbVersion = sizeof(szVersion) - sizeof(WCHAR);
    int nVersion = 0;
    LSTATUS lStatus;
    HRESULT hr;

    lStatus = RegCreateKeyExW(HKEY_LOCAL_MACHINE,
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager",
                              0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &hKey, NULL);
    if (lStatus != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(lStatus);

    ZeroMemory(szVersion, sizeof(szVersion));
    if (RegQueryValueExW(hKey, L"LMVersion", NULL, NULL, (BYTE*)szVersion, &cbVersion) == ERROR_SUCCESS)
        nVersion = _wtoi(szVersion);

    hr = WriteDecimalValue(hKey, L"LoadedBefore", 0);
    if (SUCCEEDED(hr) && nVersion != 105)
    {
        hr = WriteDecimalValue(hKey, L"LMVersion", 105);
        if (SUCCEEDED(hr))
            hr = WriteDecimalValue(hKey, L"LMOverRide", fOverride ? 1 : 0);
        if (SUCCEEDED(hr))
            hr = WriteDecimalValue(hKey, L"ThemeActive", 1);
        if (SUCCEEDED(hr))
            hr = WriteThemeDllName(hKey, pszFileName);
    }

    RegCloseKey(hKey);
    return hr;
}

HRESULT
WINAPI
DumpLoadedThemeToTextFile(
    _In_ HTHEMEFILE hThemeFile,
    _In_ PCWSTR pszFileName,
    _In_ BOOL fPacked,
    _In_ BOOL fFullInfo)
{
    UNREFERENCED_PARAMETER(hThemeFile);
    UNREFERENCED_PARAMETER(pszFileName);
    UNREFERENCED_PARAMETER(fPacked);
    UNREFERENCED_PARAMETER(fFullInfo);
    return E_NOTIMPL;
}

/* There is no server port to reconnect, which Windows reports as S_FALSE */
HRESULT
WINAPI
Remote_ReestablishServerConnection(VOID)
{
    return S_FALSE;
}

HTHEME
WINAPI
CreateThemeDataFromObjects(
    _In_opt_ PVOID pDrawObject,
    _In_opt_ PVOID pTextObject,
    _In_ int iForDpi)
{
    UNREFERENCED_PARAMETER(iForDpi);

    if (!pDrawObject && !pTextObject)
    {
        SetLastError(E_POINTER);
        return NULL;
    }

    UXGAP("theme data from render objects");
    SetLastError(E_FAIL);
    return NULL;
}

/* Only the theme service starts this under rundll32 */
int
WINAPI
Process_LoadTheme_RunDLLW(
    _In_opt_ HWND hwnd,
    _In_opt_ HINSTANCE hInstance,
    _In_opt_ PCWSTR pszCmdLine,
    _In_ int nCmdShow)
{
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(hInstance);
    UNREFERENCED_PARAMETER(pszCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);
    return 0;
}

void
WINAPI
AddThemeAppCompatFlags(
    _In_ ULONG ulFlags,
    _In_ ULONG ulFlagsEx)
{
    InterlockedOr(&g_ulAppCompatFlags, (LONG)ulFlags);
    InterlockedOr(&g_ulAppCompatFlagsEx, (LONG)ulFlagsEx);
}

void
WINAPI
ResetThemeAppCompatFlags(VOID)
{
    InterlockedExchange(&g_ulAppCompatFlagsEx, 0);
    InterlockedExchange(&g_ulAppCompatFlags, 0);
}

HRESULT
WINAPI
EnumThemeProperties(
    _In_ PVOID pEnumInfo)
{
    UNREFERENCED_PARAMETER(pEnumInfo);
    UXGAP("visual style property enumeration");
    return E_FAIL;
}

/* No visual style policy is read, the same as a machine without one */
BOOL
WINAPI
IsThemeActiveByPolicy(VOID)
{
    return FALSE;
}

/* Windows answers 1 for a window it does not frame */
BOOL
WINAPI
ThemeForwardCapturedMouseMessage(
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);
    return TRUE;
}

void
WINAPI
EnableServiceConnection(
    _In_ BOOL fEnable)
{
    InterlockedExchange(&g_fServiceConnection, fEnable ? TRUE : FALSE);
}

/* Theme sections are not shared between processes here, so only the handles go */
HRESULT
WINAPI
ClearTheme(
    _In_opt_ HANDLE hSection,
    _In_opt_ HANDLE hReadOnlySection,
    _In_ BOOL fForce)
{
    UNREFERENCED_PARAMETER(fForce);

    if (hSection)
        CloseHandle(hSection);
    if (hReadOnlySection)
        CloseHandle(hReadOnlySection);
    return S_OK;
}

BOOL
WINAPI
ClassicWndProc(
    _In_opt_ PVOID pDrawing,
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_opt_ LRESULT* plResult)
{
    UNREFERENCED_PARAMETER(pDrawing);
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);
    UNREFERENCED_PARAMETER(plResult);
    return FALSE;
}

BOOL
WINAPI
IsValidShakeWindow(
    _In_ HWND hwnd)
{
    HANDLE hProp = GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(UX_PROP_SHAKE_WINDOW));

    return hProp && hProp != (HANDLE)-1 && hProp != (HANDLE)-2;
}

void
WINAPI
SetSystemMetrics(
    _In_opt_ PVOID pMetrics,
    _In_ ULONG ulFlags)
{
    UNREFERENCED_PARAMETER(pMetrics);
    UNREFERENCED_PARAMETER(ulFlags);
    UXGAP("system metrics from a theme");
}

/* Without the theme service nothing is acquired and no section comes back */
HRESULT
WINAPI
SendAcquireOrAddTheme(
    _In_ PCWSTR pszThemeName,
    _In_ PCWSTR pszColorParam,
    _In_ PCWSTR pszSizeParam,
    _In_ ULONG ulFlags,
    _In_opt_ HANDLE hSection,
    _Out_ HANDLE* phSection,
    _Out_opt_ BOOLEAN* pfAcquired)
{
    UNREFERENCED_PARAMETER(pszThemeName);
    UNREFERENCED_PARAMETER(pszColorParam);
    UNREFERENCED_PARAMETER(pszSizeParam);
    UNREFERENCED_PARAMETER(ulFlags);
    UNREFERENCED_PARAMETER(hSection);

    if (pfAcquired)
        *pfAcquired = FALSE;
    *phSection = NULL;
    return S_OK;
}

HRESULT
WINAPI
SendReleaseTheme(
    _In_ PCWSTR pszThemeName)
{
    UNREFERENCED_PARAMETER(pszThemeName);
    return S_OK;
}

HRESULT
WINAPI
LoaderLoadTheme(
    _In_opt_ HANDLE hSection,
    _In_opt_ HINSTANCE hInstance,
    _In_ PCWSTR pszThemeFileName,
    _In_opt_ PCWSTR pszColorParam,
    _In_opt_ PCWSTR pszSizeParam,
    _Out_opt_ HANDLE* phSection,
    _Out_opt_ PWSTR pszSharableSectionName,
    _In_ int cchSharableSectionName,
    _Out_opt_ HANDLE* phNonSharableSection,
    _Out_opt_ PWSTR pszNonSharableSectionName,
    _In_ int cchNonSharableSectionName,
    _In_opt_ PVOID pfnCustomLoadHandler,
    _Out_opt_ HANDLE* phReuseSection,
    _In_ int iCurrentScreenPpi,
    _In_ int wCurrentLangID)
{
    UNREFERENCED_PARAMETER(hSection);
    UNREFERENCED_PARAMETER(hInstance);
    UNREFERENCED_PARAMETER(pszThemeFileName);
    UNREFERENCED_PARAMETER(pszColorParam);
    UNREFERENCED_PARAMETER(pszSizeParam);
    UNREFERENCED_PARAMETER(phSection);
    UNREFERENCED_PARAMETER(pszSharableSectionName);
    UNREFERENCED_PARAMETER(cchSharableSectionName);
    UNREFERENCED_PARAMETER(phNonSharableSection);
    UNREFERENCED_PARAMETER(pszNonSharableSectionName);
    UNREFERENCED_PARAMETER(cchNonSharableSectionName);
    UNREFERENCED_PARAMETER(pfnCustomLoadHandler);
    UNREFERENCED_PARAMETER(phReuseSection);
    UNREFERENCED_PARAMETER(iCurrentScreenPpi);
    UNREFERENCED_PARAMETER(wCurrentLangID);
    UXGAP("shared section theme loader");
    return E_FAIL;
}

HRESULT
WINAPI
LoaderLoadThemeForTesting(
    _In_ PVOID pParams)
{
    UNREFERENCED_PARAMETER(pParams);
    UXGAP("shared section theme loader");
    return E_FAIL;
}

HRESULT
WINAPI
ApplyThemeSections(
    _In_opt_ HTHEMEFILE hThemeFile,
    _In_opt_ PCWSTR pszColorParam,
    _In_opt_ PCWSTR pszSizeParam,
    _In_ ULONG ulFlags)
{
    UNREFERENCED_PARAMETER(hThemeFile);
    UNREFERENCED_PARAMETER(pszColorParam);
    UNREFERENCED_PARAMETER(pszSizeParam);
    UNREFERENCED_PARAMETER(ulFlags);
    UXGAP("shared section theme apply");
    return E_FAIL;
}

/* A theme change makes OpenThemeData pick the new file up already */
void
WINAPI
InvalidateAppTheme(VOID)
{
}

HRESULT
WINAPI
ClearDpiInfo(VOID)
{
    return S_OK;
}

void
WINAPI
RegisterUxControlLibrary(
    _In_ HINSTANCE hInstance)
{
    if (hInstance && !g_hUxControlLibrary)
        g_hUxControlLibrary = hInstance;
}

/* Ordinal 110 is a body that returns 0 and is shared with another routine */
HRESULT
WINAPI
ThemeReservedOrdinal110(VOID)
{
    return S_OK;
}

/* No WinRT classes or COM servers live in this module */
HRESULT
WINAPI
DllCanUnloadNow(VOID)
{
    return S_OK;
}

HRESULT
WINAPI
DllGetActivationFactory(
    _In_opt_ PVOID hstrActivatableClassId,
    _Outptr_ PVOID* ppFactory)
{
    if (!ppFactory)
        return E_POINTER;

    *ppFactory = NULL;
    if (!hstrActivatableClassId)
        return E_INVALIDARG;

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT
WINAPI
DllGetClassObject(
    _In_ REFCLSID rclsid,
    _In_ REFIID riid,
    _Outptr_ PVOID* ppv)
{
    UNREFERENCED_PARAMETER(rclsid);
    UNREFERENCED_PARAMETER(riid);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

}
