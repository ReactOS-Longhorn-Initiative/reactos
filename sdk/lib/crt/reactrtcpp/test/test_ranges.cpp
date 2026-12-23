/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <ranges>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ranges>
#include <array>
#include <forward_list>
#include <list>
#include <map>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <version>
#include "rtcpptest.h"

using namespace std;

namespace
{
/* Compares any range against a list, element by element */
template <class _Range, class _Ty>
constexpr bool
RtcppSame(
    _Range &&Source,
    initializer_list<_Ty> Expected)
{
    auto Want = Expected.begin();
    for (auto &&Element : Source)
    {
        if (Want == Expected.end() || !(Element == *Want))
            return false;
        ++Want;
    }
    return Want == Expected.end();
}

template <class _Range>
vector<int>
RtcppCollect(
    _Range &&Source)
{
    vector<int> Result;
    for (auto &&Element : Source)
        Result.push_back(static_cast<int>(Element));
    return Result;
}

/* 64 bit LCG for the differential checks */
struct RtcppLcg
{
    unsigned long long State;

    int
    Below(
        int Bound)
    {
        State = State * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<int>((State >> 33) % static_cast<unsigned long long>(Bound));
    }
};

/* Marks where an int array ends, so ranges over it are random access but not common or sized */
struct RtcppEndAt
{
    const int *Stop = nullptr;

    friend constexpr bool
    operator==(
        const int *Where,
        const RtcppEndAt &End)
    {
        return Where == End.Stop;
    }
};

/* A view whose const and non-const iterators differ, to reach the cross-const sentinel comparisons */
template <bool _Sized>
struct RtcppSplitView : ranges::view_base
{
    int *First = nullptr;
    int *Last = nullptr;

    struct Sentinel
    {
        const int *Stop = nullptr;

        friend constexpr bool
        operator==(
            const int *Where,
            const Sentinel &End)
        {
            return Where == End.Stop;
        }

        friend constexpr ptrdiff_t
        operator-(
            const int *Where,
            const Sentinel &End)
            requires _Sized
        {
            return Where - End.Stop;
        }

        friend constexpr ptrdiff_t
        operator-(
            const Sentinel &End,
            const int *Where)
            requires _Sized
        {
            return End.Stop - Where;
        }
    };

    constexpr int *begin() { return First; }
    constexpr const int *begin() const { return First; }
    constexpr Sentinel end() const { return Sentinel{ Last }; }
};

/* A copyable predicate that counts its calls through a pointer */
struct RtcppCountingEven
{
    int *Calls = nullptr;

    constexpr bool
    operator()(
        int Value) const
    {
        ++*Calls;
        return Value % 2 == 0;
    }
};

/* A predicate with no default constructor; P2325 still lets filter_view over it be a view */
struct RtcppBelow
{
    int Limit;

    constexpr explicit RtcppBelow(
        int Value)
        : Limit(Value)
    {
    }

    constexpr bool
    operator()(
        int Value) const
    {
        return Value < Limit;
    }
};

/* Copy constructible but not assignable, with a throwing copy, so copyable-box keeps an engaged flag */
struct RtcppStubbornFn
{
    int Offset;

    explicit RtcppStubbornFn(
        int Value)
        : Offset(Value)
    {
    }

    RtcppStubbornFn(
        const RtcppStubbornFn &Other) noexcept(false)
        : Offset(Other.Offset)
    {
    }

    RtcppStubbornFn &operator=(const RtcppStubbornFn &) = delete;

    int
    operator()(
        int Value) const
    {
        return Value + Offset;
    }
};

constexpr int
RtcppConstexprPipeline()
{
    int Sum = 0;
    for (int Value : views::iota(1, 11) | views::filter([](int Item) { return Item % 3 != 0; }) |
                         views::transform([](int Item) { return Item * Item; }) | views::reverse | views::take(4))
        Sum += Value;
    return Sum;
}

constexpr bool
RtcppConstexprViews()
{
    int Values[] = { 5, 1, 4, 1, 3 };
    int Grid[3][2] = { { 1, 2 }, { 3, 4 }, { 5, 6 } };
    pair<int, char> Pairs[] = { { 1, 'a' }, { 2, 'b' } };

    bool Good = RtcppSame(Values | views::drop(1) | views::take(3), { 1, 4, 1 });
    Good = Good && RtcppSame(Grid | views::join, { 1, 2, 3, 4, 5, 6 });
    Good = Good && RtcppSame(Pairs | views::keys, { 1, 2 }) && RtcppSame(Pairs | views::values, { 'a', 'b' });
    Good = Good && RtcppSame(views::single(7), { 7 }) && views::empty<int>.size() == 0;
    Good = Good && RtcppSame(Values | views::take_while([](int Item) { return Item > 2; }), { 5 });
    Good = Good && RtcppSame(Values | views::drop_while([](int Item) { return Item > 2; }), { 1, 4, 1, 3 });
    Good = Good && RtcppSame(views::counted(Values + 1, 2), { 1, 4 });
    Good = Good && ranges::distance(views::iota(0) | views::take(5) | views::common) == 5;

    string_view Text = "ab,c,,d";
    int Pieces = 0;
    for (auto Piece : Text | views::split(','))
        Pieces += static_cast<int>(ranges::distance(Piece)) + 10;
    Good = Good && Pieces == 44;

    int Lazy = 0;
    for (auto Piece : Text | views::lazy_split(','))
    {
        for (char Letter : Piece)
            Lazy += Letter - 'a' + 1;
        Lazy += 100;
    }
    Good = Good && Lazy == 410;
    return Good;
}

using RtcppVec = vector<int>;
using RtcppRef = ranges::ref_view<RtcppVec>;
using RtcppEvenFn = bool (*)(int);
using RtcppTwiceFn = int (*)(int);
using RtcppIota = ranges::iota_view<int, int>;
using RtcppFilter = ranges::filter_view<RtcppRef, RtcppEvenFn>;
using RtcppTransform = ranges::transform_view<RtcppRef, RtcppTwiceFn>;
using RtcppJoin = ranges::join_view<ranges::ref_view<vector<RtcppVec>>>;
using RtcppSplit = ranges::split_view<string_view, ranges::single_view<char>>;
using RtcppLazySplit = ranges::lazy_split_view<string_view, ranges::single_view<char>>;
using RtcppListTake = ranges::take_view<ranges::ref_view<list<int>>>;

template <class _Iter>
concept RtcppHasCategory = requires { typename _Iter::iterator_category; };

constexpr bool
RtcppConstexprPrvalueJoin()
{
    int Sum = 0;
    for (int Value : views::iota(0, 4) | views::transform([](int Count) { return views::iota(0, Count); }) | views::join)
        Sum += Value + 1;
    return Sum == 10;
}
}

