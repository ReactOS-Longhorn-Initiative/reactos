/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Iterator tags, traits, concepts and iter_move/iter_swap, below <iterator>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <type_traits>
#include <concepts>
#include <utility>
#include <rtcpp/ranges_functional.h>

namespace std
{
    struct input_iterator_tag {};
    struct output_iterator_tag {};
    struct forward_iterator_tag : input_iterator_tag {};
    struct bidirectional_iterator_tag : forward_iterator_tag {};
    struct random_access_iterator_tag : bidirectional_iterator_tag {};
    struct contiguous_iterator_tag : random_access_iterator_tag {};

    template <class _Ty>
    using _Rt_with_reference = _Ty &;

    template <class _Ty>
    concept _Rt_can_reference = requires { typename _Rt_with_reference<_Ty>; };

    template <class _Ty>
    concept _Rt_dereferenceable = requires(_Ty &_Value) {
        { *_Value } -> _Rt_can_reference;
    };

    /* incrementable_traits */

    template <class _Ty>
    struct incrementable_traits {};

    template <class _Ty>
        requires is_object_v<_Ty>
    struct incrementable_traits<_Ty *>
    {
        using difference_type = ptrdiff_t;
    };

    template <class _Ty>
    struct incrementable_traits<const _Ty> : incrementable_traits<_Ty> {};

    template <class _Ty>
        requires requires { typename _Ty::difference_type; }
    struct incrementable_traits<_Ty>
    {
        using difference_type = typename _Ty::difference_type;
    };

    template <class _Ty>
        requires(!requires { typename _Ty::difference_type; } &&
                 requires(const _Ty &_Left, const _Ty &_Right) {
                     { _Left - _Right } -> integral;
                 })
    struct incrementable_traits<_Ty>
    {
        using difference_type = make_signed_t<decltype(declval<_Ty>() - declval<_Ty>())>;
    };

    template <class _Ty>
    struct iterator_traits;

    /* An iterator_traits specialization the user did not write is the primary template */
    template <class _Ty>
    concept _Rt_traits_is_primary = requires { typename iterator_traits<_Ty>::_Rt_primary; };

    template <class _Ty>
    using iter_difference_t = typename conditional_t<_Rt_traits_is_primary<remove_cvref_t<_Ty>>,
                                                     incrementable_traits<remove_cvref_t<_Ty>>,
                                                     iterator_traits<remove_cvref_t<_Ty>>>::difference_type;

    /* indirectly_readable_traits */

    template <class _Ty>
    struct _Rt_cond_value_type {};

    template <class _Ty>
        requires is_object_v<_Ty>
    struct _Rt_cond_value_type<_Ty>
    {
        using value_type = remove_cv_t<_Ty>;
    };

    template <class _Ty>
    concept _Rt_has_member_value_type = requires { typename _Ty::value_type; };

    template <class _Ty>
    concept _Rt_has_member_element_type = requires { typename _Ty::element_type; };

    template <class _Ty>
    struct indirectly_readable_traits {};

    template <class _Ty>
    struct indirectly_readable_traits<_Ty *> : _Rt_cond_value_type<_Ty> {};

    template <class _Ty>
        requires is_array_v<_Ty>
    struct indirectly_readable_traits<_Ty>
    {
        using value_type = remove_cv_t<remove_extent_t<_Ty>>;
    };

    template <class _Ty>
    struct indirectly_readable_traits<const _Ty> : indirectly_readable_traits<_Ty> {};

    template <_Rt_has_member_value_type _Ty>
    struct indirectly_readable_traits<_Ty> : _Rt_cond_value_type<typename _Ty::value_type> {};

    template <_Rt_has_member_element_type _Ty>
    struct indirectly_readable_traits<_Ty> : _Rt_cond_value_type<typename _Ty::element_type> {};

    template <class _Ty>
        requires(_Rt_has_member_value_type<_Ty> && _Rt_has_member_element_type<_Ty>)
    struct indirectly_readable_traits<_Ty> {};

