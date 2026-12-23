/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Keyboard navigation directions and GetAdjacent flags
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Direction bits of Element::GetAdjacent and KeyboardNavigateEvent::iNavDir */
static const int ROSUI_NAV_LOGICAL = 0x1;
static const int ROSUI_NAV_FORWARD = 0x2;
static const int ROSUI_NAV_VERTICAL = 0x4;
static const int ROSUI_NAV_RELATIVE = 0x8;

/* The directions built from those bits */
static const int ROSUI_NAV_LAST = ROSUI_NAV_LOGICAL;
static const int ROSUI_NAV_FIRST = ROSUI_NAV_LOGICAL | ROSUI_NAV_FORWARD;
static const int ROSUI_NAV_LEFT = ROSUI_NAV_RELATIVE;
static const int ROSUI_NAV_RIGHT = ROSUI_NAV_RELATIVE | ROSUI_NAV_FORWARD;
static const int ROSUI_NAV_UP = ROSUI_NAV_RELATIVE | ROSUI_NAV_VERTICAL;
static const int ROSUI_NAV_DOWN = ROSUI_NAV_RELATIVE | ROSUI_NAV_VERTICAL | ROSUI_NAV_FORWARD;
static const int ROSUI_NAV_PREVIOUS = ROSUI_NAV_RELATIVE | ROSUI_NAV_LOGICAL;
static const int ROSUI_NAV_NEXT = ROSUI_NAV_RELATIVE | ROSUI_NAV_LOGICAL | ROSUI_NAV_FORWARD;

/* GetAdjacent flags: only elements that take key focus, and zero sized ones count too */
static const unsigned long ROSUI_GA_KEYBOARD_ONLY = 0x1;
static const unsigned long ROSUI_GA_ALLOW_EMPTY = 0x2;

/* What Layout::GetAdjacent returns to let the element walk its children itself */
#define ROSUI_GA_NOT_HANDLED ((Element*)(LONG_PTR)-1)

/* Active property bit of elements that take key focus */
static const int ROSUI_NAV_ACTIVE_KEYBOARD = 0x2;

/* Enabled as inherited down the tree: the nearest local value decides */
bool
RosuiIsEnabledInTree(
    _In_ Element* Target);

} // namespace DirectUI
