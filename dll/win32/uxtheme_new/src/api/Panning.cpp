/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Window bounce when a pan runs past the end of its content
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"
#include <dwmapi.h>
#include <math.h>

/* Set on the root window while it is being moved by overpan feedback */
#define UX_PROP_PANNING_FEEDBACK    0xA91D

#define UX_PAN_SWP_FLAGS        (SWP_ASYNCWINDOWPOS | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE)
#define UX_PAN_DEADZONE         3
#define UX_PAN_MAX_OFFSET       20
#define UX_SNAPBACK_TICK        17
#define UX_SNAPBACK_SECONDS     0.125
#define UX_SNAPBACK_PING_MS     40

struct UXPANMANAGER;

/* One window being displaced, and later eased back to where it started */
struct UXPANANIMATION
{
    RECT rcHome;
    RECT rcDisplaced;
    HWND hwndTarget;
    HWND hwndRoot;
    POINT ptCarry;
    UXPANMANAGER* pManager;
    BOOL fSnapping;
    BOOL fSliding;
    BOOL fInInertia;
    BOOL fInertiaSeen;
    BOOL fFinished;
    UINT_PTR idTimer;
    double dStart;
};

/* The live animation, and one that may still be snapping back */
struct UXPANMANAGER
{
    UXPANANIMATION* pActive;
    UXPANANIMATION* pReturning;
    BOOL fEnabled;
};

static volatile LONG g_dwPanThread;
static HWND g_hwndPanning;
static UXPANMANAGER* g_pPanManager;
static UXPANANIMATION* g_pSnapping;

static double
CurrentSeconds(void)
{
    LARGE_INTEGER liCount;
    LARGE_INTEGER liFrequency;

    QueryPerformanceCounter(&liCount);
    QueryPerformanceFrequency(&liFrequency);
    if (!liFrequency.QuadPart)
        return 0.0;

    return (double)liCount.QuadPart / (double)liFrequency.QuadPart;
}

static HRESULT
LastErrorResult(void)
{
    DWORD dwError = GetLastError();

    return dwError ? HRESULT_FROM_WIN32(dwError) : S_OK;
}

/* Feedback is on unless the user turned "Bouncing" off, and only with composition */
static BOOL
IsPanFeedbackEnabled(void)
{
    BOOL fComposited = FALSE;
    BOOL fEnabled = TRUE;
    HKEY hKey = NULL;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Wisp\\Touch", 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        DWORD dwValue = 0;
        DWORD cbValue = sizeof(dwValue);

        if (RegGetValueW(hKey, NULL, L"Bouncing", RRF_RT_REG_DWORD, NULL, &dwValue, &cbValue) == ERROR_SUCCESS &&
            dwValue == 0)
        {
            fEnabled = FALSE;
        }
        RegCloseKey(hKey);
    }

#ifdef UXTHEME_USE_DWM
    if (FAILED(DwmIsCompositionEnabled(&fComposited)))
        fComposited = FALSE;
#endif

    return fEnabled && fComposited;
}

static BOOL
RestoreDisplacedWindow(
    _Inout_ UXPANANIMATION* pAnim)
{
    RECT rcNow;

    if (pAnim->fSnapping)
        return FALSE;

    SetRectEmpty(&rcNow);
    GetWindowRect(pAnim->hwndRoot, &rcNow);
    if (IsRectEmpty(&pAnim->rcHome) || EqualRect(&rcNow, &pAnim->rcHome))
        return FALSE;

    if (!SetWindowPos(pAnim->hwndRoot, NULL, pAnim->rcHome.left, pAnim->rcHome.top,
                      pAnim->rcHome.right - pAnim->rcHome.left,
                      pAnim->rcHome.bottom - pAnim->rcHome.top, UX_PAN_SWP_FLAGS))
    {
        return FALSE;
    }

    SetRectEmpty(&pAnim->rcHome);
    return TRUE;
}

static VOID
StopSnapBack(
    _Inout_ UXPANANIMATION* pAnim)
{
    pAnim->fSnapping = FALSE;
    RemovePropW(pAnim->hwndRoot, (LPCWSTR)MAKEINTATOM(UX_PROP_PANNING_FEEDBACK));

    if (pAnim->idTimer && KillTimer(NULL, pAnim->idTimer))
    {
        if (g_pSnapping == pAnim)
            g_pSnapping = NULL;
        pAnim->idTimer = 0;
        SetRectEmpty(&pAnim->rcDisplaced);
    }
}

