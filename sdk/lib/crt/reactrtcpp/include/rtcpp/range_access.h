/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     ranges::begin, end, size, data and friends, which <iterator> and <ranges> both provide
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/iterator_core.h>
#include <rtcpp/pointer_traits.h>
#include <rtcpp/algorithm_results.h>

namespace std
{
    template <class _Iter>
    class reverse_iterator;

    template <class _Iter>
    constexpr reverse_iterator<_Iter> make_reverse_iterator(_Iter _Base);

    namespace ranges
    {
        template <class _Ty>
        inline constexpr bool enable_borrowed_range = false;

        template <class _Ty>
        inline constexpr bool disable_sized_range = false;

        template <class _Ty>
        constexpr auto
        _Rt_decay_copy(
            _Ty &&_Value) noexcept(is_nothrow_convertible_v<_Ty, decay_t<_Ty>>) -> decay_t<_Ty>
        {
            return static_cast<_Ty &&>(_Value);
        }

        /* Only lvalues and borrowed ranges may hand out iterators that outlive the expression */
        template <class _Ty>
        concept _Rt_maybe_borrowed = is_lvalue_reference_v<_Ty> || enable_borrowed_range<remove_cvref_t<_Ty>>;

        template <class _Ty>
        concept _Rt_class_or_enum = is_class_v<remove_cvref_t<_Ty>> || is_enum_v<remove_cvref_t<_Ty>> || is_union_v<remove_cvref_t<_Ty>>;

        namespace _Rt_begin_cpo
        {
            void begin(auto &) = delete;
            void begin(const auto &) = delete;

            template <class _Ty>
            concept _Has_member = requires(_Ty &_Range) {
                { _Rt_decay_copy(_Range.begin()) } -> input_or_output_iterator;
            };

            template <class _Ty>
            concept _Has_adl = _Rt_class_or_enum<_Ty> && requires(_Ty &_Range) {
                { _Rt_decay_copy(begin(_Range)) } -> input_or_output_iterator;
            };

            struct _Fn
            {
                template <class _Ty>
                    requires _Rt_maybe_borrowed<_Ty> &&
                             (is_array_v<remove_reference_t<_Ty>> || _Has_member<_Ty> || _Has_adl<_Ty>)
                _RTCPP_NODISCARD constexpr auto
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (is_array_v<remove_reference_t<_Ty>>)
                        return _Range + 0;
                    else if constexpr (_Has_member<_Ty>)
                        return _Rt_decay_copy(_Range.begin());
                    else
                        return _Rt_decay_copy(begin(_Range));
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_begin_cpo::_Fn begin;
        }

        template <class _Ty>
        using iterator_t = decltype(ranges::begin(declval<_Ty &>()));

        namespace _Rt_end_cpo
        {
            void end(auto &) = delete;
            void end(const auto &) = delete;

            template <class _Ty>
            concept _Has_member = requires(_Ty &_Range) {
                typename iterator_t<_Ty>;
                { _Rt_decay_copy(_Range.end()) } -> sentinel_for<iterator_t<_Ty>>;
            };

            template <class _Ty>
            concept _Has_adl = _Rt_class_or_enum<_Ty> && requires(_Ty &_Range) {
                typename iterator_t<_Ty>;
                { _Rt_decay_copy(end(_Range)) } -> sentinel_for<iterator_t<_Ty>>;
            };

            struct _Fn
            {
                template <class _Ty>
                    requires _Rt_maybe_borrowed<_Ty> &&
                             (is_bounded_array_v<remove_reference_t<_Ty>> || _Has_member<_Ty> || _Has_adl<_Ty>)
                _RTCPP_NODISCARD constexpr auto
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (is_bounded_array_v<remove_reference_t<_Ty>>)
                        return _Range + extent_v<remove_reference_t<_Ty>>;
                    else if constexpr (_Has_member<_Ty>)
                        return _Rt_decay_copy(_Range.end());
                    else
                        return _Rt_decay_copy(end(_Range));
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_end_cpo::_Fn end;
        }

        /* C++20 cbegin and friends apply the plain objects to a const view of the argument */
        template <class _Ty>
        constexpr auto &&
        _Rt_as_const(
            _Ty &&_Range) noexcept
        {
            if constexpr (is_lvalue_reference_v<_Ty>)
                return static_cast<const remove_reference_t<_Ty> &>(_Range);
            else
                return static_cast<const _Ty &&>(_Range);
        }

