/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Per-window theme association
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"
#include "../load/ThemeLoader.hpp"

#include <uxundoc.h>

extern "C" ATOM atWindowTheme;
extern "C" ATOM atSubAppName;
extern "C" ATOM atSubIdList;
extern "C" ATOM atDialogThemeEnabled;

extern "C" BOOL CALLBACK UXTHEME_broadcast_theme_changed(HWND hWnd, LPARAM enable);

static HRESULT SetWindowStringProperty(HWND hwnd, ATOM atProp, LPCWSTR pszValue)
{
    LPWSTR pszOld;

    if (!atProp)
        return E_UNEXPECTED;

    pszOld = (LPWSTR)GetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atProp));

    if (pszValue && *pszValue)
    {
        int cch = (int)wcslen(pszValue) + 1;
        LPWSTR pszNew = (LPWSTR)ThemeHeapAlloc(0, (SIZE_T)cch * sizeof(WCHAR));

        if (!pszNew)
            return E_OUTOFMEMORY;

        memcpy(pszNew, pszValue, (SIZE_T)cch * sizeof(WCHAR));

        if (!SetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atProp), pszNew))
        {
            ThemeHeapFree(pszNew);
            return MakeErrorLast();
        }
    }
    else
    {
        RemovePropW(hwnd, (LPCWSTR)MAKEINTATOM(atProp));
    }

    ThemeHeapFree(pszOld);
    return S_OK;
}

extern "C" {

HRESULT WINAPI SetWindowTheme(HWND hwnd, LPCWSTR pszSubAppName, LPCWSTR pszSubIdList)
{
    HRESULT hr;

    if (!IsWindow(hwnd))
        return E_HANDLE;

    hr = SetWindowStringProperty(hwnd, atSubAppName, pszSubAppName);
    if (FAILED(hr))
        return hr;

    hr = SetWindowStringProperty(hwnd, atSubIdList, pszSubIdList);
    if (FAILED(hr))
        return hr;

    UXTHEME_broadcast_theme_changed(hwnd, TRUE);
    return S_OK;
}

HRESULT WINAPI EnableThemeDialogTexture(HWND hwnd, DWORD dwFlags)
{
    static const WCHAR szTab[] = L"Tab";

    if (!IsWindow(hwnd))
        return E_HANDLE;

    if (!SetPropW(hwnd, (LPCWSTR)MAKEINTATOM(atDialogThemeEnabled),
                  UlongToHandle(dwFlags | 0x80000000)))
    {
        return MakeErrorLast();
    }

    if (dwFlags & ETDT_USETABTEXTURE)
        return SetWindowTheme(hwnd, NULL, szTab);

    return S_OK;
}

BOOL WINAPI IsThemeDialogTextureEnabled(HWND hwnd)
{
    DWORD dwFlags = HandleToUlong(GetPropW(hwnd,
                                           (LPCWSTR)MAKEINTATOM(atDialogThemeEnabled)));

    if (dwFlags == 0)
        return FALSE;

    return (dwFlags & ETDT_ENABLE) && !(dwFlags & ETDT_DISABLE);
}

#define UX_PROP_PARENT_PAINTING    0xA915

#ifndef DTPB_WINDOWDC
#define DTPB_WINDOWDC               0x00000001
#endif

HRESULT
WINAPI
DrawThemeParentBackgroundEx(
    _In_ HWND hwnd,
    _In_ HDC hdc,
    _In_ DWORD dwFlags,
    _In_opt_ const RECT* prc)
{
    HWND hParent;
    HRGN hrgnSaved;
    RECT rc;
    POINT ptOrg;
    BOOL fRestoreClip = FALSE;
    int nClip;

    if (!IsWindow(hwnd) || !hdc)
        return E_HANDLE;

    hParent = GetParent(hwnd);
    if (!hParent)
        return S_OK;

    /* The parent is already painting for one of its children */
    if ((ULONG_PTR)GetPropW(hParent, (LPCWSTR)MAKEINTATOM(UX_PROP_PARENT_PAINTING)) & 1)
        return S_FALSE;

    hrgnSaved = CreateRectRgn(0, 0, 1, 1);
    nClip = hrgnSaved ? GetClipRgn(hdc, hrgnSaved) : -1;
    if (nClip == -1)
    {
        HRESULT hr = HRESULT_FROM_WIN32(GetLastError());

        if (FAILED(hr) && (dwFlags || prc))
        {
            if (hrgnSaved)
                DeleteObject(hrgnSaved);
            return hr;
        }
    }
    else
    {
        if (nClip == 0)
        {
            DeleteObject(hrgnSaved);
            hrgnSaved = NULL;
        }
        fRestoreClip = TRUE;
    }

    if (prc)
        IntersectClipRect(hdc, prc->left, prc->top, prc->right, prc->bottom);

    if (dwFlags & DTPB_WINDOWDC)
    {
        GetWindowRect(hwnd, &rc);
        MapWindowPoints(NULL, hParent, (LPPOINT)&rc, 2);
    }
    else
    {
        GetClientRect(hwnd, &rc);
        MapWindowPoints(hwnd, hParent, (LPPOINT)&rc, 2);
    }

    SetPropW(hParent, (LPCWSTR)MAKEINTATOM(UX_PROP_PARENT_PAINTING), (HANDLE)1);

    OffsetViewportOrgEx(hdc, -rc.left, -rc.top, &ptOrg);
    SendMessageW(hParent, WM_ERASEBKGND, (WPARAM)hdc, 0);
    SendMessageW(hParent, WM_PRINTCLIENT, (WPARAM)hdc, PRF_CLIENT);
    SetViewportOrgEx(hdc, ptOrg.x, ptOrg.y, NULL);

    RemovePropW(hParent, (LPCWSTR)MAKEINTATOM(UX_PROP_PARENT_PAINTING));

    if (fRestoreClip)
        SelectClipRgn(hdc, hrgnSaved);
    if (hrgnSaved)
        DeleteObject(hrgnSaved);

    return S_OK;
}

HRESULT
WINAPI
DrawThemeParentBackground(
    _In_ HWND hwnd,
    _In_ HDC hdc,
    _In_opt_ RECT* prc)
{
    return DrawThemeParentBackgroundEx(hwnd, hdc, 0, prc);
}

}
