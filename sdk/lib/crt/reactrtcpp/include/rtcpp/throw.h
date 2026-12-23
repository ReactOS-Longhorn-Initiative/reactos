/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Out of line throw helpers, so headers stay usable without exceptions enabled
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>

namespace std
{
    _RTCPP_NORETURN void _Rt_throw_bad_alloc();
    _RTCPP_NORETURN void _Rt_throw_bad_array_new_length();
    _RTCPP_NORETURN void _Rt_throw_length_error(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_out_of_range(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_invalid_argument(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_overflow_error(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_range_error(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_runtime_error(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_logic_error(const char *Message);
    _RTCPP_NORETURN void _Rt_throw_bad_function_call();
    _RTCPP_NORETURN void _Rt_throw_bad_optional_access();
    _RTCPP_NORETURN void _Rt_throw_bad_variant_access();
    _RTCPP_NORETURN void _Rt_throw_bad_any_cast();
    _RTCPP_NORETURN void _Rt_throw_bad_weak_ptr();
    _RTCPP_NORETURN void _Rt_throw_bad_cast();
    _RTCPP_NORETURN void _Rt_throw_system_error(int Code, const char *Message);
    _RTCPP_NORETURN void _Rt_throw_win32_error(unsigned long Code, const char *Message);
    _RTCPP_NORETURN void _Rt_throw_future_error(int Code);
    _RTCPP_NORETURN void _Rt_throw_format_error(const char *Message);
}
