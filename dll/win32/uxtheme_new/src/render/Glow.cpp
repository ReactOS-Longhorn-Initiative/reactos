/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Composited text and the glow drawn behind it
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "../api/ThemeApi.hpp"
#include "Glow.hpp"
#include "GlowGamma.h"

/* Packed BGRA lanes: blue and red in one word pair, green and alpha in the other */
#define UX_LANE_MASK    0x00FF00FFu
#define UX_LANE_ROUND   0x00800080u

/* Scales two 8 bit lanes by a / 255 with rounding */
static inline DWORD
ScaleLanes(
    _In_ DWORD dwLanes,
    _In_ DWORD a)
{
    DWORD t = a * dwLanes + UX_LANE_ROUND;

    return t + ((t >> 8) & UX_LANE_MASK);
}

/* Multiplies a BGRA pixel by a; the alpha byte becomes a, or a + 1 from the rounding */
static inline DWORD
PremultiplyPixel(
    _In_ DWORD dwPixel,
    _In_ DWORD a)
{
    DWORD dwEven = ScaleLanes(dwPixel & UX_LANE_MASK, a);
    DWORD dwOdd = ScaleLanes(((dwPixel >> 8) & 0xFF) | 0x01000000, a);

    return (dwOdd & ~UX_LANE_MASK) | ((dwEven >> 8) & UX_LANE_MASK);
}

/* Scales every byte of a premultiplied pixel by a */
static inline DWORD
ScalePixel(
    _In_ DWORD dwPixel,
    _In_ DWORD a)
{
    DWORD dwEven = ScaleLanes(dwPixel & UX_LANE_MASK, a);
    DWORD dwOdd = ScaleLanes((dwPixel >> 8) & UX_LANE_MASK, a);

    return (dwOdd & ~UX_LANE_MASK) | ((dwEven >> 8) & UX_LANE_MASK);
}

static inline DWORD
PremultiplySample(
    _In_ DWORD dwPixel)
{
    DWORD a = dwPixel >> 24;

    if (a == 0xFF)
        return dwPixel;
    if (!a)
        return 0;
    return PremultiplyPixel(dwPixel, a);
}

static inline DWORD
UnpremultiplySample(
    _In_ DWORD dwPixel)
{
    DWORD a = dwPixel >> 24;
    DWORD b, g, r;

    if (a == 0 || a == 0xFF)
        return dwPixel;

    b = (BYTE)(255 * (dwPixel & 0xFF) / a);
    g = (BYTE)(255 * ((dwPixel >> 8) & 0xFF) / a);
    r = (BYTE)(255 * ((dwPixel >> 16) & 0xFF) / a);
    return (a << 24) | (r << 16) | (g << 8) | b;
}

/*
 * Running box filter along a line of n samples, in place. Each output is the
 * mean of the next cRadius samples, so the line drifts toward its start.
 */
static void
BoxFilterLine(
    _Inout_ DWORD* pdw,
    _In_ UINT n,
    _In_ UINT cStep,
    _In_ UINT cRadius)
{
    UINT cHead = min(cRadius, n);
    DWORD dwSum = 0;
    UINT i;

    for (i = 0; i < cHead; i++)
        dwSum += pdw[i * cStep];

    i = 0;
    if (cRadius < n)
    {
        for (; i < n - cRadius; i++)
        {
            dwSum += pdw[(i + cRadius) * cStep] - pdw[i * cStep];
            pdw[i * cStep] = dwSum / cRadius;
        }
    }

    for (; i < n; i++)
    {
        dwSum -= pdw[i * cStep];
        pdw[i * cStep] = dwSum / cRadius;
    }
}

/*
 * Grows the text mask by one pixel up and left, blurs it twice in each
 * direction, then turns the result into glow colored pixels.
 */
static void
BlurGlowMask(
    _Inout_ DWORD* pGlow,
    _In_ UINT cx,
    _In_ UINT cy,
    _In_ UINT cStride,
    _In_ COLORREF crGlow,
    _In_ UINT nRadius,
    _In_ UINT nIntensity,
    _In_ BOOL fPremultiply)
{
    DWORD dwColor = RGB(GetBValue(crGlow), GetGValue(crGlow), GetRValue(crGlow));
    UINT x, y;

    for (y = 1; y < cy; y++)
    {
        DWORD* pRow = pGlow + y * cStride;
        DWORD* pAbove = pRow - cStride;

        for (x = 1; x < cx; x++)
        {
            if (pRow[x])
            {
                pRow[x] = nIntensity;
                pRow[x - 1] = nIntensity;
                pAbove[x] = nIntensity;
                pAbove[x - 1] = nIntensity;
            }
        }
    }

    for (UINT iPass = 0; iPass < 2; iPass++)
    {
        for (y = 0; y < cy; y++)
            BoxFilterLine(pGlow + y * cStride, cx, 1, nRadius);
        for (x = 0; x < cx; x++)
            BoxFilterLine(pGlow + x, cy, cStride, nRadius);
    }

    for (y = 0; y < cy; y++)
    {
        DWORD* pRow = pGlow + y * cStride;

        for (x = 0; x < cx; x++)
        {
            DWORD a = min(pRow[x], (DWORD)0xFF);

            if (!fPremultiply)
                pRow[x] = (a << 24) | dwColor;
            else if (a == 0xFF)
                pRow[x] = 0xFF000000 | dwColor;
            else if (a)
                pRow[x] = PremultiplyPixel(dwColor, a);
            else
                pRow[x] = 0;
        }
    }
}

