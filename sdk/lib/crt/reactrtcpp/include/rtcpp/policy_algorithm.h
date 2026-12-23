/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     ExecutionPolicy overloads of the <algorithm> functions, included at the end of <algorithm>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/execution_policy.h>
#include <algorithm>

/*
 * Every policy runs the sequential algorithm on the calling thread. The overloads are noexcept, so an
 * exception leaving an element access or a user callable ends in terminate as the policies require.
 */
namespace std
{
    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    adjacent_find(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::adjacent_find(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    adjacent_find(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::adjacent_find(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    bool
    all_of(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::all_of(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    bool
    any_of(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::any_of(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    bool
    none_of(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::none_of(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest) noexcept
    {
        return std::copy(_First1, _Last1, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    copy_if(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        _Pred _Test) noexcept
    {
        return std::copy_if(_First1, _Last1, _Dest, _Test);
    }

    template <class _Policy, class _Iter1, class _Size, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    copy_n(
        _Policy &&,
        _Iter1 _First,
        _Size _Count,
        _Iter2 _Dest) noexcept
    {
        return std::copy_n(_First, _Count, _Dest);
    }

    template <class _Policy, class _Iter, class _Ty>
        requires _Rt_execution_policy<_Policy>
    typename iterator_traits<_Iter>::difference_type
    count(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        const _Ty & _Value) noexcept
    {
        return std::count(_First, _Last, _Value);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    typename iterator_traits<_Iter>::difference_type
    count_if(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::count_if(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    bool
    equal(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2) noexcept
    {
        return std::equal(_First1, _Last1, _First2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    bool
    equal(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Pred _Test) noexcept
    {
        return std::equal(_First1, _Last1, _First2, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    bool
    equal(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::equal(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    bool
    equal(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Pred _Test) noexcept
    {
        return std::equal(_First1, _Last1, _First2, _Last2, _Test);
    }

    template <class _Policy, class _Iter, class _Ty>
        requires _Rt_execution_policy<_Policy>
    void
    fill(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        const _Ty & _Value) noexcept
    {
        std::fill(_First, _Last, _Value);
    }

    template <class _Policy, class _Iter, class _Size, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter
    fill_n(
        _Policy &&,
        _Iter _First,
        _Size _Count,
        const _Ty & _Value) noexcept
    {
        return std::fill_n(_First, _Count, _Value);
    }

    template <class _Policy, class _Iter, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter
    find(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        const _Ty & _Value) noexcept
    {
        return std::find(_First, _Last, _Value);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    find_if(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::find_if(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    find_if_not(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::find_if_not(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter1
    find_end(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::find_end(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter1
    find_end(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Pred _Test) noexcept
    {
        return std::find_end(_First1, _Last1, _First2, _Last2, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter1
    find_first_of(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::find_first_of(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter1
    find_first_of(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Pred _Test) noexcept
    {
        return std::find_first_of(_First1, _Last1, _First2, _Last2, _Test);
    }

    template <class _Policy, class _Iter, class _Fn>
        requires _Rt_execution_policy<_Policy>
    void
    for_each(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Fn _Func) noexcept
    {
        std::for_each(_First, _Last, _Func);
    }

    template <class _Policy, class _Iter, class _Size, class _Fn>
        requires _Rt_execution_policy<_Policy>
    _Iter
    for_each_n(
        _Policy &&,
        _Iter _First,
        _Size _Count,
        _Fn _Func) noexcept
    {
        return std::for_each_n(_First, _Count, _Func);
    }

    template <class _Policy, class _Iter, class _Gen>
        requires _Rt_execution_policy<_Policy>
    void
    generate(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Gen _Func) noexcept
    {
        std::generate(_First, _Last, _Func);
    }

    template <class _Policy, class _Iter, class _Size, class _Gen>
        requires _Rt_execution_policy<_Policy>
    _Iter
    generate_n(
        _Policy &&,
        _Iter _First,
        _Size _Count,
        _Gen _Func) noexcept
    {
        return std::generate_n(_First, _Count, _Func);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    bool
    includes(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::includes(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Compare>
        requires _Rt_execution_policy<_Policy>
    bool
    includes(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Compare _Comp) noexcept
    {
        return std::includes(_First1, _Last1, _First2, _Last2, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    void
    inplace_merge(
        _Policy &&,
        _Iter _First,
        _Iter _Middle,
        _Iter _Last) noexcept
    {
        std::inplace_merge(_First, _Middle, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    void
    inplace_merge(
        _Policy &&,
        _Iter _First,
        _Iter _Middle,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        std::inplace_merge(_First, _Middle, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    bool
    is_heap(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::is_heap(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    bool
    is_heap(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::is_heap(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    is_heap_until(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::is_heap_until(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Iter
    is_heap_until(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::is_heap_until(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    bool
    is_sorted(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::is_sorted(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    bool
    is_sorted(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::is_sorted(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    is_sorted_until(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::is_sorted_until(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Iter
    is_sorted_until(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::is_sorted_until(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    max_element(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::max_element(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Iter
    max_element(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::max_element(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    min_element(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::min_element(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Iter
    min_element(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::min_element(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    pair<_Iter, _Iter>
    minmax_element(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::minmax_element(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    pair<_Iter, _Iter>
    minmax_element(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        return std::minmax_element(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    bool
    is_partitioned(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::is_partitioned(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    bool
    lexicographical_compare(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::lexicographical_compare(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Compare>
        requires _Rt_execution_policy<_Policy>
    bool
    lexicographical_compare(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Compare _Comp) noexcept
    {
        return std::lexicographical_compare(_First1, _Last1, _First2, _Last2, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out>
        requires _Rt_execution_policy<_Policy>
    _Out
    merge(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest) noexcept
    {
        return std::merge(_First1, _Last1, _First2, _Last2, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Out
    merge(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest,
        _Compare _Comp) noexcept
    {
        return std::merge(_First1, _Last1, _First2, _Last2, _Dest, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    pair<_Iter1, _Iter2>
    mismatch(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2) noexcept
    {
        return std::mismatch(_First1, _Last1, _First2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    pair<_Iter1, _Iter2>
    mismatch(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Pred _Test) noexcept
    {
        return std::mismatch(_First1, _Last1, _First2, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    pair<_Iter1, _Iter2>
    mismatch(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::mismatch(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    pair<_Iter1, _Iter2>
    mismatch(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Pred _Test) noexcept
    {
        return std::mismatch(_First1, _Last1, _First2, _Last2, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    move(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest) noexcept
    {
        return std::move(_First1, _Last1, _Dest);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    void
    nth_element(
        _Policy &&,
        _Iter _First,
        _Iter _Nth,
        _Iter _Last) noexcept
    {
        std::nth_element(_First, _Nth, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    void
    nth_element(
        _Policy &&,
        _Iter _First,
        _Iter _Nth,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        std::nth_element(_First, _Nth, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    void
    partial_sort(
        _Policy &&,
        _Iter _First,
        _Iter _Middle,
        _Iter _Last) noexcept
    {
        std::partial_sort(_First, _Middle, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    void
    partial_sort(
        _Policy &&,
        _Iter _First,
        _Iter _Middle,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        std::partial_sort(_First, _Middle, _Last, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    partial_sort_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest_first,
        _Iter2 _Dest_last) noexcept
    {
        return std::partial_sort_copy(_First1, _Last1, _Dest_first, _Dest_last);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    partial_sort_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest_first,
        _Iter2 _Dest_last,
        _Compare _Comp) noexcept
    {
        return std::partial_sort_copy(_First1, _Last1, _Dest_first, _Dest_last, _Comp);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    partition(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::partition(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter, class _Out1, class _Out2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    pair<_Out1, _Out2>
    partition_copy(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Out1 _True,
        _Out2 _False,
        _Pred _Test) noexcept
    {
        return std::partition_copy(_First, _Last, _True, _False, _Test);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    stable_partition(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::stable_partition(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter
    remove(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        const _Ty & _Value) noexcept
    {
        return std::remove(_First, _Last, _Value);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    remove_if(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::remove_if(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    remove_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        const _Ty & _Value) noexcept
    {
        return std::remove_copy(_First1, _Last1, _Dest, _Value);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    remove_copy_if(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        _Pred _Test) noexcept
    {
        return std::remove_copy_if(_First1, _Last1, _Dest, _Test);
    }

    template <class _Policy, class _Iter, class _Ty>
        requires _Rt_execution_policy<_Policy>
    void
    replace(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        const _Ty & _Old,
        const _Ty & _New) noexcept
    {
        std::replace(_First, _Last, _Old, _New);
    }

    template <class _Policy, class _Iter, class _Pred, class _Ty>
        requires _Rt_execution_policy<_Policy>
    void
    replace_if(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test,
        const _Ty & _New) noexcept
    {
        std::replace_if(_First, _Last, _Test, _New);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    replace_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        const _Ty & _Old,
        const _Ty & _New) noexcept
    {
        return std::replace_copy(_First1, _Last1, _Dest, _Old, _New);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    replace_copy_if(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        _Pred _Test,
        const _Ty & _New) noexcept
    {
        return std::replace_copy_if(_First1, _Last1, _Dest, _Test, _New);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    void
    reverse(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        std::reverse(_First, _Last);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    reverse_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest) noexcept
    {
        return std::reverse_copy(_First1, _Last1, _Dest);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    rotate(
        _Policy &&,
        _Iter _First,
        _Iter _Middle,
        _Iter _Last) noexcept
    {
        return std::rotate(_First, _Middle, _Last);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    rotate_copy(
        _Policy &&,
        _Iter1 _First,
        _Iter1 _Middle,
        _Iter1 _Last,
        _Iter2 _Dest) noexcept
    {
        return std::rotate_copy(_First, _Middle, _Last, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter1
    search(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2) noexcept
    {
        return std::search(_First1, _Last1, _First2, _Last2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter1
    search(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Pred _Test) noexcept
    {
        return std::search(_First1, _Last1, _First2, _Last2, _Test);
    }

    template <class _Policy, class _Iter, class _Size, class _Ty>
        requires _Rt_execution_policy<_Policy>
    _Iter
    search_n(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Size _Count,
        const _Ty & _Value) noexcept
    {
        return std::search_n(_First, _Last, _Count, _Value);
    }

    template <class _Policy, class _Iter, class _Size, class _Ty, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    search_n(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Size _Count,
        const _Ty & _Value,
        _Pred _Test) noexcept
    {
        return std::search_n(_First, _Last, _Count, _Value, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_difference(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest) noexcept
    {
        return std::set_difference(_First1, _Last1, _First2, _Last2, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_difference(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest,
        _Compare _Comp) noexcept
    {
        return std::set_difference(_First1, _Last1, _First2, _Last2, _Dest, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_intersection(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest) noexcept
    {
        return std::set_intersection(_First1, _Last1, _First2, _Last2, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_intersection(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest,
        _Compare _Comp) noexcept
    {
        return std::set_intersection(_First1, _Last1, _First2, _Last2, _Dest, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_symmetric_difference(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest) noexcept
    {
        return std::set_symmetric_difference(_First1, _Last1, _First2, _Last2, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_symmetric_difference(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest,
        _Compare _Comp) noexcept
    {
        return std::set_symmetric_difference(_First1, _Last1, _First2, _Last2, _Dest, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_union(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest) noexcept
    {
        return std::set_union(_First1, _Last1, _First2, _Last2, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out, class _Compare>
        requires _Rt_execution_policy<_Policy>
    _Out
    set_union(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Iter2 _Last2,
        _Out _Dest,
        _Compare _Comp) noexcept
    {
        return std::set_union(_First1, _Last1, _First2, _Last2, _Dest, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    shift_left(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        typename iterator_traits<_Iter>::difference_type _Count) noexcept
    {
        return std::shift_left(_First, _Last, _Count);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    shift_right(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        typename iterator_traits<_Iter>::difference_type _Count) noexcept
    {
        return std::shift_right(_First, _Last, _Count);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    void
    sort(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        std::sort(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    void
    sort(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        std::sort(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    void
    stable_sort(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        std::stable_sort(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Compare>
        requires _Rt_execution_policy<_Policy>
    void
    stable_sort(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Compare _Comp) noexcept
    {
        std::stable_sort(_First, _Last, _Comp);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    swap_ranges(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2) noexcept
    {
        return std::swap_ranges(_First1, _Last1, _First2);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Fn>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    transform(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        _Fn _Func) noexcept
    {
        return std::transform(_First1, _Last1, _Dest, _Func);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Out, class _Fn>
        requires _Rt_execution_policy<_Policy>
    _Out
    transform(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _First2,
        _Out _Dest,
        _Fn _Func) noexcept
    {
        return std::transform(_First1, _Last1, _First2, _Dest, _Func);
    }

    template <class _Policy, class _Iter>
        requires _Rt_execution_policy<_Policy>
    _Iter
    unique(
        _Policy &&,
        _Iter _First,
        _Iter _Last) noexcept
    {
        return std::unique(_First, _Last);
    }

    template <class _Policy, class _Iter, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter
    unique(
        _Policy &&,
        _Iter _First,
        _Iter _Last,
        _Pred _Test) noexcept
    {
        return std::unique(_First, _Last, _Test);
    }

    template <class _Policy, class _Iter1, class _Iter2>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    unique_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest) noexcept
    {
        return std::unique_copy(_First1, _Last1, _Dest);
    }

    template <class _Policy, class _Iter1, class _Iter2, class _Pred>
        requires _Rt_execution_policy<_Policy>
    _Iter2
    unique_copy(
        _Policy &&,
        _Iter1 _First1,
        _Iter1 _Last1,
        _Iter2 _Dest,
        _Pred _Test) noexcept
    {
        return std::unique_copy(_First1, _Last1, _Dest, _Test);
    }
}
