/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Part and state image resolution
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "DrawInfo.hpp"
#include "../load/Primitives.hpp"
#include "../load/VSUnpack.hpp"
#include "../model/Tmt.hpp"

static int GetInt(CThemeFile* pFile, int iClass, int iPart, int iState,
                  int sym, int nDefault)
{
    const CThemeProperty* p = pFile->ResolveProperty(iClass, iPart, iState, sym);
    return p ? p->value.GetInt() : nDefault;
}

static BOOL GetBool(CThemeFile* pFile, int iClass, int iPart, int iState,
                    int sym, BOOL fDefault)
{
    const CThemeProperty* p = pFile->ResolveProperty(iClass, iPart, iState, sym);
    return p ? p->value.GetBool() : fDefault;
}

static COLORREF GetColor(CThemeFile* pFile, int iClass, int iPart, int iState,
                         int sym, COLORREF crDefault)
{
    const CThemeProperty* p = pFile->ResolveProperty(iClass, iPart, iState, sym);
    return p ? p->value.GetColor() : crDefault;
}

static const CThemeProperty*
FindImage(
    _In_ CThemeFile* pFile,
    _In_ int iClass,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropertyId)
{
    const CThemeProperty* prop = pFile->ResolveProperty(iClass, iPartId, iStateId, iPropertyId);
    if (!prop || prop->value.GetDataSize() < (int)sizeof(VSIMAGEREF))
        return NULL;

    const VSIMAGEREF* ref = (const VSIMAGEREF*)prop->value.GetData();
    return ref->pvBits ? prop : NULL;
}

static CUxImage*
DecodeImage(
    _In_ CThemeFile* pFile,
    _In_opt_ const CThemeProperty* prop)
{
    if (!prop)
        return NULL;

    const VSIMAGEREF* ref = (const VSIMAGEREF*)prop->value.GetData();
    return pFile->images.GetOrDecode(prop->value.GetResourceId(), ref->pvBits, ref->cbBits);
}

static const CThemeProperty*
SelectImage(
    _In_ CThemeFile* pFile,
    _In_ int iClass,
    _In_ int iPartId,
    _In_ int iStateId)
{
    const CThemeProperty* best = NULL;
    int bestDpi = -1;

    for (int i = 0; i < UX_IMAGE_SLOTS; i++)
    {
        const CThemeProperty* prop = FindImage(pFile, iClass, iPartId, iStateId, UxImageFileSymbol(i));
        if (!prop)
            continue;

        int dpi = GetInt(pFile, iClass, iPartId, iStateId, UxMinDpiSymbol(i), 0);
        if (dpi <= pFile->dpi && dpi > bestDpi)
        {
            best = prop;
            bestDpi = dpi;
        }
    }
    return best;
}

static CUxImage*
LoadClassAtlas(
    _In_ CThemeFile* pFile,
    _In_ int iClass,
    _In_ int iPartId,
    _In_ int iStateId)
{
    const CThemeProperty* p =
        pFile->ResolveProperty(iClass, iPartId, iStateId, TMT_DISKSTREAM);
    const void* pv;
    DWORD cb;

    if (!p || !p->value.GetResourceId())
        return NULL;

    if (FAILED(pFile->style.GetResource(L"STREAM",
                                        (UINT)LOWORD(p->value.GetResourceId()),
                                        &pv, &cb)))
        return NULL;

    return pFile->images.GetOrDecode(p->value.GetResourceId(), pv, cb);
}

static BOOL
GetStateRect(
    _In_ const CUxImage* image,
    _In_ const UXDRAWINFO* info,
    _In_ int state,
    _In_opt_ const RECT* atlas,
    _Out_ RECT* cell)
{
    RECT bounds = {0, 0, image->Width(), image->Height()};
    if (atlas && !IntersectRect(&bounds, &bounds, atlas))
        return FALSE;

    int count = max(1, info->iImageCount);
    int index = state > 0 && state <= count ? state - 1 : 0;
    if (info->eImageLayout == IL_HORIZONTAL)
    {
        int width = (bounds.right - bounds.left) / count;
        bounds.left += width * index;
        bounds.right = bounds.left + width;
    }
    else
    {
        int height = (bounds.bottom - bounds.top) / count;
        bounds.top += height * index;
        bounds.bottom = bounds.top + height;
    }

    *cell = bounds;
    return !IsRectEmpty(cell);
}

