/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme handles and the process theme file
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"
#include "../load/ThemeLoader.hpp"
#include "UxImmersive.hpp"

#include <uxundoc.h>
#include <dwmapi.h>

extern "C" ATOM atWindowTheme;
extern "C" ATOM atSubAppName;
extern "C" ATOM atSubIdList;

static CRITICAL_SECTION g_csTheme;
static BOOL             g_fCsInit = FALSE;
static CThemeFile*      g_pThemeFile = NULL;
static BOOL             g_fLoadAttempted = FALSE;
static DWORD            g_dwAppProperties = STAP_ALLOW_NONCLIENT | STAP_ALLOW_CONTROLS |
                                            STAP_ALLOW_WEBCONTENT;

void UxThemeApiInit(void)
{
    if (!g_fCsInit)
    {
        InitializeCriticalSection(&g_csTheme);
        g_fCsInit = TRUE;
    }
}

void UxThemeApiTerm(void)
{
    if (g_pThemeFile)
    {
        g_pThemeFile->Release();
        g_pThemeFile = NULL;
    }
}

HRESULT GetCurrentThemeSettings(BOOL* pfActive, WCHAR* pszDll, int cchDll,
                                WCHAR* pszColor, int cchColor,
                                WCHAR* pszSize, int cchSize)
{
    static const WCHAR szThemeManager[] =
        L"Software\\Microsoft\\Windows\\CurrentVersion\\ThemeManager";
    HKEY hKey;
    DWORD cb;
    WCHAR szActive[8];
    LONG lRes;

    if (pfActive)
        *pfActive = FALSE;
    if (pszDll && cchDll)
        pszDll[0] = L'\0';
    if (pszColor && cchColor)
        pszColor[0] = L'\0';
    if (pszSize && cchSize)
        pszSize[0] = L'\0';

    lRes = RegOpenKeyExW(HKEY_CURRENT_USER, szThemeManager, 0, KEY_QUERY_VALUE, &hKey);
    if (lRes != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(lRes);

    cb = sizeof(szActive);
    if (RegQueryValueExW(hKey, L"ThemeActive", NULL, NULL, (LPBYTE)szActive, &cb) == ERROR_SUCCESS)
    {
        if (pfActive)
            *pfActive = (szActive[0] != L'0');
    }

    if (pszDll)
    {
        cb = (DWORD)cchDll * sizeof(WCHAR);
        if (RegQueryValueExW(hKey, L"DllName", NULL, NULL, (LPBYTE)pszDll, &cb) != ERROR_SUCCESS)
            pszDll[0] = L'\0';
    }
    if (pszColor)
    {
        cb = (DWORD)cchColor * sizeof(WCHAR);
        if (RegQueryValueExW(hKey, L"ColorName", NULL, NULL, (LPBYTE)pszColor, &cb) != ERROR_SUCCESS)
            pszColor[0] = L'\0';
    }
    if (pszSize)
    {
        cb = (DWORD)cchSize * sizeof(WCHAR);
        if (RegQueryValueExW(hKey, L"SizeName", NULL, NULL, (LPBYTE)pszSize, &cb) != ERROR_SUCCESS)
            pszSize[0] = L'\0';
    }

    RegCloseKey(hKey);
    return S_OK;
}

static CThemeFile*
AcquireProcessThemeFile(VOID)
{
    WCHAR szDll[MAX_PATH];
    WCHAR szColor[64];
    WCHAR szSize[64];
    WCHAR szExpanded[MAX_PATH];
    BOOL fActive = FALSE;
    HRESULT hr;

    if (!g_fCsInit)
        return NULL;

    EnterCriticalSection(&g_csTheme);

    if (g_pThemeFile || g_fLoadAttempted)
    {
        CThemeFile* file = g_pThemeFile;
        if (file)
            file->AddRef();
        LeaveCriticalSection(&g_csTheme);
        return file;
    }

    g_fLoadAttempted = TRUE;

    hr = GetCurrentThemeSettings(&fActive, szDll, ARRAYSIZE(szDll),
                                 szColor, ARRAYSIZE(szColor),
                                 szSize, ARRAYSIZE(szSize));
    if (FAILED(hr) || !fActive || !szDll[0])
    {
        UXTRACE(("uxtheme_new: no theme selected (active=%d dll='%ls')\n",
                 fActive, szDll));
        LeaveCriticalSection(&g_csTheme);
        return NULL;
    }

    if (!ExpandEnvironmentStringsW(szDll, szExpanded, ARRAYSIZE(szExpanded)))
        StringCchCopyW(szExpanded, ARRAYSIZE(szExpanded), szDll);

    hr = CThemeLoader::LoadTheme(szExpanded,
                                 szColor[0] ? szColor : NULL,
                                 szSize[0] ? szSize : NULL,
                                 &g_pThemeFile);
    if (FAILED(hr))
    {
        UXTRACE(("uxtheme_new: LoadTheme('%ls') failed: %08lx\n",
                 szExpanded, (unsigned long)hr));
        g_pThemeFile = NULL;
    }

    CThemeFile* file = g_pThemeFile;
    if (file)
        file->AddRef();
    LeaveCriticalSection(&g_csTheme);
    return file;
}

void ReleaseProcessThemeFile(void)
{
    if (!g_fCsInit)
        return;

    EnterCriticalSection(&g_csTheme);
    if (g_pThemeFile)
    {
        g_pThemeFile->Release();
        g_pThemeFile = NULL;
    }
    g_fLoadAttempted = FALSE;
    LeaveCriticalSection(&g_csTheme);
}

static
BOOL
ThemeNameDiffers(
    _In_ PCWSTR pszWanted,
    _In_ const CStringW& Loaded)
{
    if (!pszWanted[0])
        return FALSE;

    return !Loaded.Get() || _wcsicmp(pszWanted, Loaded.Get()) != 0;
}

/**
 * @brief Drops the cached theme only when the selected style, color or size no longer matches it.
 */
void RefreshProcessThemeFile(void)
{
    WCHAR szDll[MAX_PATH];
    WCHAR szColor[64];
    WCHAR szSize[64];
    WCHAR szExpanded[MAX_PATH];
    BOOL fActive = FALSE;
    BOOL fStale = TRUE;

    if (!g_fCsInit)
        return;

    EnterCriticalSection(&g_csTheme);
    if (g_pThemeFile &&
        SUCCEEDED(GetCurrentThemeSettings(&fActive, szDll, ARRAYSIZE(szDll),
                                          szColor, ARRAYSIZE(szColor),
                                          szSize, ARRAYSIZE(szSize))) &&
        fActive && szDll[0])
    {
        if (!ExpandEnvironmentStringsW(szDll, szExpanded, ARRAYSIZE(szExpanded)))
            StringCchCopyW(szExpanded, ARRAYSIZE(szExpanded), szDll);

        fStale = ThemeNameDiffers(szExpanded, g_pThemeFile->strPath) ||
                 ThemeNameDiffers(szColor, g_pThemeFile->strColorName) ||
                 ThemeNameDiffers(szSize, g_pThemeFile->strSizeName);
    }
    if (fStale)
        ReleaseProcessThemeFile();
    LeaveCriticalSection(&g_csTheme);
}

THEMEHANDLE* ValidateThemeHandle(HTHEME hTheme)
{
    THEMEHANDLE* p = (THEMEHANDLE*)hTheme;

    if (!p)
        return NULL;

    if (IsBadReadPtr(p, sizeof(*p)) || p->dwMagic != THEMEHANDLE_MAGIC)
        return NULL;

    return p;
}

/* Theme app names are compared with the same 260 character limit Windows uses */
#define UX_APP_NAME_MAX     260

/* Builds "First_Second", or just "First" when there is no second name */
static HRESULT
JoinAppNames(
    _In_ PCWSTR pszFirst,
    _In_opt_ PCWSTR pszSecond,
    _Out_writes_(cchOut) PWSTR pszOut,
    _In_ size_t cchOut)
{
    HRESULT hr = StringCchCopyW(pszOut, cchOut, pszFirst);

    if (SUCCEEDED(hr) && pszSecond && *pszSecond)
    {
        hr = StringCchCatW(pszOut, cchOut, L"_");
        if (SUCCEEDED(hr))
            hr = StringCchCatW(pszOut, cchOut, pszSecond);
    }
    return hr;
}

/* Looks up the dark variant of an app class, e.g. DarkMode_Explorer::TreeView */
static HRESULT
MatchDarkModeClass(
    _In_opt_ HWND hwnd,
    _In_opt_ PCWSTR pszApp,
    _In_ PCWSTR pszClass,
    _In_ const CThemeFile* pFile,
    _Out_ int* piClass)
{
    WCHAR szDarkApp[UX_APP_NAME_MAX + 32];
    int iClass;

    if (!ShouldAppsUseDarkMode() ||
        GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE) ||
        !IsDarkModeAllowedForWindow(hwnd))
    {
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }

    if (FAILED(JoinAppNames(L"DarkMode", pszApp, szDarkApp, ARRAYSIZE(szDarkApp))))
        return E_OUTOFMEMORY;

    iClass = pFile->FindAppClass(szDarkApp, pszClass);

    if (iClass < 0 && UxIsDarkThemeV7Enabled() && UxIsDarkModeActiveForWindowV7(hwnd))
    {
        if (SUCCEEDED(JoinAppNames(L"DarkMode_DarkTheme", pszApp, szDarkApp, ARRAYSIZE(szDarkApp))))
            iClass = pFile->FindAppClass(szDarkApp, pszClass);

        if (iClass < 0 && pszApp)
            iClass = pFile->FindAppClass(L"DarkMode_DarkTheme", pszClass);
    }

    if (iClass < 0)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    *piClass = iClass;
    return S_OK;
}

