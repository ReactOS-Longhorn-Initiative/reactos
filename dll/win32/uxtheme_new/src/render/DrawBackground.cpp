/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme background drawing
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "../api/ThemeApi.hpp"
#include "../image/DrawInfo.hpp"
#include "../model/Tmt.hpp"

class CImageDC
{
public:
    CImageDC() : m_hdc(NULL), m_hbm(NULL), m_hbmOld(NULL) { }
    ~CImageDC() { Free(); }

    HRESULT Create(HDC hdcCompat, const CUxImage* pBackground)
    {
        BITMAPINFO bmi;
        void* pvBits = NULL;

        Free();

        m_hdc = CreateCompatibleDC(hdcCompat);
        if (!m_hdc)
            return MakeErrorLast();

        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = pBackground->Width();
        bmi.bmiHeader.biHeight = -pBackground->Height();
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        m_hbm = CreateDIBSection(m_hdc, &bmi, DIB_RGB_COLORS, &pvBits, NULL, 0);
        if (!m_hbm || !pvBits)
        {
            Free();
            return E_OUTOFMEMORY;
        }

        memcpy(pvBits, pBackground->Bits(),
               (SIZE_T)pBackground->Height() * (SIZE_T)pBackground->Stride());

        m_hbmOld = (HBITMAP)SelectObject(m_hdc, m_hbm);
        return S_OK;
    }

    HDC Get() const { return m_hdc; }

    void Free()
    {
        if (m_hdc)
        {
            if (m_hbmOld)
                SelectObject(m_hdc, m_hbmOld);
            DeleteDC(m_hdc);
            m_hdc = NULL;
            m_hbmOld = NULL;
        }
        if (m_hbm)
        {
            DeleteObject(m_hbm);
            m_hbm = NULL;
        }
    }

private:
    CImageDC(const CImageDC&);
    CImageDC& operator=(const CImageDC&);

    HDC     m_hdc;
    HBITMAP m_hbm;
    HBITMAP m_hbmOld;
};

static HRESULT
DrawImageRegion(
    _In_ BOOL tile,
    _In_ HDC hdcDst,
    _In_ const RECT* prcDst,
    _In_ HDC hdcSrc,
    _In_ const RECT* prcSrc)
{
    const BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    int width = prcSrc->right - prcSrc->left;
    int height = prcSrc->bottom - prcSrc->top;

    if (IsRectEmpty(prcDst) || IsRectEmpty(prcSrc))
        return S_OK;

    if (!tile)
    {
        return GdiAlphaBlend(hdcDst, prcDst->left, prcDst->top,
                             prcDst->right - prcDst->left, prcDst->bottom - prcDst->top,
                             hdcSrc, prcSrc->left, prcSrc->top, width, height, blend) ? S_OK : E_FAIL;
    }

    for (LONG y = prcDst->top; y < prcDst->bottom; )
    {
        LONG cy = min(height, prcDst->bottom - y);
        for (LONG x = prcDst->left; x < prcDst->right; )
        {
            LONG cx = min(width, prcDst->right - x);
            if (!GdiAlphaBlend(hdcDst, x, y, cx, cy, hdcSrc, prcSrc->left, prcSrc->top, cx, cy, blend))
                return E_FAIL;
            x += cx;
        }
        y += cy;
    }
    return S_OK;
}

static VOID
AlignImage(
    _In_ const UXDRAWINFO* info,
    _In_ const RECT* src,
    _In_ const RECT* dst,
    _Out_ RECT* aligned)
{
    LONG width = src->right - src->left;
    LONG height = src->bottom - src->top;
    LONG cx = dst->right - dst->left;
    LONG cy = dst->bottom - dst->top;

    if (info->fUniformSizing && (width > cx || height > cy))
    {
        if ((LONGLONG)width * cy > (LONGLONG)height * cx)
            height = max(1, MulDiv(height, cx, width));
        else
            width = max(1, MulDiv(width, cy, height));
    }

    width = min(cx, width);
    height = min(cy, height);
    LONG x = dst->left;
    LONG y = dst->top;
    if (info->eHAlign == HA_CENTER)
        x += (cx - width) / 2;
    else if (info->eHAlign == HA_RIGHT)
        x += cx - width;
    if (info->eVAlign == VA_CENTER)
        y += (cy - height) / 2;
    else if (info->eVAlign == VA_BOTTOM)
        y += cy - height;

    SetRect(aligned, x, y, x + width, y + height);
}

