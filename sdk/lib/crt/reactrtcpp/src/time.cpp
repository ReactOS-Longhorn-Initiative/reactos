/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     timespec_get
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ctime>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

/* 100ns intervals between 1601-01-01 and 1970-01-01 */
#define RTCPP_EPOCH_DIFFERENCE 116444736000000000ULL

int
std::timespec_get(
    timespec *Time,
    int Base) noexcept
{
    FILETIME FileTime;
    ULONGLONG Ticks;

    if (Base != TIME_UTC || !Time)
        return 0;

    GetSystemTimeAsFileTime(&FileTime);
    Ticks = (static_cast<ULONGLONG>(FileTime.dwHighDateTime) << 32 | FileTime.dwLowDateTime) - RTCPP_EPOCH_DIFFERENCE;
    Time->tv_sec = static_cast<time_t>(Ticks / 10000000);
    Time->tv_nsec = static_cast<long>(Ticks % 10000000) * 100;
    return Base;
}
