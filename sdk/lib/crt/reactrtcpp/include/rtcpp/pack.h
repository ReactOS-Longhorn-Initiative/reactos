/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Type pack queries and INVOKE<R>, shared by <tuple>, <variant> and <functional>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>
#include <utility>

namespace std
{
    template <class... _Types>
    struct _Rt_type_list
    {
    };

    /* Indexing a pack by deducing the base that carries the wanted index */
    template <size_t _Index, class _Ty>
    struct _Rt_indexed_type
    {
        using type = _Ty;
    };

    template <class _Indices, class... _Types>
    struct _Rt_indexed_types;

    template <size_t... _Indices, class... _Types>
    struct _Rt_indexed_types<index_sequence<_Indices...>, _Types...> : _Rt_indexed_type<_Indices, _Types>...
    {
    };

    template <size_t _Index, class _Ty>
    _Rt_indexed_type<_Index, _Ty> _Rt_select_indexed(const _Rt_indexed_type<_Index, _Ty> &);

    template <size_t _Index, class... _Types>
    using _Rt_pack_element_t =
        typename decltype(_Rt_select_indexed<_Index>(declval<_Rt_indexed_types<index_sequence_for<_Types...>, _Types...>>()))::type;

    template <class _Ty, class... _Types>
    inline constexpr size_t _Rt_pack_count = (static_cast<size_t>(is_same_v<_Ty, _Types>) + ... + 0);

    inline constexpr size_t _Rt_pack_npos = static_cast<size_t>(-1);

    /* Index of the first _Ty in _Types, or _Rt_pack_npos */
    template <class _Ty, class... _Types>
    consteval size_t
    _Rt_pack_find()
    {
        constexpr bool _Matches[] = {is_same_v<_Ty, _Types>..., false};

        for (size_t _Index = 0; _Index < sizeof...(_Types); ++_Index)
        {
            if (_Matches[_Index])
                return _Index;
        }
        return _Rt_pack_npos;
    }

    template <class _Ty, class... _Types>
    inline constexpr size_t _Rt_pack_index = _Rt_pack_find<_Ty, _Types...>();

    /* Swap through ADL, for members named swap that would otherwise hide it */
    template <class _Ty>
    constexpr void
    _Rt_adl_swap(
        _Ty &_Left,
        _Ty &_Right) noexcept(is_nothrow_swappable_v<_Ty>)
    {
        swap(_Left, _Right);
    }

    /* INVOKE<R>: the result converts implicitly to _Result, or is discarded when _Result is void */
    template <class _Result, class _Callable, class... _Args>
    constexpr _Result
    _Rt_invoke_r(
        _Callable &&_Fn,
        _Args &&..._Arguments) noexcept(is_nothrow_invocable_r_v<_Result, _Callable, _Args...>)
    {
        if constexpr (is_void_v<_Result>)
            static_cast<void>(_Rt_invoke(static_cast<_Callable &&>(_Fn), static_cast<_Args &&>(_Arguments)...));
        else
            return _Rt_invoke(static_cast<_Callable &&>(_Fn), static_cast<_Args &&>(_Arguments)...);
    }
}