static HRESULT
DrawImageNineGrid(
    _In_ BOOL tile,
    _In_ const MARGINS* pmSizingMargins,
    _In_ HDC hdcDst,
    _In_ const RECT* prcDst,
    _In_ HDC hdcSrc,
    _In_ const RECT* prcSrc)
{
    HRESULT hr;
    MARGINS mSrc = *pmSizingMargins;
    MARGINS mDst;
    int cxDst = prcDst->right - prcDst->left;
    int cyDst = prcDst->bottom - prcDst->top;
    int cxSrc = prcSrc->right - prcSrc->left;
    int cySrc = prcSrc->bottom - prcSrc->top;
    int ix, iy;
    int rgxDst[4], rgyDst[4], rgxSrc[4], rgySrc[4];

    if (mSrc.cxLeftWidth + mSrc.cxRightWidth > cxSrc &&
        mSrc.cxLeftWidth + mSrc.cxRightWidth > 0)
    {
        int cxTotal = mSrc.cxLeftWidth + mSrc.cxRightWidth;
        mSrc.cxLeftWidth = MulDiv(mSrc.cxLeftWidth, cxSrc, cxTotal);
        mSrc.cxRightWidth = cxSrc - mSrc.cxLeftWidth;
    }
    if (mSrc.cyTopHeight + mSrc.cyBottomHeight > cySrc &&
        mSrc.cyTopHeight + mSrc.cyBottomHeight > 0)
    {
        int cyTotal = mSrc.cyTopHeight + mSrc.cyBottomHeight;
        mSrc.cyTopHeight = MulDiv(mSrc.cyTopHeight, cySrc, cyTotal);
        mSrc.cyBottomHeight = cySrc - mSrc.cyTopHeight;
    }

    mDst = mSrc;

    if (mDst.cxLeftWidth + mDst.cxRightWidth > cxDst &&
        mDst.cxLeftWidth + mDst.cxRightWidth > 0)
    {
        int cxTotal = mDst.cxLeftWidth + mDst.cxRightWidth;
        mDst.cxLeftWidth = MulDiv(mDst.cxLeftWidth, cxDst, cxTotal);
        mDst.cxRightWidth = cxDst - mDst.cxLeftWidth;
    }
    if (mDst.cyTopHeight + mDst.cyBottomHeight > cyDst &&
        mDst.cyTopHeight + mDst.cyBottomHeight > 0)
    {
        int cyTotal = mDst.cyTopHeight + mDst.cyBottomHeight;
        mDst.cyTopHeight = MulDiv(mDst.cyTopHeight, cyDst, cyTotal);
        mDst.cyBottomHeight = cyDst - mDst.cyTopHeight;
    }

    rgxDst[0] = prcDst->left;
    rgxDst[1] = prcDst->left + mDst.cxLeftWidth;
    rgxDst[2] = prcDst->right - mDst.cxRightWidth;
    rgxDst[3] = prcDst->right;

    rgyDst[0] = prcDst->top;
    rgyDst[1] = prcDst->top + mDst.cyTopHeight;
    rgyDst[2] = prcDst->bottom - mDst.cyBottomHeight;
    rgyDst[3] = prcDst->bottom;

    rgxSrc[0] = prcSrc->left;
    rgxSrc[1] = prcSrc->left + mSrc.cxLeftWidth;
    rgxSrc[2] = prcSrc->right - mSrc.cxRightWidth;
    rgxSrc[3] = prcSrc->right;

    rgySrc[0] = prcSrc->top;
    rgySrc[1] = prcSrc->top + mSrc.cyTopHeight;
    rgySrc[2] = prcSrc->bottom - mSrc.cyBottomHeight;
    rgySrc[3] = prcSrc->bottom;

    for (iy = 0; iy < 3; iy++)
    {
        for (ix = 0; ix < 3; ix++)
        {
            RECT rcD, rcS;

            rcD.left = rgxDst[ix];
            rcD.right = rgxDst[ix + 1];
            rcD.top = rgyDst[iy];
            rcD.bottom = rgyDst[iy + 1];

            rcS.left = rgxSrc[ix];
            rcS.right = rgxSrc[ix + 1];
            rcS.top = rgySrc[iy];
            rcS.bottom = rgySrc[iy + 1];

            hr = DrawImageRegion(tile, hdcDst, &rcD, hdcSrc, &rcS);
            if (FAILED(hr))
                return hr;
        }
    }

    return S_OK;
}