/* Lays the glow over the target bits with source over blending */
static void
BlendGlowOver(
    _Inout_ DWORD* pDst,
    _In_ int xDst,
    _In_ int yDst,
    _In_ int cxDst,
    _In_ int cyDst,
    _In_ const DWORD* pSrc,
    _In_ int cxSrc,
    _In_ int cySrc,
    _In_ int cSrcStride,
    _In_ BOOL fPremultiply)
{
    int xSrc = (xDst < 0) ? -xDst : 0;
    int ySrc = (yDst < 0) ? -yDst : 0;
    int cx, cy, x, y;

    xDst = max(xDst, 0);
    yDst = max(yDst, 0);
    cx = min(cxSrc - xSrc, cxDst - xDst);
    cy = min(cySrc - ySrc, cyDst - yDst);
    if (cx <= 0 || cy <= 0)
        return;

    for (y = 0; y < cy; y++)
    {
        const DWORD* ps = pSrc + (ySrc + y) * cSrcStride + xSrc;
        DWORD* pd = pDst + (yDst + y) * cxDst + xDst;

        for (x = 0; x < cx; x++)
        {
            DWORD dwInv = 0xFF - (ps[x] >> 24);

            if (fPremultiply)
                pd[x] = ps[x] + ScalePixel(pd[x], dwInv);
            else
                pd[x] = UnpremultiplySample(ps[x] + ScalePixel(PremultiplySample(pd[x]), dwInv));
        }
    }
}

/*
 * The glow shape is the text mask moved down and right by nRadius + 1, so
 * after the blur pulls it back it sits centered under the text.
 */
static HRESULT
DrawGlowBehindText(
    _In_ HDC hdc,
    _Inout_ DWORD* pDst,
    _In_ int xDst,
    _In_ int yDst,
    _In_ int cxDst,
    _In_ int cyDst,
    _In_ UINT cxBuffer,
    _In_ UINT cyBuffer,
    _In_ UINT nRadius,
    _In_ const DWORD* pText,
    _In_ UINT cTextStride,
    _In_ COLORREF crGlow,
    _In_ UINT nIntensity,
    _In_ BOOL fPremultiply)
{
    DWORD dwLayout = GetLayout(hdc);
    DWORD* pGlow;
    UINT x, y;

    /* The target is addressed in device pixels, so mirroring is switched off meanwhile */
    if (dwLayout & LAYOUT_RTL)
        SetLayout(hdc, 0);

    pGlow = (DWORD*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)cxBuffer * cyBuffer * sizeof(*pGlow));
    if (pGlow)
    {
        for (y = nRadius + 1; y < cyBuffer; y++)
        {
            const DWORD* pTextRow = pText + (y - nRadius - 1) * cTextStride;
            DWORD* pGlowRow = pGlow + y * cxBuffer;

            for (x = nRadius + 1; x < cxBuffer; x++)
            {
                if ((pTextRow[x - nRadius - 1] & 0x00FFFFFF) != 0x00FFFFFF)
                    pGlowRow[x] = 0xFF;
            }
        }

        BlurGlowMask(pGlow, cxBuffer, cyBuffer, cxBuffer, crGlow, nRadius, nIntensity, fPremultiply);
        BlendGlowOver(pDst, xDst, yDst, cxDst, cyDst, pGlow, cxBuffer, cyBuffer, cxBuffer, fPremultiply);
        HeapFree(GetProcessHeap(), 0, pGlow);
    }

    if (dwLayout & LAYOUT_RTL)
        SetLayout(hdc, dwLayout);

    return pGlow ? S_OK : E_OUTOFMEMORY;
}

/*
 * Puts crText on the target wherever the black on white scratch text is dark.
 * Coverage goes through a gamma ramp picked by how bright the text color is.
 */