/* Concepts, borrowing and the types the views:: objects pick */

static_assert(ranges::viewable_range<RtcppVec &> && ranges::viewable_range<RtcppVec>);
static_assert(!ranges::viewable_range<const RtcppVec> && ranges::viewable_range<const RtcppVec &>);
static_assert(!ranges::viewable_range<initializer_list<int>> && ranges::viewable_range<initializer_list<int> &>);
static_assert(ranges::viewable_range<string_view> && !ranges::viewable_range<int>);

static_assert(same_as<views::all_t<RtcppVec &>, RtcppRef>);
static_assert(same_as<views::all_t<RtcppVec>, ranges::owning_view<RtcppVec>>);
static_assert(same_as<views::all_t<string_view &>, string_view>);
static_assert(same_as<views::all_t<const RtcppVec &>, ranges::ref_view<const RtcppVec>>);

static_assert(ranges::view<ranges::empty_view<int>> && ranges::view<ranges::single_view<int>>);
static_assert(ranges::view<ranges::iota_view<int, int>> && ranges::view<RtcppRef>);
static_assert(ranges::view<ranges::owning_view<RtcppVec>> && !copyable<ranges::owning_view<RtcppVec>>);
static_assert(!default_initializable<RtcppRef>, "P2325 removed ref_view's default constructor");
static_assert(ranges::view<ranges::filter_view<RtcppRef, RtcppBelow>> && !default_initializable<ranges::filter_view<RtcppRef, RtcppBelow>>);
static_assert(default_initializable<ranges::filter_view<ranges::iota_view<int, int>, RtcppEvenFn>>);
static_assert(ranges::view<ranges::istream_view<int>> && !default_initializable<ranges::istream_view<int>>);
static_assert(!default_initializable<ranges::iterator_t<ranges::istream_view<int>>> && !copyable<ranges::iterator_t<ranges::istream_view<int>>>);

/* Feature-test macros for what this file covers */
static_assert(__cpp_lib_ranges == 202110L && __cpp_lib_concepts == 202002L && __cpp_lib_span == 202002L);
#ifdef __cpp_lib_boyer_moore_searcher
#error the searchers are not implemented
#endif

static_assert(ranges::borrowed_range<ranges::empty_view<int>> && ranges::borrowed_range<ranges::iota_view<int, int>>);
static_assert(ranges::borrowed_range<RtcppRef> && !ranges::borrowed_range<ranges::owning_view<RtcppVec>>);
static_assert(ranges::borrowed_range<ranges::owning_view<string_view>>);
static_assert(!ranges::borrowed_range<ranges::single_view<int>>);
static_assert(ranges::borrowed_range<ranges::take_view<RtcppRef>> && !ranges::borrowed_range<ranges::take_view<ranges::owning_view<RtcppVec>>>);
static_assert(ranges::borrowed_range<ranges::drop_view<RtcppRef>> && ranges::borrowed_range<ranges::drop_while_view<RtcppRef, RtcppEvenFn>>);
static_assert(ranges::borrowed_range<ranges::reverse_view<RtcppRef>> && ranges::borrowed_range<ranges::elements_view<ranges::ref_view<vector<pair<int, int>>>, 0>>);
static_assert(ranges::borrowed_range<ranges::common_view<ranges::take_view<ranges::iota_view<int>>>>);
static_assert(!ranges::borrowed_range<ranges::filter_view<RtcppRef, RtcppEvenFn>> && !ranges::borrowed_range<ranges::transform_view<RtcppRef, RtcppTwiceFn>>);
static_assert(!ranges::borrowed_range<ranges::take_while_view<RtcppRef, RtcppEvenFn>> && !ranges::borrowed_range<ranges::join_view<ranges::ref_view<vector<RtcppVec>>>>);

/* Iterator strength, sizes and common-ness */

static_assert(ranges::random_access_range<RtcppIota> && ranges::sized_range<RtcppIota> && ranges::common_range<RtcppIota>);
static_assert(!ranges::common_range<ranges::iota_view<int>> && !ranges::sized_range<ranges::iota_view<int>>);
static_assert(ranges::bidirectional_range<RtcppFilter> && !ranges::random_access_range<RtcppFilter> && ranges::common_range<RtcppFilter>);
static_assert(!ranges::sized_range<RtcppFilter> && !ranges::range<const RtcppFilter>);
static_assert(ranges::forward_range<ranges::filter_view<ranges::ref_view<forward_list<int>>, RtcppEvenFn>>);
static_assert(ranges::random_access_range<RtcppTransform> && ranges::sized_range<RtcppTransform> && ranges::random_access_range<const RtcppTransform>);
static_assert(ranges::bidirectional_range<RtcppJoin> && ranges::common_range<RtcppJoin> && ranges::range<const RtcppJoin>);
static_assert(ranges::forward_range<RtcppSplit> && !ranges::range<const RtcppSplit> && ranges::common_range<RtcppSplit>);
static_assert(ranges::forward_range<RtcppLazySplit> && ranges::forward_range<const RtcppLazySplit>);
static_assert(ranges::bidirectional_range<RtcppListTake> && ranges::sized_range<RtcppListTake> && !ranges::common_range<RtcppListTake>);
static_assert(ranges::random_access_range<ranges::drop_view<RtcppRef>> && ranges::range<const ranges::drop_view<RtcppRef>>);
static_assert(!ranges::range<const ranges::drop_view<ranges::ref_view<list<int>>>>, "drop_view const needs random access and sized");
static_assert(!ranges::range<const ranges::drop_while_view<RtcppRef, RtcppEvenFn>>);
static_assert(ranges::random_access_range<ranges::reverse_view<RtcppRef>> && ranges::range<const ranges::reverse_view<RtcppRef>>);
static_assert(ranges::common_range<ranges::common_view<ranges::take_view<ranges::iota_view<int>>>>);
static_assert(ranges::input_range<ranges::istream_view<int>> && !ranges::forward_range<ranges::istream_view<int>>);
static_assert(ranges::contiguous_range<ranges::single_view<int>> && ranges::contiguous_range<ranges::empty_view<int>>);
static_assert(ranges::contiguous_range<RtcppRef> && ranges::contiguous_range<ranges::owning_view<RtcppVec>>);

