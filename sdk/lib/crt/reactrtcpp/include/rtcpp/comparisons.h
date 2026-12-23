/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     equal_to, less and the other comparison objects, needed below <functional>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>

namespace std
{
    /* Pointers compare through their address value, so the order is total even across unrelated objects */
    template <class _Ty1, class _Ty2>
    _RTCPP_NODISCARD constexpr bool
    _Rt_pointer_less(
        const _Ty1 &_Left,
        const _Ty2 &_Right) noexcept
    {
        if (is_constant_evaluated())
            return _Left < _Right;
        return reinterpret_cast<size_t>(static_cast<const volatile void *>(_Left)) <
               reinterpret_cast<size_t>(static_cast<const volatile void *>(_Right));
    }

    template <class _Ty = void>
    struct equal_to
    {
        _RTCPP_NODISCARD constexpr bool
        operator()(
            const _Ty &_Left,
            const _Ty &_Right) const
        {
            return _Left == _Right;
        }
    };

    template <class _Ty = void>
    struct not_equal_to
    {
        _RTCPP_NODISCARD constexpr bool
        operator()(
            const _Ty &_Left,
            const _Ty &_Right) const
        {
            return _Left != _Right;
        }
    };

    template <class _Ty = void>
    struct less
    {
        _RTCPP_NODISCARD constexpr bool
        operator()(
            const _Ty &_Left,
            const _Ty &_Right) const
        {
            if constexpr (is_pointer_v<_Ty>)
                return _Rt_pointer_less(_Left, _Right);
            else
                return _Left < _Right;
        }
    };

    template <class _Ty = void>
    struct greater
    {
        _RTCPP_NODISCARD constexpr bool
        operator()(
            const _Ty &_Left,
            const _Ty &_Right) const
        {
            return less<_Ty>()(_Right, _Left);
        }
    };

    template <class _Ty = void>
    struct less_equal
    {
        _RTCPP_NODISCARD constexpr bool
        operator()(
            const _Ty &_Left,
            const _Ty &_Right) const
        {
            return !less<_Ty>()(_Right, _Left);
        }
    };

    template <class _Ty = void>
    struct greater_equal
    {
        _RTCPP_NODISCARD constexpr bool
        operator()(
            const _Ty &_Left,
            const _Ty &_Right) const
        {
            return !less<_Ty>()(_Left, _Right);
        }
    };

    /* The transparent forms use the pointer order only when the operator itself would compare builtin pointers */
    template <class _Ty1, class _Ty2>
    concept _Rt_builtin_pointer_less =
        is_convertible_v<_Ty1, const volatile void *> && is_convertible_v<_Ty2, const volatile void *> &&
        !requires(_Ty1 &&_Left, _Ty2 &&_Right) { operator<(static_cast<_Ty1 &&>(_Left), static_cast<_Ty2 &&>(_Right)); } &&
        !requires(_Ty1 &&_Left, _Ty2 &&_Right) { static_cast<_Ty1 &&>(_Left).operator<(static_cast<_Ty2 &&>(_Right)); };

    template <>
    struct equal_to<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD constexpr auto
        operator()(
            _Ty1 &&_Left,
            _Ty2 &&_Right) const noexcept(noexcept(static_cast<_Ty1 &&>(_Left) == static_cast<_Ty2 &&>(_Right)))
            -> decltype(static_cast<_Ty1 &&>(_Left) == static_cast<_Ty2 &&>(_Right))
        {
            return static_cast<_Ty1 &&>(_Left) == static_cast<_Ty2 &&>(_Right);
        }

        using is_transparent = int;
    };

    template <>
    struct not_equal_to<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD constexpr auto
        operator()(
            _Ty1 &&_Left,
            _Ty2 &&_Right) const noexcept(noexcept(static_cast<_Ty1 &&>(_Left) != static_cast<_Ty2 &&>(_Right)))
            -> decltype(static_cast<_Ty1 &&>(_Left) != static_cast<_Ty2 &&>(_Right))
        {
            return static_cast<_Ty1 &&>(_Left) != static_cast<_Ty2 &&>(_Right);
        }

        using is_transparent = int;
    };

    template <>
    struct less<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD constexpr auto
        operator()(
            _Ty1 &&_Left,
            _Ty2 &&_Right) const noexcept(noexcept(static_cast<_Ty1 &&>(_Left) < static_cast<_Ty2 &&>(_Right)))
            -> decltype(static_cast<_Ty1 &&>(_Left) < static_cast<_Ty2 &&>(_Right))
        {
            if constexpr (_Rt_builtin_pointer_less<_Ty1, _Ty2>)
                return _Rt_pointer_less(_Left, _Right);
            else
                return static_cast<_Ty1 &&>(_Left) < static_cast<_Ty2 &&>(_Right);
        }

        using is_transparent = int;
    };

    template <>
    struct greater<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD constexpr auto
        operator()(
            _Ty1 &&_Left,
            _Ty2 &&_Right) const noexcept(noexcept(static_cast<_Ty1 &&>(_Left) > static_cast<_Ty2 &&>(_Right)))
            -> decltype(static_cast<_Ty1 &&>(_Left) > static_cast<_Ty2 &&>(_Right))
        {
            if constexpr (_Rt_builtin_pointer_less<_Ty2, _Ty1>)
                return _Rt_pointer_less(_Right, _Left);
            else
                return static_cast<_Ty1 &&>(_Left) > static_cast<_Ty2 &&>(_Right);
        }

        using is_transparent = int;
    };

    template <>
    struct less_equal<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD constexpr auto
        operator()(
            _Ty1 &&_Left,
            _Ty2 &&_Right) const noexcept(noexcept(static_cast<_Ty1 &&>(_Left) <= static_cast<_Ty2 &&>(_Right)))
            -> decltype(static_cast<_Ty1 &&>(_Left) <= static_cast<_Ty2 &&>(_Right))
        {
            if constexpr (_Rt_builtin_pointer_less<_Ty2, _Ty1>)
                return !_Rt_pointer_less(_Right, _Left);
            else
                return static_cast<_Ty1 &&>(_Left) <= static_cast<_Ty2 &&>(_Right);
        }

        using is_transparent = int;
    };

    template <>
    struct greater_equal<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD constexpr auto
        operator()(
            _Ty1 &&_Left,
            _Ty2 &&_Right) const noexcept(noexcept(static_cast<_Ty1 &&>(_Left) >= static_cast<_Ty2 &&>(_Right)))
            -> decltype(static_cast<_Ty1 &&>(_Left) >= static_cast<_Ty2 &&>(_Right))
        {
            if constexpr (_Rt_builtin_pointer_less<_Ty1, _Ty2>)
                return !_Rt_pointer_less(_Left, _Right);
            else
                return static_cast<_Ty1 &&>(_Left) >= static_cast<_Ty2 &&>(_Right);
        }

        using is_transparent = int;
    };
}
