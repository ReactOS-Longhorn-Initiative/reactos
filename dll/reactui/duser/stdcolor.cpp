/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Standard color table and GDI drawing helpers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <gdiplus.h>
#include <stdlib.h>

/* Size used by UtilDrawBlendRect when the caller gives no brush size */
#define ROSUI_DEFAULT_BRUSH_SIZE    100

#define ROSUI_DEFAULT_DPI           96
#define ROSUI_DECIPOINTS_PER_INCH   720
#define ROSUI_OPAQUE_BRUSH_ALPHA    255

/* FindStdColor result for an unknown name */
#define ROSUI_STDCOLOR_NOT_FOUND    ((UINT)-1)

/* The reference hands out pens for every color but the last */
#define ROSUI_STDCOLOR_PEN_COUNT    (ROSUI_STDCOLOR_COUNT - 1)

namespace
{

struct StdColorEntry
{
    LPCWSTR Name;
    COLORREF Color;
};

} // namespace

/* Names, order and values match the DirectUser standard color table */
static const StdColorEntry s_StdColors[ROSUI_STDCOLOR_COUNT] =
{
    { L"AliceBlue", RGB(0xF0, 0xF8, 0xFF) },
    { L"AntiqueWhite", RGB(0xFA, 0xEB, 0xD7) },
    { L"Aqua", RGB(0x00, 0xFF, 0xFF) },
    { L"Aquamarine", RGB(0x7F, 0xFF, 0xD4) },
    { L"Azure", RGB(0xF0, 0xFF, 0xFF) },
    { L"Beige", RGB(0xF5, 0xF5, 0xDC) },
    { L"Bisque", RGB(0xFF, 0xE4, 0xC4) },
    { L"Black", RGB(0x00, 0x00, 0x00) },
    { L"BlanchedAlmond", RGB(0xFF, 0xEB, 0xCD) },
    { L"Blue", RGB(0x00, 0x00, 0xFF) },
    { L"BlueViolet", RGB(0x8A, 0x2B, 0xE2) },
    { L"Brown", RGB(0xA5, 0x2A, 0x2A) },
    { L"BurlyWood", RGB(0xDE, 0xB8, 0x87) },
    { L"CadetBlue", RGB(0x5F, 0x9E, 0xA0) },
    { L"Chartreuse", RGB(0x7F, 0xFF, 0x00) },
    { L"Chocolate", RGB(0xD2, 0x69, 0x1E) },
    { L"Coral", RGB(0xFF, 0x7F, 0x50) },
    { L"CornflowerBlue", RGB(0x64, 0x95, 0xED) },
    { L"Cornsilk", RGB(0xFF, 0xF8, 0xDC) },
    { L"Crimson", RGB(0xDC, 0x14, 0x3C) },
    { L"Cyan", RGB(0x00, 0xFF, 0xFF) },
    { L"DarkBlue", RGB(0x00, 0x00, 0x8B) },
    { L"DarkCyan", RGB(0x00, 0x8B, 0x8B) },
    { L"DarkGoldenrod", RGB(0xB8, 0x86, 0x0B) },
    { L"DarkGray", RGB(0xA9, 0xA9, 0xA9) },
    { L"DarkGreen", RGB(0x00, 0x64, 0x00) },
    { L"DarkKhaki", RGB(0xBD, 0xB7, 0x6B) },
    { L"DarkMagenta", RGB(0x8B, 0x00, 0x8B) },
    { L"DarkOliveGreen", RGB(0x55, 0x6B, 0x2F) },
    { L"DarkOrange", RGB(0xFF, 0x8C, 0x00) },
    { L"DarkOrchid", RGB(0x99, 0x32, 0xCC) },
    { L"DarkRed", RGB(0x8B, 0x00, 0x00) },
    { L"DarkSalmon", RGB(0xE9, 0x96, 0x7A) },
    { L"DarkSeaGreen", RGB(0x8F, 0xBC, 0x8F) },
    { L"DarkSlateBlue", RGB(0x48, 0x3D, 0x8B) },
    { L"DarkSlateGray", RGB(0x2F, 0x4F, 0x4F) },
    { L"DarkTurquoise", RGB(0x00, 0xCE, 0xD1) },
    { L"DarkViolet", RGB(0x94, 0x00, 0xD3) },
    { L"DeepPink", RGB(0xFF, 0x14, 0x93) },
    { L"DeepSkyBlue", RGB(0x00, 0xBF, 0xFF) },
    { L"DimGray", RGB(0x69, 0x69, 0x69) },
    { L"DodgerBlue", RGB(0x1E, 0x90, 0xFF) },
    { L"FireBrick", RGB(0xB2, 0x22, 0x22) },
    { L"FloralWhite", RGB(0xFF, 0xFA, 0xF0) },
    { L"ForestGreen", RGB(0x22, 0x8B, 0x22) },
    { L"Fuchsia", RGB(0xFF, 0x00, 0xFF) },
    { L"Gainsboro", RGB(0xDC, 0xDC, 0xDC) },
    { L"GhostWhite", RGB(0xF8, 0xF8, 0xFF) },
    { L"Gold", RGB(0xFF, 0xD7, 0x00) },
    { L"Goldenrod", RGB(0xDA, 0xA5, 0x20) },
    { L"Gray", RGB(0x80, 0x80, 0x80) },
    { L"Green", RGB(0x00, 0x80, 0x00) },
    { L"GreenYellow", RGB(0xAD, 0xFF, 0x2F) },
    { L"Honeydew", RGB(0xF0, 0xFF, 0xF0) },
    { L"HotPink", RGB(0xFF, 0x69, 0xB4) },
    { L"IndianRed", RGB(0xCD, 0x5C, 0x5C) },
    { L"Indigo", RGB(0x4B, 0x00, 0x82) },
    { L"Ivory", RGB(0xFF, 0xFF, 0xF0) },
    { L"Khaki", RGB(0xF0, 0xE6, 0x8C) },
    { L"Lavender", RGB(0xE6, 0xE6, 0xFA) },
    { L"LavenderBlush", RGB(0xFF, 0xF0, 0xF5) },
    { L"LawnGreen", RGB(0x7C, 0xFC, 0x00) },
    { L"LemonChiffon", RGB(0xFF, 0xFA, 0xCD) },
    { L"LightBlue", RGB(0xAD, 0xD8, 0xE6) },
    { L"LightCoral", RGB(0xF0, 0x80, 0x80) },
    { L"LightCyan", RGB(0xE0, 0xFF, 0xFF) },
    { L"LightGoldenrodYellow", RGB(0xFA, 0xFA, 0xD2) },
    { L"LightGreen", RGB(0x90, 0xEE, 0x90) },
    { L"LightGrey", RGB(0xD3, 0xD3, 0xD3) },
    { L"LightPink", RGB(0xFF, 0xB6, 0xC1) },
    { L"LightSalmon", RGB(0xFF, 0xA0, 0x7A) },
    { L"LightSeaGreen", RGB(0x20, 0xB2, 0xAA) },
    { L"LightSkyBlue", RGB(0x87, 0xCE, 0xFA) },
    { L"LightSlateGray", RGB(0x77, 0x88, 0x99) },
    { L"LightSteelBlue", RGB(0xB0, 0xC4, 0xDE) },
    { L"LightYellow", RGB(0xFF, 0xFF, 0xE0) },
    { L"Lime", RGB(0x00, 0xFF, 0x00) },
    { L"LimeGreen", RGB(0x32, 0xCD, 0x32) },
    { L"Linen", RGB(0xFA, 0xF0, 0xE6) },
    { L"Magenta", RGB(0xFF, 0x00, 0xFF) },
    { L"Maroon", RGB(0x80, 0x00, 0x00) },
    { L"MediumAquamarine", RGB(0x66, 0xCD, 0xAA) },
    { L"MediumBlue", RGB(0x00, 0x00, 0xCD) },
    { L"MediumOrchid", RGB(0xBA, 0x55, 0xD3) },
    { L"MediumPurple", RGB(0x93, 0x70, 0xDB) },
    { L"MediumSeaGreen", RGB(0x3C, 0xB3, 0x71) },
    { L"MediumSlateBlue", RGB(0x7B, 0x68, 0xEE) },
    { L"MediumSpringGreen", RGB(0x00, 0xFA, 0x9A) },
    { L"MediumTurquoise", RGB(0x48, 0xD1, 0xCC) },
    { L"MediumVioletRed", RGB(0xC7, 0x15, 0x85) },
    { L"MidnightBlue", RGB(0x19, 0x19, 0x70) },
    { L"MintCream", RGB(0xF5, 0xFF, 0xFA) },
    { L"MistyRose", RGB(0xFF, 0xE4, 0xE1) },
    { L"Moccasin", RGB(0xFF, 0xE4, 0xB5) },
    { L"NavajoWhite", RGB(0xFF, 0xDE, 0xAD) },
    { L"Navy", RGB(0x00, 0x00, 0x80) },
    { L"OldLace", RGB(0xFD, 0xF5, 0xE6) },
    { L"Olive", RGB(0x80, 0x80, 0x00) },
    { L"OliveDrab", RGB(0x6B, 0x8E, 0x23) },
    { L"Orange", RGB(0xFF, 0xA5, 0x00) },
    { L"OrangeRed", RGB(0xFF, 0x45, 0x00) },
    { L"Orchid", RGB(0xDA, 0x70, 0xD6) },
    { L"PaleGoldenrod", RGB(0xEE, 0xE8, 0xAA) },
    { L"PaleGreen", RGB(0x98, 0xFB, 0x98) },
    { L"PaleTurquoise", RGB(0xAF, 0xEE, 0xEE) },
    { L"PaleVioletRed", RGB(0xDB, 0x70, 0x93) },
    { L"PapayaWhip", RGB(0xFF, 0xEF, 0xD5) },
    { L"PeachPuff", RGB(0xFF, 0xDA, 0xB9) },
    { L"Peru", RGB(0xCD, 0x85, 0x3F) },
    { L"Pink", RGB(0xFF, 0xC0, 0xCB) },
    { L"Plum", RGB(0xDD, 0xA0, 0xDD) },
    { L"PowderBlue", RGB(0xB0, 0xE0, 0xE6) },
    { L"Purple", RGB(0x80, 0x00, 0x80) },
    { L"Red", RGB(0xFF, 0x00, 0x00) },
    { L"RosyBrown", RGB(0xBC, 0x8F, 0x8F) },
    { L"RoyalBlue", RGB(0x41, 0x69, 0xE1) },
    { L"SaddleBrown", RGB(0x8B, 0x45, 0x13) },
    { L"Salmon", RGB(0xFA, 0x80, 0x72) },
    { L"SandyBrown", RGB(0xF4, 0xA4, 0x60) },
    { L"SeaGreen", RGB(0x2E, 0x8B, 0x57) },
    { L"Seashell", RGB(0xFF, 0xF5, 0xEE) },
    { L"Sienna", RGB(0xA0, 0x52, 0x2D) },
    { L"Silver", RGB(0xC0, 0xC0, 0xC0) },
    { L"SkyBlue", RGB(0x87, 0xCE, 0xEB) },
    { L"SlateBlue", RGB(0x6A, 0x5A, 0xCD) },
    { L"SlateGray", RGB(0x70, 0x80, 0x90) },
    { L"Snow", RGB(0xFF, 0xFA, 0xFA) },
    { L"SpringGreen", RGB(0x00, 0xFF, 0x7F) },
    { L"SteelBlue", RGB(0x46, 0x82, 0xB4) },
    { L"Tan", RGB(0xD2, 0xB4, 0x8C) },
    { L"Teal", RGB(0x00, 0x80, 0x80) },
    { L"Thistle", RGB(0xD8, 0xBF, 0xD8) },
    { L"Tomato", RGB(0xFF, 0x63, 0x47) },
    { L"Turquoise", RGB(0x40, 0xE0, 0xD0) },
    { L"Violet", RGB(0xEE, 0x82, 0xEE) },
    { L"Wheat", RGB(0xF5, 0xDE, 0xB3) },
    { L"White", RGB(0xFF, 0xFF, 0xFF) },
    { L"WhiteSmoke", RGB(0xF5, 0xF5, 0xF5) },
    { L"Yellow", RGB(0xFF, 0xFF, 0x00) },
    { L"YellowGreen", RGB(0x9A, 0xCD, 0x32) },
};

