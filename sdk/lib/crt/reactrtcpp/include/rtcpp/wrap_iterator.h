/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Contiguous iterator class for string and vector
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/iterator_core.h>
#include <compare>

namespace std
{
    /*
     * A pointer in a class. Raw pointers would let a literal 0 convert to an iterator and make calls such
     * as insert(0, n, c) ambiguous. _Owner keeps the iterators of different containers distinct types.
     */
    template <class _Ty, class _Owner>
    class _Rt_wrap_iterator
    {
    public:
        using iterator_concept = contiguous_iterator_tag;
        using iterator_category = random_access_iterator_tag;
        using value_type = remove_cv_t<_Ty>;
        using difference_type = ptrdiff_t;
        using pointer = _Ty *;
        using reference = _Ty &;

        constexpr _Rt_wrap_iterator() noexcept = default;

        constexpr explicit _Rt_wrap_iterator(
            _Ty *_Pointer) noexcept : _Ptr(_Pointer)
        {
        }

        /* iterator converts to const_iterator */
        template <class _Other>
            requires(!is_same_v<_Other, _Ty> && is_convertible_v<_Other *, _Ty *>)
        constexpr _Rt_wrap_iterator(
            const _Rt_wrap_iterator<_Other, _Owner> &_Source) noexcept : _Ptr(_Source._Ptr)
        {
        }

        _RTCPP_NODISCARD constexpr reference operator*() const noexcept { return *_Ptr; }
        _RTCPP_NODISCARD constexpr pointer operator->() const noexcept { return _Ptr; }

        _RTCPP_NODISCARD constexpr reference
        operator[](
            difference_type _Index) const noexcept
        {
            return _Ptr[_Index];
        }

        constexpr _Rt_wrap_iterator &operator++() noexcept { ++_Ptr; return *this; }
        constexpr _Rt_wrap_iterator operator++(int) noexcept { _Rt_wrap_iterator _Old = *this; ++_Ptr; return _Old; }
        constexpr _Rt_wrap_iterator &operator--() noexcept { --_Ptr; return *this; }
        constexpr _Rt_wrap_iterator operator--(int) noexcept { _Rt_wrap_iterator _Old = *this; --_Ptr; return _Old; }

        constexpr _Rt_wrap_iterator &
        operator+=(
            difference_type _Count) noexcept
        {
            _Ptr += _Count;
            return *this;
        }

        constexpr _Rt_wrap_iterator &
        operator-=(
            difference_type _Count) noexcept
        {
            _Ptr -= _Count;
            return *this;
        }

        _RTCPP_NODISCARD constexpr _Rt_wrap_iterator
        operator+(
            difference_type _Count) const noexcept
        {
            return _Rt_wrap_iterator(_Ptr + _Count);
        }

        _RTCPP_NODISCARD friend constexpr _Rt_wrap_iterator
        operator+(
            difference_type _Count,
            const _Rt_wrap_iterator &_Where) noexcept
        {
            return _Rt_wrap_iterator(_Where._Ptr + _Count);
        }

        _RTCPP_NODISCARD constexpr _Rt_wrap_iterator
        operator-(
            difference_type _Count) const noexcept
        {
            return _Rt_wrap_iterator(_Ptr - _Count);
        }

        template <class _Other>
        _RTCPP_NODISCARD constexpr difference_type
        operator-(
            const _Rt_wrap_iterator<_Other, _Owner> &_Right) const noexcept
        {
            return _Ptr - _Right._Ptr;
        }

        template <class _Other>
        _RTCPP_NODISCARD constexpr bool
        operator==(
            const _Rt_wrap_iterator<_Other, _Owner> &_Right) const noexcept
        {
            return _Ptr == _Right._Ptr;
        }

        template <class _Other>
        _RTCPP_NODISCARD constexpr strong_ordering
        operator<=>(
            const _Rt_wrap_iterator<_Other, _Owner> &_Right) const noexcept
        {
            return _Ptr <=> _Right._Ptr;
        }

        /* Public so the owning container reaches the pointer without friendship */
        _Ty *_Ptr = nullptr;
    };
}
