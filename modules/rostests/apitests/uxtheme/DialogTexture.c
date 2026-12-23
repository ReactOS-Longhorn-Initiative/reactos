/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later
 * PURPOSE:     Check custom brushes in themed dialogs
 */

#include <apitest.h>
#include <windows.h>
#include <uxtheme.h>

static INT_PTR
CALLBACK
ColorDlgProc(
    _In_ HWND hwnd,
    _In_ UINT Msg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam)
{
    if (Msg == WM_CTLCOLORSTATIC)
        return GetWindowLongPtrW(hwnd, DWLP_USER);

    return FALSE;
}

START_TEST(DialogTexture)
{
    static const struct
    {
        DLGTEMPLATE Dialog;
        WORD Menu, Class, Title;
    } Template = {{WS_POPUP, 0, 0, 0, 0, 40, 20}, 0, 0, 0};
    static const int Brushes[] = {HOLLOW_BRUSH, BLACK_BRUSH};
    HWND hwndDlg, hwndStatic;
    HDC hdc;
    HBITMAP Bitmap;
    HBRUSH Brush, Result;
    UINT i;

    hwndDlg = CreateDialogIndirectW(GetModuleHandleW(NULL), &Template.Dialog, NULL, ColorDlgProc);
    ok(hwndDlg != NULL, "CreateDialogIndirectW failed with %lu\n", GetLastError());
    if (!hwndDlg)
        return;

    hwndStatic = CreateWindowW(L"Static", NULL, WS_CHILD, 0, 0, 16, 16, hwndDlg, NULL, NULL, NULL);
    ok(hwndStatic != NULL, "CreateWindowW failed with %lu\n", GetLastError());
    hdc = CreateCompatibleDC(NULL);
    ok(hdc != NULL, "CreateCompatibleDC failed\n");
    Bitmap = CreateBitmap(16, 16, 1, 1, NULL);
    ok(Bitmap != NULL, "CreateBitmap failed\n");
    if (hwndStatic && hdc && Bitmap)
    {
        ok(SelectObject(hdc, Bitmap) != NULL, "SelectObject failed\n");
        ok_hex(EnableThemeDialogTexture(hwndDlg, ETDT_ENABLETAB), S_OK);
        for (i = 0; i < ARRAYSIZE(Brushes); ++i)
        {
            Brush = GetStockObject(Brushes[i]);
            SetWindowLongPtrW(hwndDlg, DWLP_USER, (LONG_PTR)Brush);
            ok_hex(SetPixel(hdc, 0, 0, RGB(0, 0, 0)), RGB(0, 0, 0));
            SetBkMode(hdc, OPAQUE);

            Result = (HBRUSH)SendMessageW(hwndDlg, WM_CTLCOLORSTATIC, (WPARAM)hdc, (LPARAM)hwndStatic);
            ok_ptr(Result, Brush);
            ok_int(GetBkMode(hdc), OPAQUE);
            ok_hex(GetPixel(hdc, 0, 0), RGB(0, 0, 0));
        }
    }
    if (hdc)
        DeleteDC(hdc);
    if (Bitmap)
        DeleteObject(Bitmap);
    DestroyWindow(hwndDlg);
}
