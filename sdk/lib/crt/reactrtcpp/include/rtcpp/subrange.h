/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     ranges::view_interface and ranges::subrange, shared by <ranges> and <algorithm>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/iterator_core.h>
#include <rtcpp/pointer_traits.h>
#include <rtcpp/range_access.h>
#include <iterator>
#include <utility>

namespace std::ranges
{
    /* view_interface */

    template <class _Derived>
        requires is_class_v<_Derived> && same_as<_Derived, remove_cv_t<_Derived>>
    class view_interface
    {
    private:
        constexpr _Derived &_Rt_derived() noexcept { return static_cast<_Derived &>(*this); }
        constexpr const _Derived &_Rt_derived() const noexcept { return static_cast<const _Derived &>(*this); }

    public:
        constexpr bool
        empty()
            requires forward_range<_Derived>
        {
            return ranges::begin(_Rt_derived()) == ranges::end(_Rt_derived());
        }

        constexpr bool
        empty() const
            requires forward_range<const _Derived>
        {
            return ranges::begin(_Rt_derived()) == ranges::end(_Rt_derived());
        }

        constexpr explicit
        operator bool()
            requires requires(_Derived &_Self) { ranges::empty(_Self); }
        {
            return !ranges::empty(_Rt_derived());
        }

        constexpr explicit
        operator bool() const
            requires requires(const _Derived &_Self) { ranges::empty(_Self); }
        {
            return !ranges::empty(_Rt_derived());
        }

        constexpr auto
        data()
            requires contiguous_iterator<iterator_t<_Derived>>
        {
            return std::to_address(ranges::begin(_Rt_derived()));
        }

        constexpr auto
        data() const
            requires range<const _Derived> && contiguous_iterator<iterator_t<const _Derived>>
        {
            return std::to_address(ranges::begin(_Rt_derived()));
        }

        constexpr auto
        size()
            requires forward_range<_Derived> && sized_sentinel_for<sentinel_t<_Derived>, iterator_t<_Derived>>
        {
            using _Size = make_unsigned_t<range_difference_t<_Derived>>;
            return static_cast<_Size>(ranges::end(_Rt_derived()) - ranges::begin(_Rt_derived()));
        }

        constexpr auto
        size() const
            requires forward_range<const _Derived> && sized_sentinel_for<sentinel_t<const _Derived>, iterator_t<const _Derived>>
        {
            using _Size = make_unsigned_t<range_difference_t<const _Derived>>;
            return static_cast<_Size>(ranges::end(_Rt_derived()) - ranges::begin(_Rt_derived()));
        }

        constexpr decltype(auto)
        front()
            requires forward_range<_Derived>
        {
            _RTCPP_ASSERT(!empty(), "front of an empty view");
            return *ranges::begin(_Rt_derived());
        }

        constexpr decltype(auto)
        front() const
            requires forward_range<const _Derived>
        {
            _RTCPP_ASSERT(!empty(), "front of an empty view");
            return *ranges::begin(_Rt_derived());
        }

        constexpr decltype(auto)
        back()
            requires bidirectional_range<_Derived> && common_range<_Derived>
        {
            _RTCPP_ASSERT(!empty(), "back of an empty view");
            return *ranges::prev(ranges::end(_Rt_derived()));
        }

        constexpr decltype(auto)
        back() const
            requires bidirectional_range<const _Derived> && common_range<const _Derived>
        {
            _RTCPP_ASSERT(!empty(), "back of an empty view");
            return *ranges::prev(ranges::end(_Rt_derived()));
        }

        template <random_access_range _Range = _Derived>
        constexpr decltype(auto)
        operator[](
            range_difference_t<_Range> _Index)
        {
            return ranges::begin(_Rt_derived())[_Index];
        }

        template <random_access_range _Range = const _Derived>
        constexpr decltype(auto)
        operator[](
            range_difference_t<_Range> _Index) const
        {
            return ranges::begin(_Rt_derived())[_Index];
        }
    };

    /* subrange */

    enum class subrange_kind : bool
    {
        unsized,
        sized
    };

    template <class _From, class _To>
    concept _Rt_nonqualification_pointer_conversion =
        is_pointer_v<_From> && is_pointer_v<_To> &&
        !convertible_to<remove_pointer_t<_From> (*)[], remove_pointer_t<_To> (*)[]>;

    template <class _From, class _To>
    concept _Rt_convertible_to_non_slicing =
        convertible_to<_From, _To> && !_Rt_nonqualification_pointer_conversion<decay_t<_From>, decay_t<_To>>;

    template <class _Ty>
    concept _Rt_pair_like = !is_reference_v<_Ty> && requires(_Ty _Value) {
        typename tuple_size<_Ty>::type;
        requires derived_from<tuple_size<_Ty>, integral_constant<size_t, 2>>;
        typename tuple_element_t<0, remove_const_t<_Ty>>;
        typename tuple_element_t<1, remove_const_t<_Ty>>;
        { get<0>(_Value) } -> convertible_to<const tuple_element_t<0, _Ty> &>;
        { get<1>(_Value) } -> convertible_to<const tuple_element_t<1, _Ty> &>;
    };

