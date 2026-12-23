/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Themed edges, icons and non-client window attributes
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"
#include "UxCtrl.hpp"
#include "../model/Tmt.hpp"

extern "C" {
#include "../nc/UxNc.h"
BOOL WINAPI IsCompositionActive(void);
}

/* Four corner colors and a fill used by the themed edge */
struct UXEDGECOLORS
{
    COLORREF crLight;
    COLORREF crHighlight;
    COLORREF crShadow;
    COLORREF crDkShadow;
    COLORREF crFill;
};

/* The WTA_NONCLIENT payload: the bits to set and the bits that may change */
struct UXNCATTRIBUTES
{
    DWORD dwFlags;
    DWORD dwMask;
};

/* Layout user32 takes for SetWindowCompositionAttribute */
struct UXCOMPOSITIONDATA
{
    DWORD dwAttribute;
    PVOID pvData;
    SIZE_T cbData;
};

typedef BOOL (WINAPI *PFN_SET_WINDOW_COMPOSITION_ATTRIBUTE)(_In_ HWND hwnd, _In_ UXCOMPOSITIONDATA* pData);

#define UX_COMPOSITION_NCATTRIBUTES 10

static COLORREF
ResolveColorOr(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId,
    _In_ COLORREF crDefault)
{
    const CThemeProperty* pProp = pTheme->pFile->ResolveProperty(pTheme->iClass, iPartId, iStateId, iPropId);

    return pProp ? pProp->value.GetColor() : crDefault;
}

static int
ResolveIntOr(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId,
    _In_ int iDefault)
{
    const CThemeProperty* pProp = pTheme->pFile->ResolveProperty(pTheme->iClass, iPartId, iStateId, iPropId);

    return pProp ? pProp->value.GetInt() : iDefault;
}

static VOID
FillSolid(
    _In_ HDC hdc,
    _In_ const RECT* prc,
    _In_ COLORREF cr)
{
    COLORREF crOld = SetBkColor(hdc, cr);

    ExtTextOutW(hdc, 0, 0, ETO_OPAQUE, prc, NULL, 0, NULL);
    SetBkColor(hdc, crOld);
}

/**
 * @brief Picks the bottom right and top left colors for one edge pass.
 * @return FALSE when the pass names more than one edge style.
 */
static BOOL
PickEdgeColors(
    _In_ const UXEDGECOLORS* pColors,
    _In_ UINT uPass,
    _In_ BOOL fOuter,
    _In_ UINT uFlags,
    _Out_ COLORREF* pcrBottomRight,
    _Out_ COLORREF* pcrTopLeft)
{
    BOOL fSoft = (uFlags & BF_SOFT) != 0;

    if (uFlags & BF_FLAT)
    {
        if (uFlags & BF_MONO)
            *pcrBottomRight = fOuter ? pColors->crDkShadow : pColors->crHighlight;
        else
            *pcrBottomRight = fOuter ? pColors->crShadow : pColors->crFill;

        *pcrTopLeft = *pcrBottomRight;
        return TRUE;
    }

    switch (uPass)
    {
        case BDR_RAISEDOUTER:
            *pcrBottomRight = pColors->crDkShadow;
            *pcrTopLeft = fSoft ? pColors->crHighlight : pColors->crLight;
            return TRUE;

        case BDR_SUNKENOUTER:
            *pcrBottomRight = pColors->crHighlight;
            *pcrTopLeft = fSoft ? pColors->crDkShadow : pColors->crShadow;
            return TRUE;

        case BDR_RAISEDINNER:
            *pcrBottomRight = pColors->crShadow;
            *pcrTopLeft = fSoft ? pColors->crLight : pColors->crHighlight;
            return TRUE;

        case BDR_SUNKENINNER:
            *pcrBottomRight = pColors->crLight;
            *pcrTopLeft = fSoft ? pColors->crShadow : pColors->crDkShadow;
            return TRUE;
    }

    *pcrBottomRight = 0;
    *pcrTopLeft = 0;
    return FALSE;
}