    template <class _Ty>
        requires(_Rt_has_member_value_type<_Ty> && _Rt_has_member_element_type<_Ty> &&
                 same_as<remove_cv_t<typename _Ty::element_type>, remove_cv_t<typename _Ty::value_type>>)
    struct indirectly_readable_traits<_Ty> : _Rt_cond_value_type<typename _Ty::value_type> {};

    template <class _Ty>
    using iter_value_t = typename conditional_t<_Rt_traits_is_primary<remove_cvref_t<_Ty>>,
                                                indirectly_readable_traits<remove_cvref_t<_Ty>>,
                                                iterator_traits<remove_cvref_t<_Ty>>>::value_type;

    template <_Rt_dereferenceable _Ty>
    using iter_reference_t = decltype(*declval<_Ty &>());

    /* ranges::iter_move */

    namespace ranges
    {
        namespace _Rt_iter_move_cpo
        {
            void iter_move();

            template <class _Ty>
            concept _Has_adl = (is_class_v<remove_cvref_t<_Ty>> || is_enum_v<remove_cvref_t<_Ty>>) &&
                               requires(_Ty &&_Value) { iter_move(static_cast<_Ty &&>(_Value)); };

            template <class _Ty>
            concept _Can_deref = requires(_Ty &&_Value) { *static_cast<_Ty &&>(_Value); };

            struct _Fn
            {
                template <class _Ty>
                static consteval bool
                _Nothrow()
                {
                    if constexpr (_Has_adl<_Ty>)
                        return noexcept(iter_move(declval<_Ty>()));
                    else
                        return noexcept(*declval<_Ty>());
                }

                template <class _Ty>
                    requires(_Has_adl<_Ty> || _Can_deref<_Ty>)
                constexpr decltype(auto)
                operator()(
                    _Ty &&_Value) const noexcept(_Nothrow<_Ty>())
                {
                    if constexpr (_Has_adl<_Ty>)
                        return iter_move(static_cast<_Ty &&>(_Value));
                    else if constexpr (is_lvalue_reference_v<decltype(*static_cast<_Ty &&>(_Value))>)
                        return std::move(*static_cast<_Ty &&>(_Value));
                    else
                        return *static_cast<_Ty &&>(_Value);
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_iter_move_cpo::_Fn iter_move;
        }
    }

    template <_Rt_dereferenceable _Ty>
        requires requires(_Ty &_Value) {
            { ranges::iter_move(_Value) } -> _Rt_can_reference;
        }
    using iter_rvalue_reference_t = decltype(ranges::iter_move(declval<_Ty &>()));

    template <class _In>
    concept _Rt_indirectly_readable_impl = requires(const _In _Iterator) {
        typename iter_value_t<_In>;
        typename iter_reference_t<_In>;
        typename iter_rvalue_reference_t<_In>;
        { *_Iterator } -> same_as<iter_reference_t<_In>>;
        { ranges::iter_move(_Iterator) } -> same_as<iter_rvalue_reference_t<_In>>;
    } && common_reference_with<iter_reference_t<_In> &&, iter_value_t<_In> &> &&
        common_reference_with<iter_reference_t<_In> &&, iter_rvalue_reference_t<_In> &&> &&
        common_reference_with<iter_rvalue_reference_t<_In> &&, const iter_value_t<_In> &>;

    template <class _In>
    concept indirectly_readable = _Rt_indirectly_readable_impl<remove_cvref_t<_In>>;

    template <indirectly_readable _Ty>
    using iter_common_reference_t = common_reference_t<iter_reference_t<_Ty>, iter_value_t<_Ty> &>;

    template <class _Out, class _Ty>
    concept indirectly_writable = requires(_Out &&_Iterator, _Ty &&_Value) {
        *_Iterator = static_cast<_Ty &&>(_Value);
        *static_cast<_Out &&>(_Iterator) = static_cast<_Ty &&>(_Value);
        const_cast<const iter_reference_t<_Out> &&>(*_Iterator) = static_cast<_Ty &&>(_Value);
        const_cast<const iter_reference_t<_Out> &&>(*static_cast<_Out &&>(_Iterator)) = static_cast<_Ty &&>(_Value);
    };