/* iterator_category follows P2259 and the per-view rules */

static_assert(same_as<ranges::iterator_t<RtcppIota>::iterator_category, input_iterator_tag>);
static_assert(same_as<ranges::iterator_t<RtcppIota>::iterator_concept, random_access_iterator_tag>);
static_assert(same_as<ranges::range_difference_t<RtcppIota>, long long> && same_as<ranges::range_difference_t<ranges::iota_view<short, short>>, int>);
static_assert(same_as<ranges::iterator_t<RtcppFilter>::iterator_category, bidirectional_iterator_tag>);
static_assert(same_as<ranges::iterator_t<RtcppTransform>::iterator_category, input_iterator_tag>, "prvalue results are input only");
static_assert(same_as<ranges::iterator_t<ranges::transform_view<RtcppRef, int &(*)(int &)>>::iterator_category, random_access_iterator_tag>);
static_assert(!RtcppHasCategory<ranges::iterator_t<ranges::transform_view<ranges::istream_view<int>, RtcppTwiceFn>>>);
static_assert(!RtcppHasCategory<ranges::iterator_t<ranges::filter_view<ranges::istream_view<int>, RtcppEvenFn>>>);
static_assert(same_as<ranges::iterator_t<RtcppJoin>::iterator_category, bidirectional_iterator_tag>);
static_assert(same_as<ranges::iterator_t<RtcppSplit>::iterator_category, input_iterator_tag>);
static_assert(same_as<ranges::iterator_t<RtcppLazySplit>::iterator_category, input_iterator_tag>);
static_assert(same_as<ranges::iterator_t<ranges::range_reference_t<RtcppLazySplit>>::iterator_category, forward_iterator_tag>);
static_assert(same_as<ranges::iterator_t<ranges::elements_view<ranges::ref_view<vector<pair<int, int>>>, 1>>::iterator_category, random_access_iterator_tag>);
static_assert(same_as<ranges::range_value_t<RtcppSplit>, ranges::subrange<const char *>>);

/* The views:: objects return the cheapest view that does the job */
static_assert(same_as<decltype(views::take(declval<span<int, 4>>(), 2)), span<int>>);
static_assert(same_as<decltype(views::take(declval<string_view>(), 2)), string_view>);
static_assert(same_as<decltype(views::take(views::iota(0, 9), 2)), RtcppIota>);
static_assert(same_as<decltype(views::take(views::empty<int>, 2)), ranges::empty_view<int>>);
static_assert(same_as<decltype(views::take(declval<RtcppVec &>(), 2)), ranges::take_view<RtcppRef>>);
static_assert(same_as<decltype(views::drop(declval<span<int>>(), 2)), span<int>>);
static_assert(same_as<decltype(views::drop(views::iota(0, 9), 2)), RtcppIota>);
static_assert(same_as<decltype(views::drop(declval<ranges::subrange<int *>>(), 2)), ranges::subrange<int *>>);
static_assert(same_as<decltype(views::reverse(declval<ranges::reverse_view<RtcppRef>>())), RtcppRef>);
static_assert(same_as<decltype(views::reverse(declval<ranges::subrange<reverse_iterator<int *>>>())), ranges::subrange<int *>>);
static_assert(same_as<decltype(views::common(declval<RtcppVec &>())), RtcppRef>);
static_assert(same_as<decltype(views::counted(declval<int *>(), 3)), span<int>>);
static_assert(same_as<decltype(views::counted(declval<list<int>::iterator>(), 3)), ranges::subrange<counted_iterator<list<int>::iterator>, default_sentinel_t>>);
static_assert(same_as<decltype(views::single(1)), ranges::single_view<int>>);
static_assert(same_as<decltype(views::join(declval<vector<RtcppVec> &>())), RtcppJoin>);
static_assert(same_as<decltype(views::istream<int>(declval<istringstream &>())), ranges::istream_view<int>>);

/* Adaptors that do not apply are rejected rather than failing inside */
static_assert(!invocable<decltype(views::filter), int, RtcppEvenFn>);
static_assert(!invocable<decltype(views::reverse), forward_list<int> &>);
static_assert(!invocable<decltype(views::split), ranges::istream_view<int>, int>);
static_assert(!invocable<decltype(views::take), RtcppVec &, string>);
static_assert(!invocable<decltype(views::join), RtcppVec &>);
static_assert(invocable<decltype(views::all), RtcppVec> && !invocable<decltype(views::all), initializer_list<int>>);

/* Constant evaluation */
static_assert(RtcppConstexprPipeline() == 100 + 64 + 49 + 25);
static_assert(RtcppConstexprViews());
static_assert(RtcppConstexprPrvalueJoin());
static_assert(views::iota(-5, 5).size() == 10 && views::iota(0u, 7u).size() == 7);

RTCPP_TEST(RangesFactories)
{
    ranges::empty_view<int> Nothing;
    RTCPP_CHECK(Nothing.begin() == nullptr && Nothing.size() == 0 && Nothing.empty() && Nothing.data() == nullptr);

    ranges::single_view<string> One(in_place, 3, 'x');
    RTCPP_CHECK(One.size() == 1 && *One.begin() == "xxx" && One.end() - One.begin() == 1 && One.front() == "xxx");
    const ranges::single_view<string> &Fixed = One;
    RTCPP_CHECK(Fixed.data() == One.data() && !Fixed.empty());
    ranges::single_view<int> Default;
    RTCPP_CHECK(*Default.data() == 0);

    auto Count = views::iota(3, 8);
    RTCPP_CHECK(RtcppSame(Count, { 3, 4, 5, 6, 7 }) && Count.size() == 5 && Count[2] == 5 && Count.back() == 7);
    auto First = Count.begin();
    RTCPP_CHECK(*(First + 3) == 6 && *(3 + First) == 6 && (First + 4) - First == 4 && First[1] == 4);
    RTCPP_CHECK(First < First + 1 && (First <=> First + 1) < 0 && *--(First + 2) == 4);
    auto Stepped = First;
    Stepped += 2;
    Stepped -= 1;
    RTCPP_CHECK(*Stepped == 4 && *(Stepped - 1) == 3);

    auto Unsigned = views::iota(2u, 6u);
    auto UFirst = Unsigned.begin();
    auto ULast = Unsigned.end();
    RTCPP_CHECK(UFirst - ULast == -4 && ULast - UFirst == 4 && *(ULast - 4) == 2u && Unsigned.size() == 4);

    RTCPP_CHECK(views::iota(-3, 2).size() == 5 && views::iota(static_cast<short>(-2), static_cast<short>(3)).size() == 5);
    RTCPP_CHECK(RtcppSame(views::iota(10) | views::take(3), { 10, 11, 12 }));

    /* Bounded by a sentinel of another type */
    auto Mixed = views::iota(0, 4LL);
    RTCPP_CHECK(RtcppSame(Mixed, { 0, 1, 2, 3 }) && Mixed.size() == 4);

    /* iota over iterators */
    int Values[] = { 4, 5, 6 };
    auto Pointers = views::iota(Values + 0, Values + 3);
    RTCPP_CHECK(Pointers.size() == 3 && *Pointers[1] == 5);

    /* The (iterator, sentinel) constructor */
    ranges::iota_view<int, int> Again(Count.begin() + 1, Count.end());
    RTCPP_CHECK(RtcppSame(Again, { 4, 5, 6, 7 }));
}

