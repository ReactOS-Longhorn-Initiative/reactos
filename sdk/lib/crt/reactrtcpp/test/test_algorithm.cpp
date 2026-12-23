/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <algorithm> and <execution>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <algorithm>
#include <execution>
#include <iterator>
#include <memory>
#include <rtcpp/temporary_buffer.h>
#include "rtcpptest.h"

using namespace std;

namespace
{
/* 64 bit LCG, enough to drive randomized comparisons deterministically */
struct RtcppRandom
{
    using result_type = unsigned int;

    unsigned long long State;

    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return 0xFFFFFFFFu; }

    constexpr result_type
    operator()()
    {
        State = State * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<result_type>(State >> 32);
    }

    constexpr int
    Below(
        int Bound)
    {
        return static_cast<int>((*this)() % static_cast<unsigned int>(Bound));
    }
};

/* Generator with a tiny range, so bounded draws have to combine several calls */
struct RtcppNarrowRandom
{
    using result_type = unsigned char;

    RtcppRandom Source;

    static constexpr result_type min() { return 3; }
    static constexpr result_type max() { return 9; }

    result_type
    operator()()
    {
        return static_cast<result_type>(3 + Source.Below(7));
    }
};

struct RtcppPair
{
    int Key;
    int Order;

    constexpr bool operator==(const RtcppPair &) const = default;
};

struct RtcppKeyLess
{
    constexpr bool
    operator()(
        const RtcppPair &Left,
        const RtcppPair &Right) const
    {
        return Left.Key < Right.Key;
    }
};

/* Forward and bidirectional only views over an array, to reach the weaker iterator code paths */
template <class _Ty, class _Category>
struct RtcppIter
{
    using value_type = remove_cv_t<_Ty>;
    using difference_type = ptrdiff_t;
    using iterator_category = _Category;
    using pointer = _Ty *;
    using reference = _Ty &;

    _Ty *Where = nullptr;

    constexpr _Ty &operator*() const { return *Where; }
    constexpr _Ty *operator->() const { return Where; }

    constexpr RtcppIter &
    operator++()
    {
        ++Where;
        return *this;
    }

    constexpr RtcppIter
    operator++(int)
    {
        RtcppIter Copy = *this;
        ++Where;
        return Copy;
    }

    constexpr RtcppIter &
    operator--()
        requires derived_from<_Category, bidirectional_iterator_tag>
    {
        --Where;
        return *this;
    }

    constexpr RtcppIter
    operator--(int)
        requires derived_from<_Category, bidirectional_iterator_tag>
    {
        RtcppIter Copy = *this;
        --Where;
        return Copy;
    }

    constexpr bool operator==(const RtcppIter &) const = default;
};

template <class _Ty>
using RtcppForward = RtcppIter<_Ty, forward_iterator_tag>;
template <class _Ty>
using RtcppBidi = RtcppIter<_Ty, bidirectional_iterator_tag>;

/* Single pass input iterator */
struct RtcppInput
{
    using value_type = int;
    using difference_type = ptrdiff_t;
    using iterator_category = input_iterator_tag;
    using pointer = const int *;
    using reference = const int &;

    const int *Where = nullptr;

    constexpr const int &operator*() const { return *Where; }

    constexpr RtcppInput &
    operator++()
    {
        ++Where;
        return *this;
    }

    constexpr RtcppInput
    operator++(int)
    {
        RtcppInput Copy = *this;
        ++Where;
        return Copy;
    }

    constexpr bool operator==(const RtcppInput &) const = default;
};

/* Output only iterator writing through a cursor */
struct RtcppSlot
{
    int **Cursor;

    const RtcppSlot &
    operator=(
        int Value) const
    {
        *(*Cursor)++ = Value;
        return *this;
    }
};

struct RtcppSink
{
    using difference_type = ptrdiff_t;

    int **Cursor;

    RtcppSlot operator*() const { return RtcppSlot{ Cursor }; }
    RtcppSink &operator++() { return *this; }
    RtcppSink operator++(int) { return *this; }
};

/* Ends a range at the first zero */
struct RtcppZero
{
    friend constexpr bool
    operator==(
        const int *Where,
        RtcppZero)
    {
        return *Where == 0;
    }
};

/* An owning range, so rvalues of it are not borrowed */
struct RtcppOwner
{
    int Data[4];

    int *begin() { return Data; }
    int *end() { return Data + 4; }
};

static_assert(input_iterator<RtcppInput> && !forward_iterator<RtcppInput>);
static_assert(forward_iterator<RtcppForward<int>> && !bidirectional_iterator<RtcppForward<int>>);
static_assert(bidirectional_iterator<RtcppBidi<int>> && !random_access_iterator<RtcppBidi<int>>);
static_assert(sentinel_for<RtcppZero, int *> && sentinel_for<RtcppZero, const int *>);
static_assert(uniform_random_bit_generator<RtcppRandom> && uniform_random_bit_generator<RtcppNarrowRandom>);

int RtcppAlgoLive = 0;

/* Counts live objects; a move keeps the value so a lost element shows up as a duplicate */
struct RtcppItem
{
    int Key;
    int Id;

    RtcppItem(int NewKey, int NewId) : Key(NewKey), Id(NewId) { RtcppAlgoLive++; }
    RtcppItem(const RtcppItem &Other) : Key(Other.Key), Id(Other.Id) { RtcppAlgoLive++; }
    RtcppItem(RtcppItem &&Other) noexcept : Key(Other.Key), Id(Other.Id) { RtcppAlgoLive++; }
    ~RtcppItem() { RtcppAlgoLive--; }

    RtcppItem &operator=(const RtcppItem &) = default;
    RtcppItem &operator=(RtcppItem &&) noexcept = default;
};

struct RtcppThrowingLess
{
    int *Budget;

    bool
    operator()(
        const RtcppItem &Left,
        const RtcppItem &Right) const
    {
        if (--*Budget < 0)
            throw 7;
        return Left.Key < Right.Key;
    }
};

struct RtcppThrowingTest
{
    int *Budget;

    bool
    operator()(
        const RtcppItem &Item) const
    {
        if (--*Budget < 0)
            throw 7;
        return (Item.Key & 1) != 0;
    }
};

/* Insertion sort, the obviously stable reference */
template <class _Ty, class _Compare>
void
RtcppReferenceSort(
    _Ty *First,
    int Count,
    _Compare Comp)
{
    for (int Index = 1; Index < Count; ++Index)
    {
        _Ty Value = First[Index];
        int Hole = Index;
        for (; Hole > 0 && Comp(Value, First[Hole - 1]); --Hole)
            First[Hole] = First[Hole - 1];
        First[Hole] = Value;
    }
}

template <class _Ty>
bool
RtcppSameArray(
    const _Ty *Left,
    const _Ty *Right,
    int Count)
{
    for (int Index = 0; Index < Count; ++Index)
    {
        if (!(Left[Index] == Right[Index]))
            return false;
    }
    return true;
}

/* Fills with one of several shapes: random, few keys, sorted, reversed, organ pipe, constant, sawtooth */
void
RtcppFill(
    int *Values,
    int Count,
    int Shape,
    RtcppRandom &Gen)
{
    for (int Index = 0; Index < Count; ++Index)
    {
        switch (Shape)
        {
        case 0:
            Values[Index] = Gen.Below(1000000);
            break;
        case 1:
            Values[Index] = Gen.Below(5);
            break;
        case 2:
            Values[Index] = Index;
            break;
        case 3:
            Values[Index] = Count - Index;
            break;
        case 4:
            Values[Index] = Index < Count / 2 ? Index : Count - Index;
            break;
        case 5:
            Values[Index] = 42;
            break;
        default:
            Values[Index] = Index % 17;
            break;
        }
    }
}

bool
RtcppIdsArePermutation(
    const RtcppItem *Items,
    int Count)
{
    bool Seen[512] = {};
    for (int Index = 0; Index < Count; ++Index)
    {
        if (Items[Index].Id < 0 || Items[Index].Id >= Count || Seen[Items[Index].Id])
            return false;
        Seen[Items[Index].Id] = true;
    }
    return true;
}

