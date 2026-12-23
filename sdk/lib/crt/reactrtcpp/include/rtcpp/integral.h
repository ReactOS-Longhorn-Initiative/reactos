/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Integral and floating type tests, needed below <type_traits>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>

namespace std
{
    template <class _Ty> struct _Rt_strip_cv { using type = _Ty; };
    template <class _Ty> struct _Rt_strip_cv<const _Ty> { using type = _Ty; };
    template <class _Ty> struct _Rt_strip_cv<volatile _Ty> { using type = _Ty; };
    template <class _Ty> struct _Rt_strip_cv<const volatile _Ty> { using type = _Ty; };

    template <class _Ty> inline constexpr bool _Rt_integral_unqual = false;
    template <> inline constexpr bool _Rt_integral_unqual<bool> = true;
    template <> inline constexpr bool _Rt_integral_unqual<char> = true;
    template <> inline constexpr bool _Rt_integral_unqual<signed char> = true;
    template <> inline constexpr bool _Rt_integral_unqual<unsigned char> = true;
    template <> inline constexpr bool _Rt_integral_unqual<wchar_t> = true;
    template <> inline constexpr bool _Rt_integral_unqual<char8_t> = true;
    template <> inline constexpr bool _Rt_integral_unqual<char16_t> = true;
    template <> inline constexpr bool _Rt_integral_unqual<char32_t> = true;
    template <> inline constexpr bool _Rt_integral_unqual<short> = true;
    template <> inline constexpr bool _Rt_integral_unqual<unsigned short> = true;
    template <> inline constexpr bool _Rt_integral_unqual<int> = true;
    template <> inline constexpr bool _Rt_integral_unqual<unsigned int> = true;
    template <> inline constexpr bool _Rt_integral_unqual<long> = true;
    template <> inline constexpr bool _Rt_integral_unqual<unsigned long> = true;
    template <> inline constexpr bool _Rt_integral_unqual<long long> = true;
    template <> inline constexpr bool _Rt_integral_unqual<unsigned long long> = true;

    template <class _Ty>
    inline constexpr bool _Rt_is_integral = _Rt_integral_unqual<typename _Rt_strip_cv<_Ty>::type>;

    template <class _Ty> inline constexpr bool _Rt_floating_unqual = false;
    template <> inline constexpr bool _Rt_floating_unqual<float> = true;
    template <> inline constexpr bool _Rt_floating_unqual<double> = true;
    template <> inline constexpr bool _Rt_floating_unqual<long double> = true;

    template <class _Ty>
    inline constexpr bool _Rt_is_floating = _Rt_floating_unqual<typename _Rt_strip_cv<_Ty>::type>;
}