static HBRUSH s_Brushes[ROSUI_STDCOLOR_COUNT];
static HPEN s_Pens[ROSUI_STDCOLOR_COUNT];
static Gdiplus::SolidBrush* s_BrushesF[ROSUI_STDCOLOR_COUNT];
static Gdiplus::Pen* s_PensF[ROSUI_STDCOLOR_COUNT];

static INIT_ONCE s_GdiplusInit = INIT_ONCE_STATIC_INIT;
static BOOL s_IsGdiplusReady = FALSE;

static
BOOL
CALLBACK
StartGdiplus(
    _Inout_ PINIT_ONCE InitOnce,
    _Inout_opt_ PVOID Parameter,
    _Outptr_opt_result_maybenull_ PVOID* Context)
{
    Gdiplus::GdiplusStartupInput Input;
    ULONG_PTR Token = 0;

    /* Kept running for the life of the process, the cached objects depend on it */
    s_IsGdiplusReady = (Gdiplus::GdiplusStartup(&Token, &Input, NULL) == Gdiplus::Ok);
    return TRUE;
}

static
BOOL
EnsureGdiplus()
{
    InitOnceExecuteOnce(&s_GdiplusInit, StartGdiplus, NULL, NULL);
    return s_IsGdiplusReady;
}

static
Gdiplus::Color
MakeColorF(
    _In_ COLORREF Color)
{
    return Gdiplus::Color(GetRValue(Color), GetGValue(Color), GetBValue(Color));
}

