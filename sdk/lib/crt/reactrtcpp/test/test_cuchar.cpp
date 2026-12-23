/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <cuchar>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <cuchar>
#include <cstring>
#include "rtcpptest.h"

RTCPP_TEST(Cuchar)
{
    std::mbstate_t State{};
    char16_t Unit = 0;
    char32_t Code = 0;
    char8_t Byte = 0;
    char Narrow[8] = {};

    RTCPP_CHECK(std::mbrtoc16(&Unit, "A", 1, &State) == 1 && Unit == u'A');
    RTCPP_CHECK(std::mbrtoc32(&Code, "z", 1, &State) == 1 && Code == U'z');
    RTCPP_CHECK(std::c16rtomb(Narrow, u'Q', &State) == 1 && Narrow[0] == 'Q');
    RTCPP_CHECK(std::c32rtomb(Narrow, U'R', &State) == 1 && Narrow[0] == 'R');
    RTCPP_CHECK(std::mbrtoc8(&Byte, "b", 1, &State) == 1 && Byte == u8'b');
    RTCPP_CHECK(std::c8rtomb(Narrow, u8'c', &State) == 1 && Narrow[0] == 'c');

    /* A two byte UTF-8 sequence for e acute collects across calls, then converts through the code page */
    RTCPP_CHECK(std::c8rtomb(Narrow, static_cast<char8_t>(0xC3), &State) == 0);
    RTCPP_CHECK(std::c8rtomb(Narrow, static_cast<char8_t>(0xA9), &State) != static_cast<std::size_t>(-2));
    RTCPP_CHECK(std::c32rtomb(Narrow, 0x110000, &State) == static_cast<std::size_t>(-1));
}
