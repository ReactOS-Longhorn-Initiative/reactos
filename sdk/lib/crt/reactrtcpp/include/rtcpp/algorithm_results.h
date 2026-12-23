/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Result types of the ranges algorithms, shared by <algorithm> and <memory>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <concepts>

namespace std::ranges
{
    template <class _In, class _Fn>
    struct in_fun_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _In in;
        _RTCPP_NO_UNIQUE_ADDRESS _Fn fun;

        template <class _In2, class _Fn2>
            requires convertible_to<const _In &, _In2> && convertible_to<const _Fn &, _Fn2>
        constexpr operator in_fun_result<_In2, _Fn2>() const &
        {
            return { in, fun };
        }

        template <class _In2, class _Fn2>
            requires convertible_to<_In, _In2> && convertible_to<_Fn, _Fn2>
        constexpr operator in_fun_result<_In2, _Fn2>() &&
        {
            return { static_cast<_In &&>(in), static_cast<_Fn &&>(fun) };
        }
    };

    template <class _In1, class _In2>
    struct in_in_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _In1 in1;
        _RTCPP_NO_UNIQUE_ADDRESS _In2 in2;

        template <class _Other1, class _Other2>
            requires convertible_to<const _In1 &, _Other1> && convertible_to<const _In2 &, _Other2>
        constexpr operator in_in_result<_Other1, _Other2>() const &
        {
            return { in1, in2 };
        }

        template <class _Other1, class _Other2>
            requires convertible_to<_In1, _Other1> && convertible_to<_In2, _Other2>
        constexpr operator in_in_result<_Other1, _Other2>() &&
        {
            return { static_cast<_In1 &&>(in1), static_cast<_In2 &&>(in2) };
        }
    };

    template <class _In, class _Out>
    struct in_out_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _In in;
        _RTCPP_NO_UNIQUE_ADDRESS _Out out;

        template <class _In2, class _Out2>
            requires convertible_to<const _In &, _In2> && convertible_to<const _Out &, _Out2>
        constexpr operator in_out_result<_In2, _Out2>() const &
        {
            return { in, out };
        }

        template <class _In2, class _Out2>
            requires convertible_to<_In, _In2> && convertible_to<_Out, _Out2>
        constexpr operator in_out_result<_In2, _Out2>() &&
        {
            return { static_cast<_In &&>(in), static_cast<_Out &&>(out) };
        }
    };

    template <class _In1, class _In2, class _Out>
    struct in_in_out_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _In1 in1;
        _RTCPP_NO_UNIQUE_ADDRESS _In2 in2;
        _RTCPP_NO_UNIQUE_ADDRESS _Out out;

        template <class _Other1, class _Other2, class _Out2>
            requires convertible_to<const _In1 &, _Other1> && convertible_to<const _In2 &, _Other2> &&
                     convertible_to<const _Out &, _Out2>
        constexpr operator in_in_out_result<_Other1, _Other2, _Out2>() const &
        {
            return { in1, in2, out };
        }

        template <class _Other1, class _Other2, class _Out2>
            requires convertible_to<_In1, _Other1> && convertible_to<_In2, _Other2> && convertible_to<_Out, _Out2>
        constexpr operator in_in_out_result<_Other1, _Other2, _Out2>() &&
        {
            return { static_cast<_In1 &&>(in1), static_cast<_In2 &&>(in2), static_cast<_Out &&>(out) };
        }
    };

    template <class _In, class _Out1, class _Out2>
    struct in_out_out_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _In in;
        _RTCPP_NO_UNIQUE_ADDRESS _Out1 out1;
        _RTCPP_NO_UNIQUE_ADDRESS _Out2 out2;

        template <class _In2, class _Other1, class _Other2>
            requires convertible_to<const _In &, _In2> && convertible_to<const _Out1 &, _Other1> &&
                     convertible_to<const _Out2 &, _Other2>
        constexpr operator in_out_out_result<_In2, _Other1, _Other2>() const &
        {
            return { in, out1, out2 };
        }

        template <class _In2, class _Other1, class _Other2>
            requires convertible_to<_In, _In2> && convertible_to<_Out1, _Other1> && convertible_to<_Out2, _Other2>
        constexpr operator in_out_out_result<_In2, _Other1, _Other2>() &&
        {
            return { static_cast<_In &&>(in), static_cast<_Out1 &&>(out1), static_cast<_Out2 &&>(out2) };
        }
    };

    template <class _Ty>
    struct min_max_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _Ty min;
        _RTCPP_NO_UNIQUE_ADDRESS _Ty max;

        template <class _Other>
            requires convertible_to<const _Ty &, _Other>
        constexpr operator min_max_result<_Other>() const &
        {
            return { min, max };
        }

        template <class _Other>
            requires convertible_to<_Ty, _Other>
        constexpr operator min_max_result<_Other>() &&
        {
            return { static_cast<_Ty &&>(min), static_cast<_Ty &&>(max) };
        }
    };

    template <class _In>
    struct in_found_result
    {
        _RTCPP_NO_UNIQUE_ADDRESS _In in;
        bool found;

        template <class _In2>
            requires convertible_to<const _In &, _In2>
        constexpr operator in_found_result<_In2>() const &
        {
            return { in, found };
        }

        template <class _In2>
            requires convertible_to<_In, _In2>
        constexpr operator in_found_result<_In2>() &&
        {
            return { static_cast<_In &&>(in), found };
        }
    };

    /* Returned in place of an iterator into an rvalue range that would dangle */
    struct dangling
    {
        constexpr dangling() noexcept = default;

        template <class... _Args>
        constexpr dangling(
            _Args &&...) noexcept
        {
        }
    };
}
