/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Terminate handler query and library assertions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <exception>
#include <cstdio>
#include <cstdlib>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

/* msvcrt has no _get_terminate, so the handler is read by swapping it out and back */
std::terminate_handler
std::get_terminate() noexcept
{
    terminate_handler Handler = ::set_terminate(nullptr);

    ::set_terminate(Handler);
    return Handler;
}

void
std::_Rt_assert_failed(
    const char *Message,
    const char *File,
    int Line) noexcept
{
    char Text[512];

    _snprintf(Text, sizeof(Text) - 1, "ReactRTCPP assertion failed: %s (%s:%d)\n", Message, File, Line);
    Text[sizeof(Text) - 1] = 0;
    OutputDebugStringA(Text);
    abort();
}