/* Splits "App::Class" in place; returns the class part or NULL when there is no app */
static PWSTR
SplitAppPrefix(
    _In_ PWSTR pszItem,
    _Out_writes_(cchApp) PWSTR pszApp,
    _In_ size_t cchApp)
{
    PWSTR pszSep = wcsstr(pszItem, L"::");

    if (!pszSep)
        return NULL;

    if (FAILED(StringCchCopyNW(pszApp, cchApp, pszItem, (size_t)(pszSep - pszItem))))
        return NULL;

    return pszSep + 2;
}

/* An app prefix applies to the following classes until another prefix replaces it. */
static HRESULT
MatchClassList(
    _In_opt_ HWND hwnd,
    _In_ PCWSTR pszClassList,
    _In_ const CThemeFile* pFile,
    _Out_ int* piClass)
{
    WCHAR szApp[UX_APP_NAME_MAX];
    WCHAR szItemApp[UX_APP_NAME_MAX];
    WCHAR szJoined[UX_APP_NAME_MAX];
    PCWSTR pszApp = NULL;
    PWSTR pszList;
    PWSTR pszItem;
    size_t cchList;
    HRESULT hr;

    if (!pszClassList)
        return E_INVALIDARG;

    szApp[0] = UNICODE_NULL;
    if (hwnd)
    {
        PCWSTR pszIdList = NULL;
        PCWSTR pszSubApp = NULL;

        if (atSubIdList)
            pszIdList = (PCWSTR)GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atSubIdList));
        if (pszIdList)
            pszClassList = pszIdList;

        if (atSubAppName)
            pszSubApp = (PCWSTR)GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atSubAppName));
        if (pszSubApp && SUCCEEDED(StringCchCopyW(szApp, ARRAYSIZE(szApp), pszSubApp)))
            pszApp = szApp;
    }

    cchList = wcslen(pszClassList) + 1;
    pszList = (PWSTR)ThemeHeapAlloc(0, cchList * sizeof(*pszList));
    if (!pszList)
        return E_OUTOFMEMORY;

    memcpy(pszList, pszClassList, cchList * sizeof(*pszList));

    pszItem = pszList;
    for (;;)
    {
        PWSTR pszNext = wcschr(pszItem, L';');
        PWSTR pszClass = pszItem;

        if (pszNext)
            *pszNext++ = UNICODE_NULL;

        if (!pszApp || !*pszApp)
        {
            PWSTR pszSplit = SplitAppPrefix(pszItem, szApp, ARRAYSIZE(szApp));

            if (pszSplit)
            {
                pszClass = pszSplit;
                pszApp = szApp;
            }
        }

        hr = MatchDarkModeClass(hwnd, pszApp, pszClass, pFile, piClass);
        if (SUCCEEDED(hr))
            break;

        if (pszApp && *pszApp)
        {
            PWSTR pszInner = SplitAppPrefix(pszClass, szItemApp, ARRAYSIZE(szItemApp));

            hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            if (pszInner && SUCCEEDED(JoinAppNames(pszApp, szItemApp, szJoined, ARRAYSIZE(szJoined))))
                hr = MatchDarkModeClass(hwnd, szJoined, pszInner, pFile, piClass);

            if (SUCCEEDED(hr))
                break;

            *piClass = pFile->FindAppClass(pszApp, pszClass);
            if (*piClass < 0)
                *piClass = pFile->FindPlainClass(pszClass);
        }
        else
        {
            *piClass = pFile->FindPlainClass(pszClass);
        }

        hr = (*piClass >= 0) ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        if (SUCCEEDED(hr) || !pszNext)
            break;

        pszItem = pszNext;
    }

    ThemeHeapFree(pszList);
    return hr;
}