        struct _Rt_cbegin_fn
        {
            template <class _Ty>
                requires requires(_Ty &&_Range) { ranges::begin(_Rt_as_const(static_cast<_Ty &&>(_Range))); }
            _RTCPP_NODISCARD constexpr auto
            operator()(
                _Ty &&_Range) const
            {
                return ranges::begin(_Rt_as_const(static_cast<_Ty &&>(_Range)));
            }
        };

        struct _Rt_cend_fn
        {
            template <class _Ty>
                requires requires(_Ty &&_Range) { ranges::end(_Rt_as_const(static_cast<_Ty &&>(_Range))); }
            _RTCPP_NODISCARD constexpr auto
            operator()(
                _Ty &&_Range) const
            {
                return ranges::end(_Rt_as_const(static_cast<_Ty &&>(_Range)));
            }
        };

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_cbegin_fn cbegin;
            inline constexpr _Rt_cend_fn cend;
        }

        namespace _Rt_rbegin_cpo
        {
            void rbegin(auto &) = delete;
            void rbegin(const auto &) = delete;

            template <class _Ty>
            concept _Has_member = requires(_Ty &_Range) {
                { _Rt_decay_copy(_Range.rbegin()) } -> input_or_output_iterator;
            };

            template <class _Ty>
            concept _Has_adl = _Rt_class_or_enum<_Ty> && requires(_Ty &_Range) {
                { _Rt_decay_copy(rbegin(_Range)) } -> input_or_output_iterator;
            };

            template <class _Ty>
            concept _Can_reverse = requires(_Ty &_Range) {
                { ranges::begin(_Range) } -> bidirectional_iterator;
                { ranges::end(_Range) } -> same_as<decltype(ranges::begin(_Range))>;
            };

            struct _Fn
            {
                template <class _Ty>
                    requires _Rt_maybe_borrowed<_Ty> && (_Has_member<_Ty> || _Has_adl<_Ty> || _Can_reverse<_Ty>)
                _RTCPP_NODISCARD constexpr auto
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (_Has_member<_Ty>)
                        return _Rt_decay_copy(_Range.rbegin());
                    else if constexpr (_Has_adl<_Ty>)
                        return _Rt_decay_copy(rbegin(_Range));
                    else
                        return std::make_reverse_iterator(ranges::end(_Range));
                }
            };
        }

        namespace _Rt_rend_cpo
        {
            void rend(auto &) = delete;
            void rend(const auto &) = delete;

            template <class _Ty>
            concept _Has_member = requires(_Ty &_Range) {
                { _Rt_decay_copy(_Range.rend()) } -> sentinel_for<decltype(_Rt_rbegin_cpo::_Fn{}(_Range))>;
            };

            template <class _Ty>
            concept _Has_adl = _Rt_class_or_enum<_Ty> && requires(_Ty &_Range) {
                { _Rt_decay_copy(rend(_Range)) } -> sentinel_for<decltype(_Rt_rbegin_cpo::_Fn{}(_Range))>;
            };

            struct _Fn
            {
                template <class _Ty>
                    requires _Rt_maybe_borrowed<_Ty> && (_Has_member<_Ty> || _Has_adl<_Ty> || _Rt_rbegin_cpo::_Can_reverse<_Ty>)
                _RTCPP_NODISCARD constexpr auto
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (_Has_member<_Ty>)
                        return _Rt_decay_copy(_Range.rend());
                    else if constexpr (_Has_adl<_Ty>)
                        return _Rt_decay_copy(rend(_Range));
                    else
                        return std::make_reverse_iterator(ranges::begin(_Range));
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_rbegin_cpo::_Fn rbegin;
            inline constexpr _Rt_rend_cpo::_Fn rend;
        }

        struct _Rt_crbegin_fn
        {
            template <class _Ty>
                requires requires(_Ty &&_Range) { ranges::rbegin(_Rt_as_const(static_cast<_Ty &&>(_Range))); }
            _RTCPP_NODISCARD constexpr auto
            operator()(
                _Ty &&_Range) const
            {
                return ranges::rbegin(_Rt_as_const(static_cast<_Ty &&>(_Range)));
            }
        };