static HRESULT
DrawBorderFill(
    _In_ HDC hdc,
    _In_ const RECT* prc,
    _In_ const UXDRAWINFO* pInfo)
{
    HBRUSH hbr;
    RECT rc = *prc;

    if (pInfo->eBgType == BT_NONE)
        return S_OK;

    if (pInfo->eFillType == FT_SOLID)
    {
        hbr = CreateSolidBrush(pInfo->crFill);
        if (hbr)
        {
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);
        }
    }
    else
    {
        UXGAP("FILLTYPE gradient/tile - area left unpainted");
    }

    if (pInfo->eBorderType == BT_RECT && pInfo->iBorderSize > 0)
    {
        hbr = CreateSolidBrush(pInfo->crBorder);
        if (hbr)
        {
            RECT rcEdge;
            int cb = pInfo->iBorderSize;

            rcEdge = rc; rcEdge.bottom = rcEdge.top + cb;    FillRect(hdc, &rcEdge, hbr);
            rcEdge = rc; rcEdge.top = rcEdge.bottom - cb;    FillRect(hdc, &rcEdge, hbr);
            rcEdge = rc; rcEdge.right = rcEdge.left + cb;    FillRect(hdc, &rcEdge, hbr);
            rcEdge = rc; rcEdge.left = rcEdge.right - cb;    FillRect(hdc, &rcEdge, hbr);

            DeleteObject(hbr);
        }
    }

    return S_OK;
}

static HRESULT
DrawImagePart(
    _In_ HDC hdc,
    _In_ const UXDRAWINFO* info,
    _In_ const CUxImage* image,
    _In_ const RECT* dst,
    _In_ BOOL glyph)
{
    CImageDC dc;
    HRESULT hr = dc.Create(hdc, image);
    if (FAILED(hr))
        return hr;

    const RECT* src = glyph ? &info->rcGlyphSrc : &info->rcBackgroundSrc;
    if (glyph || info->eSizingType == ST_TRUESIZE)
    {
        RECT aligned;
        AlignImage(info, src, dst, &aligned);
        return DrawImageRegion(FALSE, hdc, &aligned, dc.Get(), src);
    }

    BOOL tile = info->eSizingType == ST_TILE;
    if (info->fSizingMargins)
        return DrawImageNineGrid(tile, &info->mSizingMargins, hdc, dst, dc.Get(), src);
    return DrawImageRegion(tile, hdc, dst, dc.Get(), src);
}