static HTHEME
CreateThemeHandle(
    _In_ CThemeFile* pFile,
    _In_opt_ HWND hwnd,
    _In_ int iClass,
    _In_ BOOL fAttach)
{
    THEMEHANDLE* pHandle;

    pHandle = (THEMEHANDLE*)ThemeHeapAlloc(HEAP_ZERO_MEMORY, sizeof(*pHandle));
    if (!pHandle)
    {
        SetLastError(E_OUTOFMEMORY);
        return NULL;
    }

    pHandle->dwMagic = THEMEHANDLE_MAGIC;
    pHandle->pFile = pFile;
    pHandle->iClass = iClass;
    pHandle->hwnd = hwnd;
    pFile->AddRef();

    if (fAttach && hwnd && atWindowTheme)
        SetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atWindowTheme), (HANDLE)pHandle);

    return (HTHEME)pHandle;
}

static HTHEME
OpenThemeFromFile(
    _In_ CThemeFile* pFile,
    _In_opt_ HWND hwnd,
    _In_ PCWSTR pszClassList,
    _In_ DWORD dwFlags)
{
    HTHEME hTheme = NULL;
    int iClass = -1;
    HRESULT hr;

    hr = MatchClassList(hwnd, pszClassList, pFile, &iClass);
    if (SUCCEEDED(hr))
    {
        hTheme = CreateThemeHandle(pFile, hwnd, iClass, !(dwFlags & OTD_NONCLIENT));
        if (!hTheme)
            hr = E_OUTOFMEMORY;
    }
    else
    {
        UXTRACE(("uxtheme_new: OpenThemeData('%ls') - no such class\n", pszClassList));
    }

    SetLastError((DWORD)hr);
    return hTheme;
}

