/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme text drawing
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "../api/ThemeApi.hpp"
#include "../api/UxCtrl.hpp"
#include "../image/DrawInfo.hpp"
#include "../load/PeModule.hpp"
#include "../model/Tmt.hpp"
#include "Glow.hpp"

/* Text effects a part asks for, before any DTTOPTS override */
struct UXTEXTSTYLE
{
    COLORREF crText;
    COLORREF crBorder;
    COLORREF crShadow;
    COLORREF crGlow;
    POINT ptShadowOffset;
    int iShadowType;
    int iBorderSize;
    int iGlowSize;
    int iGlowIntensity;
    BOOL fHasTextColor;
    BOOL fApplyOverlay;
    BOOL fComposited;
    BOOL fItalic;
};

/* One draw call: the text, the working rect and the DC text color to put back */
struct UXTEXTDRAW
{
    HDC hdc;
    LPWSTR pszText;
    int cch;
    UINT uFormat;
    RECT rc;
    BOOL fColorSaved;
    COLORREF crSaved;
};

static HFONT CreatePartFont(CThemeFile* pFile, int iClass, int iPartId,
                            int iStateId, HDC hdc, int iFontPropId)
{
    const CThemeProperty* pProp;
    const LOGFONTW* plf;
    LOGFONTW lf;

    pProp = pFile->ResolveProperty(iClass, iPartId, iStateId,
                                   iFontPropId ? iFontPropId : TMT_FONT);
    if (!pProp)
        return NULL;

    plf = pProp->value.GetFont();
    if (!plf)
        return NULL;

    lf = *plf;

    if (hdc)
    {
        int nDpi = GetDeviceCaps(hdc, LOGPIXELSY);
        if (nDpi > 0 && nDpi != 96)
            lf.lfHeight = MulDiv(lf.lfHeight, nDpi, 96);
    }

    return CreateFontIndirectW(&lf);
}

static const CThemeProperty*
FindTextProperty(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId)
{
    return pTheme->pFile->ResolveProperty(pTheme->iClass, iPartId, iStateId, iPropId);
}

static COLORREF
TextColorOr(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId,
    _In_ COLORREF crDefault)
{
    const CThemeProperty* pProp = FindTextProperty(pTheme, iPartId, iStateId, iPropId);

    return pProp ? pProp->value.GetColor() : crDefault;
}

static int
TextIntOr(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId,
    _In_ int iDefault)
{
    const CThemeProperty* pProp = FindTextProperty(pTheme, iPartId, iStateId, iPropId);

    return pProp ? pProp->value.GetInt() : iDefault;
}

/* Shadow and border colors only count when the part also names their size */
static VOID
LoadTextStyle(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _Out_ UXTEXTSTYLE* pStyle)
{
    const CThemeProperty* pProp;

    ZeroMemory(pStyle, sizeof(*pStyle));
    pProp = FindTextProperty(pTheme, iPartId, iStateId, TMT_TEXTCOLOR);
    if (pProp)
    {
        pStyle->crText = pProp->value.GetColor();
        pStyle->fHasTextColor = TRUE;
    }


    pProp = FindTextProperty(pTheme, iPartId, iStateId, TMT_TEXTSHADOWOFFSET);
    if (pProp)
    {
        pStyle->ptShadowOffset = pProp->value.GetPosition();
        pStyle->crShadow = TextColorOr(pTheme, iPartId, iStateId, TMT_TEXTSHADOWCOLOR, RGB(0, 0, 0));
        pStyle->iShadowType = TextIntOr(pTheme, iPartId, iStateId, TMT_TEXTSHADOWTYPE, TST_NONE);
    }

    pProp = FindTextProperty(pTheme, iPartId, iStateId, TMT_TEXTBORDERSIZE);
    if (pProp)
    {
        pStyle->iBorderSize = pProp->value.GetInt();
        pStyle->crBorder = TextColorOr(pTheme, iPartId, iStateId, TMT_TEXTBORDERCOLOR, RGB(0, 0, 0));
        pStyle->fApplyOverlay = TextIntOr(pTheme, iPartId, iStateId, TMT_TEXTAPPLYOVERLAY, FALSE);
    }

    pStyle->iGlowSize = TextIntOr(pTheme, iPartId, iStateId, TMT_TEXTGLOWSIZE, 0);
    pStyle->iGlowIntensity = TextIntOr(pTheme, iPartId, iStateId, TMT_GLOWINTENSITY, 0);
    pStyle->crGlow = TextColorOr(pTheme, iPartId, iStateId, TMT_GLOWCOLOR, RGB(255, 255, 255));
    pStyle->fItalic = TextIntOr(pTheme, iPartId, iStateId, TMT_TEXTITALIC, FALSE);
    pStyle->fComposited = TextIntOr(pTheme, iPartId, iStateId, TMT_COMPOSITED, FALSE);

    /* A glow size alone does nothing unless the part is composited or asks for the glow */
    if (!pStyle->fComposited && !TextIntOr(pTheme, iPartId, iStateId, TMT_TEXTGLOW, FALSE))
        pStyle->iGlowSize = 0;
}

