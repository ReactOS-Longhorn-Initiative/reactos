/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     The std::ranges algorithm objects, included at the end of <algorithm>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <algorithm>

namespace std::ranges
{
    template <class _In, class _Fn>
    using for_each_result = in_fun_result<_In, _Fn>;
    template <class _In, class _Fn>
    using for_each_n_result = in_fun_result<_In, _Fn>;
    template <class _In1, class _In2>
    using mismatch_result = in_in_result<_In1, _In2>;
    template <class _In, class _Out>
    using copy_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using copy_n_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using copy_if_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using copy_backward_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using move_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using move_backward_result = in_out_result<_In, _Out>;
    template <class _In1, class _In2>
    using swap_ranges_result = in_in_result<_In1, _In2>;
    template <class _In, class _Out>
    using unary_transform_result = in_out_result<_In, _Out>;
    template <class _In1, class _In2, class _Out>
    using binary_transform_result = in_in_out_result<_In1, _In2, _Out>;
    template <class _In, class _Out>
    using replace_copy_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using replace_copy_if_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using remove_copy_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using remove_copy_if_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using unique_copy_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using reverse_copy_result = in_out_result<_In, _Out>;
    template <class _In, class _Out>
    using rotate_copy_result = in_out_result<_In, _Out>;
    template <class _In, class _Out1, class _Out2>
    using partition_copy_result = in_out_out_result<_In, _Out1, _Out2>;
    template <class _In, class _Out>
    using partial_sort_copy_result = in_out_result<_In, _Out>;
    template <class _In1, class _In2, class _Out>
    using merge_result = in_in_out_result<_In1, _In2, _Out>;
    template <class _In1, class _In2, class _Out>
    using set_union_result = in_in_out_result<_In1, _In2, _Out>;
    template <class _In1, class _In2, class _Out>
    using set_intersection_result = in_in_out_result<_In1, _In2, _Out>;
    template <class _In, class _Out>
    using set_difference_result = in_out_result<_In, _Out>;
    template <class _In1, class _In2, class _Out>
    using set_symmetric_difference_result = in_in_out_result<_In1, _In2, _Out>;
    template <class _Ty>
    using minmax_result = min_max_result<_Ty>;
    template <class _In>
    using minmax_element_result = min_max_result<_In>;
    template <class _In>
    using next_permutation_result = in_found_result<_In>;
    template <class _In>
    using prev_permutation_result = in_found_result<_In>;

    /* Projected element compared with a value through operator== */
    template <class _Ty, class _Proj>
    struct _Rt_projected_equals
    {
        const _Ty &_Value;
        _Proj &_Projection;

        template <class _Elem>
        constexpr bool
        operator()(
            _Elem &&_Element) const
        {
            return static_cast<bool>(std::_Rt_invoke(_Projection, static_cast<_Elem &&>(_Element)) == _Value);
        }
    };

    /* Non-modifying sequence operations */

