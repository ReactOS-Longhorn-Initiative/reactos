/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     allocator_arg and uses_allocator, shared by <memory>, <tuple> and the adaptors
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>

namespace std
{
    struct allocator_arg_t
    {
        explicit allocator_arg_t() = default;
    };
    inline constexpr allocator_arg_t allocator_arg{};

    template <class _Ty, class _Alloc, class = void>
    struct _Rt_uses_allocator : false_type {};

    template <class _Ty, class _Alloc>
    struct _Rt_uses_allocator<_Ty, _Alloc, void_t<typename _Ty::allocator_type>>
        : bool_constant<is_convertible_v<_Alloc, typename _Ty::allocator_type>> {};

    template <class _Ty, class _Alloc>
    struct uses_allocator : _Rt_uses_allocator<_Ty, _Alloc> {};

    template <class _Ty, class _Alloc>
    inline constexpr bool uses_allocator_v = uses_allocator<_Ty, _Alloc>::value;
}
