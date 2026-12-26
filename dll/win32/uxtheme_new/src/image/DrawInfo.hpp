/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Part and state image resolution
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"
#include "../model/ThemeFile.hpp"
#include "CImageCache.hpp"

enum UXTRANSPARENCY {
    UXT_NONE        = 0,
    UXT_CHROMAKEY   = 1,
    UXT_ALPHABLEND  = 2,
};

struct UXDRAWINFO
{
    BGTYPE      eBgType;
    SIZINGTYPE  eSizingType;
    IMAGELAYOUT eImageLayout;
    GLYPHTYPE   eGlyphType;
    HALIGN      eHAlign;
    VALIGN      eVAlign;
    int         iImageCount;

    BOOL        fSizingMargins;
    MARGINS     mSizingMargins;
    MARGINS     mContentMargins;
    BOOL        fUniformSizing;
    BOOL        fMirrorImage;

    RECT        rcBackgroundSrc;
    RECT        rcGlyphSrc;

    UXTRANSPARENCY eBackgroundTransparency;
    COLORREF    crBackgroundChromaKey;
    UXTRANSPARENCY eGlyphTransparency;
    COLORREF    crGlyphChromaKey;

    BORDERTYPE  eBorderType;
    COLORREF    crBorder;
    int         iBorderSize;

    FILLTYPE    eFillType;
    COLORREF    crFill;
};

HRESULT
UxResolveDrawInfo(
    _In_ CThemeFile* pFile,
    _In_ int iClass,
    _In_ int iPartId,
    _In_ int iStateId,
    _Out_ UXDRAWINFO* pInfo,
    _Outptr_result_maybenull_ CUxImage** ppBackground,
    _Outptr_opt_result_maybenull_ CUxImage** ppGlyph);