        struct _Rt_crend_fn
        {
            template <class _Ty>
                requires requires(_Ty &&_Range) { ranges::rend(_Rt_as_const(static_cast<_Ty &&>(_Range))); }
            _RTCPP_NODISCARD constexpr auto
            operator()(
                _Ty &&_Range) const
            {
                return ranges::rend(_Rt_as_const(static_cast<_Ty &&>(_Range)));
            }
        };

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_crbegin_fn crbegin;
            inline constexpr _Rt_crend_fn crend;
        }

        namespace _Rt_size_cpo
        {
            void size(auto &) = delete;
            void size(const auto &) = delete;

            template <class _Ty>
            concept _Integer_like = integral<_Ty> && !same_as<remove_cv_t<_Ty>, bool>;

            template <class _Ty>
            concept _Has_member = !disable_sized_range<remove_cvref_t<_Ty>> && requires(_Ty &_Range) {
                { _Rt_decay_copy(_Range.size()) } -> _Integer_like;
            };

            template <class _Ty>
            concept _Has_adl = !disable_sized_range<remove_cvref_t<_Ty>> && _Rt_class_or_enum<_Ty> && requires(_Ty &_Range) {
                { _Rt_decay_copy(size(_Range)) } -> _Integer_like;
            };

            template <class _Ty>
            concept _Can_subtract = requires(_Ty &_Range) {
                { ranges::begin(_Range) } -> forward_iterator;
                { ranges::end(_Range) } -> sized_sentinel_for<decltype(ranges::begin(_Range))>;
            };

            struct _Fn
            {
                template <class _Ty>
                    requires(is_bounded_array_v<remove_reference_t<_Ty>> || _Has_member<_Ty> || _Has_adl<_Ty> || _Can_subtract<_Ty>)
                _RTCPP_NODISCARD constexpr auto
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (is_bounded_array_v<remove_reference_t<_Ty>>)
                        return _Rt_decay_copy(extent_v<remove_reference_t<_Ty>>);
                    else if constexpr (_Has_member<_Ty>)
                        return _Rt_decay_copy(_Range.size());
                    else if constexpr (_Has_adl<_Ty>)
                        return _Rt_decay_copy(size(_Range));
                    else
                        return static_cast<make_unsigned_t<decltype(ranges::end(_Range) - ranges::begin(_Range))>>(
                            ranges::end(_Range) - ranges::begin(_Range));
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_size_cpo::_Fn size;
        }

        struct _Rt_ssize_fn
        {
            template <class _Ty>
                requires requires(_Ty &&_Range) { ranges::size(_Range); }
            _RTCPP_NODISCARD constexpr auto
            operator()(
                _Ty &&_Range) const
            {
                using _Size = decltype(ranges::size(_Range));
                using _Signed = conditional_t<(sizeof(_Size) > sizeof(ptrdiff_t)), make_signed_t<_Size>, ptrdiff_t>;
                return static_cast<_Signed>(ranges::size(_Range));
            }
        };

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_ssize_fn ssize;
        }

        namespace _Rt_empty_cpo
        {
            template <class _Ty>
            concept _Has_member = requires(_Ty &_Range) { bool(_Range.empty()); };

            template <class _Ty>
            concept _Has_size = requires(_Ty &_Range) { ranges::size(_Range) == 0; };

            template <class _Ty>
            concept _Can_compare = requires(_Ty &_Range) {
                { ranges::begin(_Range) } -> forward_iterator;
                bool(ranges::begin(_Range) == ranges::end(_Range));
            };

            struct _Fn
            {
                template <class _Ty>
                    requires(_Has_member<_Ty> || _Has_size<_Ty> || _Can_compare<_Ty>)
                _RTCPP_NODISCARD constexpr bool
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (_Has_member<_Ty>)
                        return bool(_Range.empty());
                    else if constexpr (_Has_size<_Ty>)
                        return ranges::size(_Range) == 0;
                    else
                        return bool(ranges::begin(_Range) == ranges::end(_Range));
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_empty_cpo::_Fn empty;
        }

        namespace _Rt_data_cpo
        {
            template <class _Ty>
            concept _Object_pointer = is_pointer_v<_Ty> && is_object_v<remove_pointer_t<_Ty>>;

            template <class _Ty>
            concept _Has_member = requires(_Ty &_Range) {
                { _Rt_decay_copy(_Range.data()) } -> _Object_pointer;
            };