static VOID
DestroyAnimation(
    _In_ UXPANANIMATION* pAnim)
{
    if (!pAnim->fFinished)
    {
        RestoreDisplacedWindow(pAnim);
        StopSnapBack(pAnim);
    }

    if (g_pSnapping == pAnim)
        g_pSnapping = NULL;

    ThemeHeapFree(pAnim);
}

static VOID
DeleteFinishedAnimations(
    _Inout_ UXPANMANAGER* pManager)
{
    UXPANANIMATION* pAnim;

    pAnim = pManager->pActive;
    if (pAnim && pAnim->fFinished)
    {
        pManager->pActive = NULL;
        DestroyAnimation(pAnim);
    }

    pAnim = pManager->pReturning;
    if (pAnim && pAnim->fFinished)
    {
        pManager->pReturning = NULL;
        DestroyAnimation(pAnim);
    }
}

/* Eases the window home along an arctangent curve over an eighth of a second */
static VOID
CALLBACK
SnapBackTimerProc(
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ UINT_PTR idEvent,
    _In_ DWORD dwTime)
{
    UXPANANIMATION* pAnim = g_pSnapping;
    double dLow = atan(-2.0);
    double dSpan = atan(2.0) - dLow;
    double dElapsed;
    double dScaleX, dScaleY;
    int cx, cy;

    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(idEvent);
    UNREFERENCED_PARAMETER(dwTime);

    if (!pAnim || IsRectEmpty(&pAnim->rcDisplaced))
        return;

    dScaleX = (double)(pAnim->rcDisplaced.right - pAnim->rcHome.right) / dSpan;
    dScaleY = (double)(pAnim->rcDisplaced.bottom - pAnim->rcHome.bottom) / dSpan;
    cx = pAnim->rcDisplaced.right - pAnim->rcDisplaced.left;
    cy = pAnim->rcDisplaced.bottom - pAnim->rcDisplaced.top;
    dElapsed = CurrentSeconds() - pAnim->dStart;

    if (dElapsed >= UX_SNAPBACK_SECONDS)
    {
        UXPANMANAGER* pManager = pAnim->pManager;

        SetWindowPos(pAnim->hwndRoot, NULL, pAnim->rcHome.left, pAnim->rcHome.top, cx, cy, UX_PAN_SWP_FLAGS);
        StopSnapBack(pAnim);
        SetRectEmpty(&pAnim->rcHome);
        pAnim->fFinished = TRUE;
        if (pManager)
        {
            pAnim->pManager = NULL;
            DeleteFinishedAnimations(pManager);
        }
    }
    else
    {
        DWORD_PTR dwResult = 0;

        /* A hung window is left where it is for this tick */
        if (SendMessageTimeoutW(pAnim->hwndRoot, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, UX_SNAPBACK_PING_MS, &dwResult))
        {
            double dProgress = atan(dElapsed * 32.0 - 2.0) - dLow;

            SetWindowPos(pAnim->hwndRoot, NULL,
                         pAnim->rcDisplaced.left - (int)(dProgress * dScaleX),
                         pAnim->rcDisplaced.top - (int)(dProgress * dScaleY),
                         cx, cy, UX_PAN_SWP_FLAGS);
        }
    }
}

static BOOL
StartSnapBack(
    _Inout_ UXPANANIMATION* pAnim)
{
    if (pAnim->fSnapping)
        return FALSE;

    pAnim->fSnapping = TRUE;
    if (IsRectEmpty(&pAnim->rcHome) || !GetWindowRect(pAnim->hwndRoot, &pAnim->rcDisplaced))
        return FALSE;

    pAnim->dStart = CurrentSeconds();
    g_pSnapping = pAnim;
    pAnim->idTimer = SetTimer(NULL, 0, UX_SNAPBACK_TICK, SnapBackTimerProc);
    return pAnim->idTimer != 0;
}

/* Marks the animation done now, or lets a pending snap back finish it */
static BOOL
FinishAnimation(
    _Inout_ UXPANANIMATION* pAnim,
    _In_ BOOL fForce)
{
    if (pAnim->fFinished)
        return TRUE;

    if (fForce)
    {
        pAnim->fFinished = TRUE;
        StopSnapBack(pAnim);
    }
    else if (!pAnim->fSnapping)
    {
        if (IsRectEmpty(&pAnim->rcHome))
            pAnim->fFinished = TRUE;
        else
            StartSnapBack(pAnim);
    }

    return pAnim->fFinished;
}

static VOID
ForceEndAnimation(
    _Inout_ UXPANANIMATION** ppAnim,
    _In_ BOOL fRestore)
{
    UXPANANIMATION* pAnim = *ppAnim;

    *ppAnim = NULL;
    if (!pAnim)
        return;

    if (fRestore)
        RestoreDisplacedWindow(pAnim);
    FinishAnimation(pAnim, TRUE);
    DestroyAnimation(pAnim);
}