/** @brief Publishes a new cache object, or returns the one another thread stored first. */
static
void*
PublishCached(
    _Inout_ void** Slot,
    _In_opt_ void* Created)
{
    void* Existing;

    if (!Created)
        return NULL;

    Existing = InterlockedCompareExchangePointer(Slot, Created, NULL);
    return Existing ? Existing : Created;
}

DUSER_API
COLORREF
WINAPI
GetStdColorI(
    _In_ UINT Color)
{
    if (Color >= ROSUI_STDCOLOR_COUNT)
    {
        SetLastError(E_INVALIDARG);
        return 0;
    }

    return s_StdColors[Color].Color;
}

/*
 * The original returns Gdiplus::Color by value. The class has constructors, so callers pass a
 * hidden result pointer first, which makes this C signature the same calling sequence.
 */
DUSER_API
Gdiplus::Color*
WINAPI
GetStdColorF(
    _Out_ Gdiplus::Color* Result,
    _In_ UINT Color)
{
    if (Color >= ROSUI_STDCOLOR_COUNT)
    {
        SetLastError(E_INVALIDARG);
        *Result = Gdiplus::Color(Gdiplus::Color::Black);
        return Result;
    }

    *Result = MakeColorF(s_StdColors[Color].Color);
    return Result;
}