RTCPP_TEST(RangesIstream)
{
    istringstream Input("1 2 3 x 4");
    int Sum = 0;
    for (int Value : views::istream<int>(Input))
        Sum += Value;
    RTCPP_CHECK(Sum == 6);

    istringstream Words("alpha beta gamma");
    ranges::istream_view<string> View(Words);
    auto Where = View.begin();
    RTCPP_CHECK(*Where == "alpha");
    ++Where;
    RTCPP_CHECK(*Where == "beta" && Where != View.end());
    Where++;
    ++Where;
    RTCPP_CHECK(Where == View.end());

    wistringstream Wide(L"7 8");
    int WideSum = 0;
    for (int Value : ranges::wistream_view<int>(Wide))
        WideSum += Value;
    RTCPP_CHECK(WideSum == 15);

    /* Adaptors over the input range: lazy_split needs a tiny pattern here, join an input outer range */
    istringstream Groups("1 2 0 3 0 0 4");
    vector<int> Sizes;
    for (auto Group : views::istream<int>(Groups) | views::lazy_split(0))
    {
        int Count = 0;
        for (int Value : Group)
            Count += Value > 0;
        Sizes.push_back(Count);
    }
    RTCPP_CHECK(Sizes == (vector<int>{ 2, 1, 0, 1 }));

    istringstream Lengths("2 0 3");
    auto Joined = views::istream<int>(Lengths) | views::transform([](int Count) { return views::iota(0, Count); }) | views::join;
    RTCPP_CHECK(RtcppCollect(Joined) == (vector<int>{ 0, 1, 0, 1, 2 }));
}

RTCPP_TEST(RangesAllRefOwning)
{
    vector<int> Values = { 1, 2, 3 };
    auto Ref = views::all(Values);
    RTCPP_CHECK(&Ref.base() == &Values && Ref.size() == 3 && Ref.data() == Values.data() && !Ref.empty());
    Ref.begin()[0] = 9;
    RTCPP_CHECK(Values[0] == 9);

    auto Owned = vector<int>{ 4, 5 } | views::all;
    RTCPP_CHECK(RtcppSame(Owned, { 4, 5 }) && Owned.size() == 2 && Owned.base().size() == 2);
    auto Moved = std::move(Owned);
    RTCPP_CHECK(Moved.front() == 4 && Moved.back() == 5 && Moved[1] == 5);
    const auto &Fixed = Moved;
    RTCPP_CHECK(Fixed.size() == 2 && *Fixed.data() == 4 && !Fixed.empty());
    vector<int> Taken = std::move(Moved).base();
    RTCPP_CHECK(Taken.size() == 2);

    string_view Text = "abc";
    auto Same = views::all(Text);
    RTCPP_CHECK(Same.data() == Text.data());

    /* A temporary vector stays alive inside the pipeline */
    auto Doubled = vector<int>{ 1, 2, 3 } | views::transform([](int Value) { return Value * 2; });
    RTCPP_CHECK(RtcppSame(Doubled, { 2, 4, 6 }) && Doubled.size() == 3);
}

RTCPP_TEST(RangesFilter)
{
    vector<int> Values = { 1, 2, 3, 4, 5, 6, 7, 8 };
    int Calls = 0;
    auto Even = Values | views::filter(RtcppCountingEven{ &Calls });
    RTCPP_CHECK(RtcppSame(Even, { 2, 4, 6, 8 }));

    /* begin is cached, so the second call does not run the predicate */
    Calls = 0;
    auto First = Even.begin();
    RTCPP_CHECK(Calls == 0 && *First == 2);

    auto Last = Even.end();
    --Last;
    RTCPP_CHECK(*Last == 8 && *--Last == 6);
    RTCPP_CHECK(Even.front() == 2 && Even.back() == 8 && !Even.empty());

    /* A copy drops the cached iterator and recomputes it against its own base */
    list<int> Items = { 1, 3, 4, 5, 6 };
    int ListCalls = 0;
    auto OnList = Items | views::filter(RtcppCountingEven{ &ListCalls });
    RTCPP_CHECK(*OnList.begin() == 4);
    auto Copy = OnList;
    ListCalls = 0;
    RTCPP_CHECK(*Copy.begin() == 4 && ListCalls == 3);
    ListCalls = 0;
    RTCPP_CHECK(*Copy.begin() == 4 && ListCalls == 0);

    /* iter_swap and iter_move go to the underlying elements */
    auto Odd = Values | views::filter([](int Value) { return Value % 2 != 0; });
    auto OddFirst = Odd.begin();
    auto OddSecond = ranges::next(OddFirst);
    ranges::iter_swap(OddFirst, OddSecond);
    RTCPP_CHECK(Values[0] == 3 && Values[2] == 1);
    RTCPP_CHECK(ranges::iter_move(OddFirst) == 3);

    struct Point
    {
        int X;
    };
    Point Points[] = { { 1 }, { 2 } };
    auto Arrows = Points | views::filter([](const Point &Item) { return Item.X > 1; });
    RTCPP_CHECK(Arrows.begin()->X == 2 && Arrows.begin().base() == Points + 1);
    RTCPP_CHECK(Arrows.pred()(Points[1]) && Arrows.base().size() == 2);

    /* Non-common base: the end is a sentinel */
    auto Endless = views::iota(1) | views::filter([](int Value) { return Value % 5 == 0; }) | views::take(3);
    RTCPP_CHECK(RtcppSame(Endless, { 5, 10, 15 }));
    static_assert(!ranges::common_range<decltype(views::iota(1) | views::filter([](int) { return true; }))>);
}