static void
BlendTextCoverage(
    _Inout_ DWORD* pDst,
    _In_ int xDst,
    _In_ int yDst,
    _In_ int cxDst,
    _In_ int cyDst,
    _In_ const DWORD* pText,
    _In_ int cxText,
    _In_ int cyText,
    _In_ int cTextStride,
    _In_ COLORREF crText)
{
    int rText = GetRValue(crText);
    int gText = GetGValue(crText);
    int bText = GetBValue(crText);
    int iLuma = (rText + 2 * gText + bText) >> 2;
    int iRamp = 9 * iLuma / 255;
    int xSrc = (xDst < 0) ? -xDst : 0;
    int ySrc = (yDst < 0) ? -yDst : 0;
    int cx, cy, x, y;

    xDst = max(xDst, 0);
    yDst = max(yDst, 0);
    cx = min(cxText - xSrc, cxDst - xDst);
    cy = min(cyText - ySrc, cyDst - yDst);
    if (cx <= 0 || cy <= 0)
        return;

    for (y = 0; y < cy; y++)
    {
        const BYTE* ps = (const BYTE*)(pText + (ySrc + y) * cTextStride + xSrc);
        BYTE* pd = (BYTE*)(pDst + (yDst + y) * cxDst + xDst);

        for (x = 0; x < cx; x++, ps += 4, pd += 4)
        {
            int iCover = (BYTE)~((ps[0] + 2 * ps[1] + ps[2]) >> 2);

            if (!iCover)
                continue;

            if (iRamp)
            {
                const BYTE* pRamp = c_rgTextGammaRamps[iRamp - 1][iCover];
                iCover = pRamp[0] + ((iLuma * pRamp[1]) >> 8);
            }

            pd[2] = (BYTE)(pd[2] + iCover * (rText - pd[2]) / 255);
            pd[1] = (BYTE)(pd[1] + iCover * (gText - pd[1]) / 255);
            pd[0] = (BYTE)(pd[0] + iCover * (bText - pd[0]) / 255);
            pd[3] = (BYTE)(pd[3] + iCover * (255 - pd[3]) / 255);
        }
    }
}

/* Top-down black on white scratch bitmap the text is drawn into */
struct UXTEXTSCRATCH
{
    HDC hdc;
    HBITMAP hbm;
    HGDIOBJ hbmOld;
    DWORD* pBits;
};

static BOOL
CreateTextScratch(
    _In_ HDC hdc,
    _In_ int cx,
    _In_ int cy,
    _Out_ UXTEXTSCRATCH* pScratch)
{
    BITMAPINFO bmi;

    ZeroMemory(pScratch, sizeof(*pScratch));
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = cx;
    bmi.bmiHeader.biHeight = -cy;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    pScratch->hdc = CreateCompatibleDC(hdc);
    if (!pScratch->hdc)
        return FALSE;

    pScratch->hbm = CreateDIBSection(pScratch->hdc, &bmi, DIB_RGB_COLORS, (void**)&pScratch->pBits, NULL, 0);
    if (!pScratch->hbm)
    {
        DeleteDC(pScratch->hdc);
        return FALSE;
    }

    pScratch->hbmOld = SelectObject(pScratch->hdc, pScratch->hbm);
    return TRUE;
}

static void
DestroyTextScratch(
    _In_ UXTEXTSCRATCH* pScratch)
{
    SelectObject(pScratch->hdc, pScratch->hbmOld);
    DeleteObject(pScratch->hbm);
    DeleteDC(pScratch->hdc);
}

static HRESULT
MeasureTextWithGlow(
    _In_ HDC hdc,
    _In_ HGDIOBJ hFont,
    _In_ PCWSTR pszText,
    _In_ UINT cch,
    _Inout_ RECT* pRect,
    _In_ DWORD dwFlags,
    _In_ UINT nGlowSize,
    _In_opt_ DTT_CALLBACK_PROC pfnDrawText,
    _In_ LPARAM lParam)
{
    HDC hdcMeasure = CreateCompatibleDC(hdc);
    HGDIOBJ hOldFont;
    RECT rc;

    if (!hdcMeasure)
        return E_OUTOFMEMORY;

    rc = *pRect;
    InflateRect(&rc, -(int)nGlowSize, -(int)nGlowSize);
    hOldFont = SelectObject(hdcMeasure, hFont);
    if (pfnDrawText)
        pfnDrawText(hdcMeasure, (LPWSTR)pszText, (int)cch, &rc, dwFlags, lParam);
    else
        DrawTextW(hdcMeasure, pszText, (int)cch, &rc, dwFlags & ~DT_MODIFYSTRING);
    InflateRect(&rc, (int)nGlowSize, (int)nGlowSize);
    *pRect = rc;
    SelectObject(hdcMeasure, hOldFont);
    DeleteDC(hdcMeasure);
    return S_OK;
}

