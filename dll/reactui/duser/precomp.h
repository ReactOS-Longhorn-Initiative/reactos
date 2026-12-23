/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Common private header for duser
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <windows.h>

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000
#endif
#include <DUser.h>

#include "Child.h"
#include "RootGadget.h"

/* transition.cpp: DeleteHandle for HACTION handles, FALSE when the handle is no action */
BOOL
RosuiDeleteAction(
    _In_opt_ HANDLE Handle);
