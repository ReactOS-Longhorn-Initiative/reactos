/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Composited text with an optional glow
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"

extern "C"
HRESULT
WINAPI
DrawTextWithGlow(
    _In_ HDC hdc,
    _In_reads_(cch) PCWSTR pszText,
    _In_ UINT cch,
    _Inout_ RECT* pRect,
    _In_ DWORD dwFlags,
    _In_ COLORREF crText,
    _In_ COLORREF crGlow,
    _In_ UINT nGlowSize,
    _In_ UINT nGlowIntensity,
    _In_ BOOL fPreMultiply,
    _In_opt_ DTT_CALLBACK_PROC pfnDrawText,
    _In_ LPARAM lParam);