    template <class _Ty>
    concept _Rt_signed_integer_like = signed_integral<_Ty>;

    template <class _Ty>
    concept weakly_incrementable = movable<_Ty> && requires(_Ty _Iterator) {
        typename iter_difference_t<_Ty>;
        requires _Rt_signed_integer_like<iter_difference_t<_Ty>>;
        { ++_Iterator } -> same_as<_Ty &>;
        _Iterator++;
    };

    template <class _Ty>
    concept incrementable = regular<_Ty> && weakly_incrementable<_Ty> && requires(_Ty _Iterator) {
        { _Iterator++ } -> same_as<_Ty>;
    };

    template <class _Iter>
    concept input_or_output_iterator = requires(_Iter _Iterator) {
        { *_Iterator } -> _Rt_can_reference;
    } && weakly_incrementable<_Iter>;

    template <class _Sent, class _Iter>
    concept sentinel_for = semiregular<_Sent> && input_or_output_iterator<_Iter> && _Rt_weakly_equality_comparable_with<_Sent, _Iter>;

    template <class _Sent, class _Iter>
    inline constexpr bool disable_sized_sentinel_for = false;

    template <class _Sent, class _Iter>
    concept sized_sentinel_for = sentinel_for<_Sent, _Iter> && !disable_sized_sentinel_for<remove_cv_t<_Sent>, remove_cv_t<_Iter>> &&
                                 requires(const _Iter &_Iterator, const _Sent &_Sentinel) {
                                     { _Sentinel - _Iterator } -> same_as<iter_difference_t<_Iter>>;
                                     { _Iterator - _Sentinel } -> same_as<iter_difference_t<_Iter>>;
                                 };

    /* C++17 style iterator requirements, used to fill in iterator_traits */

    template <class _Iter>
    concept _Rt_cpp17_iterator = requires(_Iter _Iterator) {
        { *_Iterator } -> _Rt_can_reference;
        { ++_Iterator } -> same_as<_Iter &>;
        { *_Iterator++ } -> _Rt_can_reference;
    } && copyable<_Iter>;

    template <class _Iter>
    concept _Rt_cpp17_input_iterator = _Rt_cpp17_iterator<_Iter> && equality_comparable<_Iter> && requires(_Iter _Iterator) {
        typename incrementable_traits<_Iter>::difference_type;
        typename indirectly_readable_traits<_Iter>::value_type;
        typename common_reference_t<iter_reference_t<_Iter> &&, typename indirectly_readable_traits<_Iter>::value_type &>;
        typename common_reference_t<decltype(*_Iterator++) &&, typename indirectly_readable_traits<_Iter>::value_type &>;
        requires signed_integral<typename incrementable_traits<_Iter>::difference_type>;
    };

    template <class _Iter>
    concept _Rt_cpp17_forward_iterator =
        _Rt_cpp17_input_iterator<_Iter> && constructible_from<_Iter> && is_lvalue_reference_v<iter_reference_t<_Iter>> &&
        same_as<remove_cvref_t<iter_reference_t<_Iter>>, typename indirectly_readable_traits<_Iter>::value_type> &&
        requires(_Iter _Iterator) {
            { _Iterator++ } -> convertible_to<const _Iter &>;
            { *_Iterator++ } -> same_as<iter_reference_t<_Iter>>;
        };

    template <class _Iter>
    concept _Rt_cpp17_bidirectional_iterator = _Rt_cpp17_forward_iterator<_Iter> && requires(_Iter _Iterator) {
        { --_Iterator } -> same_as<_Iter &>;
        { _Iterator-- } -> convertible_to<const _Iter &>;
        { *_Iterator-- } -> same_as<iter_reference_t<_Iter>>;
    };

