/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Buffered paint: offscreen buffers painted back to their target in one step
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"

#include <uxundoc.h>

/* BP_PAINTPARAMS flags the SDK header does not have yet */
#ifndef BPPF_ERASE
#define BPPF_ERASE      0x0001
#define BPPF_NOCLIP     0x0002
#define BPPF_NONCLIENT  0x0004
#endif

/* Memory DC and the bitmap selected into it */
struct UXSURFACE
{
    HDC hdc;
    HBITMAP hbm;
    HGDIOBJ hbmOld;
    RGBQUAD* pBits;             /* first row of the top-down pixels, NULL for a compatible bitmap */
    LONG lDelta;                /* bytes from one row of pBits to the next */
};

enum UXBUFFERSTATE
{
    UxBufferIdle = 1,
    UxBufferPainting,
    UxBufferAnimating
};

/* Animation buffers stay alive until their last frame is painted. */
struct UXPAINTBUFFER
{
    UXPAINTBUFFER* pNext;
    UXBUFFERSTATE State;
    HDC hdcTarget;
    RECT rcTarget;
    RECT rcExclude;             /* empty when nothing is excluded */
    BLENDFUNCTION Blend;
    BP_BUFFERFORMAT Format;
    int cx;
    int cy;
    UXSURFACE Surface;          /* what the caller paints, the last frame of a fade */

    UXSURFACE From;             /* first frame of a fade */
    HWND hwnd;
    BP_ANIMATIONPARAMS Anim;
    BP_ANIMATIONPARAMS NextAnim;
    BOOL fNonClient;
    BOOL fUpdating;             /* Begin was called again while the fade ran */
    BOOL fRedrawing;            /* set while the fade asks the window to repaint */
    BOOL fTimer;
    DWORD dwStart;
    SIZE sizeWindow;
};

/* Fade frames are requested at this interval */
#define UX_ANIMATION_TICK   50

static CRITICAL_SECTION g_csPaintBuffers;
static BOOL g_fPaintBuffersInit = FALSE;
static UXPAINTBUFFER* g_pPaintBuffers = NULL;

void
UxBufferedPaintProcessAttach(VOID)
{
    InitializeCriticalSection(&g_csPaintBuffers);
    g_fPaintBuffersInit = TRUE;
}

/* A handle is only used while it is in the list */
static UXPAINTBUFFER*
LookupBuffer(
    _In_opt_ HANDLE hBuffer)
{
    UXPAINTBUFFER* p;

    if (!hBuffer || !g_fPaintBuffersInit)
        return NULL;

    EnterCriticalSection(&g_csPaintBuffers);
    for (p = g_pPaintBuffers; p; p = p->pNext)
    {
        if (p == (UXPAINTBUFFER*)hBuffer)
            break;
    }
    LeaveCriticalSection(&g_csPaintBuffers);
    return p;
}

static void
LinkBuffer(
    _In_ UXPAINTBUFFER* pBuffer)
{
    EnterCriticalSection(&g_csPaintBuffers);
    pBuffer->pNext = g_pPaintBuffers;
    g_pPaintBuffers = pBuffer;
    LeaveCriticalSection(&g_csPaintBuffers);
}

static void
UnlinkBuffer(
    _In_ UXPAINTBUFFER* pBuffer)
{
    UXPAINTBUFFER** pp;

    EnterCriticalSection(&g_csPaintBuffers);
    for (pp = &g_pPaintBuffers; *pp; pp = &(*pp)->pNext)
    {
        if (*pp == pBuffer)
        {
            *pp = pBuffer->pNext;
            break;
        }
    }
    LeaveCriticalSection(&g_csPaintBuffers);
}

/* Next animating buffer after pAfter (or the first one) that belongs to hwnd */
static UXPAINTBUFFER*
NextAnimation(
    _In_opt_ UXPAINTBUFFER* pAfter,
    _In_ HWND hwnd)
{
    UXPAINTBUFFER* p;

    EnterCriticalSection(&g_csPaintBuffers);
    for (p = pAfter ? pAfter->pNext : g_pPaintBuffers; p; p = p->pNext)
    {
        if (p->State == UxBufferAnimating && p->hwnd == hwnd)
            break;
    }
    LeaveCriticalSection(&g_csPaintBuffers);
    return p;
}

static void
ReleaseSurface(
    _Inout_ UXSURFACE* pSurface)
{
    if (pSurface->hdc)
    {
        if (pSurface->hbmOld)
            SelectObject(pSurface->hdc, pSurface->hbmOld);
        DeleteDC(pSurface->hdc);
    }
    if (pSurface->hbm)
        DeleteObject(pSurface->hbm);
    ZeroMemory(pSurface, sizeof(*pSurface));
}

static void
DestroyBuffer(
    _In_ UXPAINTBUFFER* pBuffer)
{
    if (pBuffer->fTimer)
        KillTimer(pBuffer->hwnd, (UINT_PTR)pBuffer);

    ReleaseSurface(&pBuffer->Surface);
    ReleaseSurface(&pBuffer->From);
    HeapFree(GetProcessHeap(), 0, pBuffer);
}

