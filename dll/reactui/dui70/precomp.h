/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Common private header for dui70
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "DirectUI.h"
#include "RosuiClassInfo.h"
#include <uxtheme.h>

/* Module handle of dui70.dll. FIXME: nothing assigns it yet */
extern HMODULE hModDui70;

namespace DirectUI
{

/* The calling thread's font cache, or NULL before InitThread */
FontCache*
WINAPI
RosuiGetThreadFontCache();

/* Shared theme handle for a window and class list; the cache owns it until the next flush */
HRESULT
WINAPI
RosuiGetThemeHandle(
    _In_opt_ HWND Window,
    _In_z_ LPCWSTR ClassList,
    _Outptr_ HTHEME* Theme);

/* Root window of the tree an element is hosted in, or NULL */
HWND
WINAPI
RosuiGetThemeWindow(
    _In_opt_ Element* Target);

} // namespace DirectUI