DUSER_API
LPCWSTR
WINAPI
GetStdColorName(
    _In_ UINT Color)
{
    if (Color >= ROSUI_STDCOLOR_COUNT)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    return s_StdColors[Color].Name;
}

DUSER_API
UINT
WINAPI
FindStdColor(
    _In_opt_z_ LPCWSTR Name)
{
    UINT i;

    if (!Name)
    {
        SetLastError(E_INVALIDARG);
        return ROSUI_STDCOLOR_BLACK;
    }

    for (i = 0; i < ROSUI_STDCOLOR_COUNT; i++)
    {
        if (!_wcsicmp(s_StdColors[i].Name, Name))
            return i;
    }

    return ROSUI_STDCOLOR_NOT_FOUND;
}

DUSER_API
HBRUSH
WINAPI
GetStdColorBrushI(
    _In_ UINT Color)
{
    HBRUSH Brush;

    if (Color >= ROSUI_STDCOLOR_COUNT)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    if (s_Brushes[Color])
        return s_Brushes[Color];

    Brush = CreateSolidBrush(s_StdColors[Color].Color);
    if (PublishCached((void**)&s_Brushes[Color], Brush) != Brush)
        DeleteObject(Brush);

    return s_Brushes[Color];
}

DUSER_API
HPEN
WINAPI
GetStdColorPenI(
    _In_ UINT Color)
{
    HPEN Pen;

    if (Color >= ROSUI_STDCOLOR_PEN_COUNT)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    if (s_Pens[Color])
        return s_Pens[Color];

    Pen = CreatePen(PS_SOLID, 1, s_StdColors[Color].Color);
    if (PublishCached((void**)&s_Pens[Color], Pen) != Pen)
        DeleteObject(Pen);

    return s_Pens[Color];
}