static COLORREF s_crChromaKeyDefault = RGB(255, 0, 255);
HRESULT
UxResolveDrawInfo(
    _In_ CThemeFile* pFile,
    _In_ int iClass,
    _In_ int iPartId,
    _In_ int iStateId,
    _Out_ UXDRAWINFO* pInfo,
    _Outptr_result_maybenull_ CUxImage** ppBackground,
    _Outptr_opt_result_maybenull_ CUxImage** ppGlyph)
{
    const CThemeProperty* pProp;
    const CThemeProperty* glyph = NULL;
    CUxImage* background = NULL;
    RECT atlas;
    const RECT* bounds = NULL;

    if (!pFile || !pInfo || !ppBackground)
        return E_INVALIDARG;

    memset(pInfo, 0, sizeof(*pInfo));
    *ppBackground = NULL;
    if (ppGlyph)
        *ppGlyph = NULL;

    pInfo->eBgType = (BGTYPE)GetInt(pFile, iClass, iPartId, iStateId, TMT_BGTYPE, BT_BORDERFILL);
    pInfo->eSizingType = (SIZINGTYPE)GetInt(pFile, iClass, iPartId, iStateId, TMT_SIZINGTYPE, ST_STRETCH);
    pInfo->eImageLayout = (IMAGELAYOUT)GetInt(pFile, iClass, iPartId, iStateId, TMT_IMAGELAYOUT, IL_HORIZONTAL);
    pInfo->eGlyphType = (GLYPHTYPE)GetInt(pFile, iClass, iPartId, iStateId, TMT_GLYPHTYPE, GT_NONE);
    pInfo->eHAlign = (HALIGN)GetInt(pFile, iClass, iPartId, iStateId, TMT_HALIGN, HA_CENTER);
    pInfo->eVAlign = (VALIGN)GetInt(pFile, iClass, iPartId, iStateId, TMT_VALIGN, VA_CENTER);
    pInfo->iImageCount = GetInt(pFile, iClass, iPartId, iStateId, TMT_IMAGECOUNT, 1);

    pInfo->fUniformSizing = GetBool(pFile, iClass, iPartId, iStateId, TMT_UNIFORMSIZING, FALSE);
    pInfo->fMirrorImage = GetBool(pFile, iClass, iPartId, iStateId, TMT_MIRRORIMAGE, FALSE);

    pInfo->eBackgroundTransparency = GetBool(pFile, iClass, iPartId, iStateId, TMT_TRANSPARENT, FALSE)
        ? UXT_CHROMAKEY
        : UXT_NONE
    ;
    pInfo->crBackgroundChromaKey = GetColor(pFile, iClass, iPartId, iStateId,
                                    TMT_TRANSPARENTCOLOR, s_crChromaKeyDefault);

    pInfo->eGlyphTransparency = GetBool(pFile, iClass, iPartId, iStateId, TMT_GLYPHTRANSPARENT, FALSE)
        ? UXT_CHROMAKEY
        : UXT_ALPHABLEND
    ;
    pInfo->crGlyphChromaKey = GetColor(pFile, iClass, iPartId, iStateId,
                                    TMT_GLYPHTRANSPARENTCOLOR, s_crChromaKeyDefault);

    pProp = pFile->ResolveProperty(iClass, iPartId, iStateId, TMT_SIZINGMARGINS);
    if (pProp)
    {
        pInfo->fSizingMargins = TRUE;
        pInfo->mSizingMargins = pProp->value.GetMargins();
    }

    pProp = pFile->ResolveProperty(iClass, iPartId, iStateId, TMT_CONTENTMARGINS);
    pInfo->mContentMargins = pProp ? pProp->value.GetMargins() : pInfo->mSizingMargins;

    const CThemeProperty* selected = SelectImage(pFile, iClass, iPartId, iStateId);
    BOOL glyphOnly = FALSE;
    if (pInfo->eGlyphType == GT_IMAGEGLYPH)
    {
        glyphOnly = pInfo->eBgType == BT_IMAGEFILE &&
                    GetBool(pFile, iClass, iPartId, iStateId, TMT_GLYPHONLY, FALSE);
        glyph = FindImage(pFile, iClass, iPartId, iStateId, TMT_GLYPHIMAGEFILE);
        if (!glyph)
        {
            glyph = selected;
            selected = NULL;
            if (!glyph && glyphOnly)
                glyph = FindImage(pFile, iClass, iPartId, iStateId, TMT_IMAGEFILE);
        }
    }

    if (ppGlyph && glyph)
    {
        CUxImage* image = DecodeImage(pFile, glyph);
        if (image && GetStateRect(image, pInfo, iStateId, NULL, &pInfo->rcGlyphSrc))
        {
            *ppGlyph = image;

            if (!(image->IsOpaque()))
                pInfo->eGlyphTransparency = UXT_ALPHABLEND;
        }
    }

    if (glyphOnly)
    {
        pInfo->eBgType = BT_NONE;
        return S_OK;
    }

    switch (pInfo->eBgType)
    {
        case BT_BORDERFILL:
            pInfo->eBorderType = (BORDERTYPE)GetInt(pFile, iClass, iPartId, iStateId, TMT_BORDERTYPE, BT_RECT);
            pInfo->eFillType   = (FILLTYPE)GetInt(pFile, iClass, iPartId, iStateId, TMT_FILLTYPE, FT_SOLID);
            pInfo->iBorderSize = GetInt(pFile, iClass, iPartId, iStateId, TMT_BORDERSIZE, 1);
            pInfo->crBorder    = GetColor(pFile, iClass, iPartId, iStateId,
                                        TMT_BORDERCOLOR, RGB(0, 0, 0));
            pInfo->crFill      = GetColor(pFile, iClass, iPartId, iStateId,
                                        TMT_FILLCOLOR, RGB(255, 255, 255));
            if (!pProp)
            {
                int size = pInfo->iBorderSize;
                pInfo->mContentMargins = {size, size, size, size};
            }
            break;

        case BT_IMAGEFILE:
            pProp = pFile->ResolveProperty(iClass, iPartId, iStateId, TMT_ATLASRECT);
            if (pProp)
            {
                atlas = pProp->value.GetRect();
                if (!IsRectEmpty(&atlas))
                    bounds = &atlas;
            }

            background = DecodeImage(pFile, selected);
            if (!background)
                background = DecodeImage(pFile, FindImage(pFile, iClass, iPartId, iStateId, TMT_IMAGEFILE));
            if (!background && bounds)
                background = LoadClassAtlas(pFile, iClass, iPartId, iStateId);

            if (!background || !GetStateRect(background, pInfo, iStateId, bounds, &pInfo->rcBackgroundSrc))
                return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

            if (!(background->IsOpaque()))
                pInfo->eBackgroundTransparency = UXT_ALPHABLEND;

            *ppBackground = background;
            break;

        case BT_NONE:
        default:
            pInfo->mContentMargins = {};
            break;
    }
    return S_OK;
}