RTCPP_TEST(RangesTransform)
{
    vector<int> Values = { 1, 2, 3, 4 };
    auto Squares = Values | views::transform([](int Value) { return Value * Value; });
    RTCPP_CHECK(RtcppSame(Squares, { 1, 4, 9, 16 }) && Squares.size() == 4 && Squares[2] == 9);
    RTCPP_CHECK(Squares.end() - Squares.begin() == 4 && Squares.back() == 16);

    const auto &Fixed = Squares;
    auto CFirst = Fixed.begin();
    decltype(CFirst) Converted = Squares.begin();
    RTCPP_CHECK(Converted == CFirst && CFirst + 2 > CFirst && (CFirst <=> CFirst) == 0 && *(2 + CFirst) == 9);
    RTCPP_CHECK(Squares.begin() == Fixed.begin());

    /* Reference results allow writes and iter_move moves */
    vector<string> Words = { "a", "b" };
    auto Refs = Words | views::transform([](string &Word) -> string & { return Word; });
    *Refs.begin() = "z";
    RTCPP_CHECK(Words[0] == "z");
    string Taken = ranges::iter_move(Refs.begin() + 1);
    RTCPP_CHECK(Taken == "b" && Words[1].empty());

    /* Non-common base, compared through a sentinel and measured through it */
    int Raw[] = { 3, 1, 4, 1, 5 };
    RtcppSplitView<true> Split{ {}, Raw, Raw + 5 };
    auto Plus = Split | views::transform([](int Value) { return Value + 1; });
    RTCPP_CHECK(RtcppSame(Plus, { 4, 2, 5, 2, 6 }) && Plus.end() - Plus.begin() == 5);
    const auto &FixedPlus = Plus;
    RTCPP_CHECK(Plus.end() == FixedPlus.begin() + 5 && FixedPlus.end() == Plus.begin() + 5);
    RTCPP_CHECK(FixedPlus.end() - Plus.begin() == 5 && Plus.begin() - Plus.end() == -5);

    /* A function object that copyable-box has to guard with an engaged flag */
    auto Shifted = Values | views::transform(RtcppStubbornFn(10));
    auto ShiftedCopy = Shifted;
    ShiftedCopy = Shifted;
    RTCPP_CHECK(RtcppSame(ShiftedCopy, { 11, 12, 13, 14 }));

    /* Assigning a view holding a lambda goes through destroy and construct */
    auto Tripled = Values | views::transform([](int Value) { return Value * 3; });
    auto Other = Tripled;
    Other = Tripled;
    RTCPP_CHECK(RtcppSame(Other, { 3, 6, 9, 12 }));
}

RTCPP_TEST(RangesTakeDrop)
{
    vector<int> Values = { 1, 2, 3, 4, 5 };
    auto Front = Values | views::take(3);
    RTCPP_CHECK(RtcppSame(Front, { 1, 2, 3 }) && Front.size() == 3);
    RTCPP_CHECK(RtcppSame(Values | views::take(9), { 1, 2, 3, 4, 5 }) && (Values | views::take(9)).size() == 5);
    RTCPP_CHECK((Values | views::take(0)).empty());

    list<int> Items = { 1, 2, 3, 4 };
    auto ListFront = Items | views::take(2);
    RTCPP_CHECK(RtcppSame(ListFront, { 1, 2 }) && ListFront.size() == 2);
    auto ListLast = ListFront.begin();
    ++ListLast;
    RTCPP_CHECK(*ListLast == 2 && ranges::next(ListLast) == ListFront.end());

    /* Unsized base: counted_iterator against take_view's sentinel, from both constness sides */
    forward_list<int> Chain = { 7, 8, 9 };
    auto ChainFront = Chain | views::take(2);
    RTCPP_CHECK(RtcppSame(ChainFront, { 7, 8 }));
    int Raw[] = { 1, 2, 3, 4 };
    RtcppSplitView<false> Split{ {}, Raw, Raw + 4 };
    auto Fenced = Split | views::filter([](int) { return true; }) | views::take(3);
    RTCPP_CHECK(RtcppSame(Fenced, { 1, 2, 3 }));
    auto SplitFront = ranges::take_view(Split, 2);
    const auto &FixedFront = SplitFront;
    RTCPP_CHECK(ranges::distance(FixedFront) == 2 && ranges::next(SplitFront.begin(), 2) == FixedFront.end());

    auto Back = Values | views::drop(2);
    RTCPP_CHECK(RtcppSame(Back, { 3, 4, 5 }) && Back.size() == 3);
    RTCPP_CHECK((Values | views::drop(8)).empty() && (Values | views::drop(8)).size() == 0);

    auto ListBack = Items | views::drop(1);
    RTCPP_CHECK(RtcppSame(ListBack, { 2, 3, 4 }) && ListBack.size() == 3);
    RTCPP_CHECK(*ListBack.begin() == 2 && ListBack.begin() == ListBack.begin());

    /* Slices keep their type */
    span<int> Whole(Values);
    span<int> Head = views::take(Whole, 2);
    span<int> Tail = views::drop(Whole, 3);
    RTCPP_CHECK(Head.size() == 2 && Head[1] == 2 && Tail.size() == 2 && Tail[0] == 4);
    string_view Text = "abcdef";
    RTCPP_CHECK(views::take(Text, 2) == "ab" && views::drop(Text, 4) == "ef" && views::drop(Text, 9).empty());
    auto Numbers = views::iota(10, 20) | views::drop(3) | views::take(2);
    RTCPP_CHECK(RtcppSame(Numbers, { 13, 14 }));

    /* A subrange that stores its size keeps the right size when dropped */
    int Fixed[] = { 1, 2, 3, 4, 5 };
    ranges::subrange<int *, RtcppEndAt, ranges::subrange_kind::sized> Sized(Fixed, RtcppEndAt{ Fixed + 5 }, 5);
    auto SizedTail = views::drop(Sized, 2);
    RTCPP_CHECK(SizedTail.size() == 3 && *SizedTail.begin() == 3);
    static_assert(same_as<decltype(SizedTail), decltype(Sized)>);

    /* drop_view over a non-sized random access range caches the walk */
    auto Walked = ranges::subrange(Fixed + 0, RtcppEndAt{ Fixed + 5 }) | views::drop(4);
    RTCPP_CHECK(*Walked.begin() == 5 && Walked.begin() == Walked.begin());
}