/* Adversary that fixes values only when it must, defeating plain median of three quicksort (McIlroy) */
struct RtcppAdversary
{
    int *Values;
    int Gas;
    int Solid;
    int Candidate;
    long long Comparisons;

    void Freeze(int Item) { Values[Item] = Solid++; }

    bool
    Less(
        int Left,
        int Right)
    {
        ++Comparisons;
        if (Values[Left] == Gas && Values[Right] == Gas)
        {
            if (Left == Candidate)
                Freeze(Left);
            else
                Freeze(Right);
        }
        if (Values[Left] == Gas)
            Candidate = Left;
        else if (Values[Right] == Gas)
            Candidate = Right;
        return Values[Left] < Values[Right];
    }
};

constexpr int RtcppBig = 6000;
int RtcppData[RtcppBig];
int RtcppCopy[RtcppBig];
int RtcppCopy2[RtcppBig];
int RtcppCopy3[RtcppBig];
RtcppPair RtcppPairs[RtcppBig];
RtcppPair RtcppPairs2[RtcppBig];

/* Constant evaluation */

constexpr bool
RtcppConstexprSorts()
{
    RtcppRandom Gen{ 11 };
    int Values[80];
    int Sorted[80];

    for (int &Value : Values)
        Value = Gen.Below(40);
    std::copy(std::begin(Values), std::end(Values), Sorted);
    std::sort(std::begin(Sorted), std::end(Sorted));
    for (int Index = 1; Index < 80; ++Index)
    {
        if (Sorted[Index - 1] > Sorted[Index])
            return false;
    }
    if (!std::is_permutation(std::begin(Values), std::end(Values), std::begin(Sorted)))
        return false;

    int Other[80];
    std::copy(std::begin(Values), std::end(Values), Other);
    ranges::sort(Other, ranges::greater{});
    if (!ranges::is_sorted(Other, ranges::greater{}) || Other[0] != Sorted[79])
        return false;

    std::copy(std::begin(Values), std::end(Values), Other);
    std::stable_sort(std::begin(Other), std::end(Other));
    if (!std::equal(std::begin(Other), std::end(Other), std::begin(Sorted)))
        return false;

    std::copy(std::begin(Values), std::end(Values), Other);
    std::nth_element(Other, Other + 37, Other + 80);
    if (Other[37] != Sorted[37])
        return false;

    std::copy(std::begin(Values), std::end(Values), Other);
    ranges::partial_sort(Other, Other + 10);
    if (!std::equal(Other, Other + 10, Sorted))
        return false;

    std::copy(std::begin(Values), std::end(Values), Other);
    ranges::make_heap(Other);
    ranges::sort_heap(Other);
    return ranges::equal(Other, Sorted);
}
static_assert(RtcppConstexprSorts());

constexpr bool
RtcppConstexprStable()
{
    RtcppPair Pairs[60];
    for (int Index = 0; Index < 60; ++Index)
        Pairs[Index] = { (Index * 7) % 5, Index };

    ranges::stable_sort(Pairs, {}, &RtcppPair::Key);
    for (int Index = 1; Index < 60; ++Index)
    {
        if (Pairs[Index - 1].Key > Pairs[Index].Key)
            return false;
        if (Pairs[Index - 1].Key == Pairs[Index].Key && Pairs[Index - 1].Order > Pairs[Index].Order)
            return false;
    }

    /* Two sorted halves merged in place without a buffer */
    RtcppPair Halves[40];
    for (int Index = 0; Index < 20; ++Index)
    {
        Halves[Index] = { Index / 3, Index };
        Halves[20 + Index] = { Index / 2, 20 + Index };
    }
    std::inplace_merge(Halves, Halves + 20, Halves + 40, RtcppKeyLess());
    for (int Index = 1; Index < 40; ++Index)
    {
        if (Halves[Index - 1].Key > Halves[Index].Key)
            return false;
        if (Halves[Index - 1].Key == Halves[Index].Key && Halves[Index - 1].Order > Halves[Index].Order)
            return false;
    }

    int Mixed[30];
    for (int Index = 0; Index < 30; ++Index)
        Mixed[Index] = Index;
    auto Odd = ranges::stable_partition(Mixed, [](int Value) { return Value % 3 == 0; });
    return Odd.begin() == Mixed + 10 && Mixed[0] == 0 && Mixed[9] == 27 && Mixed[10] == 1 && Mixed[29] == 29;
}
static_assert(RtcppConstexprStable());

constexpr bool
RtcppConstexprRanges()
{
    int Values[] = { 1, 2, 3, 4, 2, 3, 4, 5, 0 };
    int Pattern[] = { 2, 3, 4 };

    auto Found = ranges::search(Values, Pattern);
    auto Last = ranges::find_end(Values, Pattern);
    if (Found.begin() != Values + 1 || Found.end() != Values + 4 || Last.begin() != Values + 4)
        return false;
    if (ranges::search_n(Values, 1, 5).begin() != Values + 7)
        return false;

    /* Sentinel ranges stop at the zero */
    if (ranges::count(Values + 0, RtcppZero{}, 4) != 2 || ranges::find(Values + 0, RtcppZero{}, 9) != Values + 8)
        return false;

    int Sorted[] = { 1, 2, 2, 2, 3, 5, 8 };
    auto Run = ranges::equal_range(Sorted, 2);
    if (Run.begin() != Sorted + 1 || ranges::distance(Run) != 3 || !ranges::binary_search(Sorted, 8))
        return false;

    int Left[] = { 1, 3, 5, 7 };
    int Right[] = { 2, 3, 6 };
    int Out[8] = {};
    auto Union = ranges::set_union(Left, Right, Out);
    if (Union.out != Out + 6 || Out[0] != 1 || Out[1] != 2 || Out[2] != 3 || Out[5] != 7)
        return false;
    auto Common = ranges::set_intersection(Left, Right, Out);
    if (Common.out != Out + 1 || Out[0] != 3 || Common.in1 != std::end(Left) || Common.in2 != std::end(Right))
        return false;

    auto Bounds = ranges::minmax({ 4, 9, 1, 9, 1 });
    if (Bounds.min != 1 || Bounds.max != 9 || ranges::clamp(12, 0, 10) != 10 || ranges::max(Values) != 5)
        return false;

    int Perm[] = { 1, 2, 3, 4 };
    int Count = 1;
    while (ranges::next_permutation(Perm).found)
        ++Count;
    if (Count != 24 || Perm[0] != 1 || Perm[3] != 4)
        return false;

    int Rotated[] = { 1, 2, 3, 4, 5 };
    auto Tail = ranges::rotate(Rotated, Rotated + 2);
    if (Tail.begin() != Rotated + 3 || Rotated[0] != 3 || Rotated[4] != 2)
        return false;

    int Dupes[] = { 1, 1, 2, 2, 2, 3, 1 };
    auto Removed = ranges::unique(Dupes);
    if (Removed.begin() != Dupes + 4 || Dupes[3] != 1)
        return false;

    int Shift[] = { 1, 2, 3, 4, 5 };
    std::shift_left(Shift, Shift + 5, 2);
    if (Shift[0] != 3 || Shift[2] != 5)
        return false;
    std::shift_right(Shift, Shift + 5, 1);
    if (Shift[1] != 3)
        return false;

    unsigned char Bytes1[] = { 1, 2, 3 };
    unsigned char Bytes2[] = { 1, 2, 4 };
    return std::lexicographical_compare_three_way(Bytes1, Bytes1 + 3, Bytes2, Bytes2 + 3) < 0 &&
           ranges::lexicographical_compare(Bytes1, Bytes2) && std::min({ 3, 1, 2 }) == 1 && std::max(2, 5) == 5;
}
static_assert(RtcppConstexprRanges());
}