static VOID
ApplyTextOptions(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const DTTOPTS* pOptions,
    _Inout_ UXTEXTSTYLE* pStyle)
{
    DWORD dwFlags = pOptions->dwFlags;

    if (dwFlags & DTT_TEXTCOLOR)
    {
        pStyle->crText = pOptions->crText;
        pStyle->fHasTextColor = TRUE;
    }

    if (dwFlags & DTT_BORDERCOLOR)
        pStyle->crBorder = pOptions->crBorder;
    if (dwFlags & DTT_SHADOWCOLOR)
        pStyle->crShadow = pOptions->crShadow;
    if (dwFlags & DTT_SHADOWTYPE)
        pStyle->iShadowType = pOptions->iTextShadowType;
    if (dwFlags & DTT_SHADOWOFFSET)
        pStyle->ptShadowOffset = pOptions->ptShadowOffset;
    if (dwFlags & DTT_BORDERSIZE)
        pStyle->iBorderSize = pOptions->iBorderSize;

    if (dwFlags & DTT_COLORPROP)
    {
        const CThemeProperty* pProp = FindTextProperty(pTheme, iPartId, iStateId, pOptions->iColorPropId);
        if (pProp)
        {
            pStyle->crText = pProp->value.GetColor();
            pStyle->fHasTextColor = TRUE;
        }
    }

    if (dwFlags & DTT_APPLYOVERLAY)
        pStyle->fApplyOverlay = pOptions->fApplyOverlay;
    if (dwFlags & DTT_GLOWSIZE)
        pStyle->iGlowSize = pOptions->iGlowSize;
}

/**
 * @brief Picks the font for the text: a DTTOPTS font property first, then the part's
 * font, then an italic copy of the DC font when the part asks for TEXTITALIC.
 */
static HFONT
CreateTextFont(
    _In_ const THEMEHANDLE* pTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_opt_ const DTTOPTS* pOptions,
    _In_ BOOL fItalic)
{
    const CThemeProperty* pProp;
    LOGFONTW lf;

    if (pOptions && (pOptions->dwFlags & DTT_FONTPROP))
    {
        /* A missing property still makes a font, from an empty LOGFONT */
        ZeroMemory(&lf, sizeof(lf));
        pProp = FindTextProperty(pTheme, iPartId, iStateId, pOptions->iFontPropId);
        if (pProp && pProp->value.GetFont())
        {
            int nDpi = GetDeviceCaps(hdc, LOGPIXELSY);

            lf = *pProp->value.GetFont();
            if (nDpi > 0 && nDpi != 96)
                lf.lfHeight = MulDiv(lf.lfHeight, nDpi, 96);
        }
        return CreateFontIndirectW(&lf);
    }

    if (FindTextProperty(pTheme, iPartId, iStateId, TMT_FONT))
        return CreatePartFont(pTheme->pFile, pTheme->iClass, iPartId, iStateId, hdc, 0);

    if (fItalic)
    {
        ZeroMemory(&lf, sizeof(lf));
        if (GetObjectW(GetCurrentObject(hdc, OBJ_FONT), sizeof(lf), &lf) == sizeof(lf))
        {
            lf.lfItalic = TRUE;
            return CreateFontIndirectW(&lf);
        }
    }

    return NULL;
}

/* Composited text needs a 32bpp DIB section to blend into */
static BOOL
IsCompositedTarget(
    _In_ HDC hdc)
{
    HGDIOBJ hbm = GetCurrentObject(hdc, OBJ_BITMAP);
    DIBSECTION ds;

    ZeroMemory(&ds, sizeof(ds));
    if (!hbm || !GetObjectW(hbm, sizeof(ds), &ds))
        return FALSE;

    return ds.dsBm.bmBitsPixel == 32 && ds.dsBm.bmBits != NULL;
}

static VOID
UseTextColor(
    _Inout_ UXTEXTDRAW* pDraw,
    _In_ COLORREF cr)
{
    COLORREF crOld = SetTextColor(pDraw->hdc, cr);

    if (!pDraw->fColorSaved)
    {
        pDraw->crSaved = crOld;
        pDraw->fColorSaved = TRUE;
    }
}