extern "C" {

HRESULT
WINAPI
DrawThemeBackgroundEx(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pRect,
    _In_opt_ const DTBGOPTS* pOptions)
{
    THEMEHANDLE* theme = ValidateThemeHandle(hTheme);
    UXDRAWINFO info;
    CUxImage* background;
    CUxImage* glyph;
    int saved = 0;

    if (!theme || !theme->pFile)
        return E_HANDLE;
    if (!pRect)
        return E_POINTER;
    if (pOptions && pOptions->dwSize < sizeof(*pOptions))
        return E_INVALIDARG;
    if (IsRectEmpty(pRect))
        return S_OK;

    HRESULT hr = UxResolveDrawInfo(theme->pFile, theme->iClass, iPartId, iStateId,
                                    &info, &background, &glyph);
    if (FAILED(hr))
        return hr;

    if (pOptions && (pOptions->dwFlags & DTBG_CLIPRECT))
    {
        const RECT* clip = &pOptions->rcClip;
        saved = SaveDC(hdc);
        if (!saved)
            return MakeErrorLast();
        if (IntersectClipRect(hdc, clip->left, clip->top, clip->right, clip->bottom) == ERROR)
        {
            RestoreDC(hdc, saved);
            return E_FAIL;
        }
    }

    if (background)
        hr = DrawImagePart(hdc, &info, background, pRect, FALSE);
    else if (info.eBgType == BT_BORDERFILL)
        hr = DrawBorderFill(hdc, pRect, &info);

    if (SUCCEEDED(hr) && glyph)
        hr = DrawImagePart(hdc, &info, glyph, pRect, TRUE);

    if (saved)
        RestoreDC(hdc, saved);
    return hr;
}

HRESULT
WINAPI
DrawThemeBackground(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pRect,
    _In_opt_ const RECT* pClipRect)
{
    DTBGOPTS opts = {sizeof(opts), DTBG_CLIPRECT, {0, 0, 0, 0}};
    if (pClipRect)
        opts.rcClip = *pClipRect;
    return DrawThemeBackgroundEx(hTheme, hdc, iPartId, iStateId, pRect, pClipRect ? &opts : NULL);
}

HRESULT
WINAPI
GetThemeBackgroundRegion(
    _In_ HTHEME hTheme,
    _In_opt_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pRect,
    _Out_ HRGN* pRegion)
{
    THEMEHANDLE* p;
    UXDRAWINFO info;
    CUxImage* pBackground = NULL;
    HRESULT hr;
    int cx, cy;

    if (!pRect || !pRegion)
        return E_POINTER;

    *pRegion = NULL;

    p = ValidateThemeHandle(hTheme);
    if (!p || !p->pFile)
        return E_HANDLE;

    cx = pRect->right - pRect->left;
    cy = pRect->bottom - pRect->top;
    if (cx <= 0 || cy <= 0)
        return E_INVALIDARG;

    hr = UxResolveDrawInfo(p->pFile, p->iClass, iPartId, iStateId, &info, &pBackground, NULL);

    if (FAILED(hr) || !pBackground || info.eBgType != BT_IMAGEFILE)
    {
        *pRegion = CreateRectRgnIndirect(pRect);
        return *pRegion ? S_OK : E_OUTOFMEMORY;
    }

    {
        HDC hdcRef = hdc ? hdc : GetDC(NULL);
        HDC hdcMem = NULL;
        HBITMAP hbm = NULL;
        HGDIOBJ hOld = NULL;
        void* pvBits = NULL;
        BITMAPINFO bmi;
        int nThreshold;

        if (!hdcRef)
            return MakeErrorLast();

        {
            const CThemeProperty* pProp = p->pFile->ResolveProperty(
                p->iClass, iPartId, iStateId, TMT_ALPHATHRESHOLD);
            nThreshold = pProp ? pProp->value.GetInt() : 0;
        }

        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = cx;
        bmi.bmiHeader.biHeight = -cy;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        hdcMem = CreateCompatibleDC(hdcRef);
        if (hdcMem)
            hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &pvBits, NULL, 0);

        if (hbm && pvBits)
        {
            RECT rcDraw = { 0, 0, cx, cy };

            hOld = SelectObject(hdcMem, hbm);
            memset(pvBits, 0, (SIZE_T)cx * cy * 4);

            hr = DrawThemeBackground(hTheme, hdcMem, iPartId, iStateId, &rcDraw, NULL);
            GdiFlush();

            if (SUCCEEDED(hr))
            {
                int cRectsMax = cx * cy / 2 + 8;
                SIZE_T cbData = sizeof(RGNDATAHEADER) + (SIZE_T)cRectsMax * sizeof(RECT);
                RGNDATA* prd = (RGNDATA*)ThemeHeapAlloc(0, cbData);

                if (prd)
                {
                    RECT* prc = (RECT*)prd->Buffer;
                    int cRects = 0;
                    int x, y;

                    for (y = 0; y < cy; y++)
                    {
                        const BYTE* pRow = (const BYTE*)pvBits + (SIZE_T)y * cx * 4;
                        x = 0;
                        while (x < cx)
                        {
                            int xStart;

                            while (x < cx && pRow[x * 4 + 3] <= nThreshold)
                                x++;
                            if (x >= cx)
                                break;

                            xStart = x;
                            while (x < cx && pRow[x * 4 + 3] > nThreshold)
                                x++;

                            if (cRects < cRectsMax)
                            {
                                prc[cRects].left   = pRect->left + xStart;
                                prc[cRects].top    = pRect->top + y;
                                prc[cRects].right  = pRect->left + x;
                                prc[cRects].bottom = pRect->top + y + 1;
                                cRects++;
                            }
                        }
                    }

                    memset(&prd->rdh, 0, sizeof(prd->rdh));
                    prd->rdh.dwSize = sizeof(RGNDATAHEADER);
                    prd->rdh.iType = RDH_RECTANGLES;
                    prd->rdh.nCount = cRects;
                    prd->rdh.nRgnSize = cRects * sizeof(RECT);
                    prd->rdh.rcBound = *pRect;

                    if (cRects > 0)
                        *pRegion = ExtCreateRegion(NULL,
                                                   (DWORD)(sizeof(RGNDATAHEADER) +
                                                           cRects * sizeof(RECT)),
                                                   prd);

                    ThemeHeapFree(prd);
                }
            }

            SelectObject(hdcMem, hOld);
        }

        if (hbm)
            DeleteObject(hbm);
        if (hdcMem)
            DeleteDC(hdcMem);
        if (!hdc)
            ReleaseDC(NULL, hdcRef);
    }

    if (!*pRegion)
        *pRegion = CreateRectRgnIndirect(pRect);

    return *pRegion ? S_OK : E_OUTOFMEMORY;
}