static HTHEME
OpenThemeDataInternal(
    _In_opt_ HWND hwnd,
    _In_ PCWSTR pszClassList,
    _In_ DWORD dwFlags,
    _In_ UINT dpi = 0)
{
    BOOL frame = (dwFlags & OTD_NONCLIENT) != 0;
    DWORD required = frame ? STAP_ALLOW_NONCLIENT : STAP_ALLOW_CONTROLS;

    if (hwnd && !IsWindow(hwnd))
    {
        SetLastError(E_HANDLE);
        return NULL;
    }

    if (hwnd && atWindowTheme && !frame)
        RemovePropW(hwnd, (LPCWSTR)MAKEINTATOM(atWindowTheme));

    CThemeFile* file = (g_dwAppProperties & required) ? AcquireProcessThemeFile() : NULL;
    if (!file)
    {
        SetLastError(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
        return NULL;
    }

    if (dpi && dpi != (UINT)file->dpi)
    {
        CThemeFile* scaled;
        HRESULT hr = CThemeLoader::LoadTheme(file->strPath.Get(), file->strColorName.Get(),
                                             file->strSizeName.Get(), &scaled, dpi);
        file->Release();
        if (FAILED(hr))
        {
            SetLastError(hr);
            return NULL;
        }
        file = scaled;
    }

    HTHEME theme = OpenThemeFromFile(file, hwnd, pszClassList, dwFlags);
    DWORD error = GetLastError();
    file->Release();
    SetLastError(error);
    return theme;
}

extern "C" {

HTHEME
WINAPI
UxOpenFrameTheme(
    _In_ HWND hwnd,
    _In_ PCWSTR ClassList)
{
    return OpenThemeDataInternal(hwnd, ClassList, OTD_NONCLIENT);
}

HTHEME
WINAPI
OpenThemeData(
    _In_opt_ HWND hwnd,
    _In_ LPCWSTR pszClassList)
{
    return OpenThemeDataInternal(hwnd, pszClassList, 0);
}

HTHEME
WINAPI
OpenThemeDataEx(
    _In_opt_ HWND hwnd,
    _In_ LPCWSTR pszClassList,
    _In_ DWORD dwFlags)
{
    return OpenThemeDataInternal(hwnd, pszClassList, dwFlags);
}

HTHEME
WINAPI
OpenThemeDataForDpi(
    _In_opt_ HWND hwnd,
    _In_ LPCWSTR pszClassList,
    _In_ UINT dpi)
{
    if (GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE))
        return NULL;
    if (dpi > 480)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    return OpenThemeDataInternal(hwnd, pszClassList, 0, dpi);
}

/* Non-client parts are opened for the frame code and stay off the window prop */
HTHEME
WINAPI
OpenNcThemeData(
    _In_opt_ HWND hwnd,
    _In_ LPCWSTR pszClassList)
{
    if (GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE))
        return NULL;

    return OpenThemeDataInternal(hwnd, pszClassList, OTD_NONCLIENT);
}

