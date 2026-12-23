/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Common controls v6 entry points used by theme drawing
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"
#include <commctrl.h>

typedef BOOL (WINAPI *PFN_UX_IMAGELIST_DRAWINDIRECT)(_In_ IMAGELISTDRAWPARAMS* pimldp);
typedef int (WINAPI *PFN_UX_DRAWSHADOWTEXT)(_In_ HDC hdc,
                                            _In_reads_(cch) LPCWSTR pszText,
                                            _In_ UINT cch,
                                            _In_ RECT* prc,
                                            _In_ DWORD dwFlags,
                                            _In_ COLORREF crText,
                                            _In_ COLORREF crShadow,
                                            _In_ int ixOffset,
                                            _In_ int iyOffset);

struct UXCTRLFUNCS
{
    PFN_UX_IMAGELIST_DRAWINDIRECT pfnImageListDrawIndirect;
    PFN_UX_DRAWSHADOWTEXT pfnDrawShadowText;
};

void UxCtrlProcessAttach(void);
void UxCtrlProcessDetach(void);

HRESULT
UxEnsureCtrlLoaded(
    _Outptr_ const UXCTRLFUNCS** ppFuncs);