/* Small overpans pass through, larger ones grow with the square root up to a cap */
static int
DampOffset(
    _In_ int iOffset,
    _In_ int iKnee)
{
    int iMagnitude = (iOffset < 0) ? -iOffset : iOffset;

    if (iMagnitude > UX_PAN_DEADZONE)
    {
        double dRoot = sqrt((double)iMagnitude - (double)iKnee);

        iMagnitude = ((double)iKnee + dRoot > UX_PAN_MAX_OFFSET) ? UX_PAN_MAX_OFFSET : iKnee + (int)dRoot;
    }

    return (iOffset < 0) ? -iMagnitude : iMagnitude;
}

static HRESULT
SlideWindow(
    _Inout_ UXPANANIMATION* pAnim,
    _In_ LONG lOverpanX,
    _In_ LONG lOverpanY)
{
    HRESULT hr = S_OK;
    RECT rcNow;
    int dx, dy;

    if (pAnim->fSliding)
        return S_OK;

    /* The second inertia update means the pan has stopped pushing, so start going home */
    if (pAnim->fInInertia)
    {
        if (pAnim->fInertiaSeen)
        {
            StartSnapBack(pAnim);
            return S_OK;
        }
        pAnim->fInertiaSeen = TRUE;
    }

    pAnim->fSliding = TRUE;

    if (IsRectEmpty(&pAnim->rcHome))
    {
        SetRectEmpty(&rcNow);
        if (GetWindowRect(pAnim->hwndRoot, &rcNow))
            pAnim->rcHome = rcNow;
        else
            hr = LastErrorResult();
    }

    if (SUCCEEDED(hr))
    {
        dx = DampOffset(pAnim->ptCarry.x + lOverpanX, pAnim->fInInertia ? 1 : UX_PAN_DEADZONE);
        dy = DampOffset(pAnim->ptCarry.y + lOverpanY, UX_PAN_DEADZONE);

        if (!SetWindowPos(pAnim->hwndRoot, NULL, pAnim->rcHome.left + dx, pAnim->rcHome.top + dy,
                          pAnim->rcHome.right - pAnim->rcHome.left,
                          pAnim->rcHome.bottom - pAnim->rcHome.top, UX_PAN_SWP_FLAGS))
        {
            hr = LastErrorResult();
        }
    }

    pAnim->fSliding = FALSE;
    return hr;
}

static UXPANANIMATION*
CreateAnimation(
    _In_ HWND hwndTarget,
    _In_ HWND hwndRoot,
    _In_ const RECT* prcHome,
    _In_ UXPANMANAGER* pManager)
{
    UXPANANIMATION* pAnim = (UXPANANIMATION*)ThemeHeapAlloc(HEAP_ZERO_MEMORY, sizeof(*pAnim));
    RECT rcNow;

    if (!pAnim)
        return NULL;

    pAnim->rcHome = *prcHome;
    pAnim->hwndTarget = hwndTarget;
    pAnim->hwndRoot = hwndRoot;
    pAnim->pManager = pManager;

    /* Taking over a window that is still on its way home keeps its current offset */
    if (!IsRectEmpty(&pAnim->rcHome))
    {
        SetRectEmpty(&rcNow);
        GetWindowRect(hwndRoot, &rcNow);
        pAnim->ptCarry.x = rcNow.left - pAnim->rcHome.left;
        pAnim->ptCarry.y = rcNow.top - pAnim->rcHome.top;
    }

    return pAnim;
}

static BOOL
ManagerBegin(
    _Inout_ UXPANMANAGER* pManager,
    _In_ HWND hwnd)
{
    RECT rcHome;
    HWND hwndRoot;

    pManager->fEnabled = IsPanFeedbackEnabled();
    if (!pManager->fEnabled)
        return TRUE;

    if (pManager->pActive || !hwnd || !IsWindow(hwnd))
        return FALSE;

    hwndRoot = GetAncestor(hwnd, GA_ROOT);
    if (!hwndRoot || !SetPropW(hwndRoot, (LPCWSTR)MAKEINTATOM(UX_PROP_PANNING_FEEDBACK), (HANDLE)1))
        return FALSE;

    SetRectEmpty(&rcHome);
    if (pManager->pReturning && pManager->pReturning->hwndRoot == hwndRoot)
    {
        rcHome = pManager->pReturning->rcHome;
        ForceEndAnimation(&pManager->pReturning, FALSE);
    }

    pManager->pActive = CreateAnimation(hwnd, hwndRoot, &rcHome, pManager);
    if (pManager->pActive)
        return TRUE;

    RemovePropW(hwndRoot, (LPCWSTR)MAKEINTATOM(UX_PROP_PANNING_FEEDBACK));
    return FALSE;
}