static HRESULT
DrawTextPass(
    _Inout_ UXTEXTDRAW* pDraw,
    _In_ COLORREF cr)
{
    UseTextColor(pDraw, cr);
    if (!DrawTextExW(pDraw->hdc, pDraw->pszText, pDraw->cch, &pDraw->rc, pDraw->uFormat, NULL))
        return MakeErrorLast();

    return S_OK;
}

/**
 * @brief Paints the TEXTGLOW backdrop behind the measured text.
 * The rect is aligned the way the text will be, then grown by the glow size.
 */
static VOID
DrawGlowBackdrop(
    _Inout_ UXTEXTDRAW* pDraw,
    _In_ const RECT* pBounds,
    _In_ int iGlowSize)
{
    HTHEME hGlow = OpenThemeData(NULL, L"TEXTGLOW");
    int cxText, cyText;
    RECT* prc = &pDraw->rc;

    if (!hGlow)
        return;

    *prc = *pBounds;
    if (DrawTextExW(pDraw->hdc, pDraw->pszText, pDraw->cch, prc, pDraw->uFormat | DT_CALCRECT, NULL))
    {
        cxText = prc->right - prc->left;
        cyText = prc->bottom - prc->top;

        /* The centering math is unsigned, so text wider than the box lands far to the right */
        if (pDraw->uFormat & DT_RIGHT)
            prc->left = pBounds->right - cxText;
        else if (pDraw->uFormat & DT_CENTER)
            prc->left = pBounds->left + (int)((UINT)(pBounds->right - pBounds->left - cxText) >> 1);
        else
            prc->left = pBounds->left;
        prc->right = prc->left + cxText;

        if (pDraw->uFormat & DT_BOTTOM)
            prc->top = pBounds->bottom - cyText;
        else if (pDraw->uFormat & DT_VCENTER)
            prc->top = pBounds->top + (int)((UINT)(pBounds->bottom - pBounds->top - cyText) >> 1);
        else
            prc->top = pBounds->top;
        prc->bottom = prc->top + cyText;

        InflateRect(prc, iGlowSize, iGlowSize);
        DrawThemeBackground(hGlow, pDraw->hdc, 1, 0, prc, NULL);
    }

    CloseThemeData(hGlow);
}

/* Outlines the glyphs with a geometric pen and fills them as one path */
static HRESULT
DrawBorderedText(
    _Inout_ UXTEXTDRAW* pDraw,
    _In_ const UXTEXTSTYLE* pStyle)
{
    LOGBRUSH lb;
    HPEN hPen;
    HBRUSH hBrush;
    HGDIOBJ hOldPen;
    HGDIOBJ hOldBrush;
    HRESULT hr = S_OK;

    if (!BeginPath(pDraw->hdc))
        return MakeErrorLast();

    lb.lbStyle = BS_SOLID;
    lb.lbColor = pStyle->crBorder;
    lb.lbHatch = 0;
    hPen = ExtCreatePen(PS_GEOMETRIC, (DWORD)pStyle->iBorderSize, &lb, 0, NULL);
    if (!hPen)
    {
        hr = MakeErrorLast();
        AbortPath(pDraw->hdc);
        return hr;
    }

    hOldPen = SelectObject(pDraw->hdc, hPen);
    if (pStyle->fHasTextColor)
        hBrush = CreateSolidBrush(pStyle->fApplyOverlay ? pStyle->crBorder : pStyle->crText);

    if (pStyle->fHasTextColor && hBrush)
    {
        hOldBrush = SelectObject(pDraw->hdc, hBrush);
        if (DrawTextExW(pDraw->hdc, pDraw->pszText, pDraw->cch, &pDraw->rc, pDraw->uFormat, NULL))
        {
            EndPath(pDraw->hdc);
            StrokeAndFillPath(pDraw->hdc);
        }
        else
        {
            hr = MakeErrorLast();
            AbortPath(pDraw->hdc);
        }
        SelectObject(pDraw->hdc, hOldBrush);
        DeleteObject(hBrush);
    }
    else
    {
        AbortPath(pDraw->hdc);
    }

    SelectObject(pDraw->hdc, hOldPen);
    DeleteObject(hPen);
    if (FAILED(hr))
        return hr;

    /* With an overlay the fill was the border color, so the text goes on top */
    if (pStyle->fApplyOverlay)
        return DrawTextPass(pDraw, pStyle->fHasTextColor
            ? pStyle->crText
            : GetTextColor(pDraw->hdc)
        );

    return S_OK;
}