/** @brief Draws the outer then the inner edge, one pixel line per side, and shrinks the rect. */
static HRESULT
DrawEdgePasses(
    _In_ HDC hdc,
    _In_ const RECT* prcDest,
    _In_ UINT uEdge,
    _In_ UINT uFlags,
    _In_ const UXEDGECOLORS* pColors,
    _Out_opt_ RECT* prcContent)
{
    int cxBorder = GetSystemMetrics(SM_CXBORDER);
    int cyBorder = GetSystemMetrics(SM_CYBORDER);
    UINT rguPass[2] = { uEdge & BDR_OUTER, uEdge & BDR_INNER };
    RECT rcInner = *prcDest;
    RECT rcSide;
    int iPass;

    if (uFlags & BF_MONO)
        uFlags |= BF_FLAT;

    for (iPass = 0; iPass < 2; iPass++)
    {
        COLORREF crBottomRight;
        COLORREF crTopLeft;

        if (!rguPass[iPass])
            continue;

        if (!PickEdgeColors(pColors, rguPass[iPass], iPass == 0, uFlags, &crBottomRight, &crTopLeft))
            return E_INVALIDARG;

        if (uFlags & BF_RIGHT)
        {
            rcInner.right -= cxBorder;
            SetRect(&rcSide, rcInner.right, rcInner.top, rcInner.right + cxBorder, rcInner.bottom);
            FillSolid(hdc, &rcSide, crBottomRight);
        }

        if (uFlags & BF_BOTTOM)
        {
            rcInner.bottom -= cyBorder;
            SetRect(&rcSide, rcInner.left, rcInner.bottom, rcInner.right, rcInner.bottom + cyBorder);
            FillSolid(hdc, &rcSide, crBottomRight);
        }

        if (uFlags & BF_LEFT)
        {
            SetRect(&rcSide, rcInner.left, rcInner.top, rcInner.left + cxBorder, rcInner.bottom);
            rcInner.left += cxBorder;
            FillSolid(hdc, &rcSide, crTopLeft);
        }

        if (uFlags & BF_TOP)
        {
            SetRect(&rcSide, rcInner.left, rcInner.top, rcInner.right, rcInner.top + cyBorder);
            rcInner.top += cyBorder;
            FillSolid(hdc, &rcSide, crTopLeft);
        }
    }

    if (uFlags & BF_MIDDLE)
        FillSolid(hdc, &rcInner, (uFlags & BF_MONO) ? pColors->crHighlight : pColors->crFill);

    if ((uFlags & BF_ADJUST) && prcContent)
        *prcContent = rcInner;

    return S_OK;
}

/** @brief Adds the part's ICONEFFECT to the draw parameters. */
static VOID
ApplyIconEffect(
    _In_ const THEMEHANDLE* pTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _Inout_ IMAGELISTDRAWPARAMS* pParams)
{
    switch (ResolveIntOr(pTheme, iPartId, iStateId, TMT_ICONEFFECT, ICE_NONE))
    {
        case ICE_GLOW:
            pParams->fState |= ILS_GLOW;
            pParams->crEffect = ResolveColorOr(pTheme, iPartId, iStateId, TMT_GLOWCOLOR, RGB(0, 0, 255));
            break;

        case ICE_SHADOW:
            pParams->fState |= ILS_SHADOW;
            pParams->crEffect = ResolveColorOr(pTheme, iPartId, iStateId, TMT_SHADOWCOLOR, RGB(0, 0, 0));
            break;

        case ICE_PULSE:
            pParams->fState |= ILS_SATURATE;
            pParams->Frame = (DWORD)ResolveIntOr(pTheme, iPartId, iStateId, TMT_SATURATION, 128);
            break;

        case ICE_ALPHA:
            pParams->fState |= ILS_ALPHA;
            pParams->Frame = (DWORD)ResolveIntOr(pTheme, iPartId, iStateId, TMT_ALPHALEVEL, 128);
            break;
    }
}