void
UxBufferedPaintProcessDetach(VOID)
{
    if (!g_fPaintBuffersInit)
        return;

    g_fPaintBuffersInit = FALSE;
    while (g_pPaintBuffers)
    {
        UXPAINTBUFFER* buffer = g_pPaintBuffers;
        g_pPaintBuffers = buffer->pNext;
        DestroyBuffer(buffer);
    }
    DeleteCriticalSection(&g_csPaintBuffers);
}

static BOOL
CreateSurfaceBitmap(
    _In_ const UXPAINTBUFFER* pBuffer,
    _Inout_ UXSURFACE* pSurface,
    _In_ HDC hdcTarget)
{
    struct
    {
        BITMAPINFOHEADER bmiHeader;
        RGBQUAD bmiColors[2];
    } bmi;
    void* pvBits = NULL;

    if (pBuffer->Format == BPBF_COMPATIBLEBITMAP)
    {
        pSurface->hbm = CreateCompatibleBitmap(hdcTarget, pBuffer->cx, pBuffer->cy);
        return pSurface->hbm != NULL;
    }

    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = pBuffer->cx;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biCompression = BI_RGB;
    if (pBuffer->Format == BPBF_TOPDOWNMONODIB)
    {
        bmi.bmiHeader.biBitCount = 1;
        bmi.bmiHeader.biHeight = -pBuffer->cy;
        bmi.bmiColors[1].rgbRed = 0xFF;
        bmi.bmiColors[1].rgbGreen = 0xFF;
        bmi.bmiColors[1].rgbBlue = 0xFF;
    }
    else
    {
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biHeight = (pBuffer->Format == BPBF_TOPDOWNDIB) ? -pBuffer->cy : pBuffer->cy;
    }

    pSurface->hbm = CreateDIBSection(pSurface->hdc, (BITMAPINFO*)&bmi, DIB_RGB_COLORS, &pvBits, NULL, 0);
    if (!pSurface->hbm)
        return FALSE;

    /* Rows are addressed top down whichever way the DIB is stored */
    if (pBuffer->Format == BPBF_TOPDOWNDIB)
    {
        pSurface->pBits = (RGBQUAD*)pvBits;
        pSurface->lDelta = pBuffer->cx * sizeof(RGBQUAD);
    }
    else if (pBuffer->Format == BPBF_DIB)
    {
        pSurface->pBits = (RGBQUAD*)pvBits + (pBuffer->cy - 1) * pBuffer->cx;
        pSurface->lDelta = -(LONG)(pBuffer->cx * sizeof(RGBQUAD));
    }
    else
    {
        pSurface->pBits = (RGBQUAD*)pvBits;
        pSurface->lDelta = ((pBuffer->cx + 31) / 32) * 4;
    }
    return TRUE;
}

/* Painting outside what the target can show is clipped away in the buffer too */
static void
ApplyTargetClip(
    _In_ const UXPAINTBUFFER* pBuffer,
    _In_ HDC hdcSurface)
{
    HRGN hrgn;
    POINT ptOrg;
    POINT ptLogical = { 0, 0 };

    if (GetObjectType(pBuffer->hdcTarget) != OBJ_DC || !WindowFromDC(pBuffer->hdcTarget))
        return;

    hrgn = CreateRectRgn(0, 0, 0, 0);
    if (!hrgn)
        return;

    /* SYSRGN is in screen coordinates; the buffer's device origin is the target rectangle */
    if (GetRandomRgn(pBuffer->hdcTarget, hrgn, SYSRGN) == 1 && GetDCOrgEx(pBuffer->hdcTarget, &ptOrg))
    {
        LPtoDP(pBuffer->hdcTarget, &ptLogical, 1);
        OffsetRgn(hrgn,
                  -ptOrg.x - ptLogical.x - pBuffer->rcTarget.left,
                  -ptOrg.y - ptLogical.y - pBuffer->rcTarget.top);
        SelectClipRgn(hdcSurface, hrgn);
    }
    DeleteObject(hrgn);
}

