/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Out of line throw helpers used by the headers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <new>
#include <typeinfo>
#include <stdexcept>
#include <system_error>
#include <rtcpp/throw.h>

void
std::_Rt_throw_bad_alloc()
{
    throw bad_alloc();
}

void
std::_Rt_throw_bad_array_new_length()
{
    throw bad_array_new_length();
}

void
std::_Rt_throw_bad_cast()
{
    throw bad_cast();
}

void
std::_Rt_throw_length_error(
    const char *Message)
{
    throw length_error(Message);
}

void
std::_Rt_throw_out_of_range(
    const char *Message)
{
    throw out_of_range(Message);
}

void
std::_Rt_throw_invalid_argument(
    const char *Message)
{
    throw invalid_argument(Message);
}

void
std::_Rt_throw_overflow_error(
    const char *Message)
{
    throw overflow_error(Message);
}

void
std::_Rt_throw_range_error(
    const char *Message)
{
    throw range_error(Message);
}

void
std::_Rt_throw_runtime_error(
    const char *Message)
{
    throw runtime_error(Message);
}

void
std::_Rt_throw_logic_error(
    const char *Message)
{
    throw logic_error(Message);
}

void
std::_Rt_throw_system_error(
    int Code,
    const char *Message)
{
    throw system_error(Code, generic_category(), Message);
}

void
std::_Rt_throw_win32_error(
    unsigned long Code,
    const char *Message)
{
    throw system_error(static_cast<int>(Code), system_category(), Message);
}