    template <class _Ty, class _First, class _Second>
    concept _Rt_pair_like_convertible_from =
        !range<_Ty> && _Rt_pair_like<_Ty> && constructible_from<_Ty, _First, _Second> &&
        _Rt_convertible_to_non_slicing<_First, tuple_element_t<0, _Ty>> && convertible_to<_Second, tuple_element_t<1, _Ty>>;

    template <class _Ty, class _Self>
    concept _Rt_not_same_as = !same_as<remove_cvref_t<_Ty>, remove_cvref_t<_Self>>;

    /* A sized subrange over a sentinel that cannot measure itself keeps the size it was given */
    template <class _Iter, class _Sent, subrange_kind _Kind>
    inline constexpr bool _Rt_subrange_stores_size = _Kind == subrange_kind::sized && !sized_sentinel_for<_Sent, _Iter>;

    template <class _Iter>
    using _Rt_subrange_size_t = make_unsigned_t<iter_difference_t<_Iter>>;

    template <class _Size, bool _Store>
    struct _Rt_subrange_size
    {
        constexpr _Rt_subrange_size() noexcept = default;
        constexpr explicit _Rt_subrange_size(_Size) noexcept {}
    };

    template <class _Size>
    struct _Rt_subrange_size<_Size, true>
    {
        _Size _Value = 0;

        constexpr _Rt_subrange_size() noexcept = default;
        constexpr explicit _Rt_subrange_size(_Size _Count) noexcept : _Value(_Count) {}
    };

    template <input_or_output_iterator _Iter, sentinel_for<_Iter> _Sent = _Iter,
              subrange_kind _Kind = sized_sentinel_for<_Sent, _Iter> ? subrange_kind::sized : subrange_kind::unsized>
        requires(_Kind == subrange_kind::sized || !sized_sentinel_for<_Sent, _Iter>)
    class subrange : public view_interface<subrange<_Iter, _Sent, _Kind>>
    {
    private:
        static constexpr bool _Store = _Rt_subrange_stores_size<_Iter, _Sent, _Kind>;
        using _Size_type = _Rt_subrange_size_t<_Iter>;

        _Iter _Begin = _Iter();
        _Sent _End = _Sent();
        _RTCPP_NO_UNIQUE_ADDRESS _Rt_subrange_size<_Size_type, _Rt_subrange_stores_size<_Iter, _Sent, _Kind>> _Count;

    public:
        subrange()
            requires default_initializable<_Iter>
        = default;

        template <_Rt_convertible_to_non_slicing<_Iter> _First>
            requires(!_Rt_subrange_stores_size<_Iter, _Sent, _Kind>)
        constexpr subrange(
            _First _Where,
            _Sent _Bound)
            : _Begin(static_cast<_First &&>(_Where)), _End(static_cast<_Sent &&>(_Bound))
        {
        }

        template <_Rt_convertible_to_non_slicing<_Iter> _First>
            requires(_Kind == subrange_kind::sized)
        constexpr subrange(
            _First _Where,
            _Sent _Bound,
            _Rt_subrange_size_t<_Iter> _Size)
            : _Begin(static_cast<_First &&>(_Where)), _End(static_cast<_Sent &&>(_Bound)), _Count(_Size)
        {
            if constexpr (sized_sentinel_for<_Sent, _Iter>)
                _RTCPP_ASSERT(static_cast<_Size_type>(_End - _Begin) == _Size, "subrange size does not match its bounds");
        }

        template <_Rt_not_same_as<subrange> _Range>
            requires borrowed_range<_Range> && _Rt_convertible_to_non_slicing<iterator_t<_Range>, _Iter> &&
                     convertible_to<sentinel_t<_Range>, _Sent> &&
                     (!_Rt_subrange_stores_size<_Iter, _Sent, _Kind> || sized_range<_Range>)
        constexpr subrange(
            _Range &&_Source)
            : _Begin(ranges::begin(_Source)), _End(ranges::end(_Source))
        {
            if constexpr (_Store)
                _Count._Value = static_cast<_Size_type>(ranges::size(_Source));
        }

        template <borrowed_range _Range>
            requires _Rt_convertible_to_non_slicing<iterator_t<_Range>, _Iter> && convertible_to<sentinel_t<_Range>, _Sent> &&
                     (_Kind == subrange_kind::sized)
        constexpr subrange(
            _Range &&_Source,
            _Rt_subrange_size_t<_Iter> _Size)
            : subrange(ranges::begin(_Source), ranges::end(_Source), _Size)
        {
        }

        template <_Rt_not_same_as<subrange> _Pair>
            requires _Rt_pair_like_convertible_from<_Pair, const _Iter &, const _Sent &>
        constexpr operator _Pair() const
        {
            return _Pair(_Begin, _End);
        }

        constexpr _Iter
        begin() const
            requires copyable<_Iter>
        {
            return _Begin;
        }

