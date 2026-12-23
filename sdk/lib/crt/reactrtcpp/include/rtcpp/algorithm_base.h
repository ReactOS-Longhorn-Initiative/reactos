/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Copy, fill, compare and min/max algorithms that containers need without all of <algorithm>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/iterator_core.h>
#include <rtcpp/pointer_traits.h>
#include <rtcpp/range_access.h>
#include <rtcpp/algorithm_results.h>
#include <rtcpp/comparisons.h>
#include <rtcpp/ranges_functional.h>
#include <iterator>
#include <compare>
#include <initializer_list>
#include <utility>
#include <cstddef>
#include <cstring>

namespace std
{
    /* Binary order through a projection, so std and ranges algorithms share one implementation */
    template <class _Compare, class _Proj>
    struct _Rt_proj_order
    {
        _Compare &_Comp;
        _Proj &_Projection;

        template <class _Left, class _Right>
        constexpr bool
        operator()(
            _Left &&_First,
            _Right &&_Second) const
        {
            return static_cast<bool>(std::_Rt_invoke(_Comp, std::_Rt_invoke(_Projection, static_cast<_Left &&>(_First)),
                                                     std::_Rt_invoke(_Projection, static_cast<_Right &&>(_Second))));
        }
    };

    template <class _Compare>
    struct _Rt_proj_order<_Compare, identity>
    {
        _Compare &_Comp;

        template <class _Left, class _Right>
        constexpr bool
        operator()(
            _Left &&_First,
            _Right &&_Second) const
        {
            return static_cast<bool>(std::_Rt_invoke(_Comp, static_cast<_Left &&>(_First), static_cast<_Right &&>(_Second)));
        }
    };

    template <class _Compare, class _Proj>
    constexpr auto
    _Rt_make_order(
        _Compare &_Comp,
        _Proj &_Projection) noexcept
    {
        if constexpr (is_same_v<_Proj, identity>)
            return _Rt_proj_order<_Compare, identity>{ _Comp };
        else
            return _Rt_proj_order<_Compare, _Proj>{ _Comp, _Projection };
    }

    template <class _Compare>
    constexpr auto
    _Rt_make_order(
        _Compare &_Comp) noexcept
    {
        return _Rt_proj_order<_Compare, identity>{ _Comp };
    }

    /* Unary predicate through a projection */
    template <class _Pred, class _Proj>
    struct _Rt_proj_test
    {
        _Pred &_Test;
        _Proj &_Projection;

