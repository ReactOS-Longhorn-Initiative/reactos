/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Debug output macros shared by dui70 and duser
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <stdio.h>

/* DPRINT1 always prints, to the debugger like DbgPrint; DPRINT is compiled out in files that define NDEBUG first */
#define DPRINT1(Format, ...)                                                                    do                                                                                          {                                                                                               char RosuiDebugLine[512];                                                                   _snprintf_s(RosuiDebugLine, sizeof(RosuiDebugLine), _TRUNCATE, "%s: " Format,                           __FUNCTION__, ##__VA_ARGS__);                                                   OutputDebugStringA(RosuiDebugLine);                                                     } while (0)

#ifdef NDEBUG
#define DPRINT(Format, ...) ((void)0)
#else
#define DPRINT(Format, ...) DPRINT1(Format, ##__VA_ARGS__)
#endif
