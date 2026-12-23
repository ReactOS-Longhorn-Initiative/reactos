/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <numeric>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <numeric>
#include <execution>
#include <limits>
#include <cstdint>
#include "rtcpptest.h"

using namespace std;

namespace
{
/* Accumulator that can only be moved, to check the algorithms move the running value */
struct RtcppMoveOnly
{
    int Value;

    constexpr explicit RtcppMoveOnly(int Start) : Value(Start) {}
    constexpr RtcppMoveOnly(RtcppMoveOnly &&) = default;
    constexpr RtcppMoveOnly &operator=(RtcppMoveOnly &&) = default;
    RtcppMoveOnly(const RtcppMoveOnly &) = delete;
    RtcppMoveOnly &operator=(const RtcppMoveOnly &) = delete;

    friend constexpr RtcppMoveOnly
    operator+(
        RtcppMoveOnly &&Left,
        int Right)
    {
        Left.Value += Right;
        return static_cast<RtcppMoveOnly &&>(Left);
    }
};

constexpr bool
RtcppNumericConstexpr()
{
    int Values[6];
    std::iota(Values, Values + 6, 1);
    if (Values[0] != 1 || Values[5] != 6)
        return false;

    if (std::accumulate(Values, Values + 6, 0) != 21 || std::accumulate(Values, Values + 3, 1, [](int Left, int Right) { return Left * Right; }) != 6)
        return false;
    if (std::reduce(Values, Values + 6) != 21 || std::reduce(Values, Values + 6, 100) != 121)
        return false;
    if (std::transform_reduce(Values, Values + 3, Values, 0) != 1 + 4 + 9)
        return false;
    if (std::transform_reduce(Values, Values + 3, 0, [](int Left, int Right) { return Left + Right; }, [](int Value) { return Value * 10; }) != 60)
        return false;
    if (std::inner_product(Values, Values + 3, Values + 3, 0) != 4 + 10 + 18)
        return false;

    int Out[6];
    std::partial_sum(Values, Values + 6, Out);
    if (Out[5] != 21 || Out[2] != 6)
        return false;
    std::adjacent_difference(Out, Out + 6, Out);
    if (Out[0] != 1 || Out[5] != 6)
        return false;

    /* Scans work in place */
    std::inclusive_scan(Out, Out + 6, Out);
    if (Out[5] != 21)
        return false;
    std::exclusive_scan(Values, Values + 6, Out, 0);
    if (Out[0] != 0 || Out[5] != 15)
        return false;
    std::exclusive_scan(Values, Values + 6, Values, 10);
    if (Values[0] != 10 || Values[5] != 25)
        return false;
    std::transform_exclusive_scan(Values, Values + 2, Out, 0, [](int Left, int Right) { return Left + Right; }, [](int Value) { return -Value; });
    if (Out[0] != 0 || Out[1] != -10)
        return false;
    std::transform_inclusive_scan(Values, Values + 2, Out, [](int Left, int Right) { return Left + Right; }, [](int Value) { return Value * 2; });
    if (Out[0] != 20 || Out[1] != 42)
        return false;
    std::transform_inclusive_scan(Values, Values + 2, Out, [](int Left, int Right) { return Left + Right; }, [](int Value) { return Value; }, 5);
    if (Out[0] != 15 || Out[1] != 26)
        return false;
    std::inclusive_scan(Values, Values + 2, Out, [](int Left, int Right) { return Left - Right; }, 0);
    if (Out[1] != -21)
        return false;

    int Moves[3] = { 1, 2, 3 };
    return std::accumulate(Moves, Moves + 3, RtcppMoveOnly(10)).Value == 16;
}
static_assert(RtcppNumericConstexpr());

/* gcd and lcm, including signs, mixed types and the extremes */
static_assert(std::gcd(0, 0) == 0 && std::gcd(0, 7) == 7 && std::gcd(-12, 18) == 6 && std::gcd(12u, 18) == 6u);
static_assert(std::lcm(0, 9) == 0 && std::lcm(-4, 6) == 12 && std::lcm(21, 6) == 42);
static_assert(std::gcd(INT32_MIN, 6) == 2 && std::gcd(static_cast<long long>(INT64_MIN), 1024LL) == 1024);
static_assert(is_same_v<decltype(std::gcd(short(4), 6L)), long> && is_same_v<decltype(std::lcm(2u, 3)), unsigned int>);

/* Integer midpoint rounds toward the first argument and never overflows */
static_assert(std::midpoint(1, 4) == 2 && std::midpoint(4, 1) == 3 && std::midpoint(-3, 0) == -2 && std::midpoint(0, -3) == -1);
static_assert(std::midpoint(INT32_MAX, INT32_MAX - 2) == INT32_MAX - 1 && std::midpoint(INT32_MIN, INT32_MAX) == -1);
static_assert(std::midpoint(INT32_MAX, INT32_MIN) == 0);
static_assert(std::midpoint(0u, 0xFFFFFFFFu) == 0x7FFFFFFFu && std::midpoint(0xFFFFFFFFu, 0u) == 0x80000000u);
static_assert(std::midpoint(static_cast<unsigned char>(250), static_cast<unsigned char>(255)) == 252);
static_assert(std::midpoint(static_cast<signed char>(-128), static_cast<signed char>(127)) == -1);

/* Floating midpoint is exact where the plain formula would overflow or underflow */
static_assert(std::midpoint(1.0, 2.0) == 1.5 && std::midpoint(-1.0, 1.0) == 0.0);
static_assert(std::midpoint(numeric_limits<double>::max(), numeric_limits<double>::max()) == numeric_limits<double>::max());
static_assert(std::midpoint(-numeric_limits<double>::max(), numeric_limits<double>::max()) == 0.0);
static_assert(std::midpoint(numeric_limits<double>::denorm_min(), numeric_limits<double>::denorm_min()) == numeric_limits<double>::denorm_min());
static_assert(std::midpoint(numeric_limits<float>::max(), numeric_limits<float>::max() / 2) == numeric_limits<float>::max() * 0.75f);

constexpr bool
RtcppPointerMidpoint()
{
    int Array[11] = {};
    return std::midpoint(Array, Array + 10) == Array + 5 && std::midpoint(Array + 10, Array) == Array + 5 &&
           std::midpoint(Array, Array + 9) == Array + 4 && std::midpoint(Array + 9, Array) == Array + 5;
}
static_assert(RtcppPointerMidpoint());
}