/* Builds a surface the caller paints in target coordinates; hdcTarget and rcTarget must be set */
static BOOL
CreateSurface(
    _In_ const UXPAINTBUFFER* pBuffer,
    _Inout_ UXSURFACE* pSurface,
    _In_ DWORD dwFlags)
{
    pSurface->hdc = CreateCompatibleDC(pBuffer->hdcTarget);
    if (!pSurface->hdc || !CreateSurfaceBitmap(pBuffer, pSurface, pBuffer->hdcTarget))
    {
        ReleaseSurface(pSurface);
        return FALSE;
    }
    pSurface->hbmOld = SelectObject(pSurface->hdc, pSurface->hbm);

    /* A new DIB starts cleared; a compatible bitmap only when asked to */
    if ((dwFlags & BPPF_ERASE) && pBuffer->Format == BPBF_COMPATIBLEBITMAP)
    {
        RECT rc = { 0, 0, pBuffer->cx, pBuffer->cy };
        FillRect(pSurface->hdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    }

    SetViewportOrgEx(pSurface->hdc, 0, 0, NULL);
    SetWindowOrgEx(pSurface->hdc, pBuffer->rcTarget.left, pBuffer->rcTarget.top, NULL);
    if (dwFlags & BPPF_NOCLIP)
        SelectClipRgn(pSurface->hdc, NULL);
    else
        ApplyTargetClip(pBuffer, pSurface->hdc);

    return TRUE;
}

/* A rectangle in target coordinates as rows and columns of the buffer, mirrored for RTL */
static BOOL
BufferRect(
    _In_ const UXPAINTBUFFER* pBuffer,
    _In_opt_ const RECT* prc,
    _Out_ RECT* prcBuffer)
{
    RECT rc = pBuffer->rcTarget;
    LONG cx;

    if (prc && !IntersectRect(&rc, prc, &pBuffer->rcTarget))
        return FALSE;

    if (GetLayout(pBuffer->Surface.hdc) & LAYOUT_RTL)
    {
        cx = rc.right - rc.left;
        rc.right = pBuffer->rcTarget.left + pBuffer->cx - (rc.left - pBuffer->rcTarget.left);
        rc.left = rc.right - cx;
    }
    OffsetRect(&rc, -pBuffer->rcTarget.left, -pBuffer->rcTarget.top);
    *prcBuffer = rc;
    return !IsRectEmpty(&rc);
}

static void
ClearSurface(
    _In_ const UXPAINTBUFFER* pBuffer,
    _In_ const UXSURFACE* pSurface,
    _In_opt_ const RECT* prc)
{
    RECT rc;
    int y;

    if (pBuffer->Format == BPBF_DIB || pBuffer->Format == BPBF_TOPDOWNDIB)
    {
        if (BufferRect(pBuffer, prc, &rc))
        {
            for (y = rc.top; y < rc.bottom; y++)
                ZeroMemory((BYTE*)pSurface->pBits + y * pSurface->lDelta + rc.left * sizeof(RGBQUAD),
                           (rc.right - rc.left) * sizeof(RGBQUAD));
        }
        return;
    }

    rc = pBuffer->rcTarget;
    if (prc && !IntersectRect(&rc, prc, &pBuffer->rcTarget))
        return;
    FillRect(pSurface->hdc,
             &rc,
             (HBRUSH)GetStockObject(pBuffer->Format == BPBF_TOPDOWNMONODIB ? WHITE_BRUSH : BLACK_BRUSH));
}

/* Clips hdc to the target rectangle less the excluded one; returns the clip to restore */
static BOOL
PushTargetClip(
    _In_ const UXPAINTBUFFER* pBuffer,
    _In_ HDC hdc,
    _Out_ HRGN* phrgnSaved)
{
    const RECT* prc = &pBuffer->rcTarget;

    *phrgnSaved = CreateRectRgn(0, 0, 0, 0);
    if (*phrgnSaved && GetClipRgn(hdc, *phrgnSaved) != 1)
    {
        DeleteObject(*phrgnSaved);
        *phrgnSaved = NULL;
    }

    if (IntersectClipRect(hdc, prc->left, prc->top, prc->right, prc->bottom) == ERROR)
        return FALSE;

    if (!IsRectEmpty(&pBuffer->rcExclude) &&
        ExcludeClipRect(hdc,
                        pBuffer->rcExclude.left,
                        pBuffer->rcExclude.top,
                        pBuffer->rcExclude.right,
                        pBuffer->rcExclude.bottom) == ERROR)
    {
        return FALSE;
    }
    return TRUE;
}

static void
PopTargetClip(
    _In_ HDC hdc,
    _In_opt_ HRGN hrgnSaved)
{
    SelectClipRgn(hdc, hrgnSaved);
    if (hrgnSaved)
        DeleteObject(hrgnSaved);
}

/* Copies a surface onto the target with the buffer's blend */
static HRESULT
PaintToTarget(
    _In_ const UXPAINTBUFFER* pBuffer,
    _In_ HDC hdcSource)
{
    const RECT* prc = &pBuffer->rcTarget;
    HRGN hrgnSaved;
    BOOL fClip;

    if (!pBuffer->hdcTarget)
        return E_FAIL;

    fClip = PushTargetClip(pBuffer, pBuffer->hdcTarget, &hrgnSaved);
    if (fClip && hdcSource)
    {
        if (pBuffer->Blend.SourceConstantAlpha != 0xFF || pBuffer->Blend.AlphaFormat == AC_SRC_ALPHA)
        {
            if (pBuffer->Blend.SourceConstantAlpha)
            {
                GdiAlphaBlend(pBuffer->hdcTarget,
                              prc->left,
                              prc->top,
                              prc->right - prc->left,
                              prc->bottom - prc->top,
                              hdcSource,
                              prc->left,
                              prc->top,
                              prc->right - prc->left,
                              prc->bottom - prc->top,
                              pBuffer->Blend);
            }
        }
        else
        {
            BitBlt(pBuffer->hdcTarget,
                   prc->left,
                   prc->top,
                   prc->right - prc->left,
                   prc->bottom - prc->top,
                   hdcSource,
                   prc->left,
                   prc->top,
                   SRCCOPY);
        }
    }
    PopTargetClip(pBuffer->hdcTarget, hrgnSaved);

    return fClip ? S_OK : E_FAIL;
}

/* Every fade style draws the final frame over the first with a linear constant alpha */
static HRESULT
PaintFade(
    _In_ HDC hdcDest,
    _In_ HDC hdcFinal,
    _In_ DWORD dwElapsed,
    _In_ const RECT* prc,
    _In_ const BP_ANIMATIONPARAMS* pAnim)
{
    BLENDFUNCTION Blend = { AC_SRC_OVER, 0, 0, 0 };
    int cx = prc->right - prc->left;
    int cy = prc->bottom - prc->top;
    BOOL fOk;

    if (!hdcDest || !hdcFinal || !pAnim->dwDuration)
        return E_FAIL;

    Blend.SourceConstantAlpha = (BYTE)(255 * min(dwElapsed, pAnim->dwDuration) / pAnim->dwDuration);
    if (Blend.SourceConstantAlpha == 0xFF)
        fOk = BitBlt(hdcDest, prc->left, prc->top, cx, cy, hdcFinal, prc->left, prc->top, SRCCOPY);
    else
        fOk = GdiAlphaBlend(hdcDest, prc->left, prc->top, cx, cy, hdcFinal, prc->left, prc->top, cx, cy, Blend);

    return fOk ? S_OK : E_FAIL;
}

static SIZE
GetWindowSize(
    _In_ HWND hwnd)
{
    RECT rc = { 0, 0, 0, 0 };
    SIZE size;

    GetWindowRect(hwnd, &rc);
    size.cx = rc.right - rc.left;
    size.cy = rc.bottom - rc.top;
    return size;
}

/* A fade is dropped once the window changes size under it */
static BOOL
WindowSizeMatches(
    _In_ const UXPAINTBUFFER* pBuffer)
{
    SIZE size;

    if (!IsWindow(pBuffer->hwnd))
        return FALSE;

    size = GetWindowSize(pBuffer->hwnd);
    return size.cx == pBuffer->sizeWindow.cx && size.cy == pBuffer->sizeWindow.cy;
}

/* Invalidates the animated area so the window paints the next frame right away */
static void
RedrawAnimationTarget(
    _In_ UXPAINTBUFFER* pBuffer)
{
    UINT uFlags = RDW_INVALIDATE | RDW_UPDATENOW;
    HRGN hrgn;

    hrgn = CreateRectRgnIndirect(&pBuffer->rcTarget);
    if (!hrgn)
        return;

    if (!IsRectEmpty(&pBuffer->rcExclude))
    {
        HRGN hrgnExclude = CreateRectRgnIndirect(&pBuffer->rcExclude);

        if (hrgnExclude)
        {
            CombineRgn(hrgn, hrgn, hrgnExclude, RGN_DIFF);
            DeleteObject(hrgnExclude);
        }
    }

    /* Non-client areas are given in window coordinates; move them into client space */
    if (pBuffer->fNonClient)
    {
        RECT rcWindow = { 0, 0, 0, 0 };

        GetWindowRect(pBuffer->hwnd, &rcWindow);
        MapWindowPoints(NULL, pBuffer->hwnd, (LPPOINT)&rcWindow, 2);
        OffsetRgn(hrgn, rcWindow.left, rcWindow.top);
        uFlags |= RDW_FRAME;
    }

    pBuffer->fRedrawing = TRUE;
    RedrawWindow(pBuffer->hwnd, NULL, hrgn, uFlags);
    pBuffer->fRedrawing = FALSE;
    DeleteObject(hrgn);
}

static void
StopAnimationTimer(
    _In_ UXPAINTBUFFER* pBuffer)
{
    if (pBuffer->fTimer)
    {
        KillTimer(pBuffer->hwnd, (UINT_PTR)pBuffer);
        pBuffer->fTimer = FALSE;
    }
}

static VOID
CALLBACK
AnimationTimerProc(
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ UINT_PTR idEvent,
    _In_ DWORD dwTime);

static HRESULT
StartAnimationTimer(
    _In_ UXPAINTBUFFER* pBuffer)
{
    if (pBuffer->State != UxBufferPainting)
        return E_FAIL;

    if (!pBuffer->hwnd ||
        pBuffer->Anim.style < BPAS_LINEAR || pBuffer->Anim.style > BPAS_SINE ||
        !pBuffer->Anim.dwDuration)
    {
        return E_FAIL;
    }

    pBuffer->dwStart = GetTickCount();
    if (!SetTimer(pBuffer->hwnd, (UINT_PTR)pBuffer, UX_ANIMATION_TICK, AnimationTimerProc))
        return E_FAIL;

    pBuffer->fTimer = TRUE;
    return S_OK;
}

/* Shows the final frame and leaves the buffer idle so it can be freed */
static void
EndAnimation(
    _In_ UXPAINTBUFFER* pBuffer)
{
    if (pBuffer->State != UxBufferAnimating)
        return;

    pBuffer->dwStart = 0;
    RedrawAnimationTarget(pBuffer);
    StopAnimationTimer(pBuffer);
    pBuffer->hwnd = NULL;
    pBuffer->fRedrawing = FALSE;
    pBuffer->State = UxBufferIdle;
}

static void
EndAndFreeAnimation(
    _In_ UXPAINTBUFFER* pBuffer)
{
    EndAnimation(pBuffer);
    UnlinkBuffer(pBuffer);
    DestroyBuffer(pBuffer);
}

static VOID
CALLBACK
AnimationTimerProc(
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ UINT_PTR idEvent,
    _In_ DWORD dwTime)
{
    UXPAINTBUFFER* pBuffer = LookupBuffer((HANDLE)idEvent);

    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(dwTime);

    if (!pBuffer || pBuffer->State != UxBufferAnimating)
    {
        KillTimer(hwnd, idEvent);
        if (pBuffer)
            pBuffer->fTimer = FALSE;
        return;
    }

    if (GetTickCount() - pBuffer->dwStart < pBuffer->Anim.dwDuration && WindowSizeMatches(pBuffer))
    {
        RedrawAnimationTarget(pBuffer);
        return;
    }

    EndAndFreeAnimation(pBuffer);
}

/* Ends fades of the window that overlap a new animation rectangle without matching it */
static void
StopConflictingAnimations(
    _In_ HWND hwnd,
    _In_ const RECT* prc)
{
    UXPAINTBUFFER* pBuffer;
    RECT rc;

    pBuffer = NextAnimation(NULL, hwnd);
    while (pBuffer)
    {
        if (!EqualRect(prc, &pBuffer->rcTarget) && IntersectRect(&rc, prc, &pBuffer->rcTarget))
        {
            /* Ending a fade repaints the window, so start over afterwards */
            EndAndFreeAnimation(pBuffer);
            pBuffer = NextAnimation(NULL, hwnd);
            continue;
        }
        pBuffer = NextAnimation(pBuffer, hwnd);
    }
}

/* Draws the current frame of one fade into a WM_PAINT DC */
static void
PaintAnimationFrame(
    _In_ const UXPAINTBUFFER* pBuffer,
    _In_ HDC hdc,
    _In_ DWORD dwElapsed)
{
    const RECT* prc = &pBuffer->rcTarget;
    HRGN hrgnSaved;

    if (!pBuffer->hwnd || !pBuffer->fTimer || !WindowSizeMatches(pBuffer))
        return;

    if (PushTargetClip(pBuffer, hdc, &hrgnSaved))
    {
        BitBlt(hdc, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top,
               pBuffer->From.hdc, prc->left, prc->top, SRCCOPY);
        PaintFade(hdc, pBuffer->Surface.hdc, dwElapsed, prc, &pBuffer->Anim);
    }
    PopTargetClip(hdc, hrgnSaved);
}

/* Shared end of a buffered paint or animation */
static HRESULT
EndBuffer(
    _In_ UXPAINTBUFFER* pBuffer,
    _In_ BOOL fUpdateTarget)
{
    HRESULT hr = E_FAIL;

    if (pBuffer->State == UxBufferPainting)
    {
        GdiFlush();

        if (pBuffer->fUpdating)
        {
            /* Begin ran again mid fade; restart the fade from the frame on screen */
            pBuffer->sizeWindow = GetWindowSize(pBuffer->hwnd);
            hr = S_OK;
            if (pBuffer->NextAnim.style != BPAS_NONE && pBuffer->NextAnim.dwDuration)
            {
                StopAnimationTimer(pBuffer);
                pBuffer->Anim = pBuffer->NextAnim;
                hr = StartAnimationTimer(pBuffer);
            }
            else if (!pBuffer->fTimer)
            {
                /* A tick during the repaint stopped the timer; keep the old fade going */
                hr = StartAnimationTimer(pBuffer);
            }
            pBuffer->State = UxBufferAnimating;

            if (SUCCEEDED(hr))
            {
                PaintToTarget(pBuffer, pBuffer->From.hdc);
            }
            else
            {
                EndAnimation(pBuffer);
                PaintToTarget(pBuffer, pBuffer->Surface.hdc);
                pBuffer->hwnd = NULL;
                pBuffer->State = UxBufferIdle;
            }
        }
        else if (fUpdateTarget &&
                 GetObjectType(pBuffer->hdcTarget) == OBJ_DC &&
                 pBuffer->Anim.style != BPAS_NONE &&
                 pBuffer->Anim.dwDuration)
        {
            pBuffer->fRedrawing = FALSE;
            if (pBuffer->hwnd)
            {
                pBuffer->sizeWindow = GetWindowSize(pBuffer->hwnd);
                hr = StartAnimationTimer(pBuffer);
            }

            if (SUCCEEDED(hr))
            {
                pBuffer->State = UxBufferAnimating;
                PaintToTarget(pBuffer, pBuffer->From.hdc);
            }
            else
            {
                pBuffer->hwnd = NULL;
                pBuffer->State = UxBufferIdle;
                PaintToTarget(pBuffer, pBuffer->Surface.hdc);
            }
        }
        else
        {
            hr = S_OK;
            if (fUpdateTarget)
                hr = PaintToTarget(pBuffer, pBuffer->Surface.hdc);
            pBuffer->hwnd = NULL;
            pBuffer->State = UxBufferIdle;
        }

        pBuffer->hdcTarget = NULL;
    }

    if (pBuffer->State == UxBufferIdle)
    {
        UnlinkBuffer(pBuffer);
        DestroyBuffer(pBuffer);
    }
    return hr;
}

extern "C" {

HRESULT
WINAPI
BufferedPaintInit(VOID)
{
    return S_OK;
}

HRESULT
WINAPI
BufferedPaintUnInit(VOID)
{
    return S_OK;
}

HPAINTBUFFER
WINAPI
BeginBufferedPaint(
    _In_ HDC hdcTarget,
    _In_ const RECT* prcTarget,
    _In_ BP_BUFFERFORMAT dwFormat,
    _In_opt_ BP_PAINTPARAMS* pPaintParams,
    _Out_ HDC* phdc)
{
    static const BLENDFUNCTION DefaultBlend = { AC_SRC_OVER, 0, 255, 0 };
    UXPAINTBUFFER* pBuffer;
    DWORD dwFlags;

    if (!phdc)
        return NULL;
    *phdc = NULL;

    if ((pPaintParams && pPaintParams->cbSize != sizeof(*pPaintParams)) ||
        !hdcTarget ||
        !prcTarget ||
        IsRectEmpty(prcTarget) ||
        dwFormat > BPBF_TOPDOWNMONODIB ||
        (pPaintParams && pPaintParams->prcExclude && IsRectEmpty(pPaintParams->prcExclude)) ||
        !g_fPaintBuffersInit)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    pBuffer = (UXPAINTBUFFER*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*pBuffer));
    if (!pBuffer)
    {
        SetLastError(E_OUTOFMEMORY);
        return NULL;
    }

    dwFlags = pPaintParams ? pPaintParams->dwFlags : 0;
    pBuffer->State = UxBufferPainting;
    pBuffer->hdcTarget = hdcTarget;
    pBuffer->rcTarget = *prcTarget;
    if (pPaintParams && pPaintParams->prcExclude)
        pBuffer->rcExclude = *pPaintParams->prcExclude;
    pBuffer->Blend = (pPaintParams && pPaintParams->pBlendFunction) ? *pPaintParams->pBlendFunction : DefaultBlend;
    pBuffer->Format = dwFormat;
    pBuffer->cx = prcTarget->right - prcTarget->left;
    pBuffer->cy = prcTarget->bottom - prcTarget->top;

    if (!CreateSurface(pBuffer, &pBuffer->Surface, dwFlags))
    {
        DestroyBuffer(pBuffer);
        SetLastError(E_OUTOFMEMORY);
        return NULL;
    }

    LinkBuffer(pBuffer);

    *phdc = pBuffer->Surface.hdc;
    return (HPAINTBUFFER)pBuffer;
}

HRESULT
WINAPI
EndBufferedPaint(
    _In_ HPAINTBUFFER hBufferedPaint,
    _In_ BOOL fUpdateTarget)
{
    UXPAINTBUFFER* pBuffer = LookupBuffer(hBufferedPaint);

    if (!pBuffer)
        return E_INVALIDARG;

    return EndBuffer(pBuffer, fUpdateTarget);
}

HRESULT
WINAPI
BufferedPaintClear(
    _In_ HPAINTBUFFER hBufferedPaint,
    _In_opt_ const RECT* prc)
{
    UXPAINTBUFFER* pBuffer = LookupBuffer(hBufferedPaint);

    if (!pBuffer)
        return E_FAIL;

    ClearSurface(pBuffer, &pBuffer->Surface, prc);
    return S_OK;
}

HRESULT
WINAPI
BufferedPaintSetAlpha(
    _In_ HPAINTBUFFER hBufferedPaint,
    _In_opt_ const RECT* prc,
    _In_ BYTE alpha)
{
    UXPAINTBUFFER* pBuffer;
    RECT rc;
    int x, y;

    if (prc && (prc->left > prc->right || prc->top > prc->bottom))
        return E_INVALIDARG;
    if (prc && IsRectEmpty(prc))
        return S_OK;

    pBuffer = LookupBuffer(hBufferedPaint);
    if (!pBuffer)
        return E_FAIL;
    if (pBuffer->Format != BPBF_DIB && pBuffer->Format != BPBF_TOPDOWNDIB)
        return E_FAIL;

    if (BufferRect(pBuffer, prc, &rc))
    {
        for (y = rc.top; y < rc.bottom; y++)
        {
            RGBQUAD* pRow = (RGBQUAD*)((BYTE*)pBuffer->Surface.pBits + y * pBuffer->Surface.lDelta);
            for (x = rc.left; x < rc.right; x++)
                pRow[x].rgbReserved = alpha;
        }
    }
    return S_OK;
}

HRESULT
WINAPI
GetBufferedPaintBits(
    _In_ HPAINTBUFFER hBufferedPaint,
    _Outptr_ RGBQUAD** ppbBuffer,
    _Out_ int* pcxRow)
{
    UXPAINTBUFFER* pBuffer;

    if (!ppbBuffer || !pcxRow)
        return E_POINTER;
    *ppbBuffer = NULL;
    *pcxRow = 0;

    pBuffer = LookupBuffer(hBufferedPaint);
    if (!pBuffer || pBuffer->Format == BPBF_COMPATIBLEBITMAP)
        return E_FAIL;

    /* Bottom-up DIBs hand out their lowest row, as the bits are stored */
    if (pBuffer->Format == BPBF_DIB)
        *ppbBuffer = (RGBQUAD*)((BYTE*)pBuffer->Surface.pBits + (pBuffer->cy - 1) * pBuffer->Surface.lDelta);
    else
        *ppbBuffer = pBuffer->Surface.pBits;
    *pcxRow = pBuffer->cx;
    return S_OK;
}

HRESULT
WINAPI
GetBufferedPaintBitsEx(
    _In_ HPAINTBUFFER hBufferedPaint,
    _Outptr_ RGBQUAD** ppbBuffer,
    _Out_ int* pcxRow,
    _Out_opt_ int* pnBitsPerPixel)
{
    HRESULT hr = GetBufferedPaintBits(hBufferedPaint, ppbBuffer, pcxRow);

    if (SUCCEEDED(hr) && pnBitsPerPixel)
        *pnBitsPerPixel = 32;
    return hr;
}

HDC
WINAPI
GetBufferedPaintDC(
    _In_ HPAINTBUFFER hBufferedPaint)
{
    UXPAINTBUFFER* pBuffer = LookupBuffer(hBufferedPaint);

    return pBuffer ? pBuffer->Surface.hdc : NULL;
}

HDC
WINAPI
GetBufferedPaintTargetDC(
    _In_ HPAINTBUFFER hBufferedPaint)
{
    UXPAINTBUFFER* pBuffer = LookupBuffer(hBufferedPaint);

    return pBuffer ? pBuffer->hdcTarget : NULL;
}

HRESULT
WINAPI
GetBufferedPaintTargetRect(
    _In_ HPAINTBUFFER hBufferedPaint,
    _Out_ RECT* prc)
{
    UXPAINTBUFFER* pBuffer;

    if (!prc)
        return E_POINTER;

    pBuffer = LookupBuffer(hBufferedPaint);
    if (!pBuffer)
        return E_FAIL;

    *prc = pBuffer->rcTarget;
    return S_OK;
}

/* A fade over the same rectangle starts from the current frame and leaves phdcFrom empty. */
HANIMATIONBUFFER
WINAPI
BeginBufferedAnimation(
    _In_ HWND hwnd,
    _In_ HDC hdcTarget,
    _In_ const RECT* prcTarget,
    _In_ BP_BUFFERFORMAT dwFormat,
    _In_opt_ BP_PAINTPARAMS* pPaintParams,
    _In_ BP_ANIMATIONPARAMS* pAnimationParams,
    _Out_ HDC* phdcFrom,
    _Out_ HDC* phdcTo)
{
    static const BLENDFUNCTION DefaultBlend = { AC_SRC_OVER, 0, 255, 0 };
    UXPAINTBUFFER* pBuffer;
    RECT rcExclude = { 0, 0, 0, 0 };
    DWORD dwFlags;
    BOOL fOk;

    if (phdcFrom)
        *phdcFrom = NULL;
    if (phdcTo)
        *phdcTo = NULL;
    if (!phdcFrom || !phdcTo || !pAnimationParams || !g_fPaintBuffersInit)
        return NULL;

    if (hwnd && prcTarget)
        StopConflictingAnimations(hwnd, prcTarget);

    if ((pPaintParams && pPaintParams->cbSize != sizeof(*pPaintParams)) ||
        pAnimationParams->cbSize != sizeof(*pAnimationParams) ||
        !hdcTarget ||
        !prcTarget ||
        IsRectEmpty(prcTarget) ||
        dwFormat > BPBF_TOPDOWNMONODIB ||
        pAnimationParams->style > BPAS_SINE ||
        (pPaintParams && pPaintParams->prcExclude && IsRectEmpty(pPaintParams->prcExclude)))
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    dwFlags = pPaintParams ? pPaintParams->dwFlags : 0;
    if (pPaintParams && pPaintParams->prcExclude)
        rcExclude = *pPaintParams->prcExclude;

    if (!hwnd && !(dwFlags & BPPF_NOCLIP) && GetObjectType(hdcTarget) == OBJ_DC)
        hwnd = WindowFromDC(hdcTarget);

    /* A running fade of the same area is picked up where it is */
    pBuffer = NULL;
    if (hwnd)
    {
        for (pBuffer = NextAnimation(NULL, hwnd); pBuffer; pBuffer = NextAnimation(pBuffer, hwnd))
        {
            if (pBuffer->Format == dwFormat &&
                EqualRect(&pBuffer->rcTarget, prcTarget) &&
                EqualRect(&pBuffer->rcExclude, &rcExclude) &&
                !((pBuffer->fNonClient ^ pAnimationParams->dwFlags) & 1))
            {
                break;
            }
        }
    }

    if (pBuffer)
    {
        pBuffer->fUpdating = TRUE;
        pBuffer->NextAnim = *pAnimationParams;

        /* Freeze the frame that is showing as the new starting point */
        SelectClipRgn(pBuffer->From.hdc, NULL);
        if (FAILED(PaintFade(pBuffer->From.hdc, pBuffer->Surface.hdc, GetTickCount() - pBuffer->dwStart,
                             &pBuffer->rcTarget, &pBuffer->Anim)))
        {
            ClearSurface(pBuffer, &pBuffer->From, NULL);
            *phdcFrom = pBuffer->From.hdc;
        }

        SelectClipRgn(pBuffer->Surface.hdc, NULL);
        if (dwFlags & BPPF_ERASE)
            ClearSurface(pBuffer, &pBuffer->Surface, NULL);
        *phdcTo = pBuffer->Surface.hdc;
    }
    else
    {
        pBuffer = (UXPAINTBUFFER*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*pBuffer));
        if (!pBuffer)
        {
            SetLastError(E_OUTOFMEMORY);
            return NULL;
        }

        pBuffer->hdcTarget = hdcTarget;
        pBuffer->rcTarget = *prcTarget;
        pBuffer->Format = dwFormat;
        pBuffer->cx = prcTarget->right - prcTarget->left;
        pBuffer->cy = prcTarget->bottom - prcTarget->top;

        if (hwnd &&
            GetObjectType(hdcTarget) == OBJ_DC &&
            pAnimationParams->style != BPAS_NONE &&
            pAnimationParams->dwDuration)
        {
            fOk = CreateSurface(pBuffer, &pBuffer->Surface, dwFlags | BPPF_NOCLIP) &&
                  CreateSurface(pBuffer, &pBuffer->From, dwFlags | BPPF_NOCLIP);
            if (fOk)
                *phdcFrom = pBuffer->From.hdc;
        }
        else
        {
            fOk = CreateSurface(pBuffer, &pBuffer->Surface, dwFlags);
        }

        if (!fOk)
        {
            DestroyBuffer(pBuffer);
            *phdcFrom = NULL;
            SetLastError(E_OUTOFMEMORY);
            return NULL;
        }

        pBuffer->Anim = *pAnimationParams;
        pBuffer->fNonClient = (dwFlags & BPPF_NONCLIENT) ? TRUE : FALSE;
        *phdcTo = pBuffer->Surface.hdc;
        LinkBuffer(pBuffer);
    }

    pBuffer->hdcTarget = hdcTarget;
    pBuffer->hwnd = hwnd;
    pBuffer->rcTarget = *prcTarget;
    pBuffer->rcExclude = rcExclude;
    pBuffer->sizeWindow.cx = 0;
    pBuffer->sizeWindow.cy = 0;
    pBuffer->Blend = (pPaintParams && pPaintParams->pBlendFunction) ? *pPaintParams->pBlendFunction : DefaultBlend;
    pBuffer->State = UxBufferPainting;

    SetLastError(S_OK);
    return (HANIMATIONBUFFER)pBuffer;
}