/** @brief GDI text path: shadow first, then a bordered or plain text pass. */
static HRESULT
DrawStyledText(
    _Inout_ UXTEXTDRAW* pDraw,
    _In_ const RECT* pBounds,
    _In_ const UXTEXTSTYLE* pStyle)
{
    const UXCTRLFUNCS* pFuncs;
    HRESULT hr;

    COLORREF crText = pStyle->fHasTextColor
        ? pStyle->crText
        : GetTextColor(pDraw->hdc)
    ;

    if (pStyle->iShadowType == TST_CONTINUOUS)
    {
        hr = UxEnsureCtrlLoaded(&pFuncs);
        if (FAILED(hr))
            return hr;

        pDraw->rc = *pBounds;
        pFuncs->pfnDrawShadowText(pDraw->hdc, pDraw->pszText, (UINT)pDraw->cch, &pDraw->rc, pDraw->uFormat,
                                  crText, pStyle->crShadow,
                                  pStyle->ptShadowOffset.x, pStyle->ptShadowOffset.y);

        if (pStyle->fApplyOverlay)
            return DrawTextPass(pDraw, crText);
        return S_OK;
    }

    /* A single shadow is the text again, offset; its bottom edge stays put */
    if (pStyle->iShadowType != TST_NONE)
    {
        SetRect(&pDraw->rc,
                pBounds->left + pStyle->ptShadowOffset.x,
                pBounds->top + pStyle->ptShadowOffset.y,
                pBounds->right + pStyle->ptShadowOffset.x,
                pBounds->bottom);
        UseTextColor(pDraw, pStyle->crShadow);
        if (!DrawTextExW(pDraw->hdc, pDraw->pszText, pDraw->cch, &pDraw->rc, pDraw->uFormat, NULL))
            return MakeErrorLast();
    }

    pDraw->rc = *pBounds;
    if (pStyle->iBorderSize)
        return DrawBorderedText(pDraw, pStyle);

    return DrawTextPass(pDraw, crText);
}

static HRESULT
DrawTextInternal(
    _In_ const THEMEHANDLE* pTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_reads_opt_(cch) LPCWSTR pszText,
    _In_ int cch,
    _In_ DWORD dwFlags,
    _Inout_ RECT* pRect,
    _In_opt_ const DTTOPTS* pOptions)
{
    UXTEXTSTYLE Style;
    UXTEXTDRAW Draw;
    BOOL fComposited = FALSE;
    HFONT hFont;
    HGDIOBJ hOldFont = NULL;
    int nOldBkMode;
    HRESULT hr;

    ZeroMemory(&Draw, sizeof(Draw));
    Draw.hdc = hdc;
    Draw.pszText = (LPWSTR)pszText;
    Draw.cch = cch;
    Draw.uFormat = dwFlags & ~DT_MODIFYSTRING;

    nOldBkMode = SetBkMode(hdc, TRANSPARENT);

    LoadTextStyle(pTheme, iPartId, iStateId, &Style);
    if (pOptions)
    {
        ApplyTextOptions(pTheme, iPartId, iStateId, pOptions, &Style);
        fComposited = (pOptions->dwFlags & DTT_COMPOSITED) != 0;
    }

    hFont = CreateTextFont(pTheme, hdc, iPartId, iStateId, pOptions, Style.fItalic);
    if (hFont)
        hOldFont = SelectObject(hdc, hFont);

    if (Style.fComposited || fComposited)
        fComposited = (Draw.uFormat & DT_CALCRECT) || IsCompositedTarget(hdc);

    if (fComposited)
    {
        BOOL fCallback = pOptions && (pOptions->dwFlags & DTT_CALLBACK);

        Draw.rc = *pRect;
        hr = DrawTextWithGlow(hdc, pszText, (UINT)cch, &Draw.rc, Draw.uFormat, Style.crText, Style.crGlow,
                              (UINT)Style.iGlowSize, (UINT)Style.iGlowIntensity, TRUE,
                              fCallback ? pOptions->pfnDrawTextCallback : NULL,
                              fCallback ? pOptions->lParam : 0);
        if (SUCCEEDED(hr))
            hr = S_OK;
    }
    else
    {
        if (Style.iGlowSize)
            DrawGlowBackdrop(&Draw, pRect, Style.iGlowSize);

        hr = DrawStyledText(&Draw, pRect, &Style);
    }

    SetBkMode(hdc, nOldBkMode);
    if (Draw.fColorSaved)
        SetTextColor(hdc, Draw.crSaved);
    if (hFont)
    {
        SelectObject(hdc, hOldFont);
        DeleteObject(hFont);
    }

    if (SUCCEEDED(hr) && pOptions && (pOptions->dwFlags & DTT_CALCRECT))
        *pRect = Draw.rc;

    return hr;
}

