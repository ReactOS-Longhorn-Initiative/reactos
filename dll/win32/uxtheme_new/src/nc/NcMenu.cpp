/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Menu bars and popup menus for win32k paint requests
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "../UxThemeP.hpp"
#include "../api/ThemeApi.hpp"
#include "../api/UxImmersive.hpp"

extern "C" {
#include "UxNc.h"
}

extern "C" ATOM atSubAppName;
extern "C" ATOM atSubIdList;

/* Menu themes are kept for the app and the last few owners with their own theme list */
#define UX_MENU_THEME_SLOTS     8

#define UX_MENU_TEXT_MAX        260

struct UXMENUTHEME
{
    BOOL fUsed;
    HWND hwnd;
    HTHEME hTheme;
};

static CRITICAL_SECTION g_csMenuThemes;
static BOOL g_fMenuThemesInit = FALSE;
static UXMENUTHEME g_MenuThemes[UX_MENU_THEME_SLOTS];
static UINT g_iNextMenuTheme = 0;

/* What a popup item needs from the menu itself */
struct UXMENUITEMDATA
{
    MENUITEMINFOW mii;
    WCHAR szText[UX_MENU_TEXT_MAX + 1];
    PCWSTR pszText;
    int cchText;
};

extern "C" void
UxMenuProcessAttach(VOID)
{
    if (g_fMenuThemesInit)
        return;

    InitializeCriticalSection(&g_csMenuThemes);
    g_fMenuThemesInit = TRUE;
}

extern "C" void
UxMenuProcessDetach(VOID)
{
    if (!g_fMenuThemesInit)
        return;

    UxFlushMenuThemes();
    DeleteCriticalSection(&g_csMenuThemes);
    g_fMenuThemesInit = FALSE;
}

extern "C" void
UxFlushMenuThemes(VOID)
{
    UINT i;

    if (!g_fMenuThemesInit)
        return;

    EnterCriticalSection(&g_csMenuThemes);
    for (i = 0; i < UX_MENU_THEME_SLOTS; i++)
    {
        if (g_MenuThemes[i].hTheme)
            CloseThemeData(g_MenuThemes[i].hTheme);
        g_MenuThemes[i].fUsed = FALSE;
        g_MenuThemes[i].hwnd = NULL;
        g_MenuThemes[i].hTheme = NULL;
    }
    g_iNextMenuTheme = 0;
    LeaveCriticalSection(&g_csMenuThemes);
}

static BOOL
IsDarkMenuTheme(
    _In_ HTHEME hTheme)
{
    THEMEHANDLE* pHandle = ValidateThemeHandle(hTheme);
    const CThemeClass* pClass;

    if (!pHandle || !pHandle->pFile)
        return FALSE;

    if (pHandle->iClass < 0 || pHandle->iClass >= pHandle->pFile->classes.GetCount())
        return FALSE;

    pClass = &pHandle->pFile->classes[pHandle->iClass];
    return _wcsnicmp(pClass->strApp.Get(), L"DarkMode", 8) == 0;
}

/*
 * The owner only takes part when it carries a SetWindowTheme list. Otherwise
 * the theme is opened without a window and the app wide dark mode decides.
 */
static HWND
GetMenuThemeWindow(
    _In_ HWND hwndNotify)
{
    if (atSubAppName && GetPropW(hwndNotify, (LPCWSTR)MAKEINTATOM(atSubAppName)))
        return hwndNotify;

    if (atSubIdList && GetPropW(hwndNotify, (LPCWSTR)MAKEINTATOM(atSubIdList)))
        return hwndNotify;

    return NULL;
}