    struct _Rt_all_of_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    return false;
            }
            return true;
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_all_of_fn all_of{};

    struct _Rt_any_of_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    return true;
            }
            return false;
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_any_of_fn any_of{};

    struct _Rt_none_of_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return !ranges::any_of(static_cast<_Iter &&>(_First), static_cast<_Sent &&>(_Last), static_cast<_Pred &&>(_Test),
                                   static_cast<_Proj &&>(_Projection));
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_none_of_fn none_of{};

    struct _Rt_for_each_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirectly_unary_invocable<projected<_Iter, _Proj>> _Fn>
        constexpr for_each_result<_Iter, _Fn>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Fn _Func,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
                std::_Rt_invoke(_Func, std::_Rt_invoke(_Projection, *_First));
            return { static_cast<_Iter &&>(_First), static_cast<_Fn &&>(_Func) };
        }

        template <input_range _Range, class _Proj = identity,
                  indirectly_unary_invocable<projected<iterator_t<_Range>, _Proj>> _Fn>
        constexpr for_each_result<borrowed_iterator_t<_Range>, _Fn>
        operator()(
            _Range &&_Values,
            _Fn _Func,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Fn &&>(_Func),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_for_each_fn for_each{};

    struct _Rt_for_each_n_fn
    {
        template <input_iterator _Iter, class _Proj = identity, indirectly_unary_invocable<projected<_Iter, _Proj>> _Fn>
        constexpr for_each_n_result<_Iter, _Fn>
        operator()(
            _Iter _First,
            iter_difference_t<_Iter> _Count,
            _Fn _Func,
            _Proj _Projection = {}) const
        {
            for (; _Count > 0; ++_First, (void)--_Count)
                std::_Rt_invoke(_Func, std::_Rt_invoke(_Projection, *_First));
            return { static_cast<_Iter &&>(_First), static_cast<_Fn &&>(_Func) };
        }
    };

    inline constexpr _Rt_for_each_n_fn for_each_n{};

    struct _Rt_find_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity>
            requires indirect_binary_predicate<ranges::equal_to, projected<_Iter, _Proj>, const _Ty *>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Projection, *_First) == _Value))
                    break;
            }
            return _First;
        }

        template <input_range _Range, class _Ty, class _Proj = identity>
            requires indirect_binary_predicate<ranges::equal_to, projected<iterator_t<_Range>, _Proj>, const _Ty *>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value, static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_find_fn find{};

    struct _Rt_find_if_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    break;
            }
            return _First;
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_find_if_fn find_if{};

    struct _Rt_find_if_not_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    break;
            }
            return _First;
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_find_if_not_fn find_if_not{};

    struct _Rt_find_end_fn
    {
        template <forward_iterator _Iter1, sentinel_for<_Iter1> _Sent1, forward_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Pred = ranges::equal_to, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_comparable<_Iter1, _Iter2, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr subrange<_Iter1>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            auto _Found = std::_Rt_find_end(static_cast<_Iter1 &&>(_First1), _Last1, static_cast<_Iter2 &&>(_First2), _Last2,
                                            _Test, _Projection1, _Projection2);
            return { _Found._First, _Found._Last };
        }

        template <forward_range _Range1, forward_range _Range2, class _Pred = ranges::equal_to, class _Proj1 = identity,
                  class _Proj2 = identity>
            requires indirectly_comparable<iterator_t<_Range1>, iterator_t<_Range2>, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr borrowed_subrange_t<_Range1>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_find_end_fn find_end{};

    struct _Rt_find_first_of_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, forward_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Pred = ranges::equal_to, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_comparable<_Iter1, _Iter2, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr _Iter1
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            for (; _First1 != _Last1; ++_First1)
            {
                for (_Iter2 _Scan = _First2; _Scan != _Last2; ++_Scan)
                {
                    if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection1, *_First1),
                                                          std::_Rt_invoke(_Projection2, *_Scan))))
                        return _First1;
                }
            }
            return _First1;
        }

        template <input_range _Range1, forward_range _Range2, class _Pred = ranges::equal_to, class _Proj1 = identity,
                  class _Proj2 = identity>
            requires indirectly_comparable<iterator_t<_Range1>, iterator_t<_Range2>, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range1>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_find_first_of_fn find_first_of{};

    struct _Rt_adjacent_find_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_binary_predicate<projected<_Iter, _Proj>, projected<_Iter, _Proj>> _Pred = ranges::equal_to>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_adjacent_find(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Test, _Projection));
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_binary_predicate<projected<iterator_t<_Range>, _Proj>, projected<iterator_t<_Range>, _Proj>> _Pred =
                      ranges::equal_to>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_adjacent_find_fn adjacent_find{};

    struct _Rt_count_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity>
            requires indirect_binary_predicate<ranges::equal_to, projected<_Iter, _Proj>, const _Ty *>
        _RTCPP_NODISCARD constexpr iter_difference_t<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            iter_difference_t<_Iter> _Count = 0;
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Projection, *_First) == _Value))
                    ++_Count;
            }
            return _Count;
        }

        template <input_range _Range, class _Ty, class _Proj = identity>
            requires indirect_binary_predicate<ranges::equal_to, projected<iterator_t<_Range>, _Proj>, const _Ty *>
        _RTCPP_NODISCARD constexpr range_difference_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value, static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_count_fn count{};

    struct _Rt_count_if_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr iter_difference_t<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            iter_difference_t<_Iter> _Count = 0;
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    ++_Count;
            }
            return _Count;
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr range_difference_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_count_if_fn count_if{};

    struct _Rt_mismatch_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Pred = ranges::equal_to, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_comparable<_Iter1, _Iter2, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr mismatch_result<_Iter1, _Iter2>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection1, *_First1),
                                                       std::_Rt_invoke(_Projection2, *_First2))))
                    break;
            }
            return { static_cast<_Iter1 &&>(_First1), static_cast<_Iter2 &&>(_First2) };
        }

        template <input_range _Range1, input_range _Range2, class _Pred = ranges::equal_to, class _Proj1 = identity,
                  class _Proj2 = identity>
            requires indirectly_comparable<iterator_t<_Range1>, iterator_t<_Range2>, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr mismatch_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_mismatch_fn mismatch{};

    struct _Rt_equal_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Pred = ranges::equal_to, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_comparable<_Iter1, _Iter2, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_equal(static_cast<_Iter1 &&>(_First1), static_cast<_Sent1 &&>(_Last1),
                                  static_cast<_Iter2 &&>(_First2), static_cast<_Sent2 &&>(_Last2), _Test, _Projection1,
                                  _Projection2);
        }

        template <input_range _Range1, input_range _Range2, class _Pred = ranges::equal_to, class _Proj1 = identity,
                  class _Proj2 = identity>
            requires indirectly_comparable<iterator_t<_Range1>, iterator_t<_Range2>, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            if constexpr (sized_range<_Range1> && sized_range<_Range2>)
            {
                if (ranges::distance(_Values1) != static_cast<range_difference_t<_Range1>>(ranges::distance(_Values2)))
                    return false;
            }
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_equal_fn equal{};

    struct _Rt_is_permutation_fn
    {
        template <forward_iterator _Iter1, sentinel_for<_Iter1> _Sent1, forward_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Proj1 = identity, class _Proj2 = identity,
                  indirect_equivalence_relation<projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>> _Pred = ranges::equal_to>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_is_permutation(static_cast<_Iter1 &&>(_First1), _Last1, static_cast<_Iter2 &&>(_First2), _Last2,
                                           _Test, _Projection1, _Projection2);
        }

        template <forward_range _Range1, forward_range _Range2, class _Proj1 = identity, class _Proj2 = identity,
                  indirect_equivalence_relation<projected<iterator_t<_Range1>, _Proj1>, projected<iterator_t<_Range2>, _Proj2>>
                      _Pred = ranges::equal_to>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_is_permutation_fn is_permutation{};

    struct _Rt_search_fn
    {
        template <forward_iterator _Iter1, sentinel_for<_Iter1> _Sent1, forward_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Pred = ranges::equal_to, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_comparable<_Iter1, _Iter2, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr subrange<_Iter1>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            auto _Found = std::_Rt_search(static_cast<_Iter1 &&>(_First1), _Last1, static_cast<_Iter2 &&>(_First2), _Last2,
                                          _Test, _Projection1, _Projection2);
            return { _Found._First, _Found._Last };
        }

        template <forward_range _Range1, forward_range _Range2, class _Pred = ranges::equal_to, class _Proj1 = identity,
                  class _Proj2 = identity>
            requires indirectly_comparable<iterator_t<_Range1>, iterator_t<_Range2>, _Pred, _Proj1, _Proj2>
        _RTCPP_NODISCARD constexpr borrowed_subrange_t<_Range1>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Pred _Test = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_search_fn search{};

    struct _Rt_search_n_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Pred = ranges::equal_to,
                  class _Proj = identity>
            requires indirectly_comparable<_Iter, const _Ty *, _Pred, _Proj>
        _RTCPP_NODISCARD constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            iter_difference_t<_Iter> _Count,
            const _Ty &_Value,
            _Pred _Test = {},
            _Proj _Projection = {}) const
        {
            auto _Found = std::_Rt_search_n(static_cast<_Iter &&>(_First), _Last, _Count, _Value, _Test, _Projection);
            return { _Found._First, _Found._Last };
        }

        template <forward_range _Range, class _Ty, class _Pred = ranges::equal_to, class _Proj = identity>
            requires indirectly_comparable<iterator_t<_Range>, const _Ty *, _Pred, _Proj>
        _RTCPP_NODISCARD constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            range_difference_t<_Range> _Count,
            const _Ty &_Value,
            _Pred _Test = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Count, _Value, static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_search_n_fn search_n{};

    /* Modifying sequence operations */

    struct _Rt_copy_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out>
            requires indirectly_copyable<_Iter, _Out>
        constexpr copy_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest) const
        {
            return std::_Rt_copy(static_cast<_Iter &&>(_First), static_cast<_Sent &&>(_Last), static_cast<_Out &&>(_Dest));
        }

        template <input_range _Range, weakly_incrementable _Out>
            requires indirectly_copyable<iterator_t<_Range>, _Out>
        constexpr copy_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest) const
        {
            return std::_Rt_copy(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest));
        }
    };

    inline constexpr _Rt_copy_fn copy{};

    struct _Rt_copy_n_fn
    {
        template <input_iterator _Iter, weakly_incrementable _Out>
            requires indirectly_copyable<_Iter, _Out>
        constexpr copy_n_result<_Iter, _Out>
        operator()(
            _Iter _First,
            iter_difference_t<_Iter> _Count,
            _Out _Dest) const
        {
            return std::_Rt_copy_n(static_cast<_Iter &&>(_First), _Count, static_cast<_Out &&>(_Dest));
        }
    };

    inline constexpr _Rt_copy_n_fn copy_n{};

    struct _Rt_copy_if_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
            requires indirectly_copyable<_Iter, _Out>
        constexpr copy_if_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                {
                    *_Dest = *_First;
                    ++_Dest;
                }
            }
            return { static_cast<_Iter &&>(_First), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range, weakly_incrementable _Out, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires indirectly_copyable<iterator_t<_Range>, _Out>
        constexpr copy_if_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_copy_if_fn copy_if{};

    struct _Rt_copy_backward_fn
    {
        template <bidirectional_iterator _Iter1, sentinel_for<_Iter1> _Sent1, bidirectional_iterator _Iter2>
            requires indirectly_copyable<_Iter1, _Iter2>
        constexpr copy_backward_result<_Iter1, _Iter2>
        operator()(
            _Iter1 _First,
            _Sent1 _Last,
            _Iter2 _Dest) const
        {
            _Iter1 _End = std::_Rt_last_iterator(_First, static_cast<_Sent1 &&>(_Last));
            _Iter2 _Start = std::_Rt_copy_backward(static_cast<_Iter1 &&>(_First), _End, static_cast<_Iter2 &&>(_Dest));
            return { static_cast<_Iter1 &&>(_End), static_cast<_Iter2 &&>(_Start) };
        }

        template <bidirectional_range _Range, bidirectional_iterator _Iter>
            requires indirectly_copyable<iterator_t<_Range>, _Iter>
        constexpr copy_backward_result<borrowed_iterator_t<_Range>, _Iter>
        operator()(
            _Range &&_Values,
            _Iter _Dest) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Iter &&>(_Dest));
        }
    };

    inline constexpr _Rt_copy_backward_fn copy_backward{};

    struct _Rt_move_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out>
            requires indirectly_movable<_Iter, _Out>
        constexpr move_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest) const
        {
            return std::_Rt_move(static_cast<_Iter &&>(_First), static_cast<_Sent &&>(_Last), static_cast<_Out &&>(_Dest));
        }

        template <input_range _Range, weakly_incrementable _Out>
            requires indirectly_movable<iterator_t<_Range>, _Out>
        constexpr move_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest) const
        {
            return std::_Rt_move(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest));
        }
    };

    inline constexpr _Rt_move_fn move{};

    struct _Rt_move_backward_fn
    {
        template <bidirectional_iterator _Iter1, sentinel_for<_Iter1> _Sent1, bidirectional_iterator _Iter2>
            requires indirectly_movable<_Iter1, _Iter2>
        constexpr move_backward_result<_Iter1, _Iter2>
        operator()(
            _Iter1 _First,
            _Sent1 _Last,
            _Iter2 _Dest) const
        {
            _Iter1 _End = std::_Rt_last_iterator(_First, static_cast<_Sent1 &&>(_Last));
            _Iter2 _Start = std::_Rt_move_backward(static_cast<_Iter1 &&>(_First), _End, static_cast<_Iter2 &&>(_Dest));
            return { static_cast<_Iter1 &&>(_End), static_cast<_Iter2 &&>(_Start) };
        }

        template <bidirectional_range _Range, bidirectional_iterator _Iter>
            requires indirectly_movable<iterator_t<_Range>, _Iter>
        constexpr move_backward_result<borrowed_iterator_t<_Range>, _Iter>
        operator()(
            _Range &&_Values,
            _Iter _Dest) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Iter &&>(_Dest));
        }
    };

    inline constexpr _Rt_move_backward_fn move_backward{};

    struct _Rt_swap_ranges_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2>
            requires indirectly_swappable<_Iter1, _Iter2>
        constexpr swap_ranges_result<_Iter1, _Iter2>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2) const
        {
            for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2)
                ranges::iter_swap(_First1, _First2);
            return { static_cast<_Iter1 &&>(_First1), static_cast<_Iter2 &&>(_First2) };
        }

        template <input_range _Range1, input_range _Range2>
            requires indirectly_swappable<iterator_t<_Range1>, iterator_t<_Range2>>
        constexpr swap_ranges_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2));
        }
    };

    inline constexpr _Rt_swap_ranges_fn swap_ranges{};

    struct _Rt_transform_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out, copy_constructible _Fn,
                  class _Proj = identity>
            requires indirectly_writable<_Out, indirect_result_t<_Fn &, projected<_Iter, _Proj>>>
        constexpr unary_transform_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            _Fn _Func,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First, (void)++_Dest)
                *_Dest = std::_Rt_invoke(_Func, std::_Rt_invoke(_Projection, *_First));
            return { static_cast<_Iter &&>(_First), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range, weakly_incrementable _Out, copy_constructible _Fn, class _Proj = identity>
            requires indirectly_writable<_Out, indirect_result_t<_Fn &, projected<iterator_t<_Range>, _Proj>>>
        constexpr unary_transform_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            _Fn _Func,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest), static_cast<_Fn &&>(_Func),
                           static_cast<_Proj &&>(_Projection));
        }

        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  weakly_incrementable _Out, copy_constructible _Fn, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_writable<_Out, indirect_result_t<_Fn &, projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>>>
        constexpr binary_transform_result<_Iter1, _Iter2, _Out>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Out _Dest,
            _Fn _Func,
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            for (; _First1 != _Last1 && _First2 != _Last2; ++_First1, (void)++_First2, (void)++_Dest)
            {
                *_Dest = std::_Rt_invoke(_Func, std::_Rt_invoke(_Projection1, *_First1),
                                         std::_Rt_invoke(_Projection2, *_First2));
            }
            return { static_cast<_Iter1 &&>(_First1), static_cast<_Iter2 &&>(_First2), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range1, input_range _Range2, weakly_incrementable _Out, copy_constructible _Fn,
                  class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_writable<_Out, indirect_result_t<_Fn &, projected<iterator_t<_Range1>, _Proj1>,
                                                                 projected<iterator_t<_Range2>, _Proj2>>>
        constexpr binary_transform_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>, _Out>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Out _Dest,
            _Fn _Func,
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Out &&>(_Dest), static_cast<_Fn &&>(_Func), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_transform_fn transform{};

    struct _Rt_replace_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty1, class _Ty2, class _Proj = identity>
            requires indirectly_writable<_Iter, const _Ty2 &> &&
                     indirect_binary_predicate<ranges::equal_to, projected<_Iter, _Proj>, const _Ty1 *>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty1 &_Old,
            const _Ty2 &_New,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Projection, *_First) == _Old))
                    *_First = _New;
            }
            return _First;
        }

        template <input_range _Range, class _Ty1, class _Ty2, class _Proj = identity>
            requires indirectly_writable<iterator_t<_Range>, const _Ty2 &> &&
                     indirect_binary_predicate<ranges::equal_to, projected<iterator_t<_Range>, _Proj>, const _Ty1 *>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty1 &_Old,
            const _Ty2 &_New,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Old, _New, static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_replace_fn replace{};

    struct _Rt_replace_if_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
            requires indirectly_writable<_Iter, const _Ty &>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            const _Ty &_New,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    *_First = _New;
            }
            return _First;
        }

        template <input_range _Range, class _Ty, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires indirectly_writable<iterator_t<_Range>, const _Ty &>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            const _Ty &_New,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test), _New,
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_replace_if_fn replace_if{};

    struct _Rt_replace_copy_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty1, class _Ty2, output_iterator<const _Ty2 &> _Out,
                  class _Proj = identity>
            requires indirectly_copyable<_Iter, _Out> &&
                     indirect_binary_predicate<ranges::equal_to, projected<_Iter, _Proj>, const _Ty1 *>
        constexpr replace_copy_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            const _Ty1 &_Old,
            const _Ty2 &_New,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First, (void)++_Dest)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Projection, *_First) == _Old))
                    *_Dest = _New;
                else
                    *_Dest = *_First;
            }
            return { static_cast<_Iter &&>(_First), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range, class _Ty1, class _Ty2, output_iterator<const _Ty2 &> _Out, class _Proj = identity>
            requires indirectly_copyable<iterator_t<_Range>, _Out> &&
                     indirect_binary_predicate<ranges::equal_to, projected<iterator_t<_Range>, _Proj>, const _Ty1 *>
        constexpr replace_copy_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            const _Ty1 &_Old,
            const _Ty2 &_New,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest), _Old, _New,
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_replace_copy_fn replace_copy{};

    struct _Rt_replace_copy_if_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, output_iterator<const _Ty &> _Out,
                  class _Proj = identity, indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
            requires indirectly_copyable<_Iter, _Out>
        constexpr replace_copy_if_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            _Pred _Test,
            const _Ty &_New,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First, (void)++_Dest)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    *_Dest = _New;
                else
                    *_Dest = *_First;
            }
            return { static_cast<_Iter &&>(_First), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range, class _Ty, output_iterator<const _Ty &> _Out, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires indirectly_copyable<iterator_t<_Range>, _Out>
        constexpr replace_copy_if_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            _Pred _Test,
            const _Ty &_New,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest),
                           static_cast<_Pred &&>(_Test), _New, static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_replace_copy_if_fn replace_copy_if{};

    struct _Rt_fill_fn
    {
        template <class _Ty, output_iterator<const _Ty &> _Out, sentinel_for<_Out> _Sent>
        constexpr _Out
        operator()(
            _Out _First,
            _Sent _Last,
            const _Ty &_Value) const
        {
            if constexpr (sized_sentinel_for<_Sent, _Out>)
            {
                return std::_Rt_fill_n(static_cast<_Out &&>(_First), _Last - _First, _Value);
            }
            else
            {
                for (; _First != _Last; ++_First)
                    *_First = _Value;
                return _First;
            }
        }

        template <class _Ty, output_range<const _Ty &> _Range>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value);
        }
    };

    inline constexpr _Rt_fill_fn fill{};

    struct _Rt_fill_n_fn
    {
        template <class _Ty, output_iterator<const _Ty &> _Out>
        constexpr _Out
        operator()(
            _Out _First,
            iter_difference_t<_Out> _Count,
            const _Ty &_Value) const
        {
            return std::_Rt_fill_n(static_cast<_Out &&>(_First), _Count, _Value);
        }
    };

    inline constexpr _Rt_fill_n_fn fill_n{};

    struct _Rt_generate_fn
    {
        template <input_or_output_iterator _Out, sentinel_for<_Out> _Sent, copy_constructible _Fn>
            requires invocable<_Fn &> && indirectly_writable<_Out, invoke_result_t<_Fn &>>
        constexpr _Out
        operator()(
            _Out _First,
            _Sent _Last,
            _Fn _Func) const
        {
            for (; _First != _Last; ++_First)
                *_First = _Func();
            return _First;
        }

        template <class _Range, copy_constructible _Fn>
            requires invocable<_Fn &> && output_range<_Range, invoke_result_t<_Fn &>>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Fn _Func) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Fn &&>(_Func));
        }
    };

    inline constexpr _Rt_generate_fn generate{};

    struct _Rt_generate_n_fn
    {
        template <input_or_output_iterator _Out, copy_constructible _Fn>
            requires invocable<_Fn &> && indirectly_writable<_Out, invoke_result_t<_Fn &>>
        constexpr _Out
        operator()(
            _Out _First,
            iter_difference_t<_Out> _Count,
            _Fn _Func) const
        {
            for (; _Count > 0; ++_First, (void)--_Count)
                *_First = _Func();
            return _First;
        }
    };

    inline constexpr _Rt_generate_n_fn generate_n{};

    struct _Rt_remove_fn
    {
        template <permutable _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity>
            requires indirect_binary_predicate<ranges::equal_to, projected<_Iter, _Proj>, const _Ty *>
        constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            auto _Kept = std::_Rt_remove_if(static_cast<_Iter &&>(_First), _Last, _Rt_projected_equals<_Ty, _Proj>{ _Value, _Projection });
            return { _Kept._First, _Kept._Last };
        }

        template <forward_range _Range, class _Ty, class _Proj = identity>
            requires permutable<iterator_t<_Range>> &&
                     indirect_binary_predicate<ranges::equal_to, projected<iterator_t<_Range>, _Proj>, const _Ty *>
        constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value, static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_remove_fn remove{};

    struct _Rt_remove_if_fn
    {
        template <permutable _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            auto _Kept = std::_Rt_remove_if(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_test(_Test, _Projection));
            return { _Kept._First, _Kept._Last };
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires permutable<iterator_t<_Range>>
        constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_remove_if_fn remove_if{};

    struct _Rt_remove_copy_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out, class _Ty, class _Proj = identity>
            requires indirectly_copyable<_Iter, _Out> &&
                     indirect_binary_predicate<ranges::equal_to, projected<_Iter, _Proj>, const _Ty *>
        constexpr remove_copy_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Projection, *_First) == _Value))
                {
                    *_Dest = *_First;
                    ++_Dest;
                }
            }
            return { static_cast<_Iter &&>(_First), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range, weakly_incrementable _Out, class _Ty, class _Proj = identity>
            requires indirectly_copyable<iterator_t<_Range>, _Out> &&
                     indirect_binary_predicate<ranges::equal_to, projected<iterator_t<_Range>, _Proj>, const _Ty *>
        constexpr remove_copy_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            const _Ty &_Value,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest), _Value,
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_remove_copy_fn remove_copy{};

    struct _Rt_remove_copy_if_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
            requires indirectly_copyable<_Iter, _Out>
        constexpr remove_copy_if_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                {
                    *_Dest = *_First;
                    ++_Dest;
                }
            }
            return { static_cast<_Iter &&>(_First), static_cast<_Out &&>(_Dest) };
        }

        template <input_range _Range, weakly_incrementable _Out, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires indirectly_copyable<iterator_t<_Range>, _Out>
        constexpr remove_copy_if_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest),
                           static_cast<_Pred &&>(_Test), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_remove_copy_if_fn remove_copy_if{};

    struct _Rt_unique_fn
    {
        template <permutable _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_equivalence_relation<projected<_Iter, _Proj>> _Compare = ranges::equal_to>
        constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            auto _Kept = std::_Rt_unique(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Comp, _Projection));
            return { _Kept._First, _Kept._Last };
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_equivalence_relation<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::equal_to>
            requires permutable<iterator_t<_Range>>
        constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_unique_fn unique{};

    struct _Rt_unique_copy_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out, class _Proj = identity,
                  indirect_equivalence_relation<projected<_Iter, _Proj>> _Compare = ranges::equal_to>
            requires indirectly_copyable<_Iter, _Out> &&
                     (forward_iterator<_Iter> || (input_iterator<_Out> && same_as<iter_value_t<_Iter>, iter_value_t<_Out>>) ||
                      indirectly_copyable_storable<_Iter, _Out>)
        constexpr unique_copy_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_unique_copy(static_cast<_Iter &&>(_First), static_cast<_Sent &&>(_Last), static_cast<_Out &&>(_Dest),
                                        std::_Rt_make_order(_Comp, _Projection));
        }

        template <input_range _Range, weakly_incrementable _Out, class _Proj = identity,
                  indirect_equivalence_relation<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::equal_to>
            requires indirectly_copyable<iterator_t<_Range>, _Out> &&
                     (forward_iterator<iterator_t<_Range>> ||
                      (input_iterator<_Out> && same_as<range_value_t<_Range>, iter_value_t<_Out>>) ||
                      indirectly_copyable_storable<iterator_t<_Range>, _Out>)
        constexpr unique_copy_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_unique_copy_fn unique_copy{};

    struct _Rt_reverse_fn
    {
        template <bidirectional_iterator _Iter, sentinel_for<_Iter> _Sent>
            requires permutable<_Iter>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_reverse(static_cast<_Iter &&>(_First), _End);
            return _End;
        }

        template <bidirectional_range _Range>
            requires permutable<iterator_t<_Range>>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values));
        }
    };

    inline constexpr _Rt_reverse_fn reverse{};

    struct _Rt_reverse_copy_fn
    {
        template <bidirectional_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out>
            requires indirectly_copyable<_Iter, _Out>
        constexpr reverse_copy_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            for (_Iter _Scan = _End; _Scan != _First; ++_Dest)
            {
                --_Scan;
                *_Dest = *_Scan;
            }
            return { static_cast<_Iter &&>(_End), static_cast<_Out &&>(_Dest) };
        }

        template <bidirectional_range _Range, weakly_incrementable _Out>
            requires indirectly_copyable<iterator_t<_Range>, _Out>
        constexpr reverse_copy_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            _Out _Dest) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest));
        }
    };

    inline constexpr _Rt_reverse_copy_fn reverse_copy{};

    struct _Rt_rotate_fn
    {
        template <permutable _Iter, sentinel_for<_Iter> _Sent>
        constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Iter _Middle,
            _Sent _Last) const
        {
            _Iter _End = std::_Rt_last_iterator(_Middle, static_cast<_Sent &&>(_Last));
            _Iter _Start = std::_Rt_rotate(static_cast<_Iter &&>(_First), static_cast<_Iter &&>(_Middle), _End);
            return { static_cast<_Iter &&>(_Start), static_cast<_Iter &&>(_End) };
        }

        template <forward_range _Range>
            requires permutable<iterator_t<_Range>>
        constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            iterator_t<_Range> _Middle) const
        {
            return (*this)(ranges::begin(_Values), static_cast<iterator_t<_Range> &&>(_Middle), ranges::end(_Values));
        }
    };

    inline constexpr _Rt_rotate_fn rotate{};

    struct _Rt_rotate_copy_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out>
            requires indirectly_copyable<_Iter, _Out>
        constexpr rotate_copy_result<_Iter, _Out>
        operator()(
            _Iter _First,
            _Iter _Middle,
            _Sent _Last,
            _Out _Dest) const
        {
            auto _Tail = std::_Rt_copy(_Middle, static_cast<_Sent &&>(_Last), static_cast<_Out &&>(_Dest));
            auto _Head = std::_Rt_copy(static_cast<_Iter &&>(_First), static_cast<_Iter &&>(_Middle), static_cast<_Out &&>(_Tail.out));
            return { static_cast<_Iter &&>(_Tail.in), static_cast<_Out &&>(_Head.out) };
        }

        template <forward_range _Range, weakly_incrementable _Out>
            requires indirectly_copyable<iterator_t<_Range>, _Out>
        constexpr rotate_copy_result<borrowed_iterator_t<_Range>, _Out>
        operator()(
            _Range &&_Values,
            iterator_t<_Range> _Middle,
            _Out _Dest) const
        {
            return (*this)(ranges::begin(_Values), static_cast<iterator_t<_Range> &&>(_Middle), ranges::end(_Values),
                           static_cast<_Out &&>(_Dest));
        }
    };

    inline constexpr _Rt_rotate_copy_fn rotate_copy{};

    struct _Rt_sample_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out, class _Gen>
            requires(forward_iterator<_Iter> || random_access_iterator<_Out>) && indirectly_copyable<_Iter, _Out> &&
                    uniform_random_bit_generator<remove_reference_t<_Gen>>
        _Out
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out _Dest,
            iter_difference_t<_Iter> _Count,
            _Gen &&_Generator) const
        {
            return std::_Rt_sample(static_cast<_Iter &&>(_First), static_cast<_Sent &&>(_Last), static_cast<_Out &&>(_Dest),
                                   _Count, _Generator);
        }

        template <input_range _Range, weakly_incrementable _Out, class _Gen>
            requires(forward_range<_Range> || random_access_iterator<_Out>) && indirectly_copyable<iterator_t<_Range>, _Out> &&
                    uniform_random_bit_generator<remove_reference_t<_Gen>>
        _Out
        operator()(
            _Range &&_Values,
            _Out _Dest,
            range_difference_t<_Range> _Count,
            _Gen &&_Generator) const
        {
            return std::_Rt_sample(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out &&>(_Dest), _Count, _Generator);
        }
    };

    inline constexpr _Rt_sample_fn sample{};

    struct _Rt_shuffle_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Gen>
            requires permutable<_Iter> && uniform_random_bit_generator<remove_reference_t<_Gen>>
        _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Gen &&_Generator) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_shuffle(static_cast<_Iter &&>(_First), _End, _Generator);
            return _End;
        }

        template <random_access_range _Range, class _Gen>
            requires permutable<iterator_t<_Range>> && uniform_random_bit_generator<remove_reference_t<_Gen>>
        borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Gen &&_Generator) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Gen &&>(_Generator));
        }
    };

    inline constexpr _Rt_shuffle_fn shuffle{};

    /* Partitions */

    struct _Rt_is_partitioned_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (!static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    break;
            }
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                    return false;
            }
            return true;
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_is_partitioned_fn is_partitioned{};

    struct _Rt_partition_fn
    {
        template <permutable _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            auto _Split = std::_Rt_partition(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_test(_Test, _Projection));
            return { _Split._First, _Split._Last };
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires permutable<iterator_t<_Range>>
        constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_partition_fn partition{};

    struct _Rt_stable_partition_fn
    {
        template <bidirectional_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
            requires permutable<_Iter>
        constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            _Iter _Point = std::_Rt_stable_partition(static_cast<_Iter &&>(_First), _End, std::_Rt_make_test(_Test, _Projection));
            return { static_cast<_Iter &&>(_Point), static_cast<_Iter &&>(_End) };
        }

        template <bidirectional_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires permutable<iterator_t<_Range>>
        constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_stable_partition_fn stable_partition{};

    struct _Rt_partition_copy_fn
    {
        template <input_iterator _Iter, sentinel_for<_Iter> _Sent, weakly_incrementable _Out1, weakly_incrementable _Out2,
                  class _Proj = identity, indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
            requires indirectly_copyable<_Iter, _Out1> && indirectly_copyable<_Iter, _Out2>
        constexpr partition_copy_result<_Iter, _Out1, _Out2>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Out1 _True,
            _Out2 _False,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            for (; _First != _Last; ++_First)
            {
                if (static_cast<bool>(std::_Rt_invoke(_Test, std::_Rt_invoke(_Projection, *_First))))
                {
                    *_True = *_First;
                    ++_True;
                }
                else
                {
                    *_False = *_First;
                    ++_False;
                }
            }
            return { static_cast<_Iter &&>(_First), static_cast<_Out1 &&>(_True), static_cast<_Out2 &&>(_False) };
        }

        template <input_range _Range, weakly_incrementable _Out1, weakly_incrementable _Out2, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
            requires indirectly_copyable<iterator_t<_Range>, _Out1> && indirectly_copyable<iterator_t<_Range>, _Out2>
        constexpr partition_copy_result<borrowed_iterator_t<_Range>, _Out1, _Out2>
        operator()(
            _Range &&_Values,
            _Out1 _True,
            _Out2 _False,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Out1 &&>(_True),
                           static_cast<_Out2 &&>(_False), static_cast<_Pred &&>(_Test), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_partition_copy_fn partition_copy{};

    struct _Rt_partition_point_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_unary_predicate<projected<_Iter, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            return std::_Rt_partition_point(static_cast<_Iter &&>(_First), _Count, std::_Rt_make_test(_Test, _Projection));
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_unary_predicate<projected<iterator_t<_Range>, _Proj>> _Pred>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Pred _Test,
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Pred &&>(_Test),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_partition_point_fn partition_point{};

    /* Sorting */

    struct _Rt_is_sorted_until_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_is_sorted_until(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Comp, _Projection));
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_is_sorted_until_fn is_sorted_until{};

    struct _Rt_is_sorted_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_is_sorted_until(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Comp, _Projection)) == _Last;
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_is_sorted_fn is_sorted{};

    struct _Rt_sort_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_sort(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_sort_fn sort{};

    struct _Rt_stable_sort_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_stable_sort(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_stable_sort_fn stable_sort{};

    struct _Rt_partial_sort_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Iter _Middle,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_Middle, static_cast<_Sent &&>(_Last));
            std::_Rt_partial_sort(static_cast<_Iter &&>(_First), static_cast<_Iter &&>(_Middle), _End,
                                  std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            iterator_t<_Range> _Middle,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), static_cast<iterator_t<_Range> &&>(_Middle), ranges::end(_Values),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_partial_sort_fn partial_sort{};

    struct _Rt_partial_sort_copy_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, random_access_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Compare = ranges::less, class _Proj1 = identity, class _Proj2 = identity>
            requires indirectly_copyable<_Iter1, _Iter2> && sortable<_Iter2, _Compare, _Proj2> &&
                     indirect_strict_weak_order<_Compare, projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>>
        constexpr partial_sort_copy_result<_Iter1, _Iter2>
        operator()(
            _Iter1 _First,
            _Sent1 _Last,
            _Iter2 _Dest_first,
            _Sent2 _Dest_last,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            _Iter2 _Dest_end = std::_Rt_last_iterator(_Dest_first, static_cast<_Sent2 &&>(_Dest_last));
            return std::_Rt_partial_sort_copy(static_cast<_Iter1 &&>(_First), static_cast<_Sent1 &&>(_Last),
                                              static_cast<_Iter2 &&>(_Dest_first), static_cast<_Iter2 &&>(_Dest_end), _Comp,
                                              _Projection1, _Projection2);
        }

        template <input_range _Range1, random_access_range _Range2, class _Compare = ranges::less, class _Proj1 = identity,
                  class _Proj2 = identity>
            requires indirectly_copyable<iterator_t<_Range1>, iterator_t<_Range2>> &&
                     sortable<iterator_t<_Range2>, _Compare, _Proj2> &&
                     indirect_strict_weak_order<_Compare, projected<iterator_t<_Range1>, _Proj1>,
                                                projected<iterator_t<_Range2>, _Proj2>>
        constexpr partial_sort_copy_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>>
        operator()(
            _Range1 &&_Values,
            _Range2 &&_Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), ranges::begin(_Dest), ranges::end(_Dest),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_partial_sort_copy_fn partial_sort_copy{};

    struct _Rt_nth_element_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Iter _Nth,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_Nth, static_cast<_Sent &&>(_Last));
            std::_Rt_nth_element(static_cast<_Iter &&>(_First), static_cast<_Iter &&>(_Nth), _End,
                                 std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            iterator_t<_Range> _Nth,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), static_cast<iterator_t<_Range> &&>(_Nth), ranges::end(_Values),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_nth_element_fn nth_element{};

    /* Binary search */

    struct _Rt_lower_bound_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            return std::_Rt_lower_bound(static_cast<_Iter &&>(_First), _Count, _Value, _Comp, _Projection);
        }

        template <forward_range _Range, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_lower_bound(ranges::begin(_Values), ranges::distance(_Values), _Value, _Comp, _Projection);
        }
    };

    inline constexpr _Rt_lower_bound_fn lower_bound{};

    struct _Rt_upper_bound_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            return std::_Rt_upper_bound(static_cast<_Iter &&>(_First), _Count, _Value, _Comp, _Projection);
        }

        template <forward_range _Range, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_upper_bound(ranges::begin(_Values), ranges::distance(_Values), _Value, _Comp, _Projection);
        }
    };

    inline constexpr _Rt_upper_bound_fn upper_bound{};

    struct _Rt_equal_range_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr subrange<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            auto _Found = std::_Rt_equal_range(static_cast<_Iter &&>(_First), _Count, _Value, _Comp, _Projection);
            return { _Found._First, _Found._Last };
        }

        template <forward_range _Range, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_subrange_t<_Range>
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value, static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_equal_range_fn equal_range{};

    struct _Rt_binary_search_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            _First = std::_Rt_lower_bound(static_cast<_Iter &&>(_First), _Count, _Value, _Comp, _Projection);
            return _First != _Last &&
                   !static_cast<bool>(std::_Rt_invoke(_Comp, _Value, std::_Rt_invoke(_Projection, *_First)));
        }

        template <forward_range _Range, class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<const _Ty *, projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            const _Ty &_Value,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value, static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_binary_search_fn binary_search{};

    /* Merge */

    struct _Rt_merge_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  weakly_incrementable _Out, class _Compare = ranges::less, class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<_Iter1, _Iter2, _Out, _Compare, _Proj1, _Proj2>
        constexpr merge_result<_Iter1, _Iter2, _Out>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_merge(static_cast<_Iter1 &&>(_First1), static_cast<_Sent1 &&>(_Last1),
                                  static_cast<_Iter2 &&>(_First2), static_cast<_Sent2 &&>(_Last2), static_cast<_Out &&>(_Dest),
                                  _Comp, _Projection1, _Projection2);
        }

        template <input_range _Range1, input_range _Range2, weakly_incrementable _Out, class _Compare = ranges::less,
                  class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<iterator_t<_Range1>, iterator_t<_Range2>, _Out, _Compare, _Proj1, _Proj2>
        constexpr merge_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>, _Out>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Out &&>(_Dest), static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_merge_fn merge{};

    struct _Rt_inplace_merge_fn
    {
        template <bidirectional_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Iter _Middle,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_Middle, static_cast<_Sent &&>(_Last));
            std::_Rt_inplace_merge(static_cast<_Iter &&>(_First), static_cast<_Iter &&>(_Middle), _End,
                                   std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <bidirectional_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            iterator_t<_Range> _Middle,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), static_cast<iterator_t<_Range> &&>(_Middle), ranges::end(_Values),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_inplace_merge_fn inplace_merge{};

    /* Set operations */

    struct _Rt_includes_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Proj1 = identity, class _Proj2 = identity,
                  indirect_strict_weak_order<projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_includes(static_cast<_Iter1 &&>(_First1), _Last1, static_cast<_Iter2 &&>(_First2), _Last2, _Comp,
                                     _Projection1, _Projection2);
        }

        template <input_range _Range1, input_range _Range2, class _Proj1 = identity, class _Proj2 = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range1>, _Proj1>, projected<iterator_t<_Range2>, _Proj2>>
                      _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_includes_fn includes{};

    struct _Rt_set_union_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  weakly_incrementable _Out, class _Compare = ranges::less, class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<_Iter1, _Iter2, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_union_result<_Iter1, _Iter2, _Out>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_set_union(static_cast<_Iter1 &&>(_First1), static_cast<_Sent1 &&>(_Last1),
                                      static_cast<_Iter2 &&>(_First2), static_cast<_Sent2 &&>(_Last2),
                                      static_cast<_Out &&>(_Dest), _Comp, _Projection1, _Projection2);
        }

        template <input_range _Range1, input_range _Range2, weakly_incrementable _Out, class _Compare = ranges::less,
                  class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<iterator_t<_Range1>, iterator_t<_Range2>, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_union_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>, _Out>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Out &&>(_Dest), static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_set_union_fn set_union{};

    struct _Rt_set_intersection_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  weakly_incrementable _Out, class _Compare = ranges::less, class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<_Iter1, _Iter2, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_intersection_result<_Iter1, _Iter2, _Out>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            auto _Result = std::_Rt_set_intersection(static_cast<_Iter1 &&>(_First1), _Last1, static_cast<_Iter2 &&>(_First2),
                                                     _Last2, static_cast<_Out &&>(_Dest), _Comp, _Projection1, _Projection2);

            /* Both inputs are reported at their ends even when one ran out first */
            return { std::_Rt_last_iterator(static_cast<_Iter1 &&>(_Result.in1), static_cast<_Sent1 &&>(_Last1)),
                     std::_Rt_last_iterator(static_cast<_Iter2 &&>(_Result.in2), static_cast<_Sent2 &&>(_Last2)),
                     static_cast<_Out &&>(_Result.out) };
        }

        template <input_range _Range1, input_range _Range2, weakly_incrementable _Out, class _Compare = ranges::less,
                  class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<iterator_t<_Range1>, iterator_t<_Range2>, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_intersection_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>, _Out>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Out &&>(_Dest), static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_set_intersection_fn set_intersection{};

    struct _Rt_set_difference_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  weakly_incrementable _Out, class _Compare = ranges::less, class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<_Iter1, _Iter2, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_difference_result<_Iter1, _Out>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_set_difference(static_cast<_Iter1 &&>(_First1), static_cast<_Sent1 &&>(_Last1),
                                           static_cast<_Iter2 &&>(_First2), static_cast<_Sent2 &&>(_Last2),
                                           static_cast<_Out &&>(_Dest), _Comp, _Projection1, _Projection2);
        }

        template <input_range _Range1, input_range _Range2, weakly_incrementable _Out, class _Compare = ranges::less,
                  class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<iterator_t<_Range1>, iterator_t<_Range2>, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_difference_result<borrowed_iterator_t<_Range1>, _Out>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Out &&>(_Dest), static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_set_difference_fn set_difference{};

    struct _Rt_set_symmetric_difference_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  weakly_incrementable _Out, class _Compare = ranges::less, class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<_Iter1, _Iter2, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_symmetric_difference_result<_Iter1, _Iter2, _Out>
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_set_symmetric_difference(static_cast<_Iter1 &&>(_First1), static_cast<_Sent1 &&>(_Last1),
                                                     static_cast<_Iter2 &&>(_First2), static_cast<_Sent2 &&>(_Last2),
                                                     static_cast<_Out &&>(_Dest), _Comp, _Projection1, _Projection2);
        }

        template <input_range _Range1, input_range _Range2, weakly_incrementable _Out, class _Compare = ranges::less,
                  class _Proj1 = identity, class _Proj2 = identity>
            requires mergeable<iterator_t<_Range1>, iterator_t<_Range2>, _Out, _Compare, _Proj1, _Proj2>
        constexpr set_symmetric_difference_result<borrowed_iterator_t<_Range1>, borrowed_iterator_t<_Range2>, _Out>
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Out _Dest,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Out &&>(_Dest), static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_set_symmetric_difference_fn set_symmetric_difference{};

    /* Heap operations */

    struct _Rt_push_heap_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_push_heap(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_push_heap_fn push_heap{};

    struct _Rt_pop_heap_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_pop_heap(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_pop_heap_fn pop_heap{};

    struct _Rt_make_heap_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_make_heap(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_make_heap_fn make_heap{};

    struct _Rt_sort_heap_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            std::_Rt_sort_heap(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return _End;
        }

        template <random_access_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_sort_heap_fn sort_heap{};

    struct _Rt_is_heap_until_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            return std::_Rt_is_heap_until(static_cast<_Iter &&>(_First), _Count, std::_Rt_make_order(_Comp, _Projection));
        }

        template <random_access_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_is_heap_until_fn is_heap_until{};

    struct _Rt_is_heap_fn
    {
        template <random_access_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            const iter_difference_t<_Iter> _Count = ranges::distance(_First, _Last);
            return std::_Rt_is_heap_until(_First, _Count, std::_Rt_make_order(_Comp, _Projection)) == _First + _Count;
        }

        template <random_access_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_is_heap_fn is_heap{};

    /* Minimum and maximum */

    struct _Rt_min_fn
    {
        template <class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr const _Ty &
        operator()(
            const _Ty &_Left,
            const _Ty &_Right,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_make_order(_Comp, _Projection)(_Right, _Left) ? _Right : _Left;
        }

        template <copyable _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Ty
        operator()(
            initializer_list<_Ty> _List,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _RTCPP_ASSERT(_List.size() != 0, "ranges::min of an empty initializer_list");
            return *std::_Rt_min_element(_List.begin(), _List.end(), std::_Rt_make_order(_Comp, _Projection));
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
            requires indirectly_copyable_storable<iterator_t<_Range>, range_value_t<_Range> *>
        _RTCPP_NODISCARD constexpr range_value_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            auto _First = ranges::begin(_Values);
            auto _Last = ranges::end(_Values);
            _RTCPP_ASSERT(_First != _Last, "ranges::min of an empty range");

            if constexpr (forward_range<_Range>)
            {
                return *std::_Rt_min_element(static_cast<decltype(_First) &&>(_First), _Last,
                                             std::_Rt_make_order(_Comp, _Projection));
            }
            else
            {
                const auto _Less = std::_Rt_make_order(_Comp, _Projection);
                range_value_t<_Range> _Best = *_First;
                while (++_First != _Last)
                {
                    if (_Less(*_First, _Best))
                        _Best = *_First;
                }
                return _Best;
            }
        }
    };

    inline constexpr _Rt_min_fn min{};

    struct _Rt_max_fn
    {
        template <class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr const _Ty &
        operator()(
            const _Ty &_Left,
            const _Ty &_Right,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_make_order(_Comp, _Projection)(_Left, _Right) ? _Right : _Left;
        }

        template <copyable _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Ty
        operator()(
            initializer_list<_Ty> _List,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _RTCPP_ASSERT(_List.size() != 0, "ranges::max of an empty initializer_list");
            return *std::_Rt_max_element(_List.begin(), _List.end(), std::_Rt_make_order(_Comp, _Projection));
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
            requires indirectly_copyable_storable<iterator_t<_Range>, range_value_t<_Range> *>
        _RTCPP_NODISCARD constexpr range_value_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            auto _First = ranges::begin(_Values);
            auto _Last = ranges::end(_Values);
            _RTCPP_ASSERT(_First != _Last, "ranges::max of an empty range");

            if constexpr (forward_range<_Range>)
            {
                return *std::_Rt_max_element(static_cast<decltype(_First) &&>(_First), _Last,
                                             std::_Rt_make_order(_Comp, _Projection));
            }
            else
            {
                const auto _Less = std::_Rt_make_order(_Comp, _Projection);
                range_value_t<_Range> _Best = *_First;
                while (++_First != _Last)
                {
                    if (_Less(_Best, *_First))
                        _Best = *_First;
                }
                return _Best;
            }
        }
    };

    inline constexpr _Rt_max_fn max{};

    struct _Rt_minmax_fn
    {
        template <class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr minmax_result<const _Ty &>
        operator()(
            const _Ty &_Left,
            const _Ty &_Right,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            if (std::_Rt_make_order(_Comp, _Projection)(_Right, _Left))
                return { _Right, _Left };
            return { _Left, _Right };
        }

        template <copyable _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr minmax_result<_Ty>
        operator()(
            initializer_list<_Ty> _List,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _RTCPP_ASSERT(_List.size() != 0, "ranges::minmax of an empty initializer_list");
            const auto _Found = std::_Rt_minmax_element(_List.begin(), _List.end(), std::_Rt_make_order(_Comp, _Projection));
            return { *_Found.min, *_Found.max };
        }

        template <input_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
            requires indirectly_copyable_storable<iterator_t<_Range>, range_value_t<_Range> *>
        _RTCPP_NODISCARD constexpr minmax_result<range_value_t<_Range>>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            using _Value = range_value_t<_Range>;
            auto _First = ranges::begin(_Values);
            auto _Last = ranges::end(_Values);
            _RTCPP_ASSERT(_First != _Last, "ranges::minmax of an empty range");

            if constexpr (forward_range<_Range>)
            {
                const auto _Found = std::_Rt_minmax_element(static_cast<decltype(_First) &&>(_First), _Last,
                                                            std::_Rt_make_order(_Comp, _Projection));
                return { *_Found.min, *_Found.max };
            }
            else
            {
                /* Single pass: the pair trick on copies keeps the 3n/2 comparison bound */
                const auto _Less = std::_Rt_make_order(_Comp, _Projection);
                minmax_result<_Value> _Result{ *_First, *_First };
                while (++_First != _Last)
                {
                    _Value _Small = *_First;
                    if (++_First == _Last)
                    {
                        if (_Less(_Small, _Result.min))
                            _Result.min = static_cast<_Value &&>(_Small);
                        else if (!_Less(_Small, _Result.max))
                            _Result.max = static_cast<_Value &&>(_Small);
                        break;
                    }

                    _Value _Large = *_First;
                    if (_Less(_Large, _Small))
                        ranges::swap(_Small, _Large);
                    if (_Less(_Small, _Result.min))
                        _Result.min = static_cast<_Value &&>(_Small);
                    if (!_Less(_Large, _Result.max))
                        _Result.max = static_cast<_Value &&>(_Large);
                }
                return _Result;
            }
        }
    };

    inline constexpr _Rt_minmax_fn minmax{};

    struct _Rt_min_element_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_min_element(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Comp, _Projection));
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_min_element_fn min_element{};

    struct _Rt_max_element_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr _Iter
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_max_element(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Comp, _Projection));
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr borrowed_iterator_t<_Range>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_max_element_fn max_element{};

    struct _Rt_minmax_element_fn
    {
        template <forward_iterator _Iter, sentinel_for<_Iter> _Sent, class _Proj = identity,
                  indirect_strict_weak_order<projected<_Iter, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr minmax_element_result<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return std::_Rt_minmax_element(static_cast<_Iter &&>(_First), _Last, std::_Rt_make_order(_Comp, _Projection));
        }

        template <forward_range _Range, class _Proj = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range>, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr minmax_element_result<borrowed_iterator_t<_Range>>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_minmax_element_fn minmax_element{};

    struct _Rt_clamp_fn
    {
        template <class _Ty, class _Proj = identity,
                  indirect_strict_weak_order<projected<const _Ty *, _Proj>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr const _Ty &
        operator()(
            const _Ty &_Value,
            const _Ty &_Low,
            const _Ty &_High,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _RTCPP_ASSERT(!std::_Rt_make_order(_Comp, _Projection)(_High, _Low), "ranges::clamp bounds are reversed");

            auto &&_Key = std::_Rt_invoke(_Projection, _Value);
            if (static_cast<bool>(std::_Rt_invoke(_Comp, _Key, std::_Rt_invoke(_Projection, _Low))))
                return _Low;
            if (static_cast<bool>(std::_Rt_invoke(_Comp, std::_Rt_invoke(_Projection, _High), _Key)))
                return _High;
            return _Value;
        }
    };

    inline constexpr _Rt_clamp_fn clamp{};

    struct _Rt_lexicographical_compare_fn
    {
        template <input_iterator _Iter1, sentinel_for<_Iter1> _Sent1, input_iterator _Iter2, sentinel_for<_Iter2> _Sent2,
                  class _Proj1 = identity, class _Proj2 = identity,
                  indirect_strict_weak_order<projected<_Iter1, _Proj1>, projected<_Iter2, _Proj2>> _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Iter1 _First1,
            _Sent1 _Last1,
            _Iter2 _First2,
            _Sent2 _Last2,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return std::_Rt_lexicographical_compare(static_cast<_Iter1 &&>(_First1), static_cast<_Sent1 &&>(_Last1),
                                                    static_cast<_Iter2 &&>(_First2), static_cast<_Sent2 &&>(_Last2), _Comp,
                                                    _Projection1, _Projection2);
        }

        template <input_range _Range1, input_range _Range2, class _Proj1 = identity, class _Proj2 = identity,
                  indirect_strict_weak_order<projected<iterator_t<_Range1>, _Proj1>, projected<iterator_t<_Range2>, _Proj2>>
                      _Compare = ranges::less>
        _RTCPP_NODISCARD constexpr bool
        operator()(
            _Range1 &&_Values1,
            _Range2 &&_Values2,
            _Compare _Comp = {},
            _Proj1 _Projection1 = {},
            _Proj2 _Projection2 = {}) const
        {
            return (*this)(ranges::begin(_Values1), ranges::end(_Values1), ranges::begin(_Values2), ranges::end(_Values2),
                           static_cast<_Compare &&>(_Comp), static_cast<_Proj1 &&>(_Projection1),
                           static_cast<_Proj2 &&>(_Projection2));
        }
    };

    inline constexpr _Rt_lexicographical_compare_fn lexicographical_compare{};

    /* Permutations */

    struct _Rt_next_permutation_fn
    {
        template <bidirectional_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr next_permutation_result<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            const bool _Found = std::_Rt_next_permutation(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return { static_cast<_Iter &&>(_End), _Found };
        }

        template <bidirectional_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr next_permutation_result<borrowed_iterator_t<_Range>>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_next_permutation_fn next_permutation{};

    struct _Rt_prev_permutation_fn
    {
        template <bidirectional_iterator _Iter, sentinel_for<_Iter> _Sent, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<_Iter, _Compare, _Proj>
        constexpr prev_permutation_result<_Iter>
        operator()(
            _Iter _First,
            _Sent _Last,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            _Iter _End = std::_Rt_last_iterator(_First, static_cast<_Sent &&>(_Last));
            const bool _Found = std::_Rt_prev_permutation(static_cast<_Iter &&>(_First), _End, std::_Rt_make_order(_Comp, _Projection));
            return { static_cast<_Iter &&>(_End), _Found };
        }

        template <bidirectional_range _Range, class _Compare = ranges::less, class _Proj = identity>
            requires sortable<iterator_t<_Range>, _Compare, _Proj>
        constexpr prev_permutation_result<borrowed_iterator_t<_Range>>
        operator()(
            _Range &&_Values,
            _Compare _Comp = {},
            _Proj _Projection = {}) const
        {
            return (*this)(ranges::begin(_Values), ranges::end(_Values), static_cast<_Compare &&>(_Comp),
                           static_cast<_Proj &&>(_Projection));
        }
    };

    inline constexpr _Rt_prev_permutation_fn prev_permutation{};
}