RTCPP_TEST(RangesTakeDropWhile)
{
    int Values[] = { 2, 4, 6, 7, 8, 9 };
    auto Even = [](int Value) { return Value % 2 == 0; };
    auto Head = Values | views::take_while(Even);
    RTCPP_CHECK(RtcppSame(Head, { 2, 4, 6 }));
    const auto &FixedHead = Head;
    RTCPP_CHECK(RtcppSame(FixedHead, { 2, 4, 6 }) && FixedHead.pred()(4) && FixedHead.base().size() == 6);
    RTCPP_CHECK(RtcppSame(views::iota(1) | views::take_while([](int Value) { return Value < 4; }), { 1, 2, 3 }));

    auto Tail = Values | views::drop_while(Even);
    RTCPP_CHECK(RtcppSame(Tail, { 7, 8, 9 }) && Tail.size() == 3 && Tail.begin() == Tail.begin());
    RTCPP_CHECK((Values | views::drop_while([](int) { return true; })).empty());

    /* drop_while caches its begin like filter */
    int Calls = 0;
    auto Counted = Values | views::drop_while(RtcppCountingEven{ &Calls });
    RTCPP_CHECK(*Counted.begin() == 7 && Calls == 4);
    RTCPP_CHECK(*Counted.begin() == 7 && Calls == 4);

    /* take_while over a view whose const and non-const iterators differ */
    int Raw[] = { 1, 2, 3, 9, 4 };
    RtcppSplitView<false> Split{ {}, Raw, Raw + 5 };
    auto Small = Split | views::take_while([](int Value) { return Value < 5; });
    const auto &FixedSmall = Small;
    RTCPP_CHECK(RtcppSame(Small, { 1, 2, 3 }) && RtcppSame(FixedSmall, { 1, 2, 3 }));
    RTCPP_CHECK(ranges::next(FixedSmall.begin(), 3) == Small.end() && ranges::next(Small.begin(), 3) == FixedSmall.end());
}

RTCPP_TEST(RangesJoin)
{
    vector<vector<int>> Nested = { { 1, 2 }, {}, { 3 }, {}, { 4, 5 } };
    auto Flat = Nested | views::join;
    RTCPP_CHECK(RtcppSame(Flat, { 1, 2, 3, 4, 5 }));

    auto Last = Flat.end();
    RTCPP_CHECK(*--Last == 5 && *--Last == 4 && *--Last == 3);
    auto Where = Flat.begin();
    Where++;
    RTCPP_CHECK(*Where == 2 && *++Where == 3);
    const auto &FixedFlat = Flat;
    RTCPP_CHECK(RtcppSame(FixedFlat, { 1, 2, 3, 4, 5 }) && FixedFlat.begin() == Flat.begin());

    /* Writes, iter_swap and arrow reach the inner elements */
    *Flat.begin() = 10;
    ranges::iter_swap(Flat.begin(), ranges::next(Flat.begin(), 4));
    RTCPP_CHECK(Nested[0][0] == 5 && Nested[4][1] == 10);
    vector<vector<pair<int, int>>> Pairs = { { { 1, 2 } } };
    RTCPP_CHECK((Pairs | views::join).begin()->second == 2);

    /* Strings joined together, then joined twice (LWG 3474) */
    vector<string> Words = { "ab", "", "cd" };
    string Letters;
    for (char Letter : Words | views::join)
        Letters += Letter;
    RTCPP_CHECK(Letters == "abcd");
    vector<vector<vector<int>>> Deep = { { { 1 }, { 2, 3 } }, { { 4 } } };
    RTCPP_CHECK(RtcppSame(Deep | views::join | views::join, { 1, 2, 3, 4 }));

    /* Inner ranges that are prvalues go through the view's cache (P2328) */
    auto Ramps = views::iota(0, 4) | views::transform([](int Count) { return views::iota(0, Count); }) | views::join;
    RTCPP_CHECK(RtcppSame(Ramps, { 0, 0, 1, 0, 1, 2 }));
    static_assert(ranges::input_range<decltype(Ramps)> && !ranges::forward_range<decltype(Ramps)>);

    /* Empty everything */
    vector<vector<int>> Hollow = { {}, {} };
    RTCPP_CHECK((Hollow | views::join).empty());
}

