/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     pointer_traits, to_address, addressof and construct_at, needed below <memory>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>
#include <new>

namespace std
{
    template <class _Ty>
    _RTCPP_NODISCARD constexpr _Ty *
    addressof(
        _Ty &_Value) noexcept
    {
        return __builtin_addressof(_Value);
    }

    template <class _Ty>
    const _Ty *addressof(const _Ty &&) = delete;

    /* element_type, difference_type and rebind follow the member types, else the first template argument */
    template <class _Ptr>
    struct _Rt_pointer_first_arg {};

    template <template <class, class...> class _Template, class _First, class... _Rest>
    struct _Rt_pointer_first_arg<_Template<_First, _Rest...>>
    {
        using type = _First;
    };

    template <class _Ptr>
    struct _Rt_pointer_element : _Rt_pointer_first_arg<_Ptr> {};

    template <class _Ptr>
        requires requires { typename _Ptr::element_type; }
    struct _Rt_pointer_element<_Ptr>
    {
        using type = typename _Ptr::element_type;
    };

    template <class _Ptr>
    struct _Rt_pointer_difference
    {
        using type = ptrdiff_t;
    };

    template <class _Ptr>
        requires requires { typename _Ptr::difference_type; }
    struct _Rt_pointer_difference<_Ptr>
    {
        using type = typename _Ptr::difference_type;
    };

    template <class _Ptr, class _Other>
    struct _Rt_pointer_rebind {};

    template <template <class, class...> class _Template, class _First, class... _Rest, class _Other>
    struct _Rt_pointer_rebind<_Template<_First, _Rest...>, _Other>
    {
        using type = _Template<_Other, _Rest...>;
    };

    template <class _Ptr, class _Other>
        requires requires { typename _Ptr::template rebind<_Other>; }
    struct _Rt_pointer_rebind<_Ptr, _Other>
    {
        using type = typename _Ptr::template rebind<_Other>;
    };

    template <class _Ptr>
    struct _Rt_pointer_traits_base {};

    template <class _Ptr>
        requires requires { typename _Rt_pointer_element<_Ptr>::type; }
    struct _Rt_pointer_traits_base<_Ptr>
    {
        using pointer = _Ptr;
        using element_type = typename _Rt_pointer_element<_Ptr>::type;
        using difference_type = typename _Rt_pointer_difference<_Ptr>::type;

        template <class _Other>
        using rebind = typename _Rt_pointer_rebind<_Ptr, _Other>::type;

        _RTCPP_NODISCARD static pointer
        pointer_to(
            conditional_t<is_void_v<element_type>, char, element_type> &_Value)
        {
            return _Ptr::pointer_to(_Value);
        }
    };

    template <class _Ptr>
    struct pointer_traits : _Rt_pointer_traits_base<_Ptr> {};

    template <class _Ty>
    struct pointer_traits<_Ty *>
    {
        using pointer = _Ty *;
        using element_type = _Ty;
        using difference_type = ptrdiff_t;

        template <class _Other>
        using rebind = _Other *;

        _RTCPP_NODISCARD static constexpr pointer
        pointer_to(
            conditional_t<is_void_v<_Ty>, char, _Ty> &_Value) noexcept
        {
            return __builtin_addressof(_Value);
        }
    };

    template <class _Ty>
    _RTCPP_NODISCARD constexpr _Ty *
    to_address(
        _Ty *_Pointer) noexcept
    {
        static_assert(!is_function_v<_Ty>, "to_address of a function pointer");
        return _Pointer;
    }

    template <class _Ptr>
    _RTCPP_NODISCARD constexpr auto
    to_address(
        const _Ptr &_Pointer) noexcept
    {
        if constexpr (requires { pointer_traits<_Ptr>::to_address(_Pointer); })
            return pointer_traits<_Ptr>::to_address(_Pointer);
        else
            return std::to_address(_Pointer.operator->());
    }

    /* The compiler allows placement new in constant evaluation only here */
    template <class _Ty, class... _Args>
        requires requires(void *_Where, _Args &&..._Arguments) { ::new (_Where) _Ty(static_cast<_Args &&>(_Arguments)...); }
    constexpr _Ty *
    construct_at(
        _Ty *_Location,
        _Args &&..._Arguments) noexcept(noexcept(::new(static_cast<void *>(_Location)) _Ty(static_cast<_Args &&>(_Arguments)...)))
    {
        _RTCPP_CONSTEXPR_NEW return ::new (static_cast<void *>(_Location)) _Ty(static_cast<_Args &&>(_Arguments)...);
    }

    template <class _Ty>
    constexpr void
    destroy_at(
        _Ty *_Location) noexcept
    {
        if constexpr (is_array_v<_Ty>)
        {
            for (auto &_Element : *_Location)
                std::destroy_at(std::addressof(_Element));
        }
        else
        {
            _Location->~_Ty();
        }
    }
}