    template <class _Iter>
    concept _Rt_cpp17_random_access_iterator =
        _Rt_cpp17_bidirectional_iterator<_Iter> && totally_ordered<_Iter> &&
        requires(_Iter _Iterator, typename incrementable_traits<_Iter>::difference_type _Offset) {
            { _Iterator += _Offset } -> same_as<_Iter &>;
            { _Iterator -= _Offset } -> same_as<_Iter &>;
            { _Iterator + _Offset } -> same_as<_Iter>;
            { _Offset + _Iterator } -> same_as<_Iter>;
            { _Iterator - _Offset } -> same_as<_Iter>;
            { _Iterator - _Iterator } -> same_as<decltype(_Offset)>;
            { _Iterator[_Offset] } -> convertible_to<iter_reference_t<_Iter>>;
        };


    /* iterator_traits, filled in from member types or from the C++17 requirements */

    template <class _Iter>
    concept _Rt_has_iterator_members = requires {
        typename _Iter::difference_type;
        typename _Iter::value_type;
        typename _Iter::reference;
        typename _Iter::iterator_category;
    };

    template <class _Iter>
    struct _Rt_member_pointer_or_void
    {
        using type = void;
    };

    template <class _Iter>
        requires requires { typename _Iter::pointer; }
    struct _Rt_member_pointer_or_void<_Iter>
    {
        using type = typename _Iter::pointer;
    };

    template <class _Iter>
    struct _Rt_cpp17_pointer
    {
        using type = void;
    };

    template <class _Iter>
        requires(!requires { typename _Iter::pointer; } && requires(_Iter &_Iterator) { _Iterator.operator->(); })
    struct _Rt_cpp17_pointer<_Iter>
    {
        using type = decltype(declval<_Iter &>().operator->());
    };

    template <class _Iter>
        requires requires { typename _Iter::pointer; }
    struct _Rt_cpp17_pointer<_Iter>
    {
        using type = typename _Iter::pointer;
    };

    template <class _Iter>
    struct _Rt_cpp17_reference
    {
        using type = iter_reference_t<_Iter>;
    };

    template <class _Iter>
        requires requires { typename _Iter::reference; }
    struct _Rt_cpp17_reference<_Iter>
    {
        using type = typename _Iter::reference;
    };

    template <class _Iter>
    struct _Rt_cpp17_category
    {
        using type = conditional_t<_Rt_cpp17_random_access_iterator<_Iter>, random_access_iterator_tag,
                     conditional_t<_Rt_cpp17_bidirectional_iterator<_Iter>, bidirectional_iterator_tag,
                     conditional_t<_Rt_cpp17_forward_iterator<_Iter>, forward_iterator_tag, input_iterator_tag>>>;
    };

    template <class _Iter>
        requires requires { typename _Iter::iterator_category; }
    struct _Rt_cpp17_category<_Iter>
    {
        using type = typename _Iter::iterator_category;
    };

    template <class _Iter>
    struct _Rt_output_difference
    {
        using type = void;
    };

    template <class _Iter>
        requires requires { typename incrementable_traits<_Iter>::difference_type; }
    struct _Rt_output_difference<_Iter>
    {
        using type = typename incrementable_traits<_Iter>::difference_type;
    };

    template <class _Iter>
    struct _Rt_iterator_traits_base
    {
    };

    template <class _Iter>
        requires _Rt_has_iterator_members<_Iter>
    struct _Rt_iterator_traits_base<_Iter>
    {
        using iterator_category = typename _Iter::iterator_category;
        using value_type = typename _Iter::value_type;
        using difference_type = typename _Iter::difference_type;
        using pointer = typename _Rt_member_pointer_or_void<_Iter>::type;
        using reference = typename _Iter::reference;
    };

    template <class _Iter>
        requires(!_Rt_has_iterator_members<_Iter> && _Rt_cpp17_input_iterator<_Iter>)
    struct _Rt_iterator_traits_base<_Iter>
    {
        using iterator_category = typename _Rt_cpp17_category<_Iter>::type;
        using value_type = typename indirectly_readable_traits<_Iter>::value_type;
        using difference_type = typename incrementable_traits<_Iter>::difference_type;
        using pointer = typename _Rt_cpp17_pointer<_Iter>::type;
        using reference = typename _Rt_cpp17_reference<_Iter>::type;
    };