RTCPP_TEST(RangesSplit)
{
    auto ToStrings = [](auto &&Pieces)
    {
        vector<string> Result;
        for (auto Piece : Pieces)
        {
            string Text;
            for (char Letter : Piece)
                Text += Letter;
            Result.push_back(Text);
        }
        return Result;
    };

    string_view Csv = "a,bc,,d,";
    RTCPP_CHECK(ToStrings(Csv | views::split(',')) == (vector<string>{ "a", "bc", "", "d", "" }));
    RTCPP_CHECK(ToStrings(Csv | views::lazy_split(',')) == (vector<string>{ "a", "bc", "", "d", "" }));
    RTCPP_CHECK(ToStrings(string_view(",x") | views::split(',')) == (vector<string>{ "", "x" }));
    RTCPP_CHECK(ToStrings(string_view("") | views::split(',')).empty());
    RTCPP_CHECK(ToStrings(string_view("") | views::lazy_split(',')).empty());

    /* Multi-element patterns, and the empty pattern splitting into single elements */
    string_view Path = "usr::local::bin";
    RTCPP_CHECK(ToStrings(Path | views::split(string_view("::"))) == (vector<string>{ "usr", "local", "bin" }));
    RTCPP_CHECK(ToStrings(Path | views::lazy_split(string_view("::"))) == (vector<string>{ "usr", "local", "bin" }));
    RTCPP_CHECK(ToStrings(string_view("a:b") | views::split(string_view("::"))) == (vector<string>{ "a:b" }));
    RTCPP_CHECK(ToStrings(string_view("abc") | views::split(string_view())) == (vector<string>{ "a", "b", "c" }));
    RTCPP_CHECK(ToStrings(string_view("abc") | views::lazy_split(string_view())) == (vector<string>{ "a", "b", "c" }));

    /* split_view hands out contiguous subranges (P2210) */
    string Sentence = "one two";
    vector<string_view> Parts;
    for (auto Part : Sentence | views::split(' '))
        Parts.emplace_back(Part.begin(), Part.end());
    RTCPP_CHECK(Parts.size() == 2 && Parts[0] == "one" && Parts[1] == "two");
    static_assert(ranges::contiguous_range<ranges::range_reference_t<decltype(Sentence | views::split(' '))>>);

    /* Constructing from a range and an element */
    ranges::split_view ByValue(Sentence, ' ');
    RTCPP_CHECK(ranges::distance(ByValue) == 2);
    ranges::lazy_split_view LazyByValue(Sentence, ' ');
    RTCPP_CHECK(ranges::distance(LazyByValue) == 2);

    /* Inner iterators of lazy_split expose base() and swap through to the source */
    string Letters = "ab|cd";
    auto Lazy = Letters | views::lazy_split('|');
    auto Inner = (*Lazy.begin()).begin();
    RTCPP_CHECK(Inner.base() == Letters.begin() && *Inner == 'a');
    auto InnerNext = Inner;
    ++InnerNext;
    ranges::iter_swap(Inner, InnerNext);
    RTCPP_CHECK(Letters == "ba|cd" && ranges::iter_move(Inner) == 'b');

    /* Const iteration of lazy_split_view over a simple view */
    const auto FixedLazy = string_view("x y") | views::lazy_split(' ');
    RTCPP_CHECK(ranges::distance(FixedLazy) == 2);

    /* Non-common base for split_view */
    int Raw[] = { 1, 0, 2, 3, 0 };
    auto Fenced = ranges::subrange(Raw + 0, RtcppEndAt{ Raw + 5 }) | views::split(0);
    vector<int> Lengths;
    for (auto Part : Fenced)
        Lengths.push_back(static_cast<int>(ranges::distance(Part)));
    RTCPP_CHECK(Lengths == (vector<int>{ 1, 2, 0 }));
}

RTCPP_TEST(RangesCountedCommonReverse)
{
    vector<int> Values = { 1, 2, 3, 4, 5 };
    auto Counted = views::counted(Values.begin() + 1, 3);
    RTCPP_CHECK(RtcppSame(Counted, { 2, 3, 4 }) && Counted.size() == 3);
    list<int> Items = { 6, 7, 8 };
    auto ListCounted = views::counted(Items.begin(), 2);
    RTCPP_CHECK(RtcppSame(ListCounted, { 6, 7 }) && ranges::distance(ListCounted) == 2);
    forward_list<int> Chain = { 1, 2, 3 };
    RTCPP_CHECK(RtcppSame(views::counted(Chain.begin(), 2), { 1, 2 }));

    auto Capped = views::iota(0) | views::take(4) | views::common;
    RTCPP_CHECK(RtcppSame(Capped, { 0, 1, 2, 3 }));
    vector<int> Copied(Capped.begin(), Capped.end());
    RTCPP_CHECK(Copied.size() == 4);
    auto Prefix = Chain | views::take_while([](int Value) { return Value < 3; }) | views::common;
    RTCPP_CHECK(RtcppSame(Prefix, { 1, 2 }));
    static_assert(same_as<decltype(Prefix.begin()), decltype(Prefix.end())>);
    int Raw[] = { 1, 2, 3 };
    auto Common = ranges::common_view(ranges::subrange(Raw + 0, RtcppEndAt{ Raw + 3 }));
    RTCPP_CHECK(RtcppSame(Common, { 1, 2, 3 }) && ranges::distance(Common) == 3);
    const auto &FixedCommon = Common;
    RTCPP_CHECK(FixedCommon.begin() == Common.begin());
    auto SizedCommon = views::common(ranges::subrange<int *, RtcppEndAt, ranges::subrange_kind::sized>(Raw, RtcppEndAt{ Raw + 3 }, 3));
    RTCPP_CHECK(SizedCommon.size() == 3 && SizedCommon.end() - SizedCommon.begin() == 3);
    static_assert(same_as<decltype(SizedCommon.begin()), int *>);

    auto Backward = Values | views::reverse;
    RTCPP_CHECK(RtcppSame(Backward, { 5, 4, 3, 2, 1 }) && Backward.size() == 5 && Backward[0] == 5);
    RTCPP_CHECK(RtcppSame(Items | views::reverse, { 8, 7, 6 }));
    RTCPP_CHECK(RtcppSame(Values | views::reverse | views::reverse, { 1, 2, 3, 4, 5 }));
    const auto &FixedBackward = Backward;
    RTCPP_CHECK(*FixedBackward.begin() == 5 && FixedBackward.size() == 5);

    /* A non-common bidirectional base: reverse_view walks to the end once and caches it */
    auto Walked = ranges::subrange(Raw + 0, RtcppEndAt{ Raw + 3 }) | views::reverse;
    RTCPP_CHECK(RtcppSame(Walked, { 3, 2, 1 }) && Walked.begin() == Walked.begin());
    auto WalkedCopy = Walked;
    RTCPP_CHECK(RtcppSame(WalkedCopy, { 3, 2, 1 }));

    /* Reversing a reversed subrange gives back the plain one, keeping a stored size */
    ranges::subrange<reverse_iterator<int *>> Flipped(make_reverse_iterator(Raw + 3), make_reverse_iterator(Raw + 0));
    auto Unflipped = views::reverse(Flipped);
    RTCPP_CHECK(Unflipped.begin() == Raw && Unflipped.size() == 3);
}

