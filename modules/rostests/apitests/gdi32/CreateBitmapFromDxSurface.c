/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later
 * PURPOSE:     GDI bitmap allocation for ExplorerFrame
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

START_TEST(CreateBitmapFromDxSurface)
{
    typedef HBITMAP (WINAPI *CREATEBITMAPFROMDX)(HDC, UINT, UINT, DWORD, HANDLE);
    CREATEBITMAPFROMDX Create;
    DIBSECTION Section = {0};
    HBITMAP Bitmap;
    HDC Dc, Memory;

    Create = (CREATEBITMAPFROMDX)GetProcAddress(GetModuleHandleW(L"gdi32.dll"),
                                               "CreateBitmapFromDxSurface");
    if (!Create)
    {
        skip("CreateBitmapFromDxSurface is unavailable\n");
        return;
    }

    Dc = GetDC(NULL);
    ok(Dc != NULL, "Failed to get the display DC\n");
    if (!Dc)
        return;

    Bitmap = Create(Dc, 17, 9, 0, NULL);
    ok(Bitmap != NULL, "Failed to create bitmap, error %lu\n", GetLastError());
    if (Bitmap)
    {
        ok_int(GetObjectW(Bitmap, sizeof(Section), &Section), sizeof(BITMAP));
        ok_int(Section.dsBm.bmWidth, 17);
        ok_int(Section.dsBm.bmHeight, 9);
        ok_int(Section.dsBm.bmBitsPixel, 32);
        ok_int(Section.dsBm.bmWidthBytes, 68);
        ok_ptr(Section.dsBm.bmBits, NULL);
        ok(DeleteObject(Bitmap), "Failed to delete bitmap\n");
    }

    Memory = CreateCompatibleDC(Dc);
    ok(Memory != NULL, "Failed to create a memory DC\n");
    if (Memory)
    {
        ok_ptr(Create(Memory, 17, 9, 0, NULL), NULL);
        DeleteDC(Memory);
    }
    ok_ptr(Create(NULL, 17, 9, 0, NULL), NULL);
    ok_ptr(Create(Dc, 0, 9, 0, NULL), NULL);
    ok_ptr(Create(Dc, 17, 0, 0, NULL), NULL);
    ok_ptr(Create(Dc, MAXDWORD, 2, 0, NULL), NULL);
    ReleaseDC(NULL, Dc);
}