        _RTCPP_NODISCARD constexpr _Iter
        begin()
            requires(!copyable<_Iter>)
        {
            return static_cast<_Iter &&>(_Begin);
        }

        constexpr _Sent end() const { return _End; }

        constexpr bool empty() const { return _Begin == _End; }

        constexpr _Size_type
        size() const
            requires(_Kind == subrange_kind::sized)
        {
            if constexpr (_Store)
                return _Count._Value;
            else
                return static_cast<_Size_type>(_End - _Begin);
        }

        _RTCPP_NODISCARD constexpr subrange
        next(
            iter_difference_t<_Iter> _Steps = 1) const &
            requires forward_iterator<_Iter>
        {
            subrange _Copy = *this;
            _Copy.advance(_Steps);
            return _Copy;
        }

        _RTCPP_NODISCARD constexpr subrange
        next(
            iter_difference_t<_Iter> _Steps = 1) &&
        {
            advance(_Steps);
            return static_cast<subrange &&>(*this);
        }

        _RTCPP_NODISCARD constexpr subrange
        prev(
            iter_difference_t<_Iter> _Steps = 1) const
            requires bidirectional_iterator<_Iter>
        {
            subrange _Copy = *this;
            _Copy.advance(-_Steps);
            return _Copy;
        }

        constexpr subrange &
        advance(
            iter_difference_t<_Iter> _Steps)
        {
            if constexpr (bidirectional_iterator<_Iter>)
            {
                if (_Steps < 0)
                {
                    ranges::advance(_Begin, _Steps);
                    if constexpr (_Store)
                        _Count._Value += static_cast<_Size_type>(-_Steps);
                    return *this;
                }
            }

            const iter_difference_t<_Iter> _Taken = _Steps - ranges::advance(_Begin, _Steps, _End);
            if constexpr (_Store)
                _Count._Value -= static_cast<_Size_type>(_Taken);
            return *this;
        }
    };

    template <input_or_output_iterator _Iter, sentinel_for<_Iter> _Sent>
    subrange(_Iter, _Sent) -> subrange<_Iter, _Sent>;

    template <input_or_output_iterator _Iter, sentinel_for<_Iter> _Sent>
    subrange(_Iter, _Sent, _Rt_subrange_size_t<_Iter>) -> subrange<_Iter, _Sent, subrange_kind::sized>;

    template <borrowed_range _Range>
    subrange(_Range &&) -> subrange<iterator_t<_Range>, sentinel_t<_Range>,
                                    (sized_range<_Range> || sized_sentinel_for<sentinel_t<_Range>, iterator_t<_Range>>)
                                        ? subrange_kind::sized
                                        : subrange_kind::unsized>;

    template <borrowed_range _Range>
    subrange(_Range &&, _Rt_subrange_size_t<iterator_t<_Range>>)
        -> subrange<iterator_t<_Range>, sentinel_t<_Range>, subrange_kind::sized>;

    template <class _Iter, class _Sent, subrange_kind _Kind>
    inline constexpr bool enable_borrowed_range<subrange<_Iter, _Sent, _Kind>> = true;

    template <size_t _Index, class _Iter, class _Sent, subrange_kind _Kind>
        requires((_Index == 0 && copyable<_Iter>) || _Index == 1)
    constexpr auto
    get(
        const subrange<_Iter, _Sent, _Kind> &_Range)
    {
        if constexpr (_Index == 0)
            return _Range.begin();
        else
            return _Range.end();
    }

    template <size_t _Index, class _Iter, class _Sent, subrange_kind _Kind>
        requires(_Index < 2)
    constexpr auto
    get(
        subrange<_Iter, _Sent, _Kind> &&_Range)
    {
        if constexpr (_Index == 0)
            return _Range.begin();
        else
            return _Range.end();
    }

    template <range _Range>
    using borrowed_subrange_t = conditional_t<borrowed_range<_Range>, subrange<iterator_t<_Range>>, dangling>;
}

namespace std
{
    using ranges::get;

    template <class _Iter, class _Sent, ranges::subrange_kind _Kind>
    struct tuple_size<ranges::subrange<_Iter, _Sent, _Kind>> : integral_constant<size_t, 2>
    {
    };

    template <class _Iter, class _Sent, ranges::subrange_kind _Kind>
    struct tuple_element<0, ranges::subrange<_Iter, _Sent, _Kind>>
    {
        using type = _Iter;
    };

    template <class _Iter, class _Sent, ranges::subrange_kind _Kind>
    struct tuple_element<1, ranges::subrange<_Iter, _Sent, _Kind>>
    {
        using type = _Sent;
    };

    template <class _Iter, class _Sent, ranges::subrange_kind _Kind>
    struct tuple_element<0, const ranges::subrange<_Iter, _Sent, _Kind>>
    {
        using type = _Iter;
    };

    template <class _Iter, class _Sent, ranges::subrange_kind _Kind>
    struct tuple_element<1, const ranges::subrange<_Iter, _Sent, _Kind>>
    {
        using type = _Sent;
    };
}