RTCPP_TEST(RangesElements)
{
    map<int, char> Table = { { 1, 'a' }, { 2, 'b' }, { 3, 'c' } };
    RTCPP_CHECK(RtcppSame(Table | views::keys, { 1, 2, 3 }) && RtcppSame(Table | views::values, { 'a', 'b', 'c' }));
    RTCPP_CHECK(RtcppSame(Table | views::values | views::reverse, { 'c', 'b', 'a' }));
    for (char &Letter : Table | views::values)
        Letter = static_cast<char>(Letter - 'a' + 'A');
    RTCPP_CHECK(Table[2] == 'B');

    vector<tuple<int, string, double>> Rows = { { 1, "x", 0.5 }, { 2, "y", 1.5 } };
    auto Names = Rows | views::elements<1>;
    RTCPP_CHECK(Names.size() == 2 && Names[1] == "y" && Names.back() == "y");
    auto First = Names.begin();
    RTCPP_CHECK(First + 1 > First && (First + 2) - First == 2 && *(1 + First) == "y");
    const auto &FixedNames = Names;
    RTCPP_CHECK(FixedNames.begin() == Names.begin() && FixedNames.end() == Names.end());

    /* Prvalue tuples are returned by value and make the iterator input only */
    auto Doubles = views::iota(0, 3) | views::transform([](int Value) { return pair<int, int>(Value, Value * 2); }) | views::values;
    RTCPP_CHECK(RtcppSame(Doubles, { 0, 2, 4 }));
    static_assert(same_as<ranges::range_reference_t<decltype(Doubles)>, int>);
    static_assert(same_as<ranges::iterator_t<decltype(Doubles)>::iterator_category, input_iterator_tag>);

    /* Non-common base through elements_view's sentinel */
    pair<int, int> Raw[] = { { 1, 2 }, { 3, 4 } };
    auto Sentineled = ranges::subrange(Raw + 0, Raw + 2) | views::take_while([](const pair<int, int> &) { return true; }) | views::keys;
    RTCPP_CHECK(RtcppSame(Sentineled, { 1, 3 }));
}

RTCPP_TEST(RangesPipes)
{
    vector<int> Values = { 5, 2, 8, 1, 9, 4 };
    auto Big = views::filter([](int Value) { return Value > 3; });
    auto Twice = views::transform([](int Value) { return Value * 2; });

    /* Closures are reusable, compose in either grouping, and copy what they bind */
    auto Left = (Big | Twice) | views::take(2);
    auto Right = Big | (Twice | views::take(2));
    RTCPP_CHECK(RtcppSame(Values | Left, { 10, 16 }) && RtcppSame(Values | Right, { 10, 16 }));
    RTCPP_CHECK(RtcppSame(Left(Values), { 10, 16 }) && RtcppSame(std::move(Right)(Values), { 10, 16 }));
    const auto FixedPipe = views::reverse | views::drop(1);
    RTCPP_CHECK(RtcppSame(Values | FixedPipe, { 9, 1, 8, 2, 5 }));

    int Limit = 4;
    auto Under = views::take_while([Limit](int Value) { return Value != Limit; });
    Limit = 0;
    RTCPP_CHECK(RtcppSame(views::iota(1, 9) | Under, { 1, 2, 3 }));

    /* A bound argument is copied into the closure */
    string Pattern = ",";
    auto Splitter = views::split(Pattern);
    Pattern = ";";
    RTCPP_CHECK(ranges::distance(string_view("a,b") | Splitter) == 2);

    /* view_interface members on adapted views */
    auto Adapted = Values | views::transform([](int Value) { return Value + 1; });
    RTCPP_CHECK(static_cast<bool>(Adapted) && Adapted.front() == 6 && Adapted.back() == 5 && Adapted[2] == 9);
    auto Nothing = Values | views::filter([](int) { return false; });
    RTCPP_CHECK(!Nothing && Nothing.empty());
}

RTCPP_TEST(RangesDifferential)
{
    RtcppLcg Random{ 0x5EED1234ULL };
    for (int Round = 0; Round < 200; Round++)
    {
        vector<int> Values(static_cast<size_t>(Random.Below(24)));
        for (int &Value : Values)
            Value = Random.Below(6);
        const int Count = Random.Below(30);
        const int Cut = Random.Below(6);

        vector<int> Expect;
        for (int Value : Values)
        {
            if (Value % 2 == 0)
                Expect.push_back(Value * 3);
        }
        RTCPP_CHECK(RtcppCollect(Values | views::filter([](int Value) { return Value % 2 == 0; }) |
                                 views::transform([](int Value) { return Value * 3; })) == Expect);

        Expect.clear();
        for (size_t Index = 0; Index < Values.size() && Index < static_cast<size_t>(Count); Index++)
            Expect.push_back(Values[Index]);
        RTCPP_CHECK(RtcppCollect(Values | views::take(Count)) == Expect);

        Expect.clear();
        for (size_t Index = static_cast<size_t>(Count); Index < Values.size(); Index++)
            Expect.push_back(Values[Index]);
        RTCPP_CHECK(RtcppCollect(Values | views::drop(Count)) == Expect);

        list<int> Items(Values.begin(), Values.end());
        RTCPP_CHECK(RtcppCollect(Items | views::drop(Count)) == Expect);

        Expect.clear();
        size_t Stop = 0;
        while (Stop < Values.size() && Values[Stop] != Cut)
            Stop++;
        Expect.assign(Values.begin(), Values.begin() + static_cast<ptrdiff_t>(Stop));
        auto NotCut = [Cut](int Value) { return Value != Cut; };
        RTCPP_CHECK(RtcppCollect(Values | views::take_while(NotCut)) == Expect);
        Expect.assign(Values.begin() + static_cast<ptrdiff_t>(Stop), Values.end());
        RTCPP_CHECK(RtcppCollect(Values | views::drop_while(NotCut)) == Expect);

        Expect.assign(Values.rbegin(), Values.rend());
        RTCPP_CHECK(RtcppCollect(Items | views::reverse) == Expect);

        /* Split by Cut, checked against a hand-written splitter, then joined back */
        vector<vector<int>> Pieces;
        if (!Values.empty())
        {
            Pieces.emplace_back();
            for (int Value : Values)
            {
                if (Value == Cut)
                    Pieces.emplace_back();
                else
                    Pieces.back().push_back(Value);
            }
        }

        vector<vector<int>> Found;
        for (auto Piece : Values | views::split(Cut))
            Found.emplace_back(Piece.begin(), Piece.end());
        RTCPP_CHECK(Found == Pieces);

        vector<vector<int>> Lazy;
        for (auto Piece : Values | views::lazy_split(Cut))
            Lazy.push_back(RtcppCollect(Piece));
        RTCPP_CHECK(Lazy == Pieces);

        Expect.clear();
        for (int Value : Values)
        {
            if (Value != Cut)
                Expect.push_back(Value);
        }
        RTCPP_CHECK(RtcppCollect(Values | views::split(Cut) | views::join) == Expect);
        RTCPP_CHECK(RtcppCollect(Pieces | views::join) == Expect);
    }
}
