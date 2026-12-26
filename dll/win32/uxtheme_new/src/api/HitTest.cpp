/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Hit testing against a themed background
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"
#include "../image/DrawInfo.hpp"
#include "../model/Tmt.hpp"

/* A zero left or top margin opposite a nonzero one means that side has no band at all */
#define UX_HTTB_ONESIDED_MARGINS    0x0400

/* Answers a side test gives: the side's code when inside its band, else the fallback */
typedef WORD (*PFN_UX_SIDE_TEST)(_In_ const RECT* prc, _In_ const SIZE* pBand, _In_ POINT pt, _In_ WORD wOutside);

static WORD
LeftSide(
    _In_ const RECT* prc,
    _In_ const SIZE* pBand,
    _In_ POINT pt,
    _In_ WORD wOutside)
{
    return (pt.x <= prc->left + pBand->cx) ? (WORD)HTLEFT : wOutside;
}

static WORD
RightSide(
    _In_ const RECT* prc,
    _In_ const SIZE* pBand,
    _In_ POINT pt,
    _In_ WORD wOutside)
{
    return (pt.x >= prc->right - pBand->cx) ? (WORD)HTRIGHT : wOutside;
}

static WORD
TopSide(
    _In_ const RECT* prc,
    _In_ const SIZE* pBand,
    _In_ POINT pt,
    _In_ WORD wOutside)
{
    return (pt.y <= prc->top + pBand->cy) ? (WORD)HTTOP : wOutside;
}

static WORD
BottomSide(
    _In_ const RECT* prc,
    _In_ const SIZE* pBand,
    _In_ POINT pt,
    _In_ WORD wOutside)
{
    return (pt.y >= prc->bottom - pBand->cy) ? (WORD)HTBOTTOM : wOutside;
}

/* The grab band for resizing: padded border, edge and frame */
static VOID
GetResizeBand(
    _Out_ SIZE* pBand)
{
    int cxPadded = GetSystemMetrics(SM_CXPADDEDBORDER);

    pBand->cx = cxPadded + GetSystemMetrics(SM_CXEDGE) + GetSystemMetrics(SM_CXFRAME);
    pBand->cy = cxPadded + GetSystemMetrics(SM_CYEDGE) + GetSystemMetrics(SM_CYFRAME);
}

/**
 * @brief Tests a corner made of two sides.
 * A point in only one side's band still counts as the corner when it is within a
 * scroll bar's width of the other side.
 */
static WORD
CornerTest(
    _In_ PFN_UX_SIDE_TEST pfnFirst,
    _In_ PFN_UX_SIDE_TEST pfnSecond,
    _In_ const RECT* prc,
    _In_ POINT pt,
    _In_ WORD wCorner,
    _In_ WORD wOutside)
{
    SIZE Band;
    SIZE Near;
    WORD wFirst;
    WORD wSecond;

    GetResizeBand(&Band);
    Near.cx = GetSystemMetrics(SM_CXVSCROLL);
    Near.cy = GetSystemMetrics(SM_CYHSCROLL);

    wFirst = pfnFirst(prc, &Band, pt, wOutside);
    wSecond = pfnSecond(prc, &Band, pt, wOutside);

    if (wFirst != wOutside && wSecond != wOutside)
        return wCorner;

    if (wFirst == wOutside && wSecond == wOutside)
        return wOutside;

    if (wFirst != wOutside)
        return (pfnSecond(prc, &Near, pt, wFirst) == wFirst) ? wFirst : wCorner;

    return (pfnFirst(prc, &Near, pt, wSecond) == wSecond) ? wSecond : wCorner;
}

static WORD
SideTest(
    _In_ PFN_UX_SIDE_TEST pfnSide,
    _In_ const RECT* prc,
    _In_ POINT pt,
    _In_ WORD wOutside)
{
    SIZE Band;

    GetResizeBand(&Band);
    return pfnSide(prc, &Band, pt, wOutside);
}