    template <class _Iter>
        requires(!_Rt_has_iterator_members<_Iter> && !_Rt_cpp17_input_iterator<_Iter> && _Rt_cpp17_iterator<_Iter>)
    struct _Rt_iterator_traits_base<_Iter>
    {
        using iterator_category = output_iterator_tag;
        using value_type = void;
        using difference_type = typename _Rt_output_difference<_Iter>::type;
        using pointer = void;
        using reference = void;
    };

    /* _Rt_primary marks the primary template, which ITER_CONCEPT and iter_value_t treat differently */
    template <class _Iter>
    struct iterator_traits : _Rt_iterator_traits_base<_Iter>
    {
        using _Rt_primary = iterator_traits;
    };

    template <class _Ty>
        requires is_object_v<_Ty>
    struct iterator_traits<_Ty *>
    {
        using iterator_concept = contiguous_iterator_tag;
        using iterator_category = random_access_iterator_tag;
        using value_type = remove_cv_t<_Ty>;
        using difference_type = ptrdiff_t;
        using pointer = _Ty *;
        using reference = _Ty &;
    };

    /* ITER_CONCEPT from the standard */
    template <class _Iter>
    using _Rt_iter_traits = conditional_t<_Rt_traits_is_primary<_Iter>, _Iter, iterator_traits<_Iter>>;

    template <class _Iter>
    struct _Rt_iter_concept_impl
    {
    };

    template <class _Iter>
        requires requires { typename _Rt_iter_traits<_Iter>::iterator_concept; }
    struct _Rt_iter_concept_impl<_Iter>
    {
        using type = typename _Rt_iter_traits<_Iter>::iterator_concept;
    };

    template <class _Iter>
        requires(!requires { typename _Rt_iter_traits<_Iter>::iterator_concept; } &&
                 requires { typename _Rt_iter_traits<_Iter>::iterator_category; })
    struct _Rt_iter_concept_impl<_Iter>
    {
        using type = typename _Rt_iter_traits<_Iter>::iterator_category;
    };

    template <class _Iter>
        requires(!requires { typename _Rt_iter_traits<_Iter>::iterator_concept; } &&
                 !requires { typename _Rt_iter_traits<_Iter>::iterator_category; } && _Rt_traits_is_primary<_Iter>)
    struct _Rt_iter_concept_impl<_Iter>
    {
        using type = random_access_iterator_tag;
    };

    template <class _Iter>
    using _Rt_iter_concept = typename _Rt_iter_concept_impl<_Iter>::type;

    /* Iterator concepts */

    template <class _Iter>
    concept input_iterator = input_or_output_iterator<_Iter> && indirectly_readable<_Iter> &&
                             requires { typename _Rt_iter_concept<_Iter>; } &&
                             derived_from<_Rt_iter_concept<_Iter>, input_iterator_tag>;

    template <class _Iter, class _Ty>
    concept output_iterator = input_or_output_iterator<_Iter> && indirectly_writable<_Iter, _Ty> &&
                              requires(_Iter _Iterator, _Ty &&_Value) { *_Iterator++ = static_cast<_Ty &&>(_Value); };

    template <class _Iter>
    concept forward_iterator = input_iterator<_Iter> && derived_from<_Rt_iter_concept<_Iter>, forward_iterator_tag> &&
                               incrementable<_Iter> && sentinel_for<_Iter, _Iter>;

    template <class _Iter>
    concept bidirectional_iterator = forward_iterator<_Iter> && derived_from<_Rt_iter_concept<_Iter>, bidirectional_iterator_tag> &&
                                     requires(_Iter _Iterator) {
                                         { --_Iterator } -> same_as<_Iter &>;
                                         { _Iterator-- } -> same_as<_Iter>;
                                     };

