/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Loads common controls v6 for icon effects and shadow text
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "UxCtrl.hpp"
#include "../load/PeModule.hpp"

extern "C" HINSTANCE hDllInst;

static CRITICAL_SECTION g_csUxCtrl;
static BOOL g_fUxCtrlLockReady;
static BOOL g_fUxCtrlAllowed;
static BOOL g_fUxCtrlLoaded;
static HMODULE g_hUxCtrl;
static UXCTRLFUNCS g_UxCtrlFuncs;

void
UxCtrlProcessAttach(void)
{
    InitializeCriticalSection(&g_csUxCtrl);
    g_fUxCtrlLockReady = TRUE;
    ZeroMemory(&g_UxCtrlFuncs, sizeof(g_UxCtrlFuncs));
    g_hUxCtrl = NULL;
    g_fUxCtrlLoaded = FALSE;
    g_fUxCtrlAllowed = TRUE;
}

void
UxCtrlProcessDetach(void)
{
    if (!g_fUxCtrlLockReady)
        return;

    g_fUxCtrlAllowed = FALSE;
    if (g_hUxCtrl)
    {
        FreeLibrary(g_hUxCtrl);
        g_hUxCtrl = NULL;
    }
    ZeroMemory(&g_UxCtrlFuncs, sizeof(g_UxCtrlFuncs));
    g_fUxCtrlLoaded = FALSE;

    DeleteCriticalSection(&g_csUxCtrl);
    g_fUxCtrlLockReady = FALSE;
}

/* Our manifest asks for common controls v6, so activating it picks that comctl32 up */
static HMODULE
LoadCommonControlsV6(void)
{
    ACTCTXW ActCtx;
    HANDLE hActCtx;
    ULONG_PTR ulCookie = 0;
    HMODULE hModule = NULL;

    ZeroMemory(&ActCtx, sizeof(ActCtx));
    ActCtx.cbSize = sizeof(ActCtx);
    ActCtx.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID | ACTCTX_FLAG_HMODULE_VALID;
    ActCtx.lpResourceName = MAKEINTRESOURCEW(ISOLATIONAWARE_MANIFEST_RESOURCE_ID);
    ActCtx.hModule = hDllInst;

    hActCtx = CreateActCtxW(&ActCtx);
    if (hActCtx == INVALID_HANDLE_VALUE)
        return NULL;

    if (ActivateActCtx(hActCtx, &ulCookie))
    {
        hModule = LoadLibraryW(L"comctl32");
        if (ulCookie)
            DeactivateActCtx(0, ulCookie);
    }

    ReleaseActCtx(hActCtx);
    return hModule;
}

HRESULT
UxEnsureCtrlLoaded(
    _Outptr_ const UXCTRLFUNCS** ppFuncs)
{
    UXCTRLFUNCS Funcs;
    HMODULE hModule;
    HRESULT hr = S_OK;

    *ppFuncs = NULL;
    if (!g_fUxCtrlLockReady)
        return E_FAIL;

    EnterCriticalSection(&g_csUxCtrl);

    if (!g_fUxCtrlAllowed)
    {
        hr = E_FAIL;
    }
    else if (!g_fUxCtrlLoaded)
    {
        /* A failure is not remembered, the next call tries again */
        hModule = LoadCommonControlsV6();
        if (!hModule)
        {
            hr = MakeErrorLast();
        }
        else
        {
            Funcs.pfnImageListDrawIndirect =
                (PFN_UX_IMAGELIST_DRAWINDIRECT)GetProcAddress(hModule, "ImageList_DrawIndirect");
            Funcs.pfnDrawShadowText =
                (PFN_UX_DRAWSHADOWTEXT)GetProcAddress(hModule, "DrawShadowText");

            if (!Funcs.pfnImageListDrawIndirect || !Funcs.pfnDrawShadowText)
            {
                hr = MakeErrorLast();
                FreeLibrary(hModule);
            }
            else
            {
                g_UxCtrlFuncs = Funcs;
                g_hUxCtrl = hModule;
                g_fUxCtrlLoaded = TRUE;
            }
        }
    }

    if (SUCCEEDED(hr))
        *ppFuncs = &g_UxCtrlFuncs;

    LeaveCriticalSection(&g_csUxCtrl);
    return hr;
}