/* Result types */
static_assert(is_same_v<decltype(ranges::sort(declval<RtcppOwner>())), ranges::dangling>);
static_assert(is_same_v<decltype(ranges::sort(declval<int(&)[4]>())), int *>);
static_assert(is_same_v<decltype(ranges::search(declval<RtcppOwner>(), declval<int(&)[2]>())), ranges::dangling>);
static_assert(is_same_v<decltype(ranges::find(declval<ranges::subrange<int *>>(), 1)), int *>);
static_assert(is_same_v<decltype(ranges::copy(declval<RtcppOwner>(), declval<int *>())), ranges::copy_result<ranges::dangling, int *>>);
static_assert(is_same_v<decltype(ranges::minmax_element(declval<int(&)[4]>())), ranges::minmax_element_result<int *>>);
static_assert(is_same_v<ranges::borrowed_subrange_t<int(&)[3]>, ranges::subrange<int *>>);
static_assert(is_same_v<decltype(ranges::equal_range(declval<RtcppOwner>(), 1)), ranges::dangling>);
static_assert(is_execution_policy_v<execution::parallel_policy> && !is_execution_policy_v<int>);

/* Runtime */

RTCPP_TEST(AlgorithmNonModifying)
{
    int Values[] = { 3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5 };
    int *End = std::end(Values);

    RTCPP_CHECK(std::all_of(Values, End, [](int Value) { return Value > 0; }));
    RTCPP_CHECK(std::any_of(Values, End, [](int Value) { return Value == 9; }));
    RTCPP_CHECK(std::none_of(Values, End, [](int Value) { return Value > 9; }));
    RTCPP_CHECK(std::find(Values, End, 5) == Values + 4);
    RTCPP_CHECK(std::find_if_not(Values, End, [](int Value) { return Value < 5; }) == Values + 4);
    RTCPP_CHECK(std::count(Values, End, 5) == 3 && std::count_if(Values, End, [](int Value) { return Value & 1; }) == 8);

    int Sum = 0;
    std::for_each_n(Values, 3, [&Sum](int Value) { Sum += Value; });
    RTCPP_CHECK(Sum == 8);
    auto Counted = ranges::for_each(Values, [](int) {});
    RTCPP_CHECK(Counted.in == End);

    int Pattern[] = { 5, 3 };
    RTCPP_CHECK(std::search(Values, End, Pattern, Pattern + 2) == Values + 8);
    RTCPP_CHECK(std::find_end(Values, End, Pattern, Pattern + 1) == Values + 10);
    RTCPP_CHECK(std::find_end(Values, End, Pattern, Pattern) == End);
    RTCPP_CHECK(std::search(Values, End, Pattern, Pattern) == Values);
    RTCPP_CHECK(std::find_first_of(Values, End, Pattern, Pattern + 2) == Values);
    RTCPP_CHECK(std::adjacent_find(Values, End) == End);
    RTCPP_CHECK(std::search_n(Values, End, 1, 9) == Values + 5 && std::search_n(Values, End, 2, 5) == End);

    int Runs[] = { 1, 7, 7, 2, 7, 7, 7, 3 };
    RTCPP_CHECK(std::search_n(Runs, std::end(Runs), 3, 7) == Runs + 4);
    RTCPP_CHECK(std::adjacent_find(Runs, std::end(Runs)) == Runs + 1);

    int Changed[] = { 3, 1, 4, 1, 6 };
    auto Pair = std::mismatch(Values, Values + 5, Changed);
    RTCPP_CHECK(Pair.first == Values + 4 && Pair.second == Changed + 4);
    auto Ranged = ranges::mismatch(Values, Changed);
    RTCPP_CHECK(Ranged.in1 == Values + 4);

    RTCPP_CHECK(std::equal(Values, Values + 4, Changed) && !std::equal(Values, Values + 5, Changed));
    RTCPP_CHECK(!std::equal(Values, Values + 4, Changed, Changed + 5));
    auto Twice = [](int Value) { return Value * 2; };
    RTCPP_CHECK(ranges::equal(Values, Values, ranges::equal_to{}, Twice, Twice));
    RTCPP_CHECK(!ranges::equal(Values, Values, ranges::equal_to{}, Twice));

    /* memcmp fast paths for char and int arrays */
    char Text1[] = "algorithm";
    char Text2[] = "algorithm";
    RTCPP_CHECK(std::equal(Text1, Text1 + 9, Text2) && ranges::equal(Text1, Text2));
    Text2[4] = 'X';
    RTCPP_CHECK(!std::equal(Text1, Text1 + 9, Text2));

    int Perm1[] = { 1, 2, 3, 3, 4 };
    int Perm2[] = { 3, 4, 3, 1, 2 };
    int Perm3[] = { 3, 4, 4, 1, 2 };
    RTCPP_CHECK(std::is_permutation(Perm1, Perm1 + 5, Perm2) && !std::is_permutation(Perm1, Perm1 + 5, Perm3));
    RTCPP_CHECK(ranges::is_permutation(Perm1, Perm2) && !ranges::is_permutation(Perm1, Perm3));
    RTCPP_CHECK(!std::is_permutation(Perm1, Perm1 + 5, Perm2, Perm2 + 4));

    unsigned char Low[] = { 1, 2, 3 };
    unsigned char High[] = { 1, 2, 3, 0 };
    RTCPP_CHECK(std::lexicographical_compare(Low, Low + 3, High, High + 4));
    RTCPP_CHECK(!std::lexicographical_compare(High, High + 4, Low, Low + 3));
    RTCPP_CHECK(std::lexicographical_compare_three_way(Low, Low + 3, High, High + 4) == strong_ordering::less);
    RTCPP_CHECK(std::lexicographical_compare_three_way(Low, Low + 3, Low, Low + 3) == strong_ordering::equal);

    int Ints1[] = { 1, 2, 3 };
    int Ints2[] = { 1, 2, 4 };
    RTCPP_CHECK(std::lexicographical_compare(Ints1, Ints1 + 3, Ints2, Ints2 + 3));
    RTCPP_CHECK(std::lexicographical_compare_three_way(Ints2, Ints2 + 3, Ints1, Ints1 + 3) == strong_ordering::greater);
    double Doubles1[] = { 1.0, 2.0 };
    double Doubles2[] = { 1.0, 2.5 };
    RTCPP_CHECK(std::lexicographical_compare_three_way(Doubles1, Doubles1 + 2, Doubles2, Doubles2 + 2) == partial_ordering::less);

    /* Input iterators and sentinels */
    RtcppInput Input{ Values };
    RTCPP_CHECK(std::find(Input, RtcppInput{ End }, 9).Where == Values + 5);
    int Zeroed[] = { 4, 4, 4, 0, 4 };
    RTCPP_CHECK(ranges::count(Zeroed + 0, RtcppZero{}, 4) == 3);
    RTCPP_CHECK(ranges::all_of(Zeroed + 0, RtcppZero{}, [](int Value) { return Value == 4; }));
}