/** @brief Places a point in one of the nine cells the margins cut the rect into. */
static WORD
HitTestNineGrid(
    _In_ const RECT* prc,
    _In_ const MARGINS* pMargins,
    _In_ POINT pt,
    _In_ BOOL fOneSided)
{
    BOOL fLeftBand;
    BOOL fRightBand;
    BOOL fTopBand;
    BOOL fBottomBand = pt.y >= prc->bottom - pMargins->cyBottomHeight;

    if (fOneSided && pMargins->cxLeftWidth == 0 && pMargins->cxRightWidth != 0)
        fLeftBand = FALSE;
    else
        fLeftBand = pt.x <= prc->left + pMargins->cxLeftWidth;

    fRightBand = !fLeftBand && pt.x >= prc->right - pMargins->cxRightWidth;
    fTopBand = pt.y <= prc->top + pMargins->cyTopHeight;

    if (fLeftBand)
        return fTopBand ? HTTOPLEFT : (fBottomBand ? HTBOTTOMLEFT : HTLEFT);

    if (fRightBand)
        return fTopBand ? HTTOPRIGHT : (fBottomBand ? HTBOTTOMRIGHT : HTRIGHT);

    /* Only the middle column honors a one sided top margin */
    if (fOneSided && pMargins->cyTopHeight == 0 && pMargins->cyBottomHeight != 0)
        fTopBand = FALSE;

    if (fTopBand)
        return HTTOP;

    return fBottomBand ? HTBOTTOM : HTCLIENT;
}

/* Hit code for the top row when the caller gave no resizing sides */
static WORD
TopRowCode(
    _In_ DWORD dwOptions)
{
    return (dwOptions & HTTB_CAPTION) ? HTCAPTION : HTBORDER;
}

/** @brief Turns a nine grid cell into a resizing code, using the system resize band. */
static WORD
ResolveResizingRect(
    _In_ DWORD dwOptions,
    _In_ const RECT* prc,
    _In_ POINT pt,
    _In_ WORD wCell)
{
    BOOL fLeft = (dwOptions & HTTB_RESIZINGBORDER_LEFT) != 0;
    BOOL fTop = (dwOptions & HTTB_RESIZINGBORDER_TOP) != 0;
    BOOL fRight = (dwOptions & HTTB_RESIZINGBORDER_RIGHT) != 0;
    BOOL fBottom = (dwOptions & HTTB_RESIZINGBORDER_BOTTOM) != 0;
    WORD wTop = TopRowCode(dwOptions);
    WORD wHit;

    switch (wCell)
    {
        case HTLEFT:
            if (!fLeft)
                return HTBORDER;
            if (fTop)
            {
                wHit = CornerTest(LeftSide, TopSide, prc, pt, HTTOPLEFT, HTBORDER);
                if (wHit != HTLEFT)
                    return wHit;
            }
            if (fBottom)
            {
                wHit = CornerTest(LeftSide, BottomSide, prc, pt, HTBOTTOMLEFT, HTBORDER);
                if (wHit != HTLEFT)
                    return wHit;
            }
            return SideTest(LeftSide, prc, pt, HTBORDER);

        case HTRIGHT:
            if (!fRight)
                return HTBORDER;
            if (fTop)
            {
                wHit = CornerTest(RightSide, TopSide, prc, pt, HTTOPRIGHT, HTBORDER);
                if (wHit != HTRIGHT)
                    return wHit;
            }
            if (fBottom)
            {
                wHit = CornerTest(RightSide, BottomSide, prc, pt, HTBOTTOMRIGHT, HTBORDER);
                if (wHit != HTRIGHT)
                    return wHit;
            }
            return SideTest(RightSide, prc, pt, HTBORDER);

        case HTTOP:
            if (!fTop)
                return wTop;
            if (fLeft)
            {
                wHit = CornerTest(LeftSide, TopSide, prc, pt, HTTOPLEFT, wTop);
                if (wHit != HTTOP)
                    return wHit;
            }
            if (fRight)
            {
                wHit = CornerTest(RightSide, TopSide, prc, pt, HTTOPRIGHT, wTop);
                if (wHit != HTTOP)
                    return wHit;
            }
            return SideTest(TopSide, prc, pt, wTop);

        case HTTOPLEFT:
            if (fLeft)
                return fTop ? CornerTest(LeftSide, TopSide, prc, pt, HTTOPLEFT, wTop) : SideTest(LeftSide, prc, pt, wTop);
            return fTop ? SideTest(TopSide, prc, pt, wTop) : wTop;

        case HTTOPRIGHT:
            if (fRight)
                return fTop ? CornerTest(RightSide, TopSide, prc, pt, HTTOPRIGHT, wTop) : SideTest(RightSide, prc, pt, wTop);
            return fTop ? SideTest(TopSide, prc, pt, wTop) : wTop;

        case HTBOTTOM:
            if (!fBottom)
                return HTBORDER;
            if (fLeft)
            {
                wHit = CornerTest(LeftSide, BottomSide, prc, pt, HTBOTTOMLEFT, HTBORDER);
                if (wHit != HTBOTTOM)
                    return wHit;
            }
            if (fRight)
            {
                wHit = CornerTest(RightSide, BottomSide, prc, pt, HTBOTTOMRIGHT, HTBORDER);
                if (wHit != HTBOTTOM)
                    return wHit;
            }
            return SideTest(BottomSide, prc, pt, HTBORDER);

        case HTBOTTOMLEFT:
            if (fLeft)
            {
                return fBottom ? CornerTest(LeftSide, BottomSide, prc, pt, HTBOTTOMLEFT, HTBORDER)
                               : SideTest(LeftSide, prc, pt, HTBORDER);
            }
            return fBottom ? SideTest(BottomSide, prc, pt, HTBORDER) : HTBORDER;

        case HTBOTTOMRIGHT:
            if (fRight)
            {
                return fBottom ? CornerTest(RightSide, BottomSide, prc, pt, HTBOTTOMRIGHT, HTBORDER)
                               : SideTest(RightSide, prc, pt, HTBORDER);
            }
            return fBottom ? SideTest(BottomSide, prc, pt, HTBORDER) : HTBORDER;
    }

    return HTBORDER;
}

