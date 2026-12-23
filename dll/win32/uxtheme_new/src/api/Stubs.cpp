/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Unimplemented exports
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"

#include <uxundoc.h>

extern "C" {
HRESULT WINAPI HitTestThemeBackground(HTHEME hTheme, HDC hdc, int iPartId, int iStateId,
                                      DWORD dwOptions, const RECT* pRect, HRGN hrgn,
                                      POINT ptTest, WORD* pwHitTestCode)
{
    UXSTUB();
    (void)hTheme; (void)hdc; (void)iPartId; (void)iStateId; (void)dwOptions;
    (void)pRect; (void)hrgn; (void)ptTest; (void)pwHitTestCode;
    return E_NOTIMPL;
}

HRESULT WINAPI GetThemeTransitionDuration(HTHEME hTheme, int iPartId, int iStateIdFrom,
                                          int iStateIdTo, int iPropId, DWORD* pdwDuration)
{
    UXSTUB();
    (void)hTheme; (void)iPartId; (void)iStateIdFrom; (void)iStateIdTo;
    (void)iPropId; (void)pdwDuration;
    return E_NOTIMPL;
}

HRESULT WINAPI EnableTheming(BOOL fEnable)
{
    UXSTUB();
    (void)fEnable;
    return E_NOTIMPL;
}

DWORD WINAPI QueryThemeServices(void)
{
    UXSTUB();
    return 0;
}

HRESULT WINAPI ParseThemeIniFile(LPCWSTR pszIniFileName, LPWSTR pszUnknown,
                                 PARSETHEMEINIFILEPROC callback, LPVOID lpData)
{
    UXSTUB();
    (void)pszIniFileName; (void)pszUnknown; (void)callback; (void)lpData;
    return E_NOTIMPL;
}

HRESULT WINAPI GetThemeParseErrorInfo(PPARSE_ERROR_INFO pInfo)
{
    UXSTUB();
    (void)pInfo;
    return E_NOTIMPL;
}

}
