/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <iterator>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <iterator>
#include "rtcpptest.h"

using namespace std;

static_assert(random_access_iterator<reverse_iterator<int *>> && !contiguous_iterator<reverse_iterator<int *>>);
static_assert(input_iterator<move_iterator<int *>> && is_same_v<iter_reference_t<move_iterator<int *>>, int &&>);
static_assert(random_access_iterator<counted_iterator<int *>> && is_same_v<iterator_traits<counted_iterator<int *>>::pointer, int *>);
static_assert(output_iterator<ostream_iterator<int>, int> && input_iterator<istream_iterator<int>>);
static_assert(sentinel_for<default_sentinel_t, counted_iterator<int *>> && sentinel_for<unreachable_sentinel_t, int *>);
static_assert(is_same_v<ranges::iterator_t<int[3]>, int *> && ranges::range<int (&)[3]> && ranges::sized_range<int[4]>);

namespace
{
struct RtcppSentinel
{
    friend constexpr bool operator==(const int *Where, RtcppSentinel) { return *Where == 0; }
};

}

using RtcppCommon = common_iterator<const int *, RtcppSentinel>;
static_assert(forward_iterator<RtcppCommon> && is_same_v<iterator_traits<RtcppCommon>::iterator_category, forward_iterator_tag>);

constexpr int
RtcppReverseSum()
{
    int Values[] = { 1, 2, 3, 4 };
    int Weighted = 0, Position = 1;

    for (auto Where = std::rbegin(Values); Where != std::rend(Values); ++Where)
        Weighted += *Where * Position++;
    return Weighted;
}
static_assert(RtcppReverseSum() == 4 + 6 + 6 + 4);

constexpr int
RtcppCommonCount()
{
    const int Values[] = { 5, 6, 7, 0 };
    RtcppCommon First(Values), Last(RtcppSentinel{});
    int Count = 0;

    for (; First != Last; ++First)
        Count++;
    return Count;
}
static_assert(RtcppCommonCount() == 3);

namespace
{
struct RtcppVectorLike
{
    int Items[8] = {};
    int Count = 0;

    using value_type = int;
    void push_back(const int &Value) { Items[Count++] = Value; }
    int *insert(int *Where, const int &Value)
    {
        for (int *Move = Items + Count; Move != Where; --Move)
            *Move = Move[-1];
        *Where = Value;
        Count++;
        return Where;
    }
    int *begin() { return Items; }
    int *end() { return Items + Count; }
};
}

RTCPP_TEST(IteratorPrimitives)
{
    int Values[] = { 10, 20, 30, 40, 50 };
    int *Where = Values;

    std::advance(Where, 3);
    RTCPP_CHECK(*Where == 40 && std::distance(Values, Where) == 3);
    RTCPP_CHECK(*std::next(Values, 2) == 30 && *std::prev(Values + 5) == 50);

    ranges::advance(Where, 10, Values + 5);
    RTCPP_CHECK(Where == Values + 5);
    RTCPP_CHECK(ranges::advance(Where, -10, Values + 0) == -5 && Where == Values);
    RTCPP_CHECK(ranges::distance(Values) == 5 && *ranges::next(Values, 4) == 50);
    RTCPP_CHECK(ranges::size(Values) == 5 && ranges::ssize(Values) == 5 && !ranges::empty(Values));
    RTCPP_CHECK(ranges::data(Values) == Values && ranges::cbegin(Values) == Values);
}

RTCPP_TEST(IteratorAdaptors)
{
    int Values[] = { 1, 2, 3 };
    RtcppVectorLike Target;

    auto Back = back_inserter(Target);
    for (int Value : Values)
        *Back++ = Value;
    RTCPP_CHECK(Target.Count == 3 && Target.Items[2] == 3);

    auto Insert = inserter(Target, Target.begin() + 1);
    *Insert++ = 7;
    *Insert++ = 8;
    RTCPP_CHECK(Target.Count == 5 && Target.Items[1] == 7 && Target.Items[2] == 8 && Target.Items[3] == 2);

    auto Reversed = make_reverse_iterator(Values + 3);
    RTCPP_CHECK(*Reversed == 3 && Reversed[2] == 1 && (make_reverse_iterator(Values) - Reversed) == 3);
    RTCPP_CHECK((Reversed <=> Reversed + 1) < 0);

    counted_iterator<int *> Counted(Values, 2);
    int Sum = 0;
    for (; Counted != default_sentinel; ++Counted)
        Sum += *Counted;
    RTCPP_CHECK(Sum == 3 && Counted.count() == 0);

    move_iterator<int *> Moving(Values);
    int &&Moved = *Moving;
    RTCPP_CHECK(Moved == 1 && (move_iterator<int *>(Values + 3) - Moving) == 3);
}
