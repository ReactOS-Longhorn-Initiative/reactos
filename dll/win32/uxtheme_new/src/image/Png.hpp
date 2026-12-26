/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     PNG decoding without COM, for themes drawn before the codecs are registered
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 * COPYRIGHT:   Copyright 2026  <splitwirez@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"

const BYTE PngSignature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };

enum
{
    PngGray = 0,
    PngRgb = 2,
    PngPalette = 3,
    PngGrayAlpha = 4,
    PngRgba = 6,
};

/* What the chunks before the image data say */
struct PNG_HEADER
{
    ULONG Width;
    ULONG Height;
    BYTE ColorType;
    BYTE Channels;
    BYTE Palette[256][4];       /* RGBA */
    ULONG PaletteCount;
};