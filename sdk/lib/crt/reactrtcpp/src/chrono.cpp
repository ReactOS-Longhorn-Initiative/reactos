/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     System, steady and file clocks
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <chrono>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

/* 100ns intervals between 1601-01-01 and 1970-01-01 */
#define RTCPP_FILETIME_UNIX_OFFSET 116444736000000000LL

/* Read once and cached; racing first callers store the same value */
static LONGLONG RtcppCounterFrequency;

static
LONGLONG
RtcppFileTimeNow()
{
    FILETIME FileTime;

    GetSystemTimeAsFileTime(&FileTime);
    return static_cast<LONGLONG>(static_cast<ULONGLONG>(FileTime.dwHighDateTime) << 32 | FileTime.dwLowDateTime);
}

std::chrono::system_clock::time_point
std::chrono::system_clock::now() noexcept
{
    return time_point(duration(RtcppFileTimeNow() - RTCPP_FILETIME_UNIX_OFFSET));
}

std::chrono::file_clock::time_point
std::chrono::file_clock::now() noexcept
{
    return time_point(duration(RtcppFileTimeNow()));
}

/* Splits the count into whole seconds and a remainder so the scale to nanoseconds cannot overflow */
std::chrono::steady_clock::time_point
std::chrono::steady_clock::now() noexcept
{
    LARGE_INTEGER Counter;
    LONGLONG Frequency = RtcppCounterFrequency;

    if (Frequency == 0)
    {
        LARGE_INTEGER Query;

        QueryPerformanceFrequency(&Query);
        Frequency = Query.QuadPart;
        RtcppCounterFrequency = Frequency;
    }

    QueryPerformanceCounter(&Counter);
    LONGLONG Whole = Counter.QuadPart / Frequency;
    LONGLONG Part = Counter.QuadPart % Frequency;

    return time_point(duration(Whole * 1000000000LL + Part * 1000000000LL / Frequency));
}
