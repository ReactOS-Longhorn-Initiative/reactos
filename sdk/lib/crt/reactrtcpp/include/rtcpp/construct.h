/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Placement construction that also works in constant evaluation
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <new>
#include <type_traits>

namespace std
{
    template <class _Ty, class... _Args>
    constexpr _Ty *
    _Rt_construct_at(
        _Ty *_Where,
        _Args &&..._Arguments) noexcept(is_nothrow_constructible_v<_Ty, _Args...>)
    {
        _RTCPP_CONSTEXPR_NEW return ::new (static_cast<void *>(const_cast<remove_cv_t<_Ty> *>(_Where))) _Ty(static_cast<_Args &&>(_Arguments)...);
    }

    template <class _Ty>
    constexpr void
    _Rt_destroy_at(
        _Ty *_Where) noexcept
    {
        _Where->~_Ty();
    }
}