HRESULT
WINAPI
GetThemePartSize(
    _In_ HTHEME hTheme,
    _In_opt_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_opt_ RECT* prc,
    _In_ THEMESIZE eSize,
    _Out_ SIZE* psz)
{
    THEMEHANDLE* theme = ValidateThemeHandle(hTheme);
    UXDRAWINFO info;
    CUxImage* background;
    CUxImage* glyph;

    if (!psz)
        return E_POINTER;
    if (!theme || !theme->pFile)
        return E_HANDLE;
    if (eSize != TS_MIN && eSize != TS_TRUE && eSize != TS_DRAW)
        return E_INVALIDARG;

    HRESULT hr = UxResolveDrawInfo(theme->pFile, theme->iClass, iPartId, iStateId,
                                    &info, &background, &glyph);
    if (FAILED(hr))
        return hr;

    if (info.eBgType == BT_BORDERFILL && eSize != TS_DRAW)
    {
        int size = 2 * info.iBorderSize;
        psz->cx = psz->cy = eSize == TS_TRUE ? size + 1 : max(1, size);
    }
    else if (eSize == TS_MIN)
    {
        const MARGINS* m = &info.mContentMargins;
        psz->cx = max(1, m->cxLeftWidth + m->cxRightWidth);
        psz->cy = max(1, m->cyTopHeight + m->cyBottomHeight);
    }
    else if (background || glyph)
    {
        const RECT* bg = &info.rcBackgroundSrc;
        const RECT* fg = &info.rcGlyphSrc;
        psz->cx = max(bg->right - bg->left, fg->right - fg->left);
        psz->cy = max(bg->bottom - bg->top, fg->bottom - fg->top);
    }
    else if (prc)
    {
        psz->cx = prc->right - prc->left;
        psz->cy = prc->bottom - prc->top;
    }
    else
    {
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }

    return S_OK;
}