    template <class _Iter>
    concept random_access_iterator =
        bidirectional_iterator<_Iter> && derived_from<_Rt_iter_concept<_Iter>, random_access_iterator_tag> &&
        totally_ordered<_Iter> && sized_sentinel_for<_Iter, _Iter> &&
        requires(_Iter _Iterator, const _Iter _Const, const iter_difference_t<_Iter> _Offset) {
            { _Iterator += _Offset } -> same_as<_Iter &>;
            { _Const + _Offset } -> same_as<_Iter>;
            { _Offset + _Const } -> same_as<_Iter>;
            { _Iterator -= _Offset } -> same_as<_Iter &>;
            { _Const - _Offset } -> same_as<_Iter>;
            { _Const[_Offset] } -> same_as<iter_reference_t<_Iter>>;
        };

    template <class _Iter>
    concept contiguous_iterator =
        random_access_iterator<_Iter> && derived_from<_Rt_iter_concept<_Iter>, contiguous_iterator_tag> &&
        is_lvalue_reference_v<iter_reference_t<_Iter>> && same_as<iter_value_t<_Iter>, remove_cvref_t<iter_reference_t<_Iter>>> &&
        requires(const _Iter &_Iterator) {
            { __builtin_addressof(*_Iterator) } -> same_as<add_pointer_t<iter_reference_t<_Iter>>>;
        };

    /* Indirect callable requirements */

    template <class _Callable, class _Iter>
    concept indirectly_unary_invocable =
        indirectly_readable<_Iter> && copy_constructible<_Callable> && invocable<_Callable &, iter_value_t<_Iter> &> &&
        invocable<_Callable &, iter_reference_t<_Iter>> && invocable<_Callable &, iter_common_reference_t<_Iter>> &&
        common_reference_with<invoke_result_t<_Callable &, iter_value_t<_Iter> &>, invoke_result_t<_Callable &, iter_reference_t<_Iter>>>;

    template <class _Callable, class _Iter>
    concept indirectly_regular_unary_invocable =
        indirectly_readable<_Iter> && copy_constructible<_Callable> && regular_invocable<_Callable &, iter_value_t<_Iter> &> &&
        regular_invocable<_Callable &, iter_reference_t<_Iter>> && regular_invocable<_Callable &, iter_common_reference_t<_Iter>> &&
        common_reference_with<invoke_result_t<_Callable &, iter_value_t<_Iter> &>, invoke_result_t<_Callable &, iter_reference_t<_Iter>>>;

    template <class _Callable, class _Iter>
    concept indirect_unary_predicate =
        indirectly_readable<_Iter> && copy_constructible<_Callable> && predicate<_Callable &, iter_value_t<_Iter> &> &&
        predicate<_Callable &, iter_reference_t<_Iter>> && predicate<_Callable &, iter_common_reference_t<_Iter>>;

    template <class _Callable, class _Iter1, class _Iter2>
    concept indirect_binary_predicate =
        indirectly_readable<_Iter1> && indirectly_readable<_Iter2> && copy_constructible<_Callable> &&
        predicate<_Callable &, iter_value_t<_Iter1> &, iter_value_t<_Iter2> &> &&
        predicate<_Callable &, iter_value_t<_Iter1> &, iter_reference_t<_Iter2>> &&
        predicate<_Callable &, iter_reference_t<_Iter1>, iter_value_t<_Iter2> &> &&
        predicate<_Callable &, iter_reference_t<_Iter1>, iter_reference_t<_Iter2>> &&
        predicate<_Callable &, iter_common_reference_t<_Iter1>, iter_common_reference_t<_Iter2>>;

    template <class _Callable, class _Iter1, class _Iter2 = _Iter1>
    concept indirect_equivalence_relation =
        indirectly_readable<_Iter1> && indirectly_readable<_Iter2> && copy_constructible<_Callable> &&
        equivalence_relation<_Callable &, iter_value_t<_Iter1> &, iter_value_t<_Iter2> &> &&
        equivalence_relation<_Callable &, iter_value_t<_Iter1> &, iter_reference_t<_Iter2>> &&
        equivalence_relation<_Callable &, iter_reference_t<_Iter1>, iter_value_t<_Iter2> &> &&
        equivalence_relation<_Callable &, iter_reference_t<_Iter1>, iter_reference_t<_Iter2>> &&
        equivalence_relation<_Callable &, iter_common_reference_t<_Iter1>, iter_common_reference_t<_Iter2>>;

