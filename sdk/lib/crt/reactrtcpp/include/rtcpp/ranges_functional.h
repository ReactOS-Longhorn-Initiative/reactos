/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     std::identity and the ranges comparison objects, needed below <functional> by <iterator>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>
#include <concepts>
#include <compare>

namespace std
{
    struct identity
    {
        template <class _Ty>
        _RTCPP_NODISCARD constexpr _Ty &&
        operator()(
            _Ty &&_Value) const noexcept
        {
            return static_cast<_Ty &&>(_Value);
        }

        using is_transparent = int;
    };

    namespace ranges
    {
        struct equal_to
        {
            template <class _Ty1, class _Ty2>
                requires equality_comparable_with<_Ty1, _Ty2>
            _RTCPP_NODISCARD constexpr bool
            operator()(
                _Ty1 &&_Left,
                _Ty2 &&_Right) const noexcept(noexcept(bool(static_cast<_Ty1 &&>(_Left) == static_cast<_Ty2 &&>(_Right))))
            {
                return static_cast<_Ty1 &&>(_Left) == static_cast<_Ty2 &&>(_Right);
            }

            using is_transparent = int;
        };

        struct not_equal_to
        {
            template <class _Ty1, class _Ty2>
                requires equality_comparable_with<_Ty1, _Ty2>
            _RTCPP_NODISCARD constexpr bool
            operator()(
                _Ty1 &&_Left,
                _Ty2 &&_Right) const noexcept(noexcept(bool(static_cast<_Ty1 &&>(_Left) == static_cast<_Ty2 &&>(_Right))))
            {
                return !equal_to{}(static_cast<_Ty1 &&>(_Left), static_cast<_Ty2 &&>(_Right));
            }

            using is_transparent = int;
        };

        /* Builtin pointer comparisons are made a total order through their integer value */
        struct less
        {
            template <class _Ty1, class _Ty2>
                requires totally_ordered_with<_Ty1, _Ty2>
            _RTCPP_NODISCARD constexpr bool
            operator()(
                _Ty1 &&_Left,
                _Ty2 &&_Right) const noexcept(noexcept(bool(static_cast<_Ty1 &&>(_Left) < static_cast<_Ty2 &&>(_Right))))
            {
                if constexpr (_Rt_builtin_pointer_three_way<_Ty1, _Ty2>)
                {
                    if (!is_constant_evaluated())
                    {
                        return reinterpret_cast<size_t>(static_cast<const volatile void *>(_Left)) <
                               reinterpret_cast<size_t>(static_cast<const volatile void *>(_Right));
                    }
                }
                return static_cast<_Ty1 &&>(_Left) < static_cast<_Ty2 &&>(_Right);
            }

            using is_transparent = int;
        };

        struct greater
        {
            template <class _Ty1, class _Ty2>
                requires totally_ordered_with<_Ty1, _Ty2>
            _RTCPP_NODISCARD constexpr bool
            operator()(
                _Ty1 &&_Left,
                _Ty2 &&_Right) const noexcept(noexcept(bool(static_cast<_Ty2 &&>(_Right) < static_cast<_Ty1 &&>(_Left))))
            {
                return less{}(static_cast<_Ty2 &&>(_Right), static_cast<_Ty1 &&>(_Left));
            }

            using is_transparent = int;
        };

        struct greater_equal
        {
            template <class _Ty1, class _Ty2>
                requires totally_ordered_with<_Ty1, _Ty2>
            _RTCPP_NODISCARD constexpr bool
            operator()(
                _Ty1 &&_Left,
                _Ty2 &&_Right) const noexcept(noexcept(bool(static_cast<_Ty1 &&>(_Left) < static_cast<_Ty2 &&>(_Right))))
            {
                return !less{}(static_cast<_Ty1 &&>(_Left), static_cast<_Ty2 &&>(_Right));
            }

            using is_transparent = int;
        };

        struct less_equal
        {
            template <class _Ty1, class _Ty2>
                requires totally_ordered_with<_Ty1, _Ty2>
            _RTCPP_NODISCARD constexpr bool
            operator()(
                _Ty1 &&_Left,
                _Ty2 &&_Right) const noexcept(noexcept(bool(static_cast<_Ty2 &&>(_Right) < static_cast<_Ty1 &&>(_Left))))
            {
                return !less{}(static_cast<_Ty2 &&>(_Right), static_cast<_Ty1 &&>(_Left));
            }

            using is_transparent = int;
        };
    }
}