RTCPP_TEST(NumericRuntime)
{
    long long Values[200];
    std::iota(Values, Values + 200, -50LL);

    long long Expected = 0;
    for (long long Value : Values)
        Expected += Value;
    RTCPP_CHECK(std::accumulate(Values, Values + 200, 0LL) == Expected);
    RTCPP_CHECK(std::reduce(execution::par, Values, Values + 200) == Expected);
    RTCPP_CHECK(std::reduce(execution::seq, Values, Values + 200, 1LL, [](long long Left, long long Right) { return Left + Right; }) == Expected + 1);

    long long Prefix[200];
    std::inclusive_scan(execution::par_unseq, Values, Values + 200, Prefix);
    RTCPP_CHECK(Prefix[199] == Expected);
    std::exclusive_scan(execution::par, Values, Values + 200, Prefix, 0LL);
    RTCPP_CHECK(Prefix[0] == 0 && Prefix[199] == Expected - Values[199]);
    std::transform_inclusive_scan(execution::unseq, Values, Values + 3, Prefix, [](long long Left, long long Right) { return Left + Right; },
                                  [](long long Value) { return Value * Value; });
    RTCPP_CHECK(Prefix[2] == 2500 + 49 * 49 + 48 * 48);
    std::adjacent_difference(execution::par, Values, Values + 200, Prefix);
    RTCPP_CHECK(Prefix[0] == -50 && Prefix[1] == 1 && Prefix[199] == 1);
    RTCPP_CHECK(std::transform_reduce(execution::par, Values, Values + 3, Values, 0LL) == 2500 + 49 * 49 + 48 * 48);

    double Weights[] = { 0.5, 0.25, 0.25 };
    double Samples[] = { 4.0, 8.0, 12.0 };
    RTCPP_CHECK(std::inner_product(Samples, Samples + 3, Weights, 0.0) == 7.0);

    /* Runtime midpoints across sign and range edges */
    for (int Left = -300; Left <= 300; Left += 7)
    {
        for (int Right = -300; Right <= 300; Right += 11)
        {
            const int Middle = std::midpoint(Left, Right);
            const int Twice = Left + Right;
            const int Rounded = Left <= Right ? (Twice >= 0 ? Twice / 2 : -((-Twice + 1) / 2)) : (Twice >= 0 ? (Twice + 1) / 2 : Twice / 2);
            RTCPP_CHECK(Middle == Rounded);
        }
    }

    const double Huge = numeric_limits<double>::max();
    RTCPP_CHECK(std::midpoint(Huge, Huge / 2) == Huge * 0.75);
    RTCPP_CHECK(std::midpoint(Huge, -Huge / 2) == Huge / 4);
    const double Tiny = numeric_limits<double>::min();
    RTCPP_CHECK(std::midpoint(Tiny, 3 * Tiny) == 2 * Tiny);
    RTCPP_CHECK(std::midpoint(numeric_limits<double>::infinity(), 1.0) == numeric_limits<double>::infinity());
    const double Nan = std::midpoint(numeric_limits<double>::quiet_NaN(), 1.0);
    RTCPP_CHECK(Nan != Nan);

    RTCPP_CHECK(std::gcd(static_cast<unsigned long long>(1) << 63, 6ULL) == 2 && std::lcm(1ULL << 32, 3ULL) == 3ULL << 32);
}