HRESULT
WINAPI
OpenThemeFileFromData(
    _In_ HTHEME hTheme,
    _Out_ HTHEMEFILE* phThemeFile)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);

    if (!p)
        return E_HANDLE;

    if (!phThemeFile)
        return E_POINTER;

    /* The caller closes this with CloseThemeFile */
    p->pFile->AddRef();
    *phThemeFile = (HTHEMEFILE)p->pFile;
    return S_OK;
}

BOOL
WINAPI
IsThemeClassDefined(
    _In_ HTHEME hTheme,
    _In_opt_ LPCWSTR pszAppName,
    _In_ LPCWSTR pszClassName,
    _In_ BOOL fAllowInheritance)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);
    WCHAR szName[192];
    int iClass = -1;

    UNREFERENCED_PARAMETER(fAllowInheritance);

    if (!p)
    {
        SetLastError(E_HANDLE);
        return FALSE;
    }

    SetLastError(0);
    if (pszClassName)
    {
        if (pszAppName && *pszAppName)
        {
            if (SUCCEEDED(StringCchPrintfW(szName, ARRAYSIZE(szName), L"%s::%s", pszAppName, pszClassName)))
                iClass = p->pFile->FindClass(szName);
        }
        else
        {
            iClass = p->pFile->FindClass(pszClassName);
        }
    }

    if (iClass >= 0)
        return TRUE;

    SetLastError(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
    return FALSE;
}

HRESULT WINAPI CloseThemeData(HTHEME hTheme)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);

    if (!p)
        return E_HANDLE;

    if (p->hwnd && atWindowTheme &&
        GetPropW(p->hwnd, (LPCWSTR)MAKEINTATOM(atWindowTheme)) == (HANDLE)p)
    {
        RemovePropW(p->hwnd, (LPCWSTR)MAKEINTATOM(atWindowTheme));
    }

    p->dwMagic = 0;
    if (p->pFile)
        p->pFile->Release();
    p->pFile = NULL;
    ThemeHeapFree(p);
    return S_OK;
}