static BOOL
ManagerEnd(
    _Inout_ UXPANMANAGER* pManager,
    _In_opt_ HWND hwnd,
    _In_ BOOL fAnimateBack)
{
    UXPANANIMATION* pAnim = pManager->pActive;

    if (!pManager->fEnabled)
        return TRUE;

    if (!hwnd || !IsWindow(hwnd) || !pAnim || pAnim->hwndTarget != hwnd)
        return FALSE;

    if (fAnimateBack)
    {
        if (!StartSnapBack(pAnim))
            RemovePropW(pAnim->hwndRoot, (LPCWSTR)MAKEINTATOM(UX_PROP_PANNING_FEEDBACK));
    }
    else
    {
        RestoreDisplacedWindow(pAnim);
        RemovePropW(pAnim->hwndRoot, (LPCWSTR)MAKEINTATOM(UX_PROP_PANNING_FEEDBACK));
    }

    /* A window still easing home is parked until its timer finishes it */
    pManager->pActive = NULL;
    if (FinishAnimation(pAnim, FALSE))
    {
        DestroyAnimation(pAnim);
    }
    else
    {
        ForceEndAnimation(&pManager->pReturning, TRUE);
        pManager->pReturning = pAnim;
    }

    DeleteFinishedAnimations(pManager);
    return TRUE;
}

static BOOL
OwnsPanning(
    _In_opt_ HWND hwnd)
{
    return g_dwPanThread == (LONG)GetCurrentThreadId() && g_pPanManager && g_hwndPanning == hwnd;
}

extern "C" {

/* Only one thread at a time may run panning feedback */
BOOL
WINAPI
BeginPanningFeedback(
    _In_ HWND hwnd)
{
    if (InterlockedCompareExchange(&g_dwPanThread, (LONG)GetCurrentThreadId(), 0) != 0)
        return FALSE;

    if (!g_pPanManager)
    {
        g_pPanManager = (UXPANMANAGER*)ThemeHeapAlloc(HEAP_ZERO_MEMORY, sizeof(*g_pPanManager));
        if (!g_pPanManager)
        {
            g_hwndPanning = NULL;
            g_dwPanThread = 0;
            return FALSE;
        }
        g_pPanManager->fEnabled = TRUE;
    }

    if (g_hwndPanning != hwnd)
        ManagerEnd(g_pPanManager, g_hwndPanning, FALSE);
    g_hwndPanning = hwnd;

    if (ManagerBegin(g_pPanManager, hwnd))
        return TRUE;

    ForceEndAnimation(&g_pPanManager->pActive, FALSE);
    ForceEndAnimation(&g_pPanManager->pReturning, FALSE);
    ThemeHeapFree(g_pPanManager);
    g_pPanManager = NULL;
    g_hwndPanning = NULL;
    g_dwPanThread = 0;
    return FALSE;
}

/* A zero offset puts the window back; otherwise it follows the damped overpan */
BOOL
WINAPI
UpdatePanningFeedback(
    _In_ HWND hwnd,
    _In_ LONG lTotalOverpanOffsetX,
    _In_ LONG lTotalOverpanOffsetY,
    _In_ BOOL fInInertia)
{
    UXPANANIMATION* pAnim;

    if (!OwnsPanning(hwnd))
        return FALSE;

    if (!g_pPanManager->fEnabled)
        return TRUE;

    pAnim = g_pPanManager->pActive;
    if (!hwnd || !IsWindow(hwnd) || !pAnim || pAnim->hwndTarget != hwnd)
        return FALSE;

    if (!lTotalOverpanOffsetX && !lTotalOverpanOffsetY)
    {
        RestoreDisplacedWindow(pAnim);
        return FALSE;
    }

    pAnim->fInInertia = fInInertia;
    return SUCCEEDED(SlideWindow(pAnim, lTotalOverpanOffsetX, lTotalOverpanOffsetY));
}

BOOL
WINAPI
EndPanningFeedback(
    _In_ HWND hwnd,
    _In_ BOOL fAnimateBack)
{
    BOOL fResult;

    if (!OwnsPanning(hwnd))
        return FALSE;

    fResult = ManagerEnd(g_pPanManager, hwnd, fAnimateBack);
    g_dwPanThread = 0;
    g_hwndPanning = NULL;
    return fResult;
}

} /* extern "C" */