/** @brief Turns a nine grid cell into a resizing code, keeping it only where the template region is. */
static WORD
ResolveResizingTemplate(
    _In_ DWORD dwOptions,
    _In_ HRGN hrgn,
    _In_ POINT pt,
    _In_ WORD wCell)
{
    BOOL fLeft = (dwOptions & HTTB_RESIZINGBORDER_LEFT) != 0;
    BOOL fTop = (dwOptions & HTTB_RESIZINGBORDER_TOP) != 0;
    BOOL fRight = (dwOptions & HTTB_RESIZINGBORDER_RIGHT) != 0;
    BOOL fBottom = (dwOptions & HTTB_RESIZINGBORDER_BOTTOM) != 0;
    BOOL fAllowed;

    switch (wCell)
    {
        case HTLEFT:
            fAllowed = fLeft;
            break;

        case HTRIGHT:
            fAllowed = fRight;
            break;

        case HTTOP:
            if (!fTop)
                return TopRowCode(dwOptions);
            fAllowed = TRUE;
            break;

        case HTTOPLEFT:
            if (!fTop || !fLeft)
                return TopRowCode(dwOptions);
            fAllowed = TRUE;
            break;

        case HTTOPRIGHT:
            if (!fTop || !fRight)
                return TopRowCode(dwOptions);
            fAllowed = TRUE;
            break;

        case HTBOTTOM:
            fAllowed = fBottom;
            break;

        case HTBOTTOMLEFT:
            fAllowed = fBottom && fLeft;
            break;

        case HTBOTTOMRIGHT:
            fAllowed = fBottom && fRight;
            break;

        default:
            fAllowed = TRUE;
            break;
    }

    if (!fAllowed)
        return HTBORDER;

    return PtInRegion(hrgn, pt.x, pt.y) ? wCell : (WORD)HTBORDER;
}

/** @brief Hit tests a rect, or the bounds of a sizing template when hrgn is given. */
static WORD
HitTestArea(
    _In_ DWORD dwOptions,
    _In_ const RECT* prc,
    _In_opt_ HRGN hrgn,
    _In_ const MARGINS* pMargins,
    _In_ POINT pt)
{
    WORD wCell;

    if (!PtInRect(prc, pt))
        return HTNOWHERE;

    wCell = HitTestNineGrid(prc, pMargins, pt, (dwOptions & UX_HTTB_ONESIDED_MARGINS) != 0);
    if (wCell == HTCLIENT)
        return wCell;

    if (dwOptions & HTTB_RESIZINGBORDER)
    {
        if (hrgn)
            return ResolveResizingTemplate(dwOptions, hrgn, pt, wCell);
        return ResolveResizingRect(dwOptions, prc, pt, wCell);
    }

    if (dwOptions & (HTTB_FIXEDBORDER | HTTB_CAPTION))
    {
        if (wCell == HTTOP || wCell == HTTOPLEFT || wCell == HTTOPRIGHT)
            return TopRowCode(dwOptions);
        return HTBORDER;
    }

    return wCell;
}

