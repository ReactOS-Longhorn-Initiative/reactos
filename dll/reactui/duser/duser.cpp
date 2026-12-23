/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     duser.dll entry point and message pump wrappers
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static HINSTANCE s_Instance = NULL;

BOOL
WINAPI
DllMain(
    _In_ HINSTANCE Instance,
    _In_ DWORD Reason,
    _In_opt_ LPVOID Reserved)
{
    if (Reason == DLL_PROCESS_ATTACH)
        s_Instance = Instance;

    return TRUE;
}

DUSER_API
HMODULE
WINAPI
GetDUserModule()
{
    return s_Instance;
}

DUSER_API
BOOL
WINAPI
GetMessageExA(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax)
{
    /* Messages posted while this thread waits go out on the next call */
    DUserFlushMessages();
    return GetMessageA(Message, Hwnd, FilterMin, FilterMax);
}

DUSER_API
BOOL
WINAPI
GetMessageExW(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax)
{
    DUserFlushMessages();
    return GetMessageW(Message, Hwnd, FilterMin, FilterMax);
}

DUSER_API
BOOL
WINAPI
PeekMessageExA(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax,
    _In_ UINT RemoveFlags)
{
    DUserFlushMessages();
    return PeekMessageA(Message, Hwnd, FilterMin, FilterMax, RemoveFlags);
}

DUSER_API
BOOL
WINAPI
PeekMessageExW(
    _Out_ LPMSG Message,
    _In_opt_ HWND Hwnd,
    _In_ UINT FilterMin,
    _In_ UINT FilterMax,
    _In_ UINT RemoveFlags)
{
    DUserFlushMessages();
    return PeekMessageW(Message, Hwnd, FilterMin, FilterMax, RemoveFlags);
}

DUSER_API
BOOL
WINAPI
WaitMessageEx()
{
    DUserFlushMessages();
    WaitMessage();
    return TRUE;
}

DUSER_API
BOOL
WINAPI
InitGadgetComponent(
    _In_ UINT Component)
{
    /* Components are created on first use, only the id is checked here */
    if (Component < ROSUI_COMPONENT_FIRST || Component > ROSUI_COMPONENT_LAST)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    return TRUE;
}

DUSER_API
void*
__cdecl
AutoTrace(
    _In_z_ _Printf_format_string_ const char* Format,
    ...)
{
    /* Tracing is compiled out in release builds of the reference as well */
    return NULL;
}
