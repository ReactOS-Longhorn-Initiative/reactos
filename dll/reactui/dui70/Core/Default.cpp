/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared default values for Element properties
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

static const int ROSUI_NO_SELECTION = -1;
static const int ROSUI_DEFAULT_ALPHA = 8;

Value*
WINAPI
svDefaultSelection()
{
    static RosuiStaticValue val(ValueType::Int, ROSUI_NO_SELECTION);
    return &val;
}

Value*
WINAPI
svDefaultForeground()
{
    static RosuiStaticValue val(ValueType::Int, ROSUI_SYSCOLOR_BASE + COLOR_WINDOWTEXT);
    return &val;
}

Value*
WINAPI
svDefaultBackground()
{
    static RosuiStaticValue val(ValueType::Int, ROSUI_SYSCOLOR_BASE + COLOR_WINDOW);
    return &val;
}

Value*
WINAPI
svDefaultAlpha()
{
    // TODO: set the remaining unknown field
    static RosuiStaticValue val(ValueType::Int, ROSUI_DEFAULT_ALPHA);
    return &val;
}

} // namespace DirectUI