    template <class _Callable, class _Iter1, class _Iter2 = _Iter1>
    concept indirect_strict_weak_order =
        indirectly_readable<_Iter1> && indirectly_readable<_Iter2> && copy_constructible<_Callable> &&
        strict_weak_order<_Callable &, iter_value_t<_Iter1> &, iter_value_t<_Iter2> &> &&
        strict_weak_order<_Callable &, iter_value_t<_Iter1> &, iter_reference_t<_Iter2>> &&
        strict_weak_order<_Callable &, iter_reference_t<_Iter1>, iter_value_t<_Iter2> &> &&
        strict_weak_order<_Callable &, iter_reference_t<_Iter1>, iter_reference_t<_Iter2>> &&
        strict_weak_order<_Callable &, iter_common_reference_t<_Iter1>, iter_common_reference_t<_Iter2>>;

    template <class _Callable, class... _Iters>
        requires(indirectly_readable<_Iters> && ...) && invocable<_Callable, iter_reference_t<_Iters>...>
    using indirect_result_t = invoke_result_t<_Callable, iter_reference_t<_Iters>...>;

    template <indirectly_readable _Iter, indirectly_regular_unary_invocable<_Iter> _Proj>
    struct projected
    {
        using value_type = remove_cvref_t<indirect_result_t<_Proj &, _Iter>>;
        /* Only named in unevaluated operands; the body keeps MSVC from warning C5046 about a missing definition */
        indirect_result_t<_Proj &, _Iter>
        operator*() const
        {
            using _Result = indirect_result_t<_Proj &, _Iter>;
            return static_cast<_Result &&>(*static_cast<remove_reference_t<_Result> *>(nullptr));
        }
    };

    template <weakly_incrementable _Iter, class _Proj>
    struct incrementable_traits<projected<_Iter, _Proj>>
    {
        using difference_type = iter_difference_t<_Iter>;
    };

    /* Common algorithm requirements */

    template <class _In, class _Out>
    concept indirectly_movable = indirectly_readable<_In> && indirectly_writable<_Out, iter_rvalue_reference_t<_In>>;

    template <class _In, class _Out>
    concept indirectly_movable_storable =
        indirectly_movable<_In, _Out> && indirectly_writable<_Out, iter_value_t<_In>> && movable<iter_value_t<_In>> &&
        constructible_from<iter_value_t<_In>, iter_rvalue_reference_t<_In>> &&
        assignable_from<iter_value_t<_In> &, iter_rvalue_reference_t<_In>>;

    template <class _In, class _Out>
    concept indirectly_copyable = indirectly_readable<_In> && indirectly_writable<_Out, iter_reference_t<_In>>;

    template <class _In, class _Out>
    concept indirectly_copyable_storable =
        indirectly_copyable<_In, _Out> && indirectly_writable<_Out, iter_value_t<_In> &> &&
        indirectly_writable<_Out, const iter_value_t<_In> &> && indirectly_writable<_Out, iter_value_t<_In> &&> &&
        indirectly_writable<_Out, const iter_value_t<_In> &&> && copyable<iter_value_t<_In>> &&
        constructible_from<iter_value_t<_In>, iter_reference_t<_In>> && assignable_from<iter_value_t<_In> &, iter_reference_t<_In>>;

    /* ranges::iter_swap */

    namespace ranges
    {
        namespace _Rt_iter_swap_cpo
        {
            template <class _Ty1, class _Ty2>
            void iter_swap(_Ty1, _Ty2) = delete;