BOOL WINAPI IsThemeActive(void)
{
    BOOL fActive = FALSE;
    WCHAR szDll[MAX_PATH];

    if (FAILED(GetCurrentThemeSettings(&fActive, szDll, ARRAYSIZE(szDll),
                                       NULL, 0, NULL, 0)))
        return FALSE;

    return fActive && szDll[0] != L'\0';
}

BOOL WINAPI IsAppThemed(void)
{
    if (!g_fCsInit)
    {
        SetLastError(E_UNEXPECTED);
        return FALSE;
    }

    return IsThemeActive() && !GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE);
}

/* Composition counts only while a theme is in use, as Windows reports it */
BOOL WINAPI IsCompositionActive(void)
{
    BOOL fEnabled = FALSE;

    if (!IsThemeActive() || GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE))
        return FALSE;
#ifdef UXTHEME_USE_DWM
    if (FAILED(DwmIsCompositionEnabled(&fEnabled)))
        return FALSE;
#endif
    return fEnabled;
}

HTHEME
WINAPI
GetWindowTheme(
    _In_ HWND hwnd)
{
    if (GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE))
        return NULL;
    if (!atWindowTheme || !IsWindow(hwnd))
    {
        SetLastError(E_HANDLE);
        return NULL;
    }

    return (HTHEME)GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atWindowTheme));
}

DWORD WINAPI GetThemeAppProperties(void)
{
    return g_dwAppProperties;
}

void WINAPI SetThemeAppProperties(DWORD dwFlags)
{
    g_dwAppProperties = dwFlags;
}

HRESULT WINAPI GetCurrentThemeName(LPWSTR pszThemeFileName, int cchMaxNameChars,
                                   LPWSTR pszColorBuff, int cchMaxColorChars,
                                   LPWSTR pszSizeBuff, int cchMaxSizeChars)
{
    BOOL fActive = FALSE;
    HRESULT hr;

    hr = GetCurrentThemeSettings(&fActive,
                                 pszThemeFileName, cchMaxNameChars,
                                 pszColorBuff, cchMaxColorChars,
                                 pszSizeBuff, cchMaxSizeChars);
    if (FAILED(hr))
        return hr;

    if (!fActive)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    return S_OK;
}

HRESULT WINAPI OpenThemeFile(LPCWSTR pszThemeFileName, LPCWSTR pszColorName,
                             LPCWSTR pszSizeName, HTHEMEFILE* phThemeFile,
                             DWORD dwFlags)
{
    CThemeFile* pFile = NULL;
    HRESULT hr;

    (void)dwFlags;

    if (!phThemeFile)
        return E_POINTER;

    *phThemeFile = NULL;

    hr = CThemeLoader::LoadTheme(pszThemeFileName,
                                 (pszColorName && *pszColorName) ? pszColorName : NULL,
                                 (pszSizeName && *pszSizeName) ? pszSizeName : NULL,
                                 &pFile);
    if (FAILED(hr))
        return hr;

    *phThemeFile = (HTHEMEFILE)pFile;
    return S_OK;
}

HRESULT WINAPI CloseThemeFile(HTHEMEFILE hThemeFile)
{
    CThemeFile* pFile = (CThemeFile*)hThemeFile;

    if (!pFile)
        return E_INVALIDARG;

    pFile->Release();
    return S_OK;
}

/* A nonzero last argument attaches the handle to the window like OpenThemeData */
HTHEME
WINAPI
OpenThemeDataFromFile(
    _In_ HTHEMEFILE hThemeFile,
    _In_opt_ HWND hwnd,
    _In_opt_ LPCWSTR pszClassList,
    _In_ DWORD fClient)
{
    CThemeFile* pFile = (CThemeFile*)hThemeFile;

    if (!pFile)
        return NULL;

    if (hwnd && !IsWindow(hwnd))
    {
        SetLastError((DWORD)E_HANDLE);
        return NULL;
    }

    return OpenThemeFromFile(pFile, hwnd, pszClassList ? pszClassList : L"globals",
                             fClient ? 0 : OTD_NONCLIENT);
}

HRESULT WINAPI CheckThemeSignature(LPCWSTR pszThemeFileName)
{
    CPeModule mod;
    HRESULT hr = mod.Open(pszThemeFileName);

    return hr;
}

}