RTCPP_TEST(AlgorithmModifying)
{
    /* Overlapping copies take the memmove path */
    int Values[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
    std::copy(Values + 2, Values + 10, Values);
    RTCPP_CHECK(Values[0] == 2 && Values[7] == 9);
    std::copy_backward(Values, Values + 5, Values + 10);
    RTCPP_CHECK(Values[5] == 2 && Values[9] == 6);
    std::move_backward(Values, Values + 2, Values + 3);
    RTCPP_CHECK(Values[1] == 2 && Values[2] == 3);
    RTCPP_CHECK(std::copy_n(Values, 3, RtcppCopy) == RtcppCopy + 3 && RtcppCopy[2] == 3);

    auto Copied = ranges::copy(Values, RtcppCopy);
    RTCPP_CHECK(Copied.in == std::end(Values) && Copied.out == RtcppCopy + 10 && RtcppCopy[9] == 6);
    auto Backward = ranges::copy_backward(Values, Values + 3, RtcppCopy + 10);
    RTCPP_CHECK(Backward.out == RtcppCopy + 7 && RtcppCopy[9] == Values[2]);

    /* Non trivial elements go one by one */
    unique_ptr<int> Owners[3] = { make_unique<int>(1), make_unique<int>(2), make_unique<int>(3) };
    unique_ptr<int> Moved[3];
    std::move(Owners, Owners + 3, Moved);
    RTCPP_CHECK(!Owners[0] && *Moved[2] == 3);
    ranges::move_backward(Moved, Owners + 3);
    RTCPP_CHECK(!Moved[0] && *Owners[0] == 1);

    char Text[8];
    std::fill(Text, Text + 7, 'q');
    Text[7] = 0;
    RTCPP_CHECK(Text[0] == 'q' && Text[6] == 'q');
    ranges::fill(Text, 'z');
    RTCPP_CHECK(Text[7] == 'z');
    bool Flags[4];
    std::fill_n(Flags, 4, 2);
    RTCPP_CHECK(Flags[0] && Flags[3]);
    int Filled[5];
    RTCPP_CHECK(ranges::fill_n(Filled, 5, -1) == Filled + 5 && Filled[4] == -1);

    int Doubled[5];
    std::transform(Values, Values + 5, Doubled, [](int Value) { return Value * 2; });
    RTCPP_CHECK(Doubled[1] == 4);
    auto Sums = ranges::transform(Values, Values + 5, Doubled, Doubled + 5, Doubled, [](int Left, int Right) { return Left + Right; });
    RTCPP_CHECK(Sums.out == Doubled + 5 && Doubled[1] == 6);

    int Repl[] = { 1, 2, 1, 3 };
    std::replace(Repl, Repl + 4, 1, 9);
    RTCPP_CHECK(Repl[0] == 9 && Repl[2] == 9);
    ranges::replace_if(Repl, [](int Value) { return Value > 5; }, 0);
    RTCPP_CHECK(Repl[0] == 0 && Repl[1] == 2);
    int Replaced[4];
    std::replace_copy(Repl, Repl + 4, Replaced, 0, 7);
    RTCPP_CHECK(Replaced[0] == 7 && Repl[0] == 0);

    int Counter = 0;
    std::generate(Filled, Filled + 5, [&Counter]() { return Counter++; });
    RTCPP_CHECK(Filled[4] == 4);
    ranges::generate_n(Filled, 2, []() { return 8; });
    RTCPP_CHECK(Filled[1] == 8 && Filled[2] == 2);

    int Removable[] = { 1, 0, 2, 0, 3, 0 };
    int *NewEnd = std::remove(Removable, Removable + 6, 0);
    RTCPP_CHECK(NewEnd == Removable + 3 && Removable[2] == 3);
    int Removable2[] = { 1, 0, 2, 0, 3, 0 };
    auto Rest = ranges::remove_if(Removable2, [](int Value) { return Value == 0; });
    RTCPP_CHECK(Rest.begin() == Removable2 + 3 && Rest.end() == std::end(Removable2));
    int Survivors[6];
    RTCPP_CHECK(std::remove_copy(Removable2, Removable2 + 3, Survivors, 2) == Survivors + 2 && Survivors[1] == 3);

    int Dupes[] = { 1, 1, 2, 2, 2, 3, 3, 1 };
    RTCPP_CHECK(std::unique(Dupes, Dupes + 8) == Dupes + 4 && Dupes[3] == 1);
    int Dupes2[] = { 5, 5, 6, 7, 7, 7 };
    int Unique[6];
    RTCPP_CHECK(std::unique_copy(Dupes2, Dupes2 + 6, Unique) == Unique + 3 && Unique[2] == 7);
    RTCPP_CHECK(std::unique_copy(RtcppInput{ Dupes2 }, RtcppInput{ Dupes2 + 6 }, Unique) == Unique + 3);
    int *Cursor = Unique;
    auto UniqueRanges = ranges::unique_copy(RtcppInput{ Dupes2 }, RtcppInput{ Dupes2 + 6 }, RtcppSink{ &Cursor });
    RTCPP_CHECK(UniqueRanges.in.Where == Dupes2 + 6 && Cursor == Unique + 3 && Unique[1] == 6);
    int Mostly[] = { 2, 2, 2, 9 };
    RTCPP_CHECK(ranges::unique_copy(Mostly, Unique).out == Unique + 2 && Unique[1] == 9);

    int Rev[] = { 1, 2, 3, 4, 5 };
    std::reverse(Rev, Rev + 5);
    RTCPP_CHECK(Rev[0] == 5 && Rev[4] == 1);
    std::reverse(RtcppBidi<int>{ Rev }, RtcppBidi<int>{ Rev + 4 });
    RTCPP_CHECK(Rev[0] == 2 && Rev[3] == 5 && Rev[4] == 1);
    int Reversed[5];
    RTCPP_CHECK(ranges::reverse_copy(Rev, Reversed).out == Reversed + 5 && Reversed[0] == 1 && Reversed[4] == 2);

    /* rotate through each iterator strength against a rotate_copy reference */
    for (int Size = 0; Size <= 12; ++Size)
    {
        for (int Split = 0; Split <= Size; ++Split)
        {
            int Expected[12];
            int Base[12];
            for (int Index = 0; Index < Size; ++Index)
                Base[Index] = Index;
            std::rotate_copy(Base, Base + Split, Base + Size, Expected);

            int Random[12], Forward[12], Bidi[12];
            std::copy(Base, Base + Size, Random);
            std::copy(Base, Base + Size, Forward);
            std::copy(Base, Base + Size, Bidi);
            int *Where1 = std::rotate(Random, Random + Split, Random + Size);
            int *Where2 = std::rotate(RtcppForward<int>{ Forward }, RtcppForward<int>{ Forward + Split }, RtcppForward<int>{ Forward + Size }).Where;
            int *Where3 = std::rotate(RtcppBidi<int>{ Bidi }, RtcppBidi<int>{ Bidi + Split }, RtcppBidi<int>{ Bidi + Size }).Where;
            const int Offset = Size - Split;
            RTCPP_CHECK(Where1 == Random + Offset && Where2 == Forward + Offset && Where3 == Bidi + Offset);
            RTCPP_CHECK(RtcppSameArray(Random, Expected, Size) && RtcppSameArray(Forward, Expected, Size) &&
                        RtcppSameArray(Bidi, Expected, Size));
        }
    }

    /* shift_left and shift_right on random access and forward iterators */
    for (int Shift = 0; Shift <= 7; ++Shift)
    {
        int Left[6] = { 1, 2, 3, 4, 5, 6 };
        int Right[6] = { 1, 2, 3, 4, 5, 6 };
        int ForwardRight[6] = { 1, 2, 3, 4, 5, 6 };
        int *LeftEnd = std::shift_left(Left, Left + 6, Shift);
        int *RightStart = std::shift_right(Right, Right + 6, Shift);
        int *ForwardStart = std::shift_right(RtcppForward<int>{ ForwardRight }, RtcppForward<int>{ ForwardRight + 6 }, Shift).Where;
        const int Kept = Shift >= 6 ? 0 : 6 - Shift;
        RTCPP_CHECK(LeftEnd == Left + (Shift == 0 ? 6 : Kept));
        RTCPP_CHECK(RightStart == Right + (Shift >= 6 ? 6 : Shift) && ForwardStart == ForwardRight + (Shift >= 6 ? 6 : Shift));
        for (int Index = 0; Index < Kept && Shift > 0; ++Index)
        {
            RTCPP_CHECK(Left[Index] == Index + Shift + 1);
            RTCPP_CHECK(Right[Shift + Index] == Index + 1 && ForwardRight[Shift + Index] == Index + 1);
        }
    }

    int Swap1[] = { 1, 2, 3 };
    int Swap2[] = { 4, 5, 6, 7 };
    auto Swapped = ranges::swap_ranges(Swap1, Swap2);
    RTCPP_CHECK(Swapped.in1 == std::end(Swap1) && Swapped.in2 == Swap2 + 3 && Swap1[0] == 4 && Swap2[2] == 3);
    std::iter_swap(Swap1, Swap2);
    RTCPP_CHECK(Swap1[0] == 1 && Swap2[0] == 4);
}

RTCPP_TEST(AlgorithmSampleShuffle)
{
    int Source[50];
    for (int Index = 0; Index < 50; ++Index)
        Source[Index] = Index;

    RtcppRandom Gen{ 99 };
    for (int Wanted = 0; Wanted <= 55; Wanted += 5)
    {
        /* Selection sampling keeps the input order */
        int Picked[60];
        int *End = std::sample(Source, Source + 50, Picked, Wanted, Gen);
        const int Expected = Wanted < 50 ? Wanted : 50;
        RTCPP_CHECK(End == Picked + Expected && std::is_sorted(Picked, End));
        RTCPP_CHECK(std::adjacent_find(Picked, End) == End);

        /* Reservoir sampling from a single pass input */
        int Reservoir[60];
        int *ReservoirEnd = ranges::sample(RtcppInput{ Source }, RtcppInput{ Source + 50 }, Reservoir, Wanted, Gen);
        RTCPP_CHECK(ReservoirEnd == Reservoir + Expected);
        std::sort(Reservoir, ReservoirEnd);
        RTCPP_CHECK(std::adjacent_find(Reservoir, ReservoirEnd) == ReservoirEnd);
        RTCPP_CHECK(std::all_of(Reservoir, ReservoirEnd, [](int Value) { return Value >= 0 && Value < 50; }));
    }

    /* Every element shows up in every position over many shuffles */
    int Hits[5][5] = {};
    RtcppNarrowRandom Narrow{ { 5 } };
    for (int Round = 0; Round < 2000; ++Round)
    {
        int Deck[5] = { 0, 1, 2, 3, 4 };
        if (Round & 1)
            std::shuffle(Deck, Deck + 5, Narrow);
        else
            ranges::shuffle(Deck, Gen);
        int Sorted[5];
        std::copy(Deck, Deck + 5, Sorted);
        std::sort(Sorted, Sorted + 5);
        RTCPP_CHECK(Sorted[0] == 0 && Sorted[4] == 4 && std::adjacent_find(Sorted, Sorted + 5) == Sorted + 5);
        for (int Index = 0; Index < 5; ++Index)
            Hits[Index][Deck[Index]]++;
    }
    for (int Row = 0; Row < 5; ++Row)
    {
        for (int Column = 0; Column < 5; ++Column)
            RTCPP_CHECK(Hits[Row][Column] > 300 && Hits[Row][Column] < 500);
    }

    /* Bounded draws stay in range and cover it, with wide and narrow generators */
    int Seen[13] = {};
    for (int Round = 0; Round < 1300; ++Round)
    {
        const auto Draw = std::_Rt_uniform_below(Narrow, 13);
        RTCPP_CHECK(Draw < 13);
        if (Draw < 13)
            Seen[Draw]++;
    }
    for (int Value : Seen)
        RTCPP_CHECK(Value > 50);
}

RTCPP_TEST(AlgorithmPartitions)
{
    RtcppRandom Gen{ 5 };
    for (int Round = 0; Round < 200; ++Round)
    {
        const int Count = Gen.Below(300);
        for (int Index = 0; Index < Count; ++Index)
            RtcppPairs[Index] = { Gen.Below(10), Index };

        auto Even = [](const RtcppPair &Pair) { return (Pair.Key & 1) == 0; };
        const int EvenCount = static_cast<int>(std::count_if(RtcppPairs, RtcppPairs + Count, Even));

        /* Reference stable partition */
        int Fill = 0;
        for (int Index = 0; Index < Count; ++Index)
        {
            if (Even(RtcppPairs[Index]))
                RtcppPairs2[Fill++] = RtcppPairs[Index];
        }
        for (int Index = 0; Index < Count; ++Index)
        {
            if (!Even(RtcppPairs[Index]))
                RtcppPairs2[Fill++] = RtcppPairs[Index];
        }

        RtcppPair Work[300];
        std::copy(RtcppPairs, RtcppPairs + Count, Work);
        int Tests = 0;
        auto Counted = [&Tests, Even](const RtcppPair &Pair) {
            ++Tests;
            return Even(Pair);
        };
        RtcppPair *Point = std::stable_partition(Work, Work + Count, Counted);
        RTCPP_CHECK(Point == Work + EvenCount && RtcppSameArray(Work, RtcppPairs2, Count));
        RTCPP_CHECK(Tests == Count);

        std::copy(RtcppPairs, RtcppPairs + Count, Work);
        auto Stable = ranges::stable_partition(RtcppBidi<RtcppPair>{ Work }, RtcppBidi<RtcppPair>{ Work + Count },
                                               [](int Key) { return (Key & 1) == 0; }, &RtcppPair::Key);
        RTCPP_CHECK(Stable.begin().Where == Work + EvenCount && RtcppSameArray(Work, RtcppPairs2, Count));

        /* The adaptive path with small buffers and with none */
        static const ptrdiff_t Capacities[] = { 0, 1, 2, 9, 64 };
        auto Storage = std::get_temporary_buffer<RtcppPair>(64);
        for (ptrdiff_t Capacity : Capacities)
        {
            std::copy(RtcppPairs, RtcppPairs + Count, Work);
            RtcppPair *Start = std::find_if_not(Work, Work + Count, Even);
            RtcppPair *Split = Start;
            if (Start != Work + Count)
            {
                Split = std::_Rt_stable_partition_adaptive(Start, Work + Count, Work + Count - Start, Storage.first, Capacity,
                                                           std::_Rt_make_test(Even));
            }
            RTCPP_CHECK(Split == Work + EvenCount && RtcppSameArray(Work, RtcppPairs2, Count));
        }
        std::return_temporary_buffer(Storage.first);

        std::copy(RtcppPairs, RtcppPairs + Count, Work);
        RtcppPair *Split = std::partition(Work, Work + Count, Even);
        RTCPP_CHECK(Split == Work + EvenCount && std::is_partitioned(Work, Work + Count, Even));
        RTCPP_CHECK(std::partition_point(Work, Work + Count, Even) == Split);

        std::copy(RtcppPairs, RtcppPairs + Count, Work);
        auto ForwardSplit = ranges::partition(RtcppForward<RtcppPair>{ Work }, RtcppForward<RtcppPair>{ Work + Count }, Even);
        RTCPP_CHECK(ForwardSplit.begin().Where == Work + EvenCount && ranges::is_partitioned(Work, Work + Count, Even));
        RTCPP_CHECK(ranges::partition_point(Work, Work + Count, Even) == Work + EvenCount);

        RtcppPair Yes[300], No[300];
        auto Copied = ranges::partition_copy(RtcppPairs, RtcppPairs + Count, Yes, No, Even);
        RTCPP_CHECK(Copied.out1 == Yes + EvenCount && Copied.out2 == No + (Count - EvenCount));
        RTCPP_CHECK(RtcppSameArray(Yes, RtcppPairs2, EvenCount) && RtcppSameArray(No, RtcppPairs2 + EvenCount, Count - EvenCount));
    }
}

RTCPP_TEST(AlgorithmSortRandomized)
{
    RtcppRandom Gen{ 1234 };
    static const int Sizes[] = { 0, 1, 2, 3, 5, 15, 16, 17, 31, 32, 33, 100, 257, 1000, 4097, RtcppBig };

    for (int Size : Sizes)
    {
        for (int Shape = 0; Shape < 7; ++Shape)
        {
            RtcppFill(RtcppData, Size, Shape, Gen);

            /* Three independent sorts must agree */
            std::copy(RtcppData, RtcppData + Size, RtcppCopy);
            std::copy(RtcppData, RtcppData + Size, RtcppCopy2);
            std::copy(RtcppData, RtcppData + Size, RtcppCopy3);
            std::sort(RtcppCopy, RtcppCopy + Size);
            std::stable_sort(RtcppCopy2, RtcppCopy2 + Size);
            std::make_heap(RtcppCopy3, RtcppCopy3 + Size);
            RTCPP_CHECK(std::is_heap(RtcppCopy3, RtcppCopy3 + Size));
            std::sort_heap(RtcppCopy3, RtcppCopy3 + Size);
            RTCPP_CHECK(std::is_sorted(RtcppCopy, RtcppCopy + Size));
            RTCPP_CHECK(RtcppSameArray(RtcppCopy, RtcppCopy2, Size) && RtcppSameArray(RtcppCopy, RtcppCopy3, Size));

            if (Size <= 1000)
            {
                std::copy(RtcppData, RtcppData + Size, RtcppCopy2);
                RtcppReferenceSort(RtcppCopy2, Size, less<int>());
                RTCPP_CHECK(RtcppSameArray(RtcppCopy, RtcppCopy2, Size));
            }

            /* Descending, through ranges with a projection */
            std::copy(RtcppData, RtcppData + Size, RtcppCopy2);
            ranges::sort(RtcppCopy2, RtcppCopy2 + Size, {}, [](int Value) { return -Value; });
            RTCPP_CHECK(std::is_sorted(RtcppCopy2, RtcppCopy2 + Size, greater<>()));

            if (Size == 0)
                continue;

            /* nth_element and partial_sort against the sorted copy */
            for (int Probe = 0; Probe < 4; ++Probe)
            {
                const int Nth = Gen.Below(Size);
                std::copy(RtcppData, RtcppData + Size, RtcppCopy2);
                std::nth_element(RtcppCopy2, RtcppCopy2 + Nth, RtcppCopy2 + Size);
                const int Pivot = RtcppCopy2[Nth];
                RTCPP_CHECK(Pivot == RtcppCopy[Nth]);
                RTCPP_CHECK(std::all_of(RtcppCopy2, RtcppCopy2 + Nth, [Pivot](int Value) { return Value <= Pivot; }));
                RTCPP_CHECK(std::all_of(RtcppCopy2 + Nth, RtcppCopy2 + Size, [Pivot](int Value) { return Value >= Pivot; }));

                std::copy(RtcppData, RtcppData + Size, RtcppCopy2);
                ranges::partial_sort(RtcppCopy2, RtcppCopy2 + Nth, RtcppCopy2 + Size);
                RTCPP_CHECK(RtcppSameArray(RtcppCopy2, RtcppCopy, Nth));

                const int Room = Gen.Below(Size + 5);
                auto Partial = ranges::partial_sort_copy(RtcppData, RtcppData + Size, RtcppCopy3, RtcppCopy3 + Room);
                const int Written = Room < Size ? Room : Size;
                RTCPP_CHECK(Partial.out == RtcppCopy3 + Written && Partial.in == RtcppData + Size);
                RTCPP_CHECK(RtcppSameArray(RtcppCopy3, RtcppCopy, Written));
            }

            RTCPP_CHECK(std::is_sorted_until(RtcppData, RtcppData + Size) == ranges::is_sorted_until(RtcppData, RtcppData + Size));
            RTCPP_CHECK(*std::min_element(RtcppData, RtcppData + Size) == RtcppCopy[0]);
            RTCPP_CHECK(*ranges::max_element(RtcppData, RtcppData + Size) == RtcppCopy[Size - 1]);
            auto Extremes = std::minmax_element(RtcppData, RtcppData + Size);
            RTCPP_CHECK(*Extremes.first == RtcppCopy[0] && *Extremes.second == RtcppCopy[Size - 1]);
            RTCPP_CHECK(Extremes.first == std::min_element(RtcppData, RtcppData + Size));
            RTCPP_CHECK(std::find(Extremes.second + 1, RtcppData + Size, *Extremes.second) == RtcppData + Size);
        }
    }
}

RTCPP_TEST(AlgorithmStableSort)
{
    RtcppRandom Gen{ 77 };
    static const int Sizes[] = { 0, 1, 2, 16, 17, 40, 100, 333, 1024, 2500, RtcppBig };

    for (int Size : Sizes)
    {
        for (int Keys = 1; Keys <= 64; Keys *= 4)
        {
            for (int Index = 0; Index < Size; ++Index)
                RtcppPairs[Index] = { Gen.Below(Keys), Index };

            /* Reference: bucket by key keeping input order */
            int Fill = 0;
            for (int Key = 0; Key < Keys; ++Key)
            {
                for (int Index = 0; Index < Size; ++Index)
                {
                    if (RtcppPairs[Index].Key == Key)
                        RtcppPairs2[Fill++] = RtcppPairs[Index];
                }
            }

            std::stable_sort(RtcppPairs, RtcppPairs + Size, RtcppKeyLess());
            RTCPP_CHECK(RtcppSameArray(RtcppPairs, RtcppPairs2, Size));

            /* Back to input order through the recorded positions, then the ranges form */
            std::copy(RtcppPairs2, RtcppPairs2 + Size, RtcppPairs);
            for (int Index = 0; Index < Size; ++Index)
                RtcppPairs[RtcppPairs2[Index].Order] = RtcppPairs2[Index];
            auto End = ranges::stable_sort(RtcppPairs, RtcppPairs + Size, {}, &RtcppPair::Key);
            RTCPP_CHECK(End == RtcppPairs + Size && RtcppSameArray(RtcppPairs, RtcppPairs2, Size));

            /* The adaptive paths with small buffers and with none */
            static const ptrdiff_t Capacities[] = { 0, 1, 3, 17, 200 };
            auto Storage = std::get_temporary_buffer<RtcppPair>(200);
            RTCPP_CHECK(Storage.first != nullptr && Storage.second == 200);
            for (ptrdiff_t Capacity : Capacities)
            {
                for (int Index = 0; Index < Size; ++Index)
                    RtcppPairs[RtcppPairs2[Index].Order] = RtcppPairs2[Index];
                RtcppKeyLess Comp;
                std::_Rt_stable_sort_with(RtcppPairs, RtcppPairs + Size, static_cast<ptrdiff_t>(Size), Storage.first, Capacity,
                                          std::_Rt_make_order(Comp));
                RTCPP_CHECK(RtcppSameArray(RtcppPairs, RtcppPairs2, Size));
            }
            std::return_temporary_buffer(Storage.first);
        }
    }
}

RTCPP_TEST(AlgorithmMerge)
{
    RtcppRandom Gen{ 4242 };
    for (int Round = 0; Round < 300; ++Round)
    {
        const int Count1 = Gen.Below(200);
        const int Count2 = Round % 10 == 0 ? 0 : Gen.Below(200);
        const int Total = Count1 + Count2;
        const int Keys = 1 + Gen.Below(30);
        for (int Index = 0; Index < Total; ++Index)
            RtcppPairs[Index] = { Gen.Below(Keys), Index };
        std::stable_sort(RtcppPairs, RtcppPairs + Count1, RtcppKeyLess());
        std::stable_sort(RtcppPairs + Count1, RtcppPairs + Total, RtcppKeyLess());

        /* Reference: stable sort of the concatenation equals the stable merge */
        std::copy(RtcppPairs, RtcppPairs + Total, RtcppPairs2);
        RtcppReferenceSort(RtcppPairs2, Total, RtcppKeyLess());

        RtcppPair Merged[400];
        RtcppPair *End = std::merge(RtcppPairs, RtcppPairs + Count1, RtcppPairs + Count1, RtcppPairs + Total, Merged, RtcppKeyLess());
        RTCPP_CHECK(End == Merged + Total && RtcppSameArray(Merged, RtcppPairs2, Total));

        auto Ranged = ranges::merge(RtcppPairs, RtcppPairs + Count1, RtcppPairs + Count1, RtcppPairs + Total, Merged, {},
                                    &RtcppPair::Key, &RtcppPair::Key);
        RTCPP_CHECK(Ranged.in1 == RtcppPairs + Count1 && Ranged.out == Merged + Total);
        RTCPP_CHECK(RtcppSameArray(Merged, RtcppPairs2, Total));

        RtcppPair Work[400];
        std::copy(RtcppPairs, RtcppPairs + Total, Work);
        std::inplace_merge(Work, Work + Count1, Work + Total, RtcppKeyLess());
        RTCPP_CHECK(RtcppSameArray(Work, RtcppPairs2, Total));

        std::copy(RtcppPairs, RtcppPairs + Total, Work);
        ranges::inplace_merge(RtcppBidi<RtcppPair>{ Work }, RtcppBidi<RtcppPair>{ Work + Count1 }, RtcppBidi<RtcppPair>{ Work + Total },
                              {}, &RtcppPair::Key);
        RTCPP_CHECK(RtcppSameArray(Work, RtcppPairs2, Total));

        /* No buffer: rotations only */
        std::copy(RtcppPairs, RtcppPairs + Total, Work);
        RtcppKeyLess Comp;
        std::_Rt_merge_adaptive(Work, Work + Count1, Work + Total, static_cast<ptrdiff_t>(Count1), static_cast<ptrdiff_t>(Count2),
                                static_cast<RtcppPair *>(nullptr), 0, std::_Rt_make_order(Comp));
        RTCPP_CHECK(RtcppSameArray(Work, RtcppPairs2, Total));
    }
}

RTCPP_TEST(AlgorithmSetOperations)
{
    RtcppRandom Gen{ 31337 };
    for (int Round = 0; Round < 300; ++Round)
    {
        const int Count1 = Gen.Below(60);
        const int Count2 = Gen.Below(60);
        const int Keys = 1 + Gen.Below(20);
        int Left[60], Right[60];
        for (int Index = 0; Index < Count1; ++Index)
            Left[Index] = Gen.Below(Keys);
        for (int Index = 0; Index < Count2; ++Index)
            Right[Index] = Gen.Below(Keys);
        std::sort(Left, Left + Count1);
        std::sort(Right, Right + Count2);

        /* Multiset arithmetic on counts is the reference */
        int Have1[20] = {}, Have2[20] = {};
        for (int Index = 0; Index < Count1; ++Index)
            Have1[Left[Index]]++;
        for (int Index = 0; Index < Count2; ++Index)
            Have2[Right[Index]]++;

        int Out[120];
        int Expected[120];
        auto Build = [&Expected](auto Rule) {
            int Fill = 0;
            for (int Key = 0; Key < 20; ++Key)
            {
                for (int Times = Rule(Key); Times > 0; --Times)
                    Expected[Fill++] = Key;
            }
            return Fill;
        };

        int Size = Build([&](int Key) { return Have1[Key] > Have2[Key] ? Have1[Key] : Have2[Key]; });
        RTCPP_CHECK(std::set_union(Left, Left + Count1, Right, Right + Count2, Out) == Out + Size && RtcppSameArray(Out, Expected, Size));

        Size = Build([&](int Key) { return Have1[Key] < Have2[Key] ? Have1[Key] : Have2[Key]; });
        auto Common = ranges::set_intersection(Left, Left + Count1, Right, Right + Count2, Out);
        RTCPP_CHECK(Common.out == Out + Size && RtcppSameArray(Out, Expected, Size));
        RTCPP_CHECK(Common.in1 == Left + Count1 && Common.in2 == Right + Count2);

        Size = Build([&](int Key) { return Have1[Key] > Have2[Key] ? Have1[Key] - Have2[Key] : 0; });
        RTCPP_CHECK(std::set_difference(Left, Left + Count1, Right, Right + Count2, Out) == Out + Size && RtcppSameArray(Out, Expected, Size));

        Size = Build([&](int Key) { return Have1[Key] > Have2[Key] ? Have1[Key] - Have2[Key] : Have2[Key] - Have1[Key]; });
        auto Symmetric = ranges::set_symmetric_difference(Left, Left + Count1, Right, Right + Count2, Out);
        RTCPP_CHECK(Symmetric.out == Out + Size && RtcppSameArray(Out, Expected, Size));

        bool Contains = true;
        for (int Key = 0; Key < 20; ++Key)
            Contains = Contains && Have2[Key] <= Have1[Key];
        RTCPP_CHECK(std::includes(Left, Left + Count1, Right, Right + Count2) == Contains);
        RTCPP_CHECK(ranges::includes(Left, Left + Count1, Right, Right + Count2) == Contains);

        /* Binary search over the sorted left side */
        for (int Key = -1; Key <= Keys; ++Key)
        {
            int Below = 0;
            for (int Index = 0; Index < Count1; ++Index)
                Below += Left[Index] < Key;
            const int Matches = Key >= 0 && Key < 20 ? Have1[Key] : 0;
            RTCPP_CHECK(std::lower_bound(Left, Left + Count1, Key) == Left + Below);
            RTCPP_CHECK(std::upper_bound(Left, Left + Count1, Key) == Left + Below + Matches);
            auto Run = std::equal_range(Left, Left + Count1, Key);
            RTCPP_CHECK(Run.first == Left + Below && Run.second == Left + Below + Matches);
            RTCPP_CHECK(std::binary_search(Left, Left + Count1, Key) == (Matches > 0));
            auto ForwardRun = ranges::equal_range(RtcppForward<int>{ Left }, RtcppForward<int>{ Left + Count1 }, Key);
            RTCPP_CHECK(ForwardRun.begin().Where == Left + Below && ForwardRun.end().Where == Left + Below + Matches);
            RTCPP_CHECK(ranges::upper_bound(Left, Left + Count1, Key) == Left + Below + Matches);
        }
    }
}

RTCPP_TEST(AlgorithmHeapAndPermutations)
{
    RtcppRandom Gen{ 8 };
    int Heap[300];
    for (int Round = 0; Round < 50; ++Round)
    {
        int Size = 0;
        for (int Step = 0; Step < 300; ++Step)
        {
            if (Size == 0 || Gen.Below(3) != 0)
            {
                Heap[Size++] = Gen.Below(100);
                std::push_heap(Heap, Heap + Size);
            }
            else
            {
                const int Top = *std::max_element(Heap, Heap + Size);
                RTCPP_CHECK(Heap[0] == Top);
                ranges::pop_heap(Heap, Heap + Size);
                RTCPP_CHECK(Heap[--Size] == Top);
            }
            RTCPP_CHECK(std::is_heap(Heap, Heap + Size) && ranges::is_heap_until(Heap, Heap + Size) == Heap + Size);
        }
    }

    int Broken[] = { 9, 5, 8, 6, 1 };
    RTCPP_CHECK(std::is_heap_until(Broken, Broken + 5) == Broken + 3);

    /* next_permutation visits all n! orders in increasing order, then wraps */
    int Perm[6] = { 1, 2, 3, 4, 5, 6 };
    int Previous[6];
    int Count = 1;
    for (;;)
    {
        std::copy(Perm, Perm + 6, Previous);
        if (!std::next_permutation(Perm, Perm + 6))
            break;
        RTCPP_CHECK(std::lexicographical_compare(Previous, Previous + 6, Perm, Perm + 6));
        ++Count;
    }
    RTCPP_CHECK(Count == 720 && Perm[0] == 1 && Perm[5] == 6);

    int Multi[] = { 1, 1, 2, 2 };
    Count = 1;
    while (std::next_permutation(RtcppBidi<int>{ Multi }, RtcppBidi<int>{ Multi + 4 }))
        ++Count;
    RTCPP_CHECK(Count == 6);

    int Down[] = { 3, 2, 1 };
    Count = 1;
    while (ranges::prev_permutation(Down).found)
        ++Count;
    RTCPP_CHECK(Count == 6 && Down[0] == 3 && Down[2] == 1);
}

RTCPP_TEST(AlgorithmIntrosortAdversary)
{
    /* Quadratic quicksort would need on the order of n * n / 4 comparisons here */
    static int Items[RtcppBig];
    static int Values[RtcppBig];
    const int Count = RtcppBig;

    for (int Pass = 0; Pass < 2; ++Pass)
    {
        RtcppAdversary Adversary{ Values, Count, 0, 0, 0 };
        for (int Index = 0; Index < Count; ++Index)
        {
            Items[Index] = Index;
            Values[Index] = Count;
        }

        auto Less = [&Adversary](int Left, int Right) { return Adversary.Less(Left, Right); };
        if (Pass == 0)
            std::sort(Items, Items + Count, Less);
        else
            std::nth_element(Items, Items + Count / 2, Items + Count, Less);

        long long Bound = 0;
        for (int Size = Count; Size > 1; Size /= 2)
            Bound += 12LL * Count;
        RTCPP_CHECK(Adversary.Comparisons < Bound);

        if (Pass == 0)
        {
            for (int Index = 1; Index < Count; ++Index)
                RTCPP_CHECK(Values[Items[Index - 1]] <= Values[Items[Index]]);
        }
    }
}

RTCPP_TEST(AlgorithmExceptionSafety)
{
    RtcppRandom Gen{ 2024 };
    alignas(RtcppItem) static unsigned char Storage[sizeof(RtcppItem) * 400];
    RtcppItem *Items = reinterpret_cast<RtcppItem *>(Storage);
    const int Count = 400;
    auto KeyLess = [](const RtcppItem &Left, const RtcppItem &Right) { return Left.Key < Right.Key; };

    for (int Budget = 0; Budget <= 6000; Budget += 250)
    {
        for (int Which = 0; Which < 5; ++Which)
        {
            for (int Index = 0; Index < Count; ++Index)
                std::construct_at(Items + Index, Gen.Below(50), Index);
            if (Which == 2)
            {
                std::stable_sort(Items, Items + Count / 3, KeyLess);
                std::stable_sort(Items + Count / 3, Items + Count, KeyLess);
            }

            const int Live = RtcppAlgoLive;
            int Remaining = Budget;
            bool Threw = false;
            try
            {
                switch (Which)
                {
                case 0:
                    std::stable_sort(Items, Items + Count, RtcppThrowingLess{ &Remaining });
                    break;
                case 1:
                    std::sort(Items, Items + Count, RtcppThrowingLess{ &Remaining });
                    break;
                case 2:
                    std::inplace_merge(Items, Items + Count / 3, Items + Count, RtcppThrowingLess{ &Remaining });
                    break;
                case 3:
                    std::stable_partition(Items, Items + Count, RtcppThrowingTest{ &Remaining });
                    break;
                default:
                    ranges::stable_sort(Items, Items + Count, RtcppThrowingLess{ &Remaining });
                    break;
                }
            }
            catch (int Code)
            {
                Threw = Code == 7;
            }

            RTCPP_CHECK(RtcppAlgoLive == Live);
            RTCPP_CHECK(RtcppIdsArePermutation(Items, Count));
            if (!Threw && Which != 3)
                RTCPP_CHECK(std::is_sorted(Items, Items + Count, KeyLess));
            if (Budget == 0)
                RTCPP_CHECK(Threw);
            std::destroy(Items, Items + Count);
        }
    }
    RTCPP_CHECK(RtcppAlgoLive == 0);
}

RTCPP_TEST(AlgorithmMinMax)
{
    int Values[] = { 4, 1, 7, 1, 7, 3 };
    RTCPP_CHECK(std::min(3, 4) == 3 && std::max(3, 4) == 4 && std::min({ 5, 2, 8 }) == 2 && std::max({ 5, 2, 8 }) == 8);
    auto Pair = std::minmax(9, 2);
    RTCPP_CHECK(Pair.first == 2 && Pair.second == 9);
    auto Listed = std::minmax({ 3, 9, 1, 9, 1 });
    RTCPP_CHECK(Listed.first == 1 && Listed.second == 9);
    RTCPP_CHECK(std::clamp(5, 1, 3) == 3 && std::clamp(-5, 1, 3) == 1 && std::clamp(2, 1, 3) == 2);

    /* Equal elements: min picks the first, max_element the first, minmax the last largest */
    auto Extremes = ranges::minmax_element(Values);
    RTCPP_CHECK(Extremes.min == Values + 1 && Extremes.max == Values + 4);
    RTCPP_CHECK(ranges::max_element(Values) == Values + 2 && ranges::min_element(Values) == Values + 1);

    RtcppPair First{ 1, 0 }, Second{ 1, 1 };
    RTCPP_CHECK(&ranges::min(First, Second, {}, &RtcppPair::Key) == &First && &ranges::max(First, Second, {}, &RtcppPair::Key) == &First);
    RTCPP_CHECK(&std::min(First, Second, RtcppKeyLess()) == &First && &std::max(First, Second, RtcppKeyLess()) == &First);
    auto Ordered = ranges::minmax(First, Second, {}, &RtcppPair::Key);
    RTCPP_CHECK(&Ordered.min == &First && &Ordered.max == &Second);

    /* Single pass input ranges copy values out */
    auto Input = ranges::subrange(RtcppInput{ Values }, RtcppInput{ std::end(Values) });
    RTCPP_CHECK(ranges::min(Input) == 1 && ranges::max(Input) == 7);
    auto InputPair = ranges::minmax(Input);
    RTCPP_CHECK(InputPair.min == 1 && InputPair.max == 7);
    int Odd[] = { 5, 3, 8, 3, 8 };
    auto OddPair = ranges::minmax(ranges::subrange(RtcppInput{ Odd }, RtcppInput{ std::end(Odd) }));
    RTCPP_CHECK(OddPair.min == 3 && OddPair.max == 8);
    RTCPP_CHECK(ranges::clamp(10, 3, 1, {}, [](int Value) { return -Value; }) == 3);
}

RTCPP_TEST(AlgorithmPolicies)
{
    int Values[64];
    for (int Index = 0; Index < 64; ++Index)
        Values[Index] = (Index * 37) % 64;

    std::sort(execution::par, Values, Values + 64);
    RTCPP_CHECK(std::is_sorted(execution::seq, Values, Values + 64) && Values[63] == 63);
    std::stable_sort(execution::par_unseq, Values, Values + 64, greater<>());
    RTCPP_CHECK(Values[0] == 63);
    RTCPP_CHECK(std::find(execution::unseq, Values, Values + 64, 10) == Values + 53);
    RTCPP_CHECK(std::count_if(execution::par, Values, Values + 64, [](int Value) { return Value < 8; }) == 8);

    int Sum = 0;
    std::for_each(execution::seq, Values, Values + 4, [&Sum](int Value) { Sum += Value; });
    RTCPP_CHECK(Sum == 63 + 62 + 61 + 60);
    int Out[64];
    RTCPP_CHECK(std::copy(execution::par, Values, Values + 64, Out) == Out + 64 && Out[1] == 62);
    RTCPP_CHECK(std::transform(execution::par, Values, Values + 2, Values, Out, [](int Left, int Right) { return Left + Right; }) == Out + 2);
    RTCPP_CHECK(Out[0] == 126 && !std::equal(execution::par, Values, Values + 64, Out + 0, Out + 64));
    RTCPP_CHECK(std::mismatch(execution::seq, Values, Values + 64, Out).first == Values);
    std::reverse(execution::par, Values, Values + 64);
    RTCPP_CHECK(std::is_sorted(execution::par, Values, Values + 64));
    std::nth_element(execution::par, Values, Values + 5, Values + 64);
    RTCPP_CHECK(Values[5] == 5);
    RTCPP_CHECK(*std::max_element(execution::par, Values, Values + 64) == 63);
    RTCPP_CHECK(std::unique(execution::par, Values, Values + 64) == Values + 64);
}

RTCPP_TEST(AlgorithmTemporaryBuffer)
{
    auto Buffer = std::get_temporary_buffer<double>(1000);
    RTCPP_CHECK(Buffer.first != nullptr && Buffer.second == 1000);
    std::return_temporary_buffer(Buffer.first);

    auto Empty = std::get_temporary_buffer<int>(0);
    RTCPP_CHECK(Empty.first == nullptr && Empty.second == 0);
    std::return_temporary_buffer(Empty.first);

    /* A request no allocator can meet shrinks until it fits or gives up cleanly */
    auto Huge = std::get_temporary_buffer<char>(static_cast<ptrdiff_t>(static_cast<size_t>(-1) / 4));
    RTCPP_CHECK(Huge.second >= 0 && (Huge.first != nullptr || Huge.second == 0));
    std::return_temporary_buffer(Huge.first);

    struct alignas(64) RtcppWide
    {
        char Bytes[64];
    };
    auto Wide = std::get_temporary_buffer<RtcppWide>(10);
    RTCPP_CHECK(Wide.first != nullptr && reinterpret_cast<size_t>(Wide.first) % 64 == 0);
    std::return_temporary_buffer(Wide.first);
}
