/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme image decoding
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "CUxImage.hpp"

HRESULT CUxImage::Create(int cx, int cy)
{
    SIZE_T cb;

    Free();

    if (cx <= 0 || cy <= 0)
        return E_INVALIDARG;

    if (cx > 0x10000 || cy > 0x10000)
        return E_INVALIDARG;

    cb = (SIZE_T)cx * (SIZE_T)cy * 4;
    m_pb = (BYTE*)ThemeHeapAlloc(HEAP_ZERO_MEMORY, cb);
    if (!m_pb)
        return E_OUTOFMEMORY;

    m_cx = cx;
    m_cy = cy;
    return S_OK;
}

HRESULT CUxImage::Decode(const void* pvBits, DWORD cbBits)
{
    if (cbBits == 0)
        return DecodeFromPackedDib(pvBits);
    /* Setup draws themes before the GDI+ codecs are registered. */
    else if (SUCCEEDED(DecodeFromPng(pvBits, cbBits)))
        return S_OK;
    else
        return DecodeWithGdiPlus(pvBits, cbBits);
}

HRESULT CUxImage::DecodeFromPackedDib(const void* pvBits)
{
    const BITMAPINFOHEADER* pbih = (const BITMAPINFOHEADER*)pvBits;
    const BYTE* pbSrc;
    int cx, cy, cbSrcStride;
    BOOL fTopDown;
    HRESULT hr;
    int y, x;

    if (pbih->biSize < sizeof(BITMAPINFOHEADER))
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    if (pbih->biCompression != BI_RGB)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    WORD bpp = pbih->biBitCount;
    BOOL bpp32;
    switch (bpp)
    {
        case 24:
            bpp32 = FALSE;
            break;

        case 32:
            bpp32 = TRUE;
            m_hasAlphaChannel = TRUE;
            break;

        default:
            return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    cx = pbih->biWidth;
    cy = pbih->biHeight;

    fTopDown = (cy < 0);
    if (fTopDown)
        cy = -cy;

    hr = Create(cx, cy);
    if (FAILED(hr))
        return hr;

    cbSrcStride = ((cx * bpp + 31) / 32) * 4;
    pbSrc = (const BYTE*)pvBits + pbih->biSize;

    for (y = 0; y < cy; y++)
    {
        const BYTE* pRow = pbSrc + (SIZE_T)(fTopDown ? y : (cy - 1 - y)) * cbSrcStride;
        BYTE* pDst = m_pb + (SIZE_T)y * Stride();

        if (bpp32)
        {
            memcpy(pDst, pRow, (SIZE_T)cx * 4);
        }
        else
        {
            for (x = 0; x < cx; x++)
            {
                pDst[x * 4 + 0] = pRow[x * 3 + 0];
                pDst[x * 4 + 1] = pRow[x * 3 + 1];
                pDst[x * 4 + 2] = pRow[x * 3 + 2];
                pDst[x * 4 + 3] = 0xFF;
            }
        }
    }

    return S_OK;
}

typedef struct _GPSTARTUPINPUT
{
    UINT32 GdiplusVersion;
    void*  DebugEventCallback;
    BOOL   SuppressBackgroundThread;
    BOOL   SuppressExternalCodecs;
} GPSTARTUPINPUT;

typedef struct _GPRECTI { INT X, Y, Width, Height; } GPRECTI;

typedef struct _GPBITMAPDATA
{
    UINT     Width;
    UINT     Height;
    INT      Stride;
    INT      PixelFormat;
    void*    Scan0;
    UINT_PTR Reserved;
} GPBITMAPDATA;

#define GP_PF_32BPP_PARGB   0x000E200B
#define GP_IMGLOCK_READ     0x0001


// yoinked from sdk/include/psdk/gdiplusenums.h
#define ImageFlagsHasAlpha          0x0002
#ifndef UXTHEME_NEW__GDIPLUS_OPACITY_HACK
#define ImageFlagsHasTranslucent    0x0004
#endif

typedef INT  (WINAPI *PFN_GdiplusStartup)(ULONG_PTR*, const GPSTARTUPINPUT*, void*);
typedef void (WINAPI *PFN_GdiplusShutdown)(ULONG_PTR);
typedef INT  (WINAPI *PFN_GdipCreateBitmapFromStream)(IStream*, void**);
typedef INT  (WINAPI *PFN_GdipGetImageWidth)(void*, UINT*);
typedef INT  (WINAPI *PFN_GdipGetImageHeight)(void*, UINT*);
typedef INT  (WINAPI *PFN_GdipGetImageFlags)(void*, UINT*);
#ifdef UXTHEME_NEW__GDIPLUS_OPACITY_HACK
typedef INT  (WINAPI *PFN_GdipBitmapGetPixel)(void*, INT, INT, DWORD* color);
#endif
typedef INT  (WINAPI *PFN_GdipBitmapLockBits)(void*, const GPRECTI*, UINT, INT, GPBITMAPDATA*);
typedef INT  (WINAPI *PFN_GdipBitmapUnlockBits)(void*, GPBITMAPDATA*);
typedef INT  (WINAPI *PFN_GdipDisposeImage)(void*);

typedef IStream* (WINAPI *PFN_SHCreateMemStream)(const BYTE*, UINT);

struct GDIPLUSFNS
{
    HMODULE hGdiPlus;
    HMODULE hShlwapi;
    ULONG_PTR ulToken;

    PFN_GdiplusStartup             pfnGdiplusStartup;
    PFN_GdiplusShutdown            pfnGdiplusShutdown;
    PFN_GdipCreateBitmapFromStream pfnGdipCreateBitmapFromStream;
    PFN_GdipGetImageWidth          pfnGdipGetImageWidth;
    PFN_GdipGetImageHeight         pfnGdipGetImageHeight;
    PFN_GdipGetImageFlags          pfnGdipGetImageFlags;
#ifdef UXTHEME_NEW__GDIPLUS_OPACITY_HACK
    PFN_GdipBitmapGetPixel         pfnGdipBitmapGetPixel;
#endif
    PFN_GdipBitmapLockBits         pfnGdipBitmapLockBits;
    PFN_GdipBitmapUnlockBits       pfnGdipBitmapUnlockBits;
    PFN_GdipDisposeImage           pfnGdipDisposeImage;
    PFN_SHCreateMemStream          pfnSHCreateMemStream;
};

static GDIPLUSFNS g_gp;
static BOOL       g_fGpTried = FALSE;

static bool EnsureGdiPlus(void)
{
    GPSTARTUPINPUT si;

    if (g_gp.ulToken)
        return true;
    if (g_fGpTried)
        return false;

    g_fGpTried = TRUE;

    g_gp.hGdiPlus = GetModuleHandleW(L"gdiplus.dll");
    if (!g_gp.hGdiPlus)
        g_gp.hGdiPlus = LoadLibraryW(L"gdiplus.dll");
    if (!g_gp.hGdiPlus)
    {
        UXTRACE(("uxtheme_new: gdiplus.dll unavailable - no image decoding\n"));
        return false;
    }

    g_gp.hShlwapi = GetModuleHandleW(L"shlwapi.dll");
    if (!g_gp.hShlwapi)
        g_gp.hShlwapi = LoadLibraryW(L"shlwapi.dll");

    g_gp.pfnGdiplusStartup              = (PFN_GdiplusStartup)GetProcAddress(g_gp.hGdiPlus, "GdiplusStartup");
    g_gp.pfnGdiplusShutdown             = (PFN_GdiplusShutdown)GetProcAddress(g_gp.hGdiPlus, "GdiplusShutdown");
    g_gp.pfnGdipCreateBitmapFromStream  = (PFN_GdipCreateBitmapFromStream)GetProcAddress(g_gp.hGdiPlus, "GdipCreateBitmapFromStream");
    g_gp.pfnGdipGetImageWidth           = (PFN_GdipGetImageWidth)GetProcAddress(g_gp.hGdiPlus, "GdipGetImageWidth");
    g_gp.pfnGdipGetImageHeight          = (PFN_GdipGetImageHeight)GetProcAddress(g_gp.hGdiPlus, "GdipGetImageHeight");
    g_gp.pfnGdipGetImageFlags           = (PFN_GdipGetImageFlags)GetProcAddress(g_gp.hGdiPlus, "GdipGetImageFlags");
#ifdef UXTHEME_NEW__GDIPLUS_OPACITY_HACK
    g_gp.pfnGdipBitmapGetPixel          = (PFN_GdipBitmapGetPixel)GetProcAddress(g_gp.hGdiPlus, "GdipBitmapGetPixel");
#endif
    g_gp.pfnGdipBitmapLockBits          = (PFN_GdipBitmapLockBits)GetProcAddress(g_gp.hGdiPlus, "GdipBitmapLockBits");
    g_gp.pfnGdipBitmapUnlockBits        = (PFN_GdipBitmapUnlockBits)GetProcAddress(g_gp.hGdiPlus, "GdipBitmapUnlockBits");
    g_gp.pfnGdipDisposeImage            = (PFN_GdipDisposeImage)GetProcAddress(g_gp.hGdiPlus, "GdipDisposeImage");

    if (g_gp.hShlwapi)
    {
        g_gp.pfnSHCreateMemStream =
            (PFN_SHCreateMemStream)GetProcAddress(g_gp.hShlwapi, "SHCreateMemStream");
        if (!g_gp.pfnSHCreateMemStream)
            g_gp.pfnSHCreateMemStream =
                (PFN_SHCreateMemStream)GetProcAddress(g_gp.hShlwapi, MAKEINTRESOURCEA(12));
    }

    if (!g_gp.pfnGdiplusStartup || !g_gp.pfnGdipCreateBitmapFromStream || !g_gp.pfnGdipGetImageWidth ||
        !g_gp.pfnGdipGetImageHeight || !g_gp.pfnGdipGetImageFlags ||
#ifdef UXTHEME_NEW__GDIPLUS_OPACITY_HACK
        !g_gp.pfnGdipBitmapGetPixel ||
#endif
        !g_gp.pfnGdipBitmapLockBits || !g_gp.pfnGdipBitmapUnlockBits ||
        !g_gp.pfnGdipDisposeImage || !g_gp.pfnSHCreateMemStream)
    {
        UXTRACE(("uxtheme_new: gdiplus/shlwapi entry points missing\n"));
        return false;
    }

    memset(&si, 0, sizeof(si));
    si.GdiplusVersion = 1;

    if (g_gp.pfnGdiplusStartup(&g_gp.ulToken, &si, NULL) != 0)
    {
        UXTRACE(("uxtheme_new: GdiplusStartup failed\n"));
        g_gp.ulToken = 0;
        return false;
    }

    return true;
}

void UxDecodeTerm(void)
{
    if (g_gp.ulToken && g_gp.pfnGdiplusShutdown)
        g_gp.pfnGdiplusShutdown(g_gp.ulToken);
    g_gp.ulToken = 0;
}


#ifdef UXTHEME_NEW__GDIPLUS_OPACITY_HACK
static void ExamineGdiplusPixelOpacity(
    _In_ void* pBitmap,
    _In_ UINT cx,
    _In_ UINT cy,
    _Out_ bool* pHasTranslucentPixels,
    _Out_ bool* pHasInvisiblePixels
)
{
    DWORD color;
    BYTE alpha;
    for (UINT y = 0; y < cy; y++)
    for (UINT x = 0; x < cx; x++)
    {
        g_gp.pfnGdipBitmapGetPixel(pBitmap, x, y, &color);
        alpha = (BYTE)(color >> 24);

        if (alpha <= 0x00)
            *pHasInvisiblePixels = true;
        else if (alpha < 0xFF)
            *pHasTranslucentPixels = true;
    }

    return FALSE;
}
#endif
HRESULT CUxImage::DecodeWithGdiPlus(const void* pvBits, DWORD cbBits)
{
    IStream* pStream;
    void* pBitmap = NULL;
    UINT cx = 0, cy = 0;
    GPRECTI rc;
    GPBITMAPDATA bd;
    HRESULT hr = E_FAIL;
    int y;

    if (!EnsureGdiPlus())
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);

    pStream = g_gp.pfnSHCreateMemStream((const BYTE*)pvBits, cbBits);
    if (!pStream)
        return E_OUTOFMEMORY;

    if (g_gp.pfnGdipCreateBitmapFromStream(pStream, &pBitmap) != 0 || !pBitmap)
    {
        pStream->Release();
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    g_gp.pfnGdipGetImageWidth(pBitmap, &cx);
    g_gp.pfnGdipGetImageHeight(pBitmap, &cy);

    if (cx == 0 || cy == 0)
    {
        g_gp.pfnGdipDisposeImage(pBitmap);
        pStream->Release();
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    UINT uFlags;
    g_gp.pfnGdipGetImageFlags(pBitmap, &uFlags);

    if (uFlags & ImageFlagsHasAlpha)
        m_hasAlphaChannel = true;

#if UXTHEME_NEW__GDIPLUS_OPACITY_HACK
    ExamineGdiplusPixelOpacity(pBitmap, cx, cy, &m_hasTranslucentPixels, &m_hasInvisiblePixels);
#else
    if (uFlags & ImageFlagsHasTranslucent)
        m_hasTranslucentPixels = true;

    //[TODO: m_hasInvisiblePixels??]
#endif


    hr = Create((int)cx, (int)cy);
    if (SUCCEEDED(hr))
    {
        rc.X = 0;
        rc.Y = 0;
        rc.Width = (INT)cx;
        rc.Height = (INT)cy;
        memset(&bd, 0, sizeof(bd));

        if (g_gp.pfnGdipBitmapLockBits(pBitmap, &rc, GP_IMGLOCK_READ,
                             GP_PF_32BPP_PARGB, &bd) == 0)
        {
            for (y = 0; y < (int)cy; y++)
            {
                memcpy(m_pb + (SIZE_T)y * Stride(),
                       (const BYTE*)bd.Scan0 + (SIZE_T)y * bd.Stride,
                       (SIZE_T)cx * 4);
            }
            g_gp.pfnGdipBitmapUnlockBits(pBitmap, &bd);
            hr = S_OK;
        }
        else
        {
            Free();
            hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
        }
    }

    g_gp.pfnGdipDisposeImage(pBitmap);
    pStream->Release();
    return hr;
}

HRESULT UxDecodeImage(const void* pvBits, DWORD cbBits, CUxImage* pOut)
{
    if (pvBits && pOut)
        return pOut->Decode(pvBits, cbBits);
    else
        return E_INVALIDARG;
}