            template <class _Ty>
            concept _Has_contiguous_begin = requires(_Ty &_Range) {
                { ranges::begin(_Range) } -> contiguous_iterator;
            };

            struct _Fn
            {
                template <class _Ty>
                    requires _Rt_maybe_borrowed<_Ty> && (_Has_member<_Ty> || _Has_contiguous_begin<_Ty>)
                _RTCPP_NODISCARD constexpr auto
                operator()(
                    _Ty &&_Range) const
                {
                    if constexpr (_Has_member<_Ty>)
                        return _Range.data();
                    else
                        return std::to_address(ranges::begin(_Range));
                }
            };
        }

        struct _Rt_cdata_fn
        {
            template <class _Ty>
                requires requires(_Ty &&_Range) { _Rt_data_cpo::_Fn{}(_Rt_as_const(static_cast<_Ty &&>(_Range))); }
            _RTCPP_NODISCARD constexpr auto
            operator()(
                _Ty &&_Range) const
            {
                return _Rt_data_cpo::_Fn{}(_Rt_as_const(static_cast<_Ty &&>(_Range)));
            }
        };

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_data_cpo::_Fn data;
            inline constexpr _Rt_cdata_fn cdata;
        }

        /* Range concepts the iterator primitives below need */
        template <class _Ty>
        concept range = requires(_Ty &_Range) {
            ranges::begin(_Range);
            ranges::end(_Range);
        };

        template <class _Ty>
        concept borrowed_range = range<_Ty> && (is_lvalue_reference_v<_Ty> || enable_borrowed_range<remove_cvref_t<_Ty>>);

        template <range _Ty>
        using sentinel_t = decltype(ranges::end(declval<_Ty &>()));

        template <range _Ty>
        using range_difference_t = iter_difference_t<iterator_t<_Ty>>;

        template <class _Ty>
        concept sized_range = range<_Ty> && requires(_Ty &_Range) { ranges::size(_Range); };

        template <sized_range _Ty>
        using range_size_t = decltype(ranges::size(declval<_Ty &>()));

        template <range _Ty>
        using range_value_t = iter_value_t<iterator_t<_Ty>>;

        template <range _Ty>
        using range_reference_t = iter_reference_t<iterator_t<_Ty>>;

        template <range _Ty>
        using range_rvalue_reference_t = iter_rvalue_reference_t<iterator_t<_Ty>>;

        template <class _Range, class _Ty>
        concept output_range = range<_Range> && output_iterator<iterator_t<_Range>, _Ty>;

        template <class _Ty>
        concept input_range = range<_Ty> && input_iterator<iterator_t<_Ty>>;

        template <class _Ty>
        concept forward_range = input_range<_Ty> && forward_iterator<iterator_t<_Ty>>;

        template <class _Ty>
        concept bidirectional_range = forward_range<_Ty> && bidirectional_iterator<iterator_t<_Ty>>;

        template <class _Ty>
        concept random_access_range = bidirectional_range<_Ty> && random_access_iterator<iterator_t<_Ty>>;

        template <class _Ty>
        concept contiguous_range = random_access_range<_Ty> && contiguous_iterator<iterator_t<_Ty>> &&
                                   requires(_Ty &_Range) {
                                       { ranges::data(_Range) } -> same_as<add_pointer_t<range_reference_t<_Ty>>>;
                                   };

        template <class _Ty>
        concept common_range = range<_Ty> && same_as<iterator_t<_Ty>, sentinel_t<_Ty>>;

        template <range _Ty>
        using borrowed_iterator_t = conditional_t<borrowed_range<_Ty>, iterator_t<_Ty>, dangling>;

        /* Views: declared here so headers below <ranges> can opt their types in */
        struct view_base
        {
        };

        template <class _Derived>
            requires is_class_v<_Derived> && same_as<_Derived, remove_cv_t<_Derived>>
        class view_interface;

        template <class _Ty>
        void _Rt_view_interface_base(const view_interface<_Ty> *);

        template <class _Ty>
        inline constexpr bool enable_view =
            derived_from<_Ty, view_base> || requires(_Ty *_Pointer) { ranges::_Rt_view_interface_base(_Pointer); };

        template <class _Ty>
        concept view = range<_Ty> && movable<_Ty> && enable_view<_Ty>;
    }
}