/* A string may be NULL only when no characters are asked for */
static BOOL
IsTextArgumentValid(
    _In_opt_ LPCWSTR pszText,
    _In_ int cch)
{
    return pszText || cch == 0;
}

extern "C" {

HRESULT
WINAPI
DrawThemeText(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_reads_opt_(cchText) LPCWSTR pszText,
    _In_ int cchText,
    _In_ DWORD dwTextFlags,
    _In_ DWORD dwTextFlags2,
    _In_ const RECT* pRect)
{
    THEMEHANDLE* pTheme;
    RECT rc;

    UNREFERENCED_PARAMETER(dwTextFlags2);

    if (!hdc)
        return E_HANDLE;

    if (!IsTextArgumentValid(pszText, cchText) || !pRect)
        return E_POINTER;

    pTheme = ValidateThemeHandle(hTheme);
    if (!pTheme || !pTheme->pFile)
        return E_HANDLE;

    rc = *pRect;
    return DrawTextInternal(pTheme, hdc, iPartId, iStateId, pszText, cchText, dwTextFlags, &rc, NULL);
}

HRESULT
WINAPI
DrawThemeTextEx(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_reads_opt_(cchText) LPCWSTR pszText,
    _In_ int cchText,
    _In_ DWORD dwTextFlags,
    _Inout_ RECT* pRect,
    _In_opt_ const DTTOPTS* pOptions)
{
    THEMEHANDLE* pTheme;

    if (!hdc)
        return E_HANDLE;

    if (!IsTextArgumentValid(pszText, cchText) || !pRect)
        return E_POINTER;

    /* Sizes from the Vista layout up to one with the callback fields are accepted */
    if (pOptions &&
        (pOptions->dwSize < FIELD_OFFSET(DTTOPTS, pfnDrawTextCallback) || pOptions->dwSize > sizeof(*pOptions)))
    {
        return E_FAIL;
    }

    pTheme = ValidateThemeHandle(hTheme);
    if (!pTheme || !pTheme->pFile)
        return E_HANDLE;

    return DrawTextInternal(pTheme, hdc, iPartId, iStateId, pszText, cchText, dwTextFlags, pRect, pOptions);
}

HRESULT
WINAPI
GetThemeTextExtent(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_reads_(iCharCount) LPCWSTR pszText,
    _In_ int iCharCount,
    _In_ DWORD dwTextFlags,
    _In_opt_ const RECT* pBoundingRect,
    _Out_ RECT* pExtentRect)
{
    THEMEHANDLE* p;
    HFONT hFont;
    HGDIOBJ hFontOld = NULL;
    RECT rc;

    if (!pszText || !pExtentRect)
        return E_POINTER;

    p = ValidateThemeHandle(hTheme);
    if (!p || !p->pFile)
        return E_HANDLE;

    if (pBoundingRect)
        rc = *pBoundingRect;
    else
        SetRect(&rc, 0, 0, 0x00FFFFFF, 0x00FFFFFF);

    hFont = CreatePartFont(p->pFile, p->iClass, iPartId, iStateId, hdc, 0);
    if (hFont)
        hFontOld = SelectObject(hdc, hFont);

    DrawTextW(hdc, pszText, iCharCount < 0 ? -1 : iCharCount, &rc,
              dwTextFlags | DT_CALCRECT);

    if (hFont)
    {
        SelectObject(hdc, hFontOld);
        DeleteObject(hFont);
    }

    *pExtentRect = rc;
    return S_OK;
}

HRESULT
WINAPI
GetThemeTextMetrics(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _Out_ TEXTMETRICW* ptm)
{
    THEMEHANDLE* p;
    HFONT hFont;
    HGDIOBJ hFontOld = NULL;
    BOOL fOk;

    if (!ptm)
        return E_POINTER;

    p = ValidateThemeHandle(hTheme);
    if (!p || !p->pFile)
        return E_HANDLE;

    hFont = CreatePartFont(p->pFile, p->iClass, iPartId, iStateId, hdc, 0);
    if (hFont)
        hFontOld = SelectObject(hdc, hFont);

    fOk = GetTextMetricsW(hdc, ptm);

    if (hFont)
    {
        SelectObject(hdc, hFontOld);
        DeleteObject(hFont);
    }

    return fOk ? S_OK : MakeErrorLast();
}

} /* extern "C" */