HRESULT
WINAPI
EndBufferedAnimation(
    _In_ HANIMATIONBUFFER hbpAnimation,
    _In_ BOOL fUpdateTarget)
{
    UXPAINTBUFFER* pBuffer;

    if (!hbpAnimation)
        return E_INVALIDARG;

    pBuffer = LookupBuffer(hbpAnimation);
    if (!pBuffer)
        return E_INVALIDARG;

    return EndBuffer(pBuffer, fUpdateTarget);
}

/* Called from WM_PAINT; TRUE means the frame was drawn and the window should skip its own paint */
BOOL
WINAPI
BufferedPaintRenderAnimation(
    _In_ HWND hwnd,
    _In_ HDC hdcTarget)
{
    UXPAINTBUFFER* pBuffer;
    DWORD dwElapsed;

    for (pBuffer = NextAnimation(NULL, hwnd); pBuffer; pBuffer = NextAnimation(pBuffer, hwnd))
    {
        if (pBuffer->fRedrawing)
            break;
    }
    if (!pBuffer)
        return FALSE;

    for (pBuffer = NextAnimation(NULL, hwnd); pBuffer; pBuffer = NextAnimation(pBuffer, hwnd))
    {
        dwElapsed = min(GetTickCount() - pBuffer->dwStart, pBuffer->Anim.dwDuration);
        PaintAnimationFrame(pBuffer, hdcTarget, dwElapsed);
    }
    return TRUE;
}

HRESULT
WINAPI
BufferedPaintStopAllAnimations(
    _In_ HWND hwnd)
{
    UXPAINTBUFFER* pBuffer;

    while ((pBuffer = NextAnimation(NULL, hwnd)) != NULL)
        EndAndFreeAnimation(pBuffer);

    return S_OK;
}

} /* extern "C" */