/* Image backgrounds may be shaped by their region and can borrow the system sizing margins */
static HRESULT
HitTestImageBackground(
    _In_ HTHEME hTheme,
    _In_ const UXDRAWINFO* pInfo,
    _In_opt_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ DWORD dwOptions,
    _In_ const RECT* pRect,
    _In_opt_ HRGN hrgn,
    _In_ POINT ptTest,
    _Out_ WORD* pwHitTestCode)
{
    HRGN hrgnOwned = NULL;
    MARGINS Margins;
    RECT rcBounds;
    HRESULT hr = S_OK;

    *pwHitTestCode = HTNOWHERE;
    if (!PtInRect(pRect, ptTest))
        return S_OK;

    if (!hrgn && (pInfo->eBackgroundTransparency != UXT_NONE))
    {
        hr = GetThemeBackgroundRegion(hTheme, hdc, iPartId, iStateId, pRect, &hrgnOwned);
        if (SUCCEEDED(hr))
            hrgn = hrgnOwned;
    }

    ZeroMemory(&Margins, sizeof(Margins));
    if ((dwOptions & HTTB_SYSTEMSIZINGMARGINS) && (dwOptions & HTTB_RESIZINGBORDER) &&
        !(dwOptions & HTTB_SIZINGTEMPLATE))
    {
        int cxySizing = GetSystemMetrics(SM_CXPADDEDBORDER) + GetSystemMetrics(SM_CXFRAME);

        if (dwOptions & HTTB_RESIZINGBORDER_LEFT)
            Margins.cxLeftWidth = cxySizing;
        if (dwOptions & HTTB_RESIZINGBORDER_RIGHT)
            Margins.cxRightWidth = cxySizing;
        if (dwOptions & HTTB_RESIZINGBORDER_TOP)
            Margins.cyTopHeight = cxySizing;
        if (dwOptions & HTTB_RESIZINGBORDER_BOTTOM)
            Margins.cyBottomHeight = cxySizing;
    }
    else
    {
        /* The content margins replace whatever the region lookup reported */
        Margins = pInfo->mContentMargins;
        hr = S_OK;
    }

    /* A region that cannot be measured leaves the point outside */
    if (hrgn)
    {
        if (GetRgnBox(hrgn, &rcBounds))
        {
            *pwHitTestCode = HitTestArea(dwOptions, &rcBounds, (dwOptions & HTTB_SIZINGTEMPLATE) ? hrgn : NULL,
                                         &Margins, ptTest);
        }
    }
    else
    {
        *pwHitTestCode = HitTestArea(dwOptions, pRect, NULL, &Margins, ptTest);
    }

    if (hrgnOwned)
        DeleteObject(hrgnOwned);
    return hr;
}

extern "C" {

HRESULT
WINAPI
HitTestThemeBackground(
    _In_ HTHEME hTheme,
    _In_opt_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ DWORD dwOptions,
    _In_ const RECT* pRect,
    _In_opt_ HRGN hrgn,
    _In_ POINT ptTest,
    _Out_ WORD* pwHitTestCode)
{
    THEMEHANDLE* pTheme;
    CUxImage* pImage = NULL;
    UXDRAWINFO Info;

    pTheme = ValidateThemeHandle(hTheme);
    if (!pTheme || !pTheme->pFile)
        return E_HANDLE;

    if (!pRect || !pwHitTestCode)
        return E_POINTER;

    /* Only the margins and flags are needed, which are there even if the image is missing */
    UxResolveDrawInfo(pTheme->pFile, pTheme->iClass, iPartId, iStateId, &Info, &pImage, NULL);

    if (Info.eBgType != BT_IMAGEFILE)
    {
        *pwHitTestCode = HitTestArea(dwOptions, pRect, NULL, &Info.mContentMargins, ptTest);
        return S_OK;
    }

    return HitTestImageBackground(hTheme, &Info, hdc, iPartId, iStateId, dwOptions,
                                  pRect, hrgn, ptTest, pwHitTestCode);
}

} /* extern "C" */
