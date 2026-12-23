/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     std::abs for long and long long, shared by <cstdlib> and <cmath>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <stdlib.h>

namespace std
{
    using ::abs;

    _RTCPP_NODISCARD inline long
    abs(
        long _Value) noexcept
    {
        return ::labs(_Value);
    }

    _RTCPP_NODISCARD inline long long
    abs(
        long long _Value) noexcept
    {
        return ::llabs(_Value);
    }
}