            template <class _Ty1, class _Ty2>
            concept _Has_adl = (is_class_v<remove_cvref_t<_Ty1>> || is_enum_v<remove_cvref_t<_Ty1>> ||
                                is_class_v<remove_cvref_t<_Ty2>> || is_enum_v<remove_cvref_t<_Ty2>>) &&
                               requires(_Ty1 &&_Left, _Ty2 &&_Right) {
                                   iter_swap(static_cast<_Ty1 &&>(_Left), static_cast<_Ty2 &&>(_Right));
                               };

            template <class _Ty1, class _Ty2>
            concept _Can_swap_references = indirectly_readable<_Ty1> && indirectly_readable<_Ty2> &&
                                           swappable_with<iter_reference_t<_Ty1>, iter_reference_t<_Ty2>>;

            template <class _Ty1, class _Ty2>
            concept _Can_move_swap = indirectly_movable_storable<_Ty1, _Ty2> && indirectly_movable_storable<_Ty2, _Ty1>;

            struct _Fn
            {
                template <class _Ty1, class _Ty2>
                    requires(_Has_adl<_Ty1, _Ty2> || _Can_swap_references<_Ty1, _Ty2> || _Can_move_swap<_Ty1, _Ty2>)
                constexpr void
                operator()(
                    _Ty1 &&_Left,
                    _Ty2 &&_Right) const
                {
                    if constexpr (_Has_adl<_Ty1, _Ty2>)
                    {
                        iter_swap(static_cast<_Ty1 &&>(_Left), static_cast<_Ty2 &&>(_Right));
                    }
                    else if constexpr (_Can_swap_references<_Ty1, _Ty2>)
                    {
                        ranges::swap(*_Left, *_Right);
                    }
                    else
                    {
                        iter_value_t<_Ty1> _Temp(ranges::iter_move(_Left));
                        *_Left = ranges::iter_move(_Right);
                        *_Right = static_cast<iter_value_t<_Ty1> &&>(_Temp);
                    }
                }
            };
        }

        inline namespace _Rt_cpo
        {
            inline constexpr _Rt_iter_swap_cpo::_Fn iter_swap;
        }
    }

    template <class _Iter1, class _Iter2 = _Iter1>
    concept indirectly_swappable = indirectly_readable<_Iter1> && indirectly_readable<_Iter2> &&
                                   requires(const _Iter1 _Left, const _Iter2 _Right) {
                                       ranges::iter_swap(_Left, _Left);
                                       ranges::iter_swap(_Right, _Right);
                                       ranges::iter_swap(_Left, _Right);
                                       ranges::iter_swap(_Right, _Left);
                                   };

    template <class _Iter1, class _Iter2, class _Relation, class _Proj1 = identity, class _Proj2 = identity>
    concept indirectly_comparable = indirect_binary_predicate<_Relation, projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>>;

    template <class _Iter>
    concept permutable = forward_iterator<_Iter> && indirectly_movable_storable<_Iter, _Iter> && indirectly_swappable<_Iter, _Iter>;

    template <class _Iter1, class _Iter2, class _Out, class _Relation = ranges::less, class _Proj1 = identity,
              class _Proj2 = identity>
    concept mergeable = input_iterator<_Iter1> && input_iterator<_Iter2> && weakly_incrementable<_Out> &&
                        indirectly_copyable<_Iter1, _Out> && indirectly_copyable<_Iter2, _Out> &&
                        indirect_strict_weak_order<_Relation, projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>>;

    template <class _Iter, class _Relation = ranges::less, class _Proj = identity>
    concept sortable = permutable<_Iter> && indirect_strict_weak_order<_Relation, projected<_Iter, _Proj>>;

    /* "Qualifies as an input iterator" from the container requirements: judged by iterator_category alone */
    template <class _Iter>
    concept _Rt_is_input_iterator = requires { typename iterator_traits<_Iter>::iterator_category; } &&
                                    is_convertible_v<typename iterator_traits<_Iter>::iterator_category, input_iterator_tag>;

    template <class _Iter>
    concept _Rt_is_forward_iterator = _Rt_is_input_iterator<_Iter> &&
                                      is_convertible_v<typename iterator_traits<_Iter>::iterator_category, forward_iterator_tag>;
}
