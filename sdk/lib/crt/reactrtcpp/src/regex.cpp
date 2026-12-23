/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Out of line throw for regex_error
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <regex>

void
std::_Rt_throw_regex_error(
    regex_constants::error_type Code)
{
    throw regex_error(Code);
}