extern "C" {

/*
 * Draws text onto the 32bpp DIB selected into hdc so it carries real alpha,
 * with an optional blurred glow behind it. For RTL DCs pRect comes back in
 * the device coordinates the text was placed at.
 */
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
    _In_ LPARAM lParam)
{
    UXTEXTSCRATCH Scratch;
    DIBSECTION ds;
    HGDIOBJ hFont;
    HGDIOBJ hbmTarget;
    HGDIOBJ hOldFont;
    RECT rcBuffer;
    RECT rcText;
    DWORD dwLayout;
    int cxText, cyText;
    int xDst, yDst;

    if ((pRect->right == pRect->left || pRect->bottom == pRect->top) && !(dwFlags & DT_CALCRECT))
        return S_OK;

    hFont = GetCurrentObject(hdc, OBJ_FONT);
    if (!hFont)
        return E_FAIL;

    if (dwFlags & DT_CALCRECT)
        return MeasureTextWithGlow(hdc, hFont, pszText, cch, pRect, dwFlags, nGlowSize, pfnDrawText, lParam);

    if (!hdc || !pszText)
        return E_INVALIDARG;

    ZeroMemory(&ds, sizeof(ds));
    hbmTarget = GetCurrentObject(hdc, OBJ_BITMAP);
    if (!hbmTarget || !GetObjectW(hbmTarget, sizeof(ds), &ds) ||
        ds.dsBm.bmBitsPixel != 32 || !ds.dsBm.bmBits ||
        ds.dsBm.bmWidth <= 0 || ds.dsBm.bmHeight <= 0)
    {
        return E_INVALIDARG;
    }

    cxText = pRect->right - pRect->left;
    cyText = pRect->bottom - pRect->top;
    SetRect(&rcBuffer, 0, 0, cxText + 2 * (int)nGlowSize, cyText + 2 * (int)nGlowSize);
    SetRect(&rcText, (int)nGlowSize, (int)nGlowSize, cxText + (int)nGlowSize, cyText + (int)nGlowSize);

    if (rcBuffer.right <= 0 || rcBuffer.bottom <= 0 ||
        !CreateTextScratch(hdc, rcBuffer.right, rcBuffer.bottom, &Scratch))
    {
        return E_FAIL;
    }

    SetBkMode(Scratch.hdc, TRANSPARENT);

    dwLayout = GetLayout(hdc);
    if (dwLayout & LAYOUT_RTL)
    {
        POINT ptWindow = { 0, 0 };
        POINT ptViewport = { 0, 0 };

        /* Mirrored DCs place the text from the right edge of the target bitmap */
        SetLayout(Scratch.hdc, LAYOUT_RTL);
        GetWindowOrgEx(hdc, &ptWindow);
        GetViewportOrgEx(hdc, &ptViewport);
        pRect->right = ds.dsBm.bmWidth + ptWindow.x - pRect->left - ptViewport.x;
        pRect->left = pRect->right - cxText;
        xDst = pRect->left - (int)nGlowSize;
        yDst = ptViewport.y + pRect->top - ptWindow.y - (int)nGlowSize;
    }
    else
    {
        POINT ptOrigin = { 0, 0 };

        LPtoDP(hdc, &ptOrigin, 1);
        xDst = ptOrigin.x + pRect->left - (int)nGlowSize;
        yDst = ptOrigin.y + pRect->top - (int)nGlowSize;
    }

    hOldFont = SelectObject(Scratch.hdc, hFont);
    FillRect(Scratch.hdc, &rcBuffer, (HBRUSH)GetStockObject(WHITE_BRUSH));
    if (pfnDrawText)
        pfnDrawText(Scratch.hdc, (LPWSTR)pszText, (int)cch, &rcText, dwFlags, lParam);
    else
        DrawTextW(Scratch.hdc, pszText, (int)cch, &rcText, dwFlags & ~DT_MODIFYSTRING);
    GdiFlush();

    if (nGlowSize)
    {
        DrawGlowBehindText(hdc, (DWORD*)ds.dsBm.bmBits, xDst, yDst, ds.dsBm.bmWidth, ds.dsBm.bmHeight,
                           (UINT)rcBuffer.right, (UINT)rcBuffer.bottom, nGlowSize,
                           Scratch.pBits, (UINT)rcBuffer.right, crGlow, nGlowIntensity, fPreMultiply);
    }

    BlendTextCoverage((DWORD*)ds.dsBm.bmBits, xDst, yDst, ds.dsBm.bmWidth, ds.dsBm.bmHeight,
                      Scratch.pBits, rcBuffer.right, rcBuffer.bottom, rcBuffer.right, crText);

    SelectObject(Scratch.hdc, hOldFont);
    DestroyTextScratch(&Scratch);
    return S_OK;
}

} /* extern "C" */