DUSER_API
Gdiplus::Brush*
WINAPI
GetStdColorBrushF(
    _In_ UINT Color)
{
    Gdiplus::SolidBrush* Brush;

    if (Color >= ROSUI_STDCOLOR_COUNT)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    if (s_BrushesF[Color])
        return (Gdiplus::Brush*)s_BrushesF[Color];

    if (!EnsureGdiplus())
    {
        SetLastError(E_FAIL);
        return NULL;
    }

    /* FIXME: the PSDK's SolidBrush inherits Brush privately, which hides GdiplusBase's
       allocator and the conversion, so allocate globally and convert with a C cast */
    Brush = ::new Gdiplus::SolidBrush(MakeColorF(s_StdColors[Color].Color));
    if (PublishCached((void**)&s_BrushesF[Color], Brush) != Brush)
    {
        Brush->~SolidBrush();
        ::operator delete(Brush);
    }

    return (Gdiplus::Brush*)s_BrushesF[Color];
}

DUSER_API
Gdiplus::Pen*
WINAPI
GetStdColorPenF(
    _In_ UINT Color)
{
    Gdiplus::Pen* Pen;

    if (Color >= ROSUI_STDCOLOR_COUNT)
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    if (s_PensF[Color])
        return s_PensF[Color];

    if (!EnsureGdiplus())
    {
        SetLastError(E_FAIL);
        return NULL;
    }

    Pen = new Gdiplus::Pen(MakeColorF(s_StdColors[Color].Color));
    if (PublishCached((void**)&s_PensF[Color], Pen) != Pen)
        delete Pen;

    return s_PensF[Color];
}

DUSER_API
HPALETTE
WINAPI
GetStdPalette()
{
    return NULL;
}

DUSER_API
BOOL
WINAPI
UtilDrawBlendRect(
    _In_ HDC Hdc,
    _In_ const RECT* DrawRect,
    _In_ HBRUSH Brush,
    _In_ BYTE Alpha,
    _In_ int BrushWidth,
    _In_ int BrushHeight)
{
    BLENDFUNCTION Blend = { AC_SRC_OVER, 0, Alpha, 0 };
    HGDIOBJ OldBitmap;
    HGDIOBJ OldBrush;
    HBITMAP Pattern;
    HDC PatternDc;

    if (!BrushWidth || !BrushHeight)
    {
        BrushWidth = ROSUI_DEFAULT_BRUSH_SIZE;
        BrushHeight = ROSUI_DEFAULT_BRUSH_SIZE;
    }

    Pattern = CreateCompatibleBitmap(Hdc, BrushWidth, BrushHeight);
    if (!Pattern)
        return FALSE;

    PatternDc = CreateCompatibleDC(Hdc);
    if (!PatternDc)
    {
        DeleteObject(Pattern);
        return FALSE;
    }

    /* Paint one brush tile, then stretch it over the target with constant alpha */
    OldBitmap = SelectObject(PatternDc, Pattern);
    OldBrush = SelectObject(PatternDc, Brush);
    PatBlt(PatternDc, 0, 0, BrushWidth, BrushHeight, PATCOPY);
    SelectObject(PatternDc, OldBrush);

    GdiAlphaBlend(Hdc, DrawRect->left, DrawRect->top, DrawRect->right - DrawRect->left,
                  DrawRect->bottom - DrawRect->top, PatternDc, 0, 0, BrushWidth, BrushHeight,
                  Blend);

    SelectObject(PatternDc, OldBitmap);
    DeleteDC(PatternDc);
    DeleteObject(Pattern);
    return TRUE;
}

/** @brief Direction of the x and y axes under the DC's mapping mode, 1 or -1. */
static
BOOL
GetAxisSigns(
    _In_ HDC Hdc,
    _Out_ int* SignX,
    _Out_ int* SignY)
{
    SIZE ViewportExtent;
    SIZE WindowExtent;

    if (!GetViewportExtEx(Hdc, &ViewportExtent) || !GetWindowExtEx(Hdc, &WindowExtent))
        return FALSE;

    *SignX = ((ViewportExtent.cx ^ WindowExtent.cx) >= 0) ? 1 : -1;
    *SignY = ((ViewportExtent.cy ^ WindowExtent.cy) >= 0) ? 1 : -1;
    return TRUE;
}