/* Called with g_csMenuThemes held. NULL means the menu keeps the classic look. */
static HTHEME
AcquireMenuTheme(
    _In_ HWND hwndNotify)
{
    HWND hwndTheme = GetMenuThemeWindow(hwndNotify);
    HTHEME hTheme;
    UINT iSlot;
    UINT i;

    if (!(GetThemeAppProperties() & STAP_ALLOW_NONCLIENT) ||
        !IsAppThemed() || GetIsImmersiveColorUsingHighContrast(UX_HC_USE_CACHE))
        return NULL;

    for (i = 0; i < UX_MENU_THEME_SLOTS; i++)
    {
        if (g_MenuThemes[i].fUsed && g_MenuThemes[i].hwnd == hwndTheme)
            return g_MenuThemes[i].hTheme;
    }

    hTheme = hwndTheme ? UxOpenFrameTheme(hwndTheme, L"MENU") : OpenThemeData(NULL, L"MENU");
    iSlot = g_iNextMenuTheme;
    g_iNextMenuTheme = (g_iNextMenuTheme + 1) % UX_MENU_THEME_SLOTS;
    if (g_MenuThemes[iSlot].hTheme)
        CloseThemeData(g_MenuThemes[iSlot].hTheme);
    g_MenuThemes[iSlot].fUsed = TRUE;
    g_MenuThemes[iSlot].hwnd = hwndTheme;
    g_MenuThemes[iSlot].hTheme = hTheme;

    return hTheme;
}

