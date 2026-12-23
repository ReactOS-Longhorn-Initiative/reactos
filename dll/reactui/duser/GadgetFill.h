/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Background fill painting shared by the gadget paint paths
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <gdiplus.h>

#include "Child.h"

#define ROSUI_OPAQUE_ALPHA          255

/* Everything here is local to each source file so none of it becomes a duser export */
namespace
{

/* The flat API needs the native brush that the wrapper class keeps protected */
class FillBrushAccess : public Gdiplus::Brush
{
public:
    static Gdiplus::GpBrush* GetNative(_In_ const Gdiplus::Brush* Brush)
    {
        return static_cast<const FillBrushAccess*>(Brush)->nativeBrush;
    }
};

VOID
RosuiPaintGadgetFill(
    _In_ Child* Gadget,
    _In_ HDC Hdc)
{
    Gdiplus::GpGraphics* Graphics = NULL;
    RECT Area;

    if (Gadget->m_FillBrushF)
    {
        if (Gdiplus::DllExports::GdipCreateFromHDC(Hdc, &Graphics) != Gdiplus::Ok)
            return;

        Gdiplus::DllExports::GdipFillRectangleI(Graphics,
                                                FillBrushAccess::GetNative(Gadget->m_FillBrushF),
                                                Gadget->m_ActualX, Gadget->m_ActualY,
                                                Gadget->m_ActualWidth, Gadget->m_ActualHeight);
        Gdiplus::DllExports::GdipDeleteGraphics(Graphics);
        return;
    }

    if (!Gadget->m_FillBrush)
        return;

    Area.left = Gadget->m_ActualX;
    Area.top = Gadget->m_ActualY;
    Area.right = Gadget->m_ActualX + Gadget->m_ActualWidth;
    Area.bottom = Gadget->m_ActualY + Gadget->m_ActualHeight;

    if (Gadget->m_FillAlpha == ROSUI_OPAQUE_ALPHA)
    {
        FillRect(Hdc, &Area, Gadget->m_FillBrush);
        return;
    }

    UtilDrawBlendRect(Hdc, &Area, Gadget->m_FillBrush, Gadget->m_FillAlpha, Gadget->m_FillWidth,
                      Gadget->m_FillHeight);
}

} // namespace