DUSER_API
BOOL
WINAPI
UtilDrawOutlineRect(
    _In_ HDC Hdc,
    _In_ const RECT* DrawRect,
    _In_ HBRUSH Brush,
    _In_ int Thickness)
{
    int Width = DrawRect->right - DrawRect->left;
    int Height = DrawRect->bottom - DrawRect->top;
    int ThicknessX;
    int ThicknessY;
    BOOL Result;
    RECT Edge;
    int SignX;
    int SignY;

    if (!GetAxisSigns(Hdc, &SignX, &SignY))
        return FALSE;

    if (Height < 0 || (Width ^ SignX) < 0 || (Height ^ SignY) < 0)
        return FALSE;

    ThicknessX = Thickness * SignX;
    ThicknessY = Thickness * SignY;

    /* Top and bottom span the full width, the sides fit between them */
    SetRect(&Edge, DrawRect->left, DrawRect->top, DrawRect->right, DrawRect->top + ThicknessY);
    Result = FillRect(Hdc, &Edge, Brush) & 1;

    SetRect(&Edge, DrawRect->left, DrawRect->bottom - ThicknessY, DrawRect->right,
            DrawRect->bottom);
    Result &= FillRect(Hdc, &Edge, Brush);

    SetRect(&Edge, DrawRect->left, DrawRect->top + ThicknessY, DrawRect->left + ThicknessX,
            DrawRect->top + Height - ThicknessY);
    Result &= FillRect(Hdc, &Edge, Brush);

    SetRect(&Edge, DrawRect->right - ThicknessX, DrawRect->top + ThicknessY, DrawRect->right,
            DrawRect->top + Height - ThicknessY);
    Result &= FillRect(Hdc, &Edge, Brush);

    return Result;
}

DUSER_API
HFONT
WINAPI
UtilBuildFont(
    _In_z_ LPCWSTR FaceName,
    _In_ int DeciPointSize,
    _In_ UINT Flags,
    _In_opt_ HDC Hdc)
{
    LOGFONTW Font = {};
    int Dpi = ROSUI_DEFAULT_DPI;

    if (Hdc)
    {
        Dpi = GetDeviceCaps(Hdc, LOGPIXELSY);
    }
    else if (Flags & ROSUI_FONT_SCREENDPI)
    {
        HDC ScreenDc = GetDC(NULL);

        if (!ScreenDc)
            return NULL;

        Dpi = GetDeviceCaps(ScreenDc, LOGPIXELSY);
        ReleaseDC(NULL, ScreenDc);
    }

    Font.lfHeight = -MulDiv(DeciPointSize, Dpi, ROSUI_DECIPOINTS_PER_INCH);
    Font.lfWeight = (Flags & ROSUI_FONT_BOLD) ? FW_BOLD : FW_NORMAL;
    Font.lfItalic = (Flags & ROSUI_FONT_ITALIC) ? TRUE : FALSE;
    Font.lfUnderline = (Flags & ROSUI_FONT_UNDERLINE) ? TRUE : FALSE;
    Font.lfStrikeOut = (Flags & ROSUI_FONT_STRIKEOUT) ? TRUE : FALSE;
    Font.lfCharSet = DEFAULT_CHARSET;
    Font.lfQuality = ANTIALIASED_QUALITY;
    if (FaceName)
        wcsncpy_s(Font.lfFaceName, ARRAYSIZE(Font.lfFaceName), FaceName, _TRUNCATE);

    return CreateFontIndirectW(&Font);
}

DUSER_API
COLORREF
WINAPI
UtilGetColor(
    _In_ HBITMAP Bitmap,
    _In_opt_ const POINT* Point)
{
    HGDIOBJ OldBitmap;
    COLORREF Color;
    int X = 0;
    int Y = 0;
    HDC MemoryDc;

    if (Point)
    {
        X = Point->x;
        Y = Point->y;
    }

    MemoryDc = CreateCompatibleDC(NULL);
    if (!MemoryDc)
        return CLR_INVALID;

    OldBitmap = SelectObject(MemoryDc, Bitmap);
    Color = GetPixel(MemoryDc, X, Y);
    SelectObject(MemoryDc, OldBitmap);
    DeleteDC(MemoryDc);
    return Color;
}

DUSER_API
BOOL
WINAPI
UtilSetBackground(
    _In_ HGADGET Gadget,
    _In_opt_ HBRUSH Brush)
{
    if (!SetGadgetFillI(Gadget, Brush, ROSUI_OPAQUE_BRUSH_ALPHA, 0, 0))
        return FALSE;

    return SetGadgetStyle(Gadget, Brush ? GS_OPAQUE : 0, GS_OPAQUE);
}