/* Callback bitmaps share the standard popup layout. Owner-drawn rows set their own metrics. */
static BOOL
IsThemeableMenu(
    _In_ HMENU hMenu,
    _In_ BOOL fPopup)
{
    MENUITEMINFOW mii;
    ULONG_PTR Bitmap;
    int cItems;
    int i;

    cItems = GetMenuItemCount(hMenu);
    if (cItems < 0)
        return FALSE;

    for (i = 0; i < cItems; i++)
    {
        ZeroMemory(&mii, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_BITMAP;
        if (!GetMenuItemInfoW(hMenu, i, TRUE, &mii))
            return FALSE;

        if (!(mii.fType & (MFT_OWNERDRAW | MFT_MENUBREAK | MFT_MENUBARBREAK)) &&
            (fPopup || mii.hbmpItem != HBMMENU_CALLBACK))
        {
            continue;
        }

        Bitmap = (ULONG_PTR)mii.hbmpItem;
        if (fPopup || Bitmap < (ULONG_PTR)HBMMENU_SYSTEM || Bitmap > (ULONG_PTR)HBMMENU_MBAR_CLOSE_D)
            return FALSE;
    }

    return TRUE;
}

/* Return the minimum icon column width and row height before win32k measures text. */
extern "C" LRESULT
UxInitPopupMenu(
    _In_ HMENU hMenu,
    _In_ HWND hwndNotify)
{
    LRESULT metrics = 0;
    HTHEME hTheme;
    POINT cell;

    if (!g_fMenuThemesInit || !IsWindow(hwndNotify) || !IsThemeableMenu(hMenu, TRUE))
        return 0;

    EnterCriticalSection(&g_csMenuThemes);
    hTheme = AcquireMenuTheme(hwndNotify);
    if (hTheme && IsDarkMenuTheme(hTheme))
    {
        /* A zero gutter keeps the dark theme's standard menu layout. */
        metrics = MAKELONG(0, 1);
    }
    else if (hTheme && SUCCEEDED(GetThemePosition(hTheme, MENU_POPUPGUTTER, 0, TMT_MINSIZE, &cell)) &&
             cell.x > 0 && cell.y > 0)
    {
        int cx = MulDiv(cell.x, GetSystemMetrics(SM_CXSMICON), 16);
        int cy = MulDiv(cell.y, GetSystemMetrics(SM_CYSMICON), 16);
        metrics = MAKELONG(cx, cy);
    }
    LeaveCriticalSection(&g_csMenuThemes);
    return metrics;
}

/* Centers a part at its true size inside a cell */
static VOID
DrawCenteredPart(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ const RECT* prcCell)
{
    SIZE size;
    RECT rc;

    if (FAILED(GetThemePartSize(hTheme, hdc, iPartId, iStateId, NULL, TS_TRUE, &size)))
        return;

    rc.left = prcCell->left + ((prcCell->right - prcCell->left) - size.cx) / 2;
    rc.top = prcCell->top + ((prcCell->bottom - prcCell->top) - size.cy) / 2;
    rc.right = rc.left + size.cx;
    rc.bottom = rc.top + size.cy;
    DrawThemeBackground(hTheme, hdc, iPartId, iStateId, &rc, NULL);
}

static int
GetBarState(
    _In_ HWND hwnd)
{
    WINDOWINFO wi;

    ZeroMemory(&wi, sizeof(wi));
    wi.cbSize = sizeof(wi);
    if (GetWindowInfo(hwnd, &wi) && wi.dwWindowStatus == WS_ACTIVECAPTION)
        return MB_ACTIVE;

    return MB_INACTIVE;
}

/* Popup background under prcClip, from the menu brush when the app set one */
static VOID
PaintPopupBackground(
    _In_ HTHEME hTheme,
    _In_ HMENU hMenu,
    _In_ HDC hdc,
    _In_ const RECT* prcArea,
    _In_opt_ const RECT* prcClip)
{
    MENUINFO mi;

    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_BACKGROUND;
    if (GetMenuInfo(hMenu, &mi) && mi.hbrBack)
    {
        FillRect(hdc, prcClip ? prcClip : prcArea, mi.hbrBack);
        return;
    }

    DrawThemeBackground(hTheme, hdc, MENU_POPUPBACKGROUND, 0, prcArea, prcClip);
}

static BOOL
PaintMenuArea(
    _In_ HTHEME hTheme,
    _In_ HWND hwnd,
    _In_ const MENUPAINTAREA* pArea)
{
    if (pArea->Hdr.dwFlags & MENUPAINT_POPUP)
        PaintPopupBackground(hTheme, pArea->Hdr.hMenu, pArea->Hdr.hdc, &pArea->rcArea, NULL);
    else
        DrawThemeBackground(hTheme, pArea->Hdr.hdc, MENU_BARBACKGROUND, GetBarState(hwnd), &pArea->rcArea, NULL);

    return TRUE;
}

/* The popup frame is the window rect minus the client rect */
static BOOL
PaintPopupFrame(
    _In_ HTHEME hTheme,
    _In_ const MENUPAINTAREA* pArea)
{
    HDC hdc = pArea->Hdr.hdc;
    int iSaved;

    if (!(pArea->Hdr.dwFlags & MENUPAINT_POPUP))
        return FALSE;

    iSaved = SaveDC(hdc);
    if (!iSaved)
        return FALSE;

    ExcludeClipRect(hdc, pArea->rcClient.left, pArea->rcClient.top,
                    pArea->rcClient.right, pArea->rcClient.bottom);
    PaintPopupBackground(hTheme, pArea->Hdr.hMenu, hdc, &pArea->rcArea, NULL);
    DrawThemeBackground(hTheme, hdc, MENU_POPUPBORDERS, 0, &pArea->rcArea, NULL);

    RestoreDC(hdc, iSaved);
    return TRUE;
}

static BOOL
ReadMenuItem(
    _In_ HMENU hMenu,
    _In_ int iPosition,
    _Out_ UXMENUITEMDATA* pData)
{
    ZeroMemory(pData, sizeof(*pData));
    pData->mii.cbSize = sizeof(pData->mii);
    pData->mii.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_STRING | MIIM_SUBMENU | MIIM_BITMAP | MIIM_CHECKMARKS;
    pData->mii.dwTypeData = pData->szText;
    pData->mii.cch = UX_MENU_TEXT_MAX;

    if (!GetMenuItemInfoW(hMenu, iPosition, TRUE, &pData->mii))
        return FALSE;

    pData->szText[UX_MENU_TEXT_MAX] = UNICODE_NULL;
    pData->pszText = pData->szText;
    pData->cchText = (int)wcslen(pData->szText);

    /* A leading \b right aligns the item and is not drawn */
    if (pData->cchText && pData->pszText[0] == L'\b')
    {
        pData->pszText++;
        pData->cchText -= 1;
    }

    return TRUE;
}

static BOOL
PaintBarItem(
    _In_ HTHEME hTheme,
    _In_ HWND hwnd,
    _In_ const MENUPAINTITEM* pItem,
    _In_ const UXMENUITEMDATA* pData)
{
    HDC hdc = pItem->Hdr.hdc;
    UINT uState = pItem->dis.itemState;
    BOOL fHot = (uState & ODS_HOTLIGHT) != 0;
    BOOL fPushed = (uState & ODS_SELECTED) != 0;
    DWORD dwFlags = DT_CENTER | DT_VCENTER | DT_SINGLELINE;
    int iState;

    if (uState & (ODS_DISABLED | ODS_INACTIVE))
        iState = fHot ? MBI_DISABLEDHOT : (fPushed ? MBI_DISABLEDPUSHED : MBI_DISABLED);
    else
        iState = fHot ? MBI_HOT : (fPushed ? MBI_PUSHED : MBI_NORMAL);

    if (IsThemeBackgroundPartiallyTransparent(hTheme, MENU_BARITEM, iState))
        DrawThemeBackground(hTheme, hdc, MENU_BARBACKGROUND, GetBarState(hwnd), &pItem->dis.rcItem, NULL);

    DrawThemeBackground(hTheme, hdc, MENU_BARITEM, iState, &pItem->dis.rcItem, NULL);

    if (uState & ODS_NOACCEL)
        dwFlags |= DT_HIDEPREFIX;

    if (pData->cchText)
        DrawThemeText(hTheme, hdc, MENU_BARITEM, iState, pData->pszText, pData->cchText, dwFlags, 0, &pItem->rcText);

    return TRUE;
}

static VOID
PaintPopupText(
    _In_ HTHEME hTheme,
    _In_ const MENUPAINTITEM* pItem,
    _In_ const UXMENUITEMDATA* pData,
    _In_ int iState)
{
    HDC hdc = pItem->Hdr.hdc;
    DWORD dwFlags = DT_LEFT | DT_VCENTER | DT_SINGLELINE;
    RECT rc = pItem->rcText;
    int cchLabel;

    if (pItem->dis.itemState & ODS_NOACCEL)
        dwFlags |= DT_HIDEPREFIX;

    /* The label ends at a tab or \b; the shortcut after it lines up at the tab column */
    for (cchLabel = 0; cchLabel < pData->cchText; cchLabel++)
    {
        if (pData->pszText[cchLabel] == L'\t' || pData->pszText[cchLabel] == L'\b')
            break;
    }

    if (cchLabel)
        DrawThemeText(hTheme, hdc, MENU_POPUPITEM, iState, pData->pszText, cchLabel, dwFlags, 0, &rc);

    if (cchLabel + 1 >= pData->cchText)
        return;

    if (pData->pszText[cchLabel] == L'\t')
    {
        rc.left = pItem->xTab;
    }
    else
    {
        rc.right = pItem->xTab;
        dwFlags = (dwFlags & ~DT_LEFT) | DT_RIGHT;
    }

    DrawThemeText(hTheme, hdc, MENU_POPUPITEM, iState, pData->pszText + cchLabel + 1,
                  pData->cchText - cchLabel - 1, dwFlags, 0, &rc);
}

static VOID
DrawPopupMark(
    _In_ HTHEME hTheme,
    _In_ HDC hdc,
    _In_ int iState,
    _In_ const RECT* prc,
    _In_ BOOL fRadio)
{
    COLORREF color;
    int size = GetSystemMetrics(SM_CXSMICON);
    int x = (prc->left + prc->right) / 2;
    int y = (prc->top + prc->bottom) / 2;

    if (FAILED(GetThemeColor(hTheme, MENU_POPUPITEM, iState, TMT_TEXTCOLOR, &color)))
        color = GetSysColor(COLOR_MENUTEXT);
    SetDCBrushColor(hdc, color);
    SelectObject(hdc, GetStockObject(DC_BRUSH));
    SelectObject(hdc, GetStockObject(NULL_PEN));
    if (fRadio)
    {
        int r = max(2, MulDiv(3, size, 16));
        Ellipse(hdc, x - r, y - r, x + r, y + r);
    }
    else
    {
        POINT tick[] = {{-4, -1}, {-1, 2}, {4, -3}, {4, 0}, {-1, 5}, {-4, 2}};
        for (UINT i = 0; i < ARRAYSIZE(tick); i++)
        {
            tick[i].x = x + MulDiv(tick[i].x, size, 16);
            tick[i].y = y + MulDiv(tick[i].y - 1, size, 16);
        }
        Polygon(hdc, tick, ARRAYSIZE(tick));
    }
}

static VOID
PaintPopupRow(
    _In_ HTHEME hTheme,
    _In_ const MENUPAINTITEM* pItem,
    _In_ int iState,
    _In_ BOOL fSeparator)
{
    HDC hdc = pItem->Hdr.hdc;
    RECT rc = pItem->dis.rcItem;
    RECT gutter = rc;
    COLORREF divider;
    MENUINFO mi;

    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_BACKGROUND;
    gutter.right = min(rc.right, rc.left + (LONG)pItem->Pos.rgcxColumns[0]);
    if (GetMenuInfo(pItem->Hdr.hMenu, &mi) && mi.hbrBack)
    {
        FillRect(hdc, &rc, mi.hbrBack);
    }
    else
    {
        DrawThemeBackground(hTheme, hdc, MENU_POPUPBACKGROUND, 0, &rc, NULL);
        DrawThemeBackground(hTheme, hdc, MENU_POPUPGUTTER, 0, &gutter, NULL);
        if (SUCCEEDED(GetThemeColor(hTheme, MENU_POPUPGUTTER, 0, TMT_BORDERCOLOR, &divider)))
        {
            RECT line = gutter;
            line.left = line.right - 1;
            SetDCBrushColor(hdc, divider);
            FillRect(hdc, &line, (HBRUSH)GetStockObject(DC_BRUSH));
            OffsetRect(&line, 1, 0);
            FillRect(hdc, &line, (HBRUSH)GetStockObject(WHITE_BRUSH));
        }
    }

    if (fSeparator)
    {
        rc.left = gutter.right + 1;
        rc.right -= 2;
        rc.top = (rc.top + rc.bottom - 1) / 2;
        rc.bottom = rc.top + 1;
        DrawThemeBackground(hTheme, hdc, MENU_POPUPSEPARATOR, 0, &rc, NULL);
        OffsetRect(&rc, 0, 1);
        FillRect(hdc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
    }
    else if (iState == MPI_HOT || iState == MPI_DISABLEDHOT)
    {
        DrawThemeBackground(hTheme, hdc, MENU_POPUPITEM, iState, &rc, NULL);
    }
}

static BOOL
PaintPopupItem(
    _In_ HTHEME hTheme,
    _In_ HWND hwnd,
    _In_ const MENUPAINTITEM* pItem,
    _In_ const UXMENUITEMDATA* pData)
{
    HDC hdc = pItem->Hdr.hdc;
    const RECT* prcItem = &pItem->dis.rcItem;
    UINT uState = pItem->dis.itemState;
    BOOL fDisabled = (uState & (ODS_DISABLED | ODS_INACTIVE)) != 0;
    BOOL fHot = (uState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0;
    RECT rcClient;
    MENUINFO mi;
    int iState;

    iState = fDisabled ? MPI_DISABLED : MPI_NORMAL;
    if (fHot)
        iState++;

    if (pItem->Pos.rgcxColumns[0])
    {
        BOOL fSeparator = (pData->mii.fType & MFT_SEPARATOR) != 0;
        PaintPopupRow(hTheme, pItem, iState, fSeparator);
        if (fSeparator)
            return TRUE;
    }
    else
    {
        GetClientRect(hwnd, &rcClient);

        if (pData->mii.fType & MFT_SEPARATOR)
        {
            SIZE size;
            RECT rc = *prcItem;

            PaintPopupBackground(hTheme, pItem->Hdr.hMenu, hdc, &rcClient, prcItem);
            if (FAILED(GetThemePartSize(hTheme, hdc, MENU_POPUPSEPARATOR, 0, NULL, TS_TRUE, &size)))
                size.cy = 1;

            rc.left++;
            rc.right -= 1;
            rc.top = prcItem->top + ((prcItem->bottom - prcItem->top) - size.cy) / 2;
            rc.bottom = rc.top + size.cy;
            DrawThemeBackground(hTheme, hdc, MENU_POPUPSEPARATOR, 0, &rc, NULL);
            return TRUE;
        }

        /* A menu brush replaces the item background unless the item is hot */
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIM_BACKGROUND;
        if (!fHot && GetMenuInfo(pItem->Hdr.hMenu, &mi) && mi.hbrBack)
        {
            FillRect(hdc, prcItem, mi.hbrBack);
        }
        else
        {
            if (IsThemeBackgroundPartiallyTransparent(hTheme, MENU_POPUPITEM, iState))
                PaintPopupBackground(hTheme, pItem->Hdr.hMenu, hdc, &rcClient, prcItem);
            DrawThemeBackground(hTheme, hdc, MENU_POPUPITEM, iState, prcItem, NULL);
        }
    }

    if ((pData->mii.fState & MFS_CHECKED) && !(pItem->dwItemFlags & MENUPAINTITEM_OWNCHECK) &&
        !IsRectEmpty(&pItem->rcCheck))
    {
        BOOL fRadio = (pData->mii.fType & MFT_RADIOCHECK) != 0;
        if (pItem->Pos.rgcxColumns[0])
        {
            DrawPopupMark(hTheme, hdc, iState, &pItem->rcCheck, fRadio);
        }
        else
        {
            int iCheck;
            if (fRadio)
                iCheck = fDisabled ? MC_BULLETDISABLED : MC_BULLETNORMAL;
            else
                iCheck = fDisabled ? MC_CHECKMARKDISABLED : MC_CHECKMARKNORMAL;
            DrawCenteredPart(hTheme, hdc, MENU_POPUPCHECK, iCheck, &pItem->rcCheck);
        }
    }

    if (pData->cchText)
        PaintPopupText(hTheme, pItem, pData, iState);

    if (pData->mii.hSubMenu && !IsRectEmpty(&pItem->rcArrow))
        DrawCenteredPart(hTheme, hdc, MENU_POPUPSUBMENU, fDisabled ? MSM_DISABLED : MSM_NORMAL, &pItem->rcArrow);

    return TRUE;
}

static BOOL
PaintMenuItem(
    _In_ HTHEME hTheme,
    _In_ HWND hwnd,
    _In_ const MENUPAINTITEM* pItem)
{
    UXMENUITEMDATA Data;

    if (!ReadMenuItem(pItem->Hdr.hMenu, pItem->Pos.iPosition, &Data))
        return FALSE;

    if (Data.mii.fType & MFT_OWNERDRAW)
        return FALSE;

    if (pItem->Hdr.dwFlags & MENUPAINT_POPUP)
        return PaintPopupItem(hTheme, hwnd, pItem, &Data);

    return PaintBarItem(hTheme, hwnd, pItem, &Data);
}

/* Answers a win32k menu paint request; FALSE leaves the classic painting in place */
extern "C" BOOL
UxMenuPaintRequest(
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ LPARAM lParam)
{
    const MENUPAINTHDR* pHdr;
    HWND hwndNotify;
    HTHEME hTheme;
    BOOL fPainted = FALSE;
    int iSaved;

    if (!lParam || !g_fMenuThemesInit)
        return FALSE;

    /* The item request carries its DRAWITEMSTRUCT ahead of the header */
    if (uMsg == WM_UAHDRAWITEM)
    {
        pHdr = &((const MENUPAINTITEM*)lParam)->Hdr;
        hwndNotify = ((const MENUPAINTITEM*)lParam)->hwndNotify;
    }
    else
    {
        pHdr = &((const MENUPAINTAREA*)lParam)->Hdr;
        hwndNotify = ((const MENUPAINTAREA*)lParam)->hwndNotify;
    }

    if (!pHdr->hMenu || !pHdr->hdc)
        return FALSE;

    if (!hwndNotify || !IsWindow(hwndNotify))
        return FALSE;

    if (!(pHdr->dwFlags & MENUPAINT_POPUP) && !IsThemeableMenu(pHdr->hMenu, FALSE))
        return FALSE;

    EnterCriticalSection(&g_csMenuThemes);

    hTheme = AcquireMenuTheme(hwndNotify);
    if (hTheme && ((pHdr->dwFlags & MENUPAINT_POPUP) || IsDarkMenuTheme(hTheme)))
    {
        iSaved = SaveDC(pHdr->hdc);
        SetBkMode(pHdr->hdc, TRANSPARENT);

        switch (uMsg)
        {
            case WM_UAHDRAWMENU:
                fPainted = PaintMenuArea(hTheme, hwnd, (const MENUPAINTAREA*)lParam);
                break;

            case WM_UAHDRAWMENUNC:
                fPainted = PaintPopupFrame(hTheme, (const MENUPAINTAREA*)lParam);
                break;

            case WM_UAHDRAWITEM:
                fPainted = PaintMenuItem(hTheme, hwnd, (const MENUPAINTITEM*)lParam);
                break;
        }

        if (iSaved)
            RestoreDC(pHdr->hdc, iSaved);
    }

    LeaveCriticalSection(&g_csMenuThemes);
    return fPainted;
}