        template <class _Ty>
        constexpr bool
        operator()(
            _Ty &&_Value) const
        {
            return static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, static_cast<_Ty &&>(_Value))));
        }
    };

    template <class _Pred>
    struct _Rt_proj_test<_Pred, identity>
    {
        _Pred &_Test;

        template <class _Ty>
        constexpr bool
        operator()(
            _Ty &&_Value) const
        {
            return static_cast<bool>(std::_Rt_invoke(_Test, static_cast<_Ty &&>(_Value)));
        }
    };

    template <class _Pred, class _Proj>
    constexpr auto
    _Rt_make_test(
        _Pred &_Test,
        _Proj &_Projection) noexcept
    {
        if constexpr (is_same_v<_Proj, identity>)
            return _Rt_proj_test<_Pred, identity>{ _Test };
        else
            return _Rt_proj_test<_Pred, _Proj>{ _Test, _Projection };
    }

    template <class _Pred>
    constexpr auto
    _Rt_make_test(
        _Pred &_Test) noexcept
    {
        return _Rt_proj_test<_Pred, identity>{ _Test };
    }

    /* Iterator strength, accepting C++17 iterators through their category as well */
    template <class _Iter>
    concept _Rt_has_category = requires { typename iterator_traits<_Iter>::iterator_category; };

    template <class _Iter>
    concept _Rt_ra_iter = random_access_iterator<_Iter> ||
                          (_Rt_has_category<_Iter> &&
                           derived_from<typename iterator_traits<_Iter>::iterator_category, random_access_iterator_tag>);

    template <class _Iter>
    concept _Rt_bidi_iter = bidirectional_iterator<_Iter> ||
                            (_Rt_has_category<_Iter> &&
                             derived_from<typename iterator_traits<_Iter>::iterator_category, bidirectional_iterator_tag>);

    template <class _Iter>
    concept _Rt_fwd_iter = forward_iterator<_Iter> ||
                           (_Rt_has_category<_Iter> &&
                            derived_from<typename iterator_traits<_Iter>::iterator_category, forward_iterator_tag>);

    template <class _Iter, class _Sent>
    constexpr iter_difference_t<_Iter>
    _Rt_distance(
        _Iter _First,
        _Sent _Last)
    {
        if constexpr (sized_sentinel_for<_Sent, _Iter> || (_Rt_ra_iter<_Iter> && same_as<_Iter, _Sent>))
        {
            return static_cast<iter_difference_t<_Iter>>(_Last - _First);
        }
        else
        {
            iter_difference_t<_Iter> _Count = 0;
            for (; _First != _Last; ++_First)
                ++_Count;
            return _Count;
        }
    }

    template <class _Iter>
    constexpr _Iter
    _Rt_next_n(
        _Iter _Where,
        iter_difference_t<_Iter> _Count)
    {
        if constexpr (_Rt_ra_iter<_Iter>)
        {
            _Where += _Count;
        }
        else
        {
            if constexpr (_Rt_bidi_iter<_Iter>)
            {
                for (; _Count < 0; ++_Count)
                    --_Where;
            }
            for (; _Count > 0; --_Count)
                ++_Where;
        }
        return _Where;
    }

    /* Iterator to the end of [_First, _Last), which algorithms that work backward or return the end need */
    template <class _Iter, class _Sent>
    constexpr _Iter
    _Rt_last_iterator(
        _Iter _First,
        _Sent _Last)
    {
        if constexpr (same_as<_Iter, _Sent>)
        {
            return _Last;
        }
        else
        {
            return ranges::next(static_cast<_Iter &&>(_First), static_cast<_Sent &&>(_Last));
        }
    }

    /* Counts given as Size convertible to an integral type */
    template <class _Size>
    constexpr long long
    _Rt_count_value(
        const _Size &_Count)
    {
        return static_cast<long long>(_Count);
    }

    /* Bitwise copies between contiguous ranges of one trivially copyable type */
    template <class _In, class _Out, class _Source>
    concept _Rt_bitwise_assignable =
        contiguous_iterator<_In> && contiguous_iterator<_Out> &&
        same_as<remove_cv_t<iter_value_t<_In>>, iter_value_t<_Out>> && is_trivially_copyable_v<iter_value_t<_Out>> &&
        is_trivially_assignable_v<iter_reference_t<_Out>, _Source> &&
        !is_volatile_v<remove_reference_t<iter_reference_t<_In>>> && !is_volatile_v<remove_reference_t<iter_reference_t<_Out>>>;

    template <class _In, class _Out>
    concept _Rt_bitwise_copyable = _Rt_bitwise_assignable<_In, _Out, iter_reference_t<_In>>;

    template <class _In, class _Out>
    concept _Rt_bitwise_movable = _Rt_bitwise_assignable<_In, _Out, iter_rvalue_reference_t<_In>>;

    template <class _In, class _Out>
    _Out
    _Rt_memmove_forward(
        _In _First,
        iter_difference_t<_In> _Count,
        _Out _Dest) noexcept
    {
        if (_Count > 0)
            memmove(std::to_address(_Dest), std::to_address(_First), static_cast<size_t>(_Count) * sizeof(iter_value_t<_Out>));
        return _Dest + static_cast<iter_difference_t<_Out>>(_Count);
    }

    template <class _In, class _Sent, class _Out>
    constexpr ranges::in_out_result<_In, _Out>
    _Rt_copy(
        _In _First,
        _Sent _Last,
        _Out _Dest)
    {
        if constexpr (_Rt_bitwise_copyable<_In, _Out> && sized_sentinel_for<_Sent, _In>)
        {
            if (!is_constant_evaluated())
            {
                const iter_difference_t<_In> _Count = _Last - _First;
                _Dest = std::_Rt_memmove_forward(_First, _Count, _Dest);
                return { _First + _Count, static_cast<_Out &&>(_Dest) };
            }
        }

        for (; _First != _Last; ++_First, (void)++_Dest)
            *_Dest = *_First;
        return { static_cast<_In &&>(_First), static_cast<_Out &&>(_Dest) };
    }

    template <class _In, class _Out>
    constexpr ranges::in_out_result<_In, _Out>
    _Rt_copy_n(
        _In _First,
        iter_difference_t<_In> _Count,
        _Out _Dest)
    {
        if constexpr (_Rt_bitwise_copyable<_In, _Out>)
        {
            if (!is_constant_evaluated())
            {
                if (_Count <= 0)
                    return { static_cast<_In &&>(_First), static_cast<_Out &&>(_Dest) };
                _Dest = std::_Rt_memmove_forward(_First, _Count, _Dest);
                return { _First + _Count, static_cast<_Out &&>(_Dest) };
            }
        }

        for (; _Count > 0; ++_First, (void)++_Dest, --_Count)
            *_Dest = *_First;
        return { static_cast<_In &&>(_First), static_cast<_Out &&>(_Dest) };
    }

    template <class _In, class _Sent, class _Out>
    constexpr ranges::in_out_result<_In, _Out>
    _Rt_move(
        _In _First,
        _Sent _Last,
        _Out _Dest)
    {
        if constexpr (_Rt_bitwise_movable<_In, _Out> && sized_sentinel_for<_Sent, _In>)
        {
            if (!is_constant_evaluated())
            {
                const iter_difference_t<_In> _Count = _Last - _First;
                _Dest = std::_Rt_memmove_forward(_First, _Count, _Dest);
                return { _First + _Count, static_cast<_Out &&>(_Dest) };
            }
        }

        for (; _First != _Last; ++_First, (void)++_Dest)
            *_Dest = ranges::iter_move(_First);
        return { static_cast<_In &&>(_First), static_cast<_Out &&>(_Dest) };
    }

    /* Backward forms take the end of the source and return the start of what was written */
    template <class _In, class _Out>
    constexpr _Out
    _Rt_copy_backward(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        if constexpr (_Rt_bitwise_copyable<_In, _Out>)
        {
            if (!is_constant_evaluated())
            {
                const iter_difference_t<_In> _Count = _Last - _First;
                _Dest -= static_cast<iter_difference_t<_Out>>(_Count);
                std::_Rt_memmove_forward(_First, _Count, _Dest);
                return _Dest;
            }
        }

        while (_First != _Last)
            *--_Dest = *--_Last;
        return _Dest;
    }

    template <class _In, class _Out>
    constexpr _Out
    _Rt_move_backward(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        if constexpr (_Rt_bitwise_movable<_In, _Out>)
        {
            if (!is_constant_evaluated())
            {
                const iter_difference_t<_In> _Count = _Last - _First;
                _Dest -= static_cast<iter_difference_t<_Out>>(_Count);
                std::_Rt_memmove_forward(_First, _Count, _Dest);
                return _Dest;
            }
        }

        while (_First != _Last)
            *--_Dest = ranges::iter_move(--_Last);
        return _Dest;
    }

    template <class _In, class _Out>
    constexpr _Out
    copy(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        return std::_Rt_copy(static_cast<_In &&>(_First), static_cast<_In &&>(_Last), static_cast<_Out &&>(_Dest)).out;
    }

    template <class _In, class _Size, class _Out>
    constexpr _Out
    copy_n(
        _In _First,
        _Size _Count,
        _Out _Dest)
    {
        if constexpr (_Rt_bitwise_copyable<_In, _Out>)
        {
            const auto _Steps = static_cast<iter_difference_t<_In>>(std::_Rt_count_value(_Count));
            return std::_Rt_copy_n(static_cast<_In &&>(_First), _Steps, static_cast<_Out &&>(_Dest)).out;
        }
        else
        {
            /* An input iterator is advanced only between copies, never past the last one */
            long long _Remaining = std::_Rt_count_value(_Count);
            if (_Remaining > 0)
            {
                *_Dest = *_First;
                ++_Dest;
                while (--_Remaining > 0)
                {
                    *_Dest = *++_First;
                    ++_Dest;
                }
            }
            return _Dest;
        }
    }

    template <class _In, class _Out>
    constexpr _Out
    copy_backward(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        return std::_Rt_copy_backward(static_cast<_In &&>(_First), static_cast<_In &&>(_Last), static_cast<_Out &&>(_Dest));
    }

    template <class _In, class _Out>
    constexpr _Out
    move(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        return std::_Rt_move(static_cast<_In &&>(_First), static_cast<_In &&>(_Last), static_cast<_Out &&>(_Dest)).out;
    }

    template <class _In, class _Out>
    constexpr _Out
    move_backward(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        return std::_Rt_move_backward(static_cast<_In &&>(_First), static_cast<_In &&>(_Last), static_cast<_Out &&>(_Dest));
    }

    /* Fill */

    template <class _Iter, class _Ty>
    concept _Rt_bytewise_fillable =
        contiguous_iterator<_Iter> && sizeof(iter_value_t<_Iter>) == 1 &&
        (is_integral_v<iter_value_t<_Iter>> || is_same_v<iter_value_t<_Iter>, byte>) &&
        !is_volatile_v<remove_reference_t<iter_reference_t<_Iter>>> &&
        (is_arithmetic_v<remove_cvref_t<_Ty>> || is_same_v<remove_cvref_t<_Ty>, iter_value_t<_Iter>>) &&
        is_assignable_v<iter_reference_t<_Iter>, const _Ty &>;

    template <class _Iter, class _Ty>
    constexpr _Iter
    _Rt_fill_n(
        _Iter _First,
        iter_difference_t<_Iter> _Count,
        const _Ty &_Value)
    {
        if constexpr (_Rt_bytewise_fillable<_Iter, _Ty>)
        {
            if (!is_constant_evaluated())
            {
                if (_Count <= 0)
                    return _First;
                const iter_value_t<_Iter> _Byte = static_cast<iter_value_t<_Iter>>(_Value);
                memset(std::to_address(_First), static_cast<unsigned char>(_Byte), static_cast<size_t>(_Count));
                return _First + _Count;
            }
        }

        for (; _Count > 0; ++_First, (void)--_Count)
            *_First = _Value;
        return _First;
    }

    template <class _Iter, class _Ty>
    constexpr void
    fill(
        _Iter _First,
        _Iter _Last,
        const _Ty &_Value)
    {
        if constexpr (_Rt_bytewise_fillable<_Iter, _Ty>)
        {
            std::_Rt_fill_n(_First, _Last - _First, _Value);
        }
        else
        {
            for (; _First != _Last; ++_First)
                *_First = _Value;
        }
    }

    template <class _Iter, class _Size, class _Ty>
    constexpr _Iter
    fill_n(
        _Iter _First,
        _Size _Count,
        const _Ty &_Value)
    {
        if constexpr (_Rt_bytewise_fillable<_Iter, _Ty>)
        {
            return std::_Rt_fill_n(_First, static_cast<iter_difference_t<_Iter>>(std::_Rt_count_value(_Count)), _Value);
        }
        else
        {
            for (long long _Remaining = std::_Rt_count_value(_Count); _Remaining > 0; --_Remaining, (void)++_First)
                *_First = _Value;
            return _First;
        }
    }

    /* Swapping */

    template <class _Iter1, class _Iter2>
    constexpr void
    iter_swap(
        _Iter1 _Left,
        _Iter2 _Right)
    {
        swap(*_Left, *_Right);
    }

    template <class _Iter1, class _Iter2>
    constexpr _Iter2
    swap_ranges(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2)
    {
        for (; _First1 != _Last1; ++_First1, (void)++_First2)
            std::iter_swap(_First1, _First2);
        return _First2;
    }

    /* Equality */

    template <class _Pred, class _Ty>
    inline constexpr bool _Rt_is_equal_pred =
        is_same_v<_Pred, equal_to<void>> || is_same_v<_Pred, equal_to<_Ty>> || is_same_v<_Pred, ranges::equal_to>;

    template <class _Ty>
    inline constexpr bool _Rt_bitwise_equality = (is_integral_v<_Ty> || is_pointer_v<_Ty> || is_same_v<_Ty, byte>) &&
                                                 !is_volatile_v<_Ty>;

    /* memcmp stands in for element equality on contiguous integers and pointers */
    template <class _Iter1, class _Iter2, class _Pred, class _Proj1, class _Proj2>
    concept _Rt_memcmp_equal =
        contiguous_iterator<_Iter1> && contiguous_iterator<_Iter2> &&
        same_as<remove_cvref_t<iter_reference_t<_Iter1>>, remove_cvref_t<iter_reference_t<_Iter2>>> &&
        _Rt_bitwise_equality<remove_reference_t<iter_reference_t<_Iter1>>> &&
        _Rt_bitwise_equality<remove_reference_t<iter_reference_t<_Iter2>>> &&
        _Rt_is_equal_pred<_Pred, remove_cvref_t<iter_reference_t<_Iter1>>> && same_as<_Proj1, identity> &&
        same_as<_Proj2, identity>;

    /* Compares _Count elements starting at each iterator */
    template <class _Iter1, class _Iter2, class _Pred, class _Proj1, class _Proj2>
    constexpr bool
    _Rt_equal_n(
        _Iter1 _First1,
        _Iter2 _First2,
        iter_difference_t<_Iter1> _Count,
        _Pred &_Test,
        _Proj1 &_Projection1,
        _Proj2 &_Projection2)
    {
        if constexpr (_Rt_memcmp_equal<_Iter1, _Iter2, _Pred, _Proj1, _Proj2>)
        {
            if (!is_constant_evaluated())
            {
                if (_Count <= 0)
                    return true;
                return memcmp(std::to_address(_First1), std::to_address(_First2),
                              static_cast<size_t>(_Count) * sizeof(iter_value_t<_Iter1>)) == 0;
            }
        }

        for (; _Count > 0; ++_First1, (void)++_First2, --_Count)
        {
            if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection1, *_First1),
                                                   std::_Rt_invoke(_Projection2, *_First2))))
                return false;
        }
        return true;
    }

    template <class _Iter1, class _Sent1, class _Iter2, class _Sent2, class _Pred, class _Proj1, class _Proj2>
    constexpr bool
    _Rt_equal(
        _Iter1 _First1,
        _Sent1 _Last1,
        _Iter2 _First2,
        _Sent2 _Last2,
        _Pred &_Test,
        _Proj1 &_Projection1,
        _Proj2 &_Projection2)
    {
        constexpr bool _Sized1 = sized_sentinel_for<_Sent1, _Iter1> || (_Rt_ra_iter<_Iter1> && same_as<_Iter1, _Sent1>);
        constexpr bool _Sized2 = sized_sentinel_for<_Sent2, _Iter2> || (_Rt_ra_iter<_Iter2> && same_as<_Iter2, _Sent2>);

        if constexpr (_Sized1 && _Sized2)
        {
            const auto _Count = std::_Rt_distance(_First1, _Last1);
            if (_Count != static_cast<iter_difference_t<_Iter1>>(std::_Rt_distance(_First2, _Last2)))
                return false;
            return std::_Rt_equal_n(static_cast<_Iter1 &&>(_First1), static_cast<_Iter2 &&>(_First2), _Count, _Test,
                                    _Projection1, _Projection2);
        }
        else
        {
            for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection1, *_First1),
                                                       std::_Rt_invoke(_Projection2, *_First2))))
                    return false;
            }
            return _First1 == _Last1 && _First2 == _Last2;
        }
    }

    template <class _Iter1, class _Iter2, class _Pred>
    _RTCPP_NODISCARD constexpr bool
    equal(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Pred _Test)
    {
        identity _Projection;

        if constexpr (_Rt_ra_iter<_Iter1>)
        {
            return std::_Rt_equal_n(_First1, _First2, static_cast<iter_difference_t<_Iter1>>(_Last1 - _First1), _Test,
                                    _Projection, _Projection);
        }
        else
        {
            for (; _First1 != _Last1; ++_First1, (void)++_First2)
            {
                if (!static_cast<bool>(_Test(*_First1, *_First2)))
                    return false;
            }
            return true;
        }
    }

    template <class _Iter1, class _Iter2>
    _RTCPP_NODISCARD constexpr bool
    equal(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2)
    {
        return std::equal(_First1, _Last1, _First2, equal_to<>());
    }

    template <class _Iter1, class _Iter2, class _Pred>
    _RTCPP_NODISCARD constexpr bool
    equal(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Pred _Test)
    {
        identity _Projection;
        return std::_Rt_equal(_First1, _Last1, _First2, _Last2, _Test, _Projection, _Projection);
    }

    template <class _Iter1, class _Iter2>
    _RTCPP_NODISCARD constexpr bool
    equal(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2)
    {
        return std::equal(_First1, _Last1, _First2, _Last2, equal_to<>());
    }

    /* Lexicographical comparison */

    template <class _Ty>
    inline constexpr bool _Rt_unsigned_bytes =
        is_same_v<_Ty, unsigned char> || is_same_v<_Ty, char8_t> || is_same_v<_Ty, byte> || is_same_v<_Ty, bool> ||
        (is_same_v<_Ty, char> && static_cast<char>(-1) > 0);

    template <class _Pred, class _Ty>
    inline constexpr bool _Rt_is_less_pred =
        is_same_v<_Pred, less<void>> || is_same_v<_Pred, less<_Ty>> || is_same_v<_Pred, ranges::less>;

    /* memcmp orders unsigned bytes the same way operator< does */
    template <class _Iter1, class _Iter2, class _Compare, class _Proj1, class _Proj2>
    concept _Rt_memcmp_ordered =
        contiguous_iterator<_Iter1> && contiguous_iterator<_Iter2> &&
        same_as<remove_cvref_t<iter_reference_t<_Iter1>>, remove_cvref_t<iter_reference_t<_Iter2>>> &&
        _Rt_unsigned_bytes<remove_cvref_t<iter_reference_t<_Iter1>>> &&
        !is_volatile_v<remove_reference_t<iter_reference_t<_Iter1>>> &&
        !is_volatile_v<remove_reference_t<iter_reference_t<_Iter2>>> && same_as<_Proj1, identity> && same_as<_Proj2, identity> &&
        (_Rt_is_less_pred<_Compare, remove_cvref_t<iter_reference_t<_Iter1>>> || same_as<_Compare, compare_three_way>);

    template <class _Iter1, class _Sent1, class _Iter2, class _Sent2, class _Compare, class _Proj1, class _Proj2>
    constexpr bool
    _Rt_lexicographical_compare(
        _Iter1 _First1,
        _Sent1 _Last1,
        _Iter2 _First2,
        _Sent2 _Last2,
        _Compare &_Comp,
        _Proj1 &_Projection1,
        _Proj2 &_Projection2)
    {
        if constexpr (_Rt_memcmp_ordered<_Iter1, _Iter2, _Compare, _Proj1, _Proj2> && sized_sentinel_for<_Sent1, _Iter1> &&
                      sized_sentinel_for<_Sent2, _Iter2>)
        {
            if (!is_constant_evaluated())
            {
                const size_t _Count1 = static_cast<size_t>(_Last1 - _First1);
                const size_t _Count2 = static_cast<size_t>(_Last2 - _First2);
                const size_t _Common = _Count1 < _Count2 ? _Count1 : _Count2;
                const int _Result = _Common ? memcmp(std::to_address(_First1), std::to_address(_First2), _Common) : 0;
                return _Result < 0 || (_Result == 0 && _Count1 < _Count2);
            }
        }

        for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2)
        {
            if (static_cast<bool>(std::_Rt_invoke(_Comp, std::_Rt_invoke(_Projection1, *_First1),
                                                  std::_Rt_invoke(_Projection2, *_First2))))
                return true;
            if (static_cast<bool>(std::_Rt_invoke(_Comp, std::_Rt_invoke(_Projection2, *_First2),
                                                  std::_Rt_invoke(_Projection1, *_First1))))
                return false;
        }
        return _First1 == _Last1 && _First2 != _Last2;
    }

    template <class _Iter1, class _Iter2, class _Compare>
    _RTCPP_NODISCARD constexpr bool
    lexicographical_compare(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Compare _Comp)
    {
        identity _Projection;
        return std::_Rt_lexicographical_compare(_First1, _Last1, _First2, _Last2, _Comp, _Projection, _Projection);
    }

    template <class _Iter1, class _Iter2>
    _RTCPP_NODISCARD constexpr bool
    lexicographical_compare(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2)
    {
        return std::lexicographical_compare(_First1, _Last1, _First2, _Last2, less<>());
    }

    template <class _Iter1, class _Iter2, class _Compare>
    _RTCPP_NODISCARD constexpr auto
    lexicographical_compare_three_way(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Compare _Comp) -> decltype(_Comp(*_First1, *_First2))
    {
        using _Result = decltype(_Comp(*_First1, *_First2));
        static_assert(is_same_v<_Result, strong_ordering> || is_same_v<_Result, weak_ordering> ||
                          is_same_v<_Result, partial_ordering>,
                      "the comparison must return a comparison category type");

        if constexpr (_Rt_memcmp_ordered<_Iter1, _Iter2, _Compare, identity, identity> && sized_sentinel_for<_Iter1, _Iter1> &&
                      sized_sentinel_for<_Iter2, _Iter2>)
        {
            if (!is_constant_evaluated())
            {
                const size_t _Count1 = static_cast<size_t>(_Last1 - _First1);
                const size_t _Count2 = static_cast<size_t>(_Last2 - _First2);
                const size_t _Common = _Count1 < _Count2 ? _Count1 : _Count2;
                const int _Bytes = _Common ? memcmp(std::to_address(_First1), std::to_address(_First2), _Common) : 0;
                if (_Bytes != 0)
                    return _Bytes < 0 ? strong_ordering::less : strong_ordering::greater;
                return _Count1 <=> _Count2;
            }
        }

        for (; _First1 != _Last1; ++_First1, (void)++_First2)
        {
            if (_First2 == _Last2)
                return strong_ordering::greater;
            if (auto _Order = _Comp(*_First1, *_First2); _Order != 0)
                return _Order;
        }
        return _First2 == _Last2 ? strong_ordering::equal : strong_ordering::less;
    }

    template <class _Iter1, class _Iter2>
    _RTCPP_NODISCARD constexpr auto
    lexicographical_compare_three_way(
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2)
    {
        return std::lexicographical_compare_three_way(_First1, _Last1, _First2, _Last2, compare_three_way());
    }

    /* min, max, minmax and clamp on values */

    template <class _Ty>
    _RTCPP_NODISCARD constexpr const _Ty &
    min(
        const _Ty &_Left,
        const _Ty &_Right)
    {
        return _Right < _Left ? _Right : _Left;
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr const _Ty &
    min(
        const _Ty &_Left,
        const _Ty &_Right,
        _Compare _Comp)
    {
        return _Comp(_Right, _Left) ? _Right : _Left;
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr _Ty
    min(
        initializer_list<_Ty> _List,
        _Compare _Comp)
    {
        _RTCPP_ASSERT(_List.size() != 0, "min of an empty initializer_list");
        const _Ty *_Best = _List.begin();
        for (const _Ty *_Where = _Best + 1; _Where != _List.end(); ++_Where)
        {
            if (_Comp(*_Where, *_Best))
                _Best = _Where;
        }
        return *_Best;
    }

    template <class _Ty>
    _RTCPP_NODISCARD constexpr _Ty
    min(
        initializer_list<_Ty> _List)
    {
        return std::min(_List, less<>());
    }

    template <class _Ty>
    _RTCPP_NODISCARD constexpr const _Ty &
    max(
        const _Ty &_Left,
        const _Ty &_Right)
    {
        return _Left < _Right ? _Right : _Left;
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr const _Ty &
    max(
        const _Ty &_Left,
        const _Ty &_Right,
        _Compare _Comp)
    {
        return _Comp(_Left, _Right) ? _Right : _Left;
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr _Ty
    max(
        initializer_list<_Ty> _List,
        _Compare _Comp)
    {
        _RTCPP_ASSERT(_List.size() != 0, "max of an empty initializer_list");
        const _Ty *_Best = _List.begin();
        for (const _Ty *_Where = _Best + 1; _Where != _List.end(); ++_Where)
        {
            if (_Comp(*_Best, *_Where))
                _Best = _Where;
        }
        return *_Best;
    }

    template <class _Ty>
    _RTCPP_NODISCARD constexpr _Ty
    max(
        initializer_list<_Ty> _List)
    {
        return std::max(_List, less<>());
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr pair<const _Ty &, const _Ty &>
    minmax(
        const _Ty &_Left,
        const _Ty &_Right,
        _Compare _Comp)
    {
        if (_Comp(_Right, _Left))
            return pair<const _Ty &, const _Ty &>(_Right, _Left);
        return pair<const _Ty &, const _Ty &>(_Left, _Right);
    }

    template <class _Ty>
    _RTCPP_NODISCARD constexpr pair<const _Ty &, const _Ty &>
    minmax(
        const _Ty &_Left,
        const _Ty &_Right)
    {
        return std::minmax(_Left, _Right, less<>());
    }

    /* The smallest is the first of equal minimums and the largest the last of equal maximums */
    template <class _Iter, class _Sent, class _Order>
    constexpr ranges::min_max_result<_Iter>
    _Rt_minmax_element(
        _Iter _First,
        _Sent _Last,
        _Order _Less)
    {
        ranges::min_max_result<_Iter> _Result{ _First, _First };

        if (_First == _Last)
            return _Result;
        ++_First;

        /* Pairs of elements cost three comparisons instead of four */
        while (_First != _Last)
        {
            _Iter _Small = _First;
            ++_First;
            if (_First == _Last)
            {
                if (_Less(*_Small, *_Result.min))
                    _Result.min = _Small;
                else if (!_Less(*_Small, *_Result.max))
                    _Result.max = _Small;
                break;
            }

            _Iter _Large = _First;
            ++_First;
            if (_Less(*_Large, *_Small))
            {
                _Iter _Swap = _Small;
                _Small = _Large;
                _Large = _Swap;
            }
            if (_Less(*_Small, *_Result.min))
                _Result.min = _Small;
            if (!_Less(*_Large, *_Result.max))
                _Result.max = _Large;
        }
        return _Result;
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr pair<_Ty, _Ty>
    minmax(
        initializer_list<_Ty> _List,
        _Compare _Comp)
    {
        _RTCPP_ASSERT(_List.size() != 0, "minmax of an empty initializer_list");
        const auto _Result = std::_Rt_minmax_element(_List.begin(), _List.end(), std::_Rt_make_order(_Comp));
        return pair<_Ty, _Ty>(*_Result.min, *_Result.max);
    }

    template <class _Ty>
    _RTCPP_NODISCARD constexpr pair<_Ty, _Ty>
    minmax(
        initializer_list<_Ty> _List)
    {
        return std::minmax(_List, less<>());
    }

    template <class _Ty, class _Compare>
    _RTCPP_NODISCARD constexpr const _Ty &
    clamp(
        const _Ty &_Value,
        const _Ty &_Low,
        const _Ty &_High,
        _Compare _Comp)
    {
        _RTCPP_ASSERT(!_Comp(_High, _Low), "clamp bounds are reversed");
        if (_Comp(_Value, _Low))
            return _Low;
        if (_Comp(_High, _Value))
            return _High;
        return _Value;
    }

    template <class _Ty>
    _RTCPP_NODISCARD constexpr const _Ty &
    clamp(
        const _Ty &_Value,
        const _Ty &_Low,
        const _Ty &_High)
    {
        return std::clamp(_Value, _Low, _High, less<>());
    }
}