static HRESULT
GetBackgroundMargins(
    _In_ HTHEME hTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _Out_ MARGINS* pMargins)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);
    CUxImage* pImage = NULL;
    UXDRAWINFO info;

    ZeroMemory(pMargins, sizeof(*pMargins));
    if (!p || !p->pFile)
        return E_HANDLE;

    /* The margins are filled in even when the image itself cannot be found */
    UxResolveDrawInfo(p->pFile, p->iClass, iPartId, iStateId, &info, &pImage, NULL);
    *pMargins = info.mContentMargins;
    return S_OK;
}

HRESULT
WINAPI
GetThemeBackgroundContentRect(
    _In_ HTHEME hTheme,
    _In_opt_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pBoundingRect,
    _Out_ RECT* pContentRect)
{
    MARGINS m;
    HRESULT hr;

    UNREFERENCED_PARAMETER(hdc);

    if (!pBoundingRect || !pContentRect)
        return E_POINTER;

    hr = GetBackgroundMargins(hTheme, iPartId, iStateId, &m);
    if (FAILED(hr))
        return hr;

    pContentRect->left = pBoundingRect->left + m.cxLeftWidth;
    pContentRect->top = pBoundingRect->top + m.cyTopHeight;
    pContentRect->right = pBoundingRect->right - m.cxRightWidth;
    pContentRect->bottom = pBoundingRect->bottom - m.cyBottomHeight;
    return S_OK;
}

HRESULT
WINAPI
GetThemeBackgroundExtent(
    _In_ HTHEME hTheme,
    _In_opt_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pContentRect,
    _Out_ RECT* pExtentRect)
{
    MARGINS m;
    HRESULT hr;

    UNREFERENCED_PARAMETER(hdc);

    if (!pContentRect || !pExtentRect)
        return E_POINTER;

    hr = GetBackgroundMargins(hTheme, iPartId, iStateId, &m);
    if (FAILED(hr))
        return hr;

    pExtentRect->left = pContentRect->left - m.cxLeftWidth;
    pExtentRect->top = pContentRect->top - m.cyTopHeight;
    pExtentRect->right = pContentRect->right + m.cxRightWidth;
    pExtentRect->bottom = pContentRect->bottom + m.cyBottomHeight;
    return S_OK;
}

BOOL
WINAPI
IsThemeBackgroundPartiallyTransparent(
    _In_ HTHEME hTheme,
    _In_ int iPartId,
    _In_ int iStateId)
{
    THEMEHANDLE* theme = ValidateThemeHandle(hTheme);
    UXDRAWINFO info;
    CUxImage* image;

    if (!theme || !theme->pFile)
        return FALSE;

    if (FAILED(UxResolveDrawInfo(theme->pFile, theme->iClass, iPartId, iStateId,
                                 &info, &image, NULL)))
        return FALSE;

    if (info.eBgType == BT_NONE)
        return TRUE;
    if (!image)
        return FALSE;
    if (info.fTransparent)
        return TRUE;

    const RECT* cell = &info.rcBackgroundSrc;
    for (LONG y = cell->top; y < cell->bottom; y++)
    {
        const BYTE* row = image->Bits() + (SIZE_T)y * image->Stride();
        for (LONG x = cell->left; x < cell->right; x++)
        {
            if (row[4 * x + 3] != 255)
                return TRUE;
        }
    }
    return FALSE;
}

}