extern "C" {

HRESULT
WINAPI
DrawThemeEdge(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pDestRect,
    _In_ UINT uEdge,
    _In_ UINT uFlags,
    _Out_opt_ RECT* pContentRect)
{
    THEMEHANDLE* pTheme;
    UXEDGECOLORS Colors;

    if (!hdc)
        return E_HANDLE;

    if (!pDestRect)
        return E_POINTER;

    pTheme = ValidateThemeHandle(hTheme);
    if (!pTheme || !pTheme->pFile)
        return E_HANDLE;

    Colors.crLight = ResolveColorOr(pTheme, iPartId, iStateId, TMT_EDGELIGHTCOLOR, RGB(192, 192, 192));
    Colors.crHighlight = ResolveColorOr(pTheme, iPartId, iStateId, TMT_EDGEHIGHLIGHTCOLOR, RGB(255, 255, 255));
    Colors.crShadow = ResolveColorOr(pTheme, iPartId, iStateId, TMT_EDGESHADOWCOLOR, RGB(128, 128, 128));
    Colors.crDkShadow = ResolveColorOr(pTheme, iPartId, iStateId, TMT_EDGEDKSHADOWCOLOR, RGB(0, 0, 0));
    Colors.crFill = ResolveColorOr(pTheme, iPartId, iStateId, TMT_EDGEFILLCOLOR, Colors.crLight);

    return DrawEdgePasses(hdc, pDestRect, uEdge, uFlags, &Colors, pContentRect);
}

/* The caller's draw parameters, when given, are filled in and used as they are */
HRESULT
WINAPI
DrawThemeIconEx(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_opt_ const RECT* pRect,
    _In_ HIMAGELIST himl,
    _In_ int iImageIndex,
    _Inout_opt_ IMAGELISTDRAWPARAMS* pDrawParams)
{
    IMAGELISTDRAWPARAMS Params;
    const UXCTRLFUNCS* pFuncs;
    THEMEHANDLE* pTheme;
    HRESULT hr;

    if (!hdc || !himl)
        return E_HANDLE;

    ZeroMemory(&Params, sizeof(Params));
    Params.cbSize = sizeof(Params);
    if (!pDrawParams)
    {
        if (!pRect)
            return E_INVALIDARG;

        Params.rgbBk = CLR_NONE;
        Params.rgbFg = CLR_NONE;
        Params.fStyle = ILD_TRANSPARENT;
        pDrawParams = &Params;
    }

    hr = UxEnsureCtrlLoaded(&pFuncs);
    if (FAILED(hr))
        return hr;

    pTheme = ValidateThemeHandle(hTheme);
    if (!pTheme || !pTheme->pFile)
        return E_HANDLE;

    pDrawParams->himl = himl;
    pDrawParams->i = iImageIndex;
    pDrawParams->hdcDst = hdc;
    if (pRect)
    {
        pDrawParams->x = pRect->left;
        pDrawParams->y = pRect->top;
        pDrawParams->cx = pRect->right - pRect->left;
        pDrawParams->cy = pRect->bottom - pRect->top;
    }

    ApplyIconEffect(pTheme, iPartId, iStateId, pDrawParams);

    return pFuncs->pfnImageListDrawIndirect(pDrawParams) ? S_OK : E_INVALIDARG;
}

HRESULT
WINAPI
DrawThemeIcon(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* pRect,
    _In_ HIMAGELIST himl,
    _In_ int iImageIndex)
{
    IMAGELISTDRAWPARAMS Params;

    ZeroMemory(&Params, sizeof(Params));
    Params.cbSize = sizeof(Params);
    Params.himl = himl;
    Params.i = iImageIndex;
    Params.hdcDst = hdc;
    Params.rgbBk = CLR_NONE;
    Params.rgbFg = CLR_NONE;
    Params.fStyle = ILD_TRANSPARENT;
    if (pRect)
    {
        Params.x = pRect->left;
        Params.y = pRect->top;
        Params.cx = pRect->right - pRect->left;
        Params.cy = pRect->bottom - pRect->top;
    }

    return DrawThemeIconEx(hTheme, hdc, iPartId, iStateId, pRect, himl, iImageIndex, &Params);
}

/* Only WTA_NONCLIENT exists; the bits live in a window property the frame code reads */
HRESULT
WINAPI
SetWindowThemeAttribute(
    _In_ HWND hwnd,
    _In_ enum WINDOWTHEMEATTRIBUTETYPE eAttribute,
    _In_reads_bytes_(cbAttribute) PVOID pvAttribute,
    _In_ DWORD cbAttribute)
{
    const UXNCATTRIBUTES* pAttributes = (const UXNCATTRIBUTES*)pvAttribute;
    DWORD dwOld;
    DWORD dwNew;

    if (eAttribute != WTA_NONCLIENT || cbAttribute != sizeof(*pAttributes))
        return E_INVALIDARG;

    dwOld = UxGetNcAttributes(hwnd);
    dwNew = (dwOld & ~pAttributes->dwMask) | (pAttributes->dwFlags & pAttributes->dwMask);
    if (dwNew == dwOld)
        return S_OK;

    if (!SetPropW(hwnd, (LPCWSTR)MAKEINTATOM(UX_PROP_NCATTRIBUTES), ULongToHandle(dwNew)))
        return E_FAIL;

    if (IsCompositionActive())
    {
        PFN_SET_WINDOW_COMPOSITION_ATTRIBUTE pfnSet;
        HMODULE hUser32 = GetModuleHandleW(L"user32.dll");

        pfnSet = hUser32 ? (PFN_SET_WINDOW_COMPOSITION_ATTRIBUTE)GetProcAddress(hUser32, "SetWindowCompositionAttribute")
                         : NULL;
        if (pfnSet)
        {
            UXCOMPOSITIONDATA Data;

            Data.dwAttribute = UX_COMPOSITION_NCATTRIBUTES;
            Data.pvData = &dwNew;
            Data.cbData = sizeof(dwNew);
            pfnSet(hwnd, &Data);
        }
    }

    SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return S_OK;
}

} /* extern "C" */
