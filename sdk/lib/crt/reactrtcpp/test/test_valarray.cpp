/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <valarray>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <valarray>
#include <initializer_list>
#include <type_traits>
#include "rtcpptest.h"

using namespace std;

namespace
{
template <class _Ty>
bool
RtcppSame(
    const valarray<_Ty> &Array,
    initializer_list<_Ty> Expected)
{
    if (Array.size() != Expected.size())
        return false;

    for (size_t Index = 0; Index < Array.size(); Index++)
    {
        if (!(Array[Index] == Expected.begin()[Index]))
            return false;
    }
    return true;
}

valarray<int>
RtcppIota(
    int Count)
{
    valarray<int> Result(static_cast<size_t>(Count));

    for (int Index = 0; Index < Count; Index++)
        Result[static_cast<size_t>(Index)] = Index;
    return Result;
}

int RtcppLive;
int RtcppThrowAt = -1;

struct RtcppTracked
{
    int Value;

    RtcppTracked(int Initial = 0) : Value(Initial)
    {
        if (RtcppThrowAt == 0)
            throw 1;
        RtcppThrowAt--;
        RtcppLive++;
    }

    RtcppTracked(const RtcppTracked &Other) : RtcppTracked(Other.Value)
    {
    }

    RtcppTracked &operator=(const RtcppTracked &) = default;
    ~RtcppTracked() { RtcppLive--; }
};

/* Found through ADL by the valarray math functions */
struct RtcppDual
{
    double Value;
    double Slope;

    bool operator==(const RtcppDual &) const = default;
};

RtcppDual
sqrt(
    const RtcppDual &Number)
{
    return { Number.Value * 0.5, Number.Slope };
}

RtcppDual
pow(
    const RtcppDual &Base,
    const RtcppDual &Power)
{
    return { Base.Value + Power.Value, 0 };
}

int
RtcppTwice(
    int Value)
{
    return Value * 2;
}

int
RtcppNegate(
    const int &Value)
{
    return -Value;
}

static_assert(is_same_v<decltype(valarray(static_cast<const int *>(nullptr), 0)), valarray<int>>);
static_assert(is_same_v<decltype(valarray<int>() == 1), valarray<bool>>);
static_assert(is_same_v<decltype(!valarray<int>()), valarray<bool>>);
static_assert(is_same_v<decltype(begin(declval<valarray<int> &>())), int *>);
static_assert(is_same_v<decltype(end(declval<const valarray<int> &>())), const int *>);
static_assert(is_same_v<slice_array<int>::value_type, int>);
static_assert(!is_default_constructible_v<slice_array<int>> && !is_default_constructible_v<indirect_array<int>>);
}

RTCPP_TEST(ValarrayConstruct)
{
    valarray<int> Empty;
    RTCPP_CHECK(Empty.size() == 0);
    RTCPP_CHECK(begin(Empty) == end(Empty));

    valarray<double> Zeros(4);
    RTCPP_CHECK(RtcppSame(Zeros, { 0.0, 0.0, 0.0, 0.0 }));

    valarray<int> Sevens(7, 3);
    RTCPP_CHECK(RtcppSame(Sevens, { 7, 7, 7 }));

    const int Raw[] = { 1, 2, 3, 4, 5 };
    valarray Deduced(Raw, 4);
    static_assert(is_same_v<decltype(Deduced), valarray<int>>);
    RTCPP_CHECK(RtcppSame(Deduced, { 1, 2, 3, 4 }));

    valarray<int> List{ 9, 8, 7 };
    valarray<int> Copy(List);
    valarray<int> Moved(static_cast<valarray<int> &&>(Copy));
    RTCPP_CHECK(RtcppSame(Moved, { 9, 8, 7 }));
    RTCPP_CHECK(Copy.size() == 0);

    Copy = Moved;
    RTCPP_CHECK(RtcppSame(Copy, { 9, 8, 7 }));
    Copy = { 1, 2 };
    RTCPP_CHECK(RtcppSame(Copy, { 1, 2 }));
    Copy = Copy;
    RTCPP_CHECK(RtcppSame(Copy, { 1, 2 }));
    Copy = 5;
    RTCPP_CHECK(RtcppSame(Copy, { 5, 5 }));
    Copy = static_cast<valarray<int> &&>(Moved);
    RTCPP_CHECK(RtcppSame(Copy, { 9, 8, 7 }));

    Copy.resize(5, 3);
    RTCPP_CHECK(RtcppSame(Copy, { 3, 3, 3, 3, 3 }));
    Copy.resize(2);
    RTCPP_CHECK(RtcppSame(Copy, { 0, 0 }));

    valarray<int> Left{ 1, 2 };
    valarray<int> Right{ 3 };
    swap(Left, Right);
    RTCPP_CHECK(RtcppSame(Left, { 3 }) && RtcppSame(Right, { 1, 2 }));

    int Total = 0;
    for (int Value : List)
        Total += Value;
    RTCPP_CHECK(Total == 24);
}

RTCPP_TEST(ValarrayExceptionSafety)
{
    RtcppLive = 0;
    {
        valarray<RtcppTracked> Some(3);
        RTCPP_CHECK(RtcppLive == 3);

        bool Threw = false;
        RtcppThrowAt = 2;
        try
        {
            valarray<RtcppTracked> Failing(Some);
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppThrowAt = -1;
        RTCPP_CHECK(Threw);
        RTCPP_CHECK(RtcppLive == 3);
    }
    RTCPP_CHECK(RtcppLive == 0);
}

RTCPP_TEST(ValarrayMembers)
{
    valarray<int> Values{ 4, -2, 9, 1, 6 };

    RTCPP_CHECK(Values.sum() == 18);
    RTCPP_CHECK(Values.min() == -2);
    RTCPP_CHECK(Values.max() == 9);

    RTCPP_CHECK(RtcppSame(Values.shift(2), { 9, 1, 6, 0, 0 }));
    RTCPP_CHECK(RtcppSame(Values.shift(-1), { 0, 4, -2, 9, 1 }));
    RTCPP_CHECK(RtcppSame(Values.shift(7), { 0, 0, 0, 0, 0 }));
    RTCPP_CHECK(RtcppSame(Values.shift(0), { 4, -2, 9, 1, 6 }));
    RTCPP_CHECK(RtcppSame(Values.cshift(2), { 9, 1, 6, 4, -2 }));
    RTCPP_CHECK(RtcppSame(Values.cshift(-1), { 6, 4, -2, 9, 1 }));
    RTCPP_CHECK(RtcppSame(Values.cshift(12), { 9, 1, 6, 4, -2 }));
    RTCPP_CHECK(RtcppSame(Values.cshift(-11), { 6, 4, -2, 9, 1 }));
    RTCPP_CHECK(valarray<int>().cshift(3).size() == 0);

    RTCPP_CHECK(RtcppSame(Values.apply(RtcppTwice), { 8, -4, 18, 2, 12 }));
    RTCPP_CHECK(RtcppSame(Values.apply(RtcppNegate), { -4, 2, -9, -1, -6 }));

    RTCPP_CHECK(RtcppSame(+Values, { 4, -2, 9, 1, 6 }));
    RTCPP_CHECK(RtcppSame(-Values, { -4, 2, -9, -1, -6 }));
    RTCPP_CHECK(RtcppSame(~valarray<unsigned>{ 0u, 1u }, { 0xFFFFFFFFu, 0xFFFFFFFEu }));
    RTCPP_CHECK(RtcppSame(!valarray<int>{ 0, 3 }, { true, false }));

    valarray<int> Work{ 10, 20, 30 };
    Work += 1;
    RTCPP_CHECK(RtcppSame(Work, { 11, 21, 31 }));
    Work -= valarray<int>{ 1, 1, 1 };
    Work *= 2;
    Work /= valarray<int>{ 2, 4, 6 };
    RTCPP_CHECK(RtcppSame(Work, { 10, 10, 10 }));
    Work %= 4;
    RTCPP_CHECK(RtcppSame(Work, { 2, 2, 2 }));
    Work <<= valarray<int>{ 0, 1, 2 };
    RTCPP_CHECK(RtcppSame(Work, { 2, 4, 8 }));
    Work >>= 1;
    Work |= 16;
    Work &= valarray<int>{ 0x13, 0x12, 0x1F };
    Work ^= 3;
    RTCPP_CHECK(RtcppSame(Work, { 0x12, 0x11, 0x17 }));
    Work += Work;
    RTCPP_CHECK(RtcppSame(Work, { 0x24, 0x22, 0x2E }));

    valarray<short> Narrow{ 100, 200 };
    Narrow *= static_cast<short>(3);
    RTCPP_CHECK(RtcppSame(Narrow + Narrow, { static_cast<short>(600), static_cast<short>(1200) }));
}

RTCPP_TEST(ValarrayBinary)
{
    const valarray<int> Left{ 6, 7, 8 };
    const valarray<int> Right{ 3, 2, 1 };

    RTCPP_CHECK(RtcppSame(Left + Right, { 9, 9, 9 }));
    RTCPP_CHECK(RtcppSame(Left - 1, { 5, 6, 7 }));
    RTCPP_CHECK(RtcppSame(10 - Left, { 4, 3, 2 }));
    RTCPP_CHECK(RtcppSame(Left * Right, { 18, 14, 8 }));
    RTCPP_CHECK(RtcppSame(Left / Right, { 2, 3, 8 }));
    RTCPP_CHECK(RtcppSame(Left % 3, { 0, 1, 2 }));
    RTCPP_CHECK(RtcppSame(17 % Right, { 2, 1, 0 }));
    RTCPP_CHECK(RtcppSame(Left ^ Right, { 5, 5, 9 }));
    RTCPP_CHECK(RtcppSame(Left & 3, { 2, 3, 0 }));
    RTCPP_CHECK(RtcppSame(1 | Left, { 7, 7, 9 }));
    RTCPP_CHECK(RtcppSame(1 << Right, { 8, 4, 2 }));
    RTCPP_CHECK(RtcppSame(Left >> 1, { 3, 3, 4 }));

    RTCPP_CHECK(RtcppSame(Left == valarray<int>{ 6, 0, 8 }, { true, false, true }));
    RTCPP_CHECK(RtcppSame(Left != 7, { true, false, true }));
    RTCPP_CHECK(RtcppSame(Left < 8, { true, true, false }));
    RTCPP_CHECK(RtcppSame(7 > Left, { true, false, false }));
    RTCPP_CHECK(RtcppSame(Left <= Right * 3, { true, false, false }));
    RTCPP_CHECK(RtcppSame(Left >= 7, { false, true, true }));
    RTCPP_CHECK(RtcppSame(Left == 7 || Left == 8, { false, true, true }));
    RTCPP_CHECK(RtcppSame(valarray<int>{ 0, 1, 2 } && 1, { false, true, true }));
    RTCPP_CHECK(RtcppSame(0 || valarray<int>{ 0, 4 }, { false, true }));

    const valarray<double> Real{ 1.5, 2.0 };
    RTCPP_CHECK(RtcppSame(Real * 2.0, { 3.0, 4.0 }));
    RTCPP_CHECK(RtcppSame(1.0 / Real, { 1.0 / 1.5, 0.5 }));
}

RTCPP_TEST(ValarrayMath)
{
    const valarray<double> Squares{ 4.0, 9.0, 0.25 };
    RTCPP_CHECK(RtcppSame(sqrt(Squares), { 2.0, 3.0, 0.5 }));
    RTCPP_CHECK(RtcppSame(abs(valarray<double>{ -1.5, 2.0 }), { 1.5, 2.0 }));
    RTCPP_CHECK(RtcppSame(abs(valarray<int>{ -3, 4, 0 }), { 3, 4, 0 }));
    RTCPP_CHECK(RtcppSame(abs(valarray<long>{ -3L }), { 3L }));
    RTCPP_CHECK(RtcppSame(abs(valarray<float>{ -0.5f }), { 0.5f }));
    RTCPP_CHECK(RtcppSame(sqrt(valarray<float>{ 16.0f }), { 4.0f }));
    RTCPP_CHECK(RtcppSame(sqrt(valarray<int>{ 16, 17 }), { 4, 4 }));

    RTCPP_CHECK(RtcppSame(exp(valarray<double>{ 0.0 }), { 1.0 }));
    RTCPP_CHECK(RtcppSame(log(valarray<double>{ 1.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(log10(valarray<double>{ 1000.0 }), { 3.0 }));
    RTCPP_CHECK(RtcppSame(sin(valarray<double>{ 0.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(cos(valarray<double>{ 0.0 }), { 1.0 }));
    RTCPP_CHECK(RtcppSame(tan(valarray<double>{ 0.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(asin(valarray<double>{ 0.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(acos(valarray<double>{ 1.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(atan(valarray<double>{ 0.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(sinh(valarray<double>{ 0.0 }), { 0.0 }));
    RTCPP_CHECK(RtcppSame(cosh(valarray<double>{ 0.0 }), { 1.0 }));
    RTCPP_CHECK(RtcppSame(tanh(valarray<double>{ 0.0 }), { 0.0 }));

    const valarray<double> Base{ 2.0, 3.0 };
    RTCPP_CHECK(RtcppSame(pow(Base, valarray<double>{ 10.0, 2.0 }), { 1024.0, 9.0 }));
    RTCPP_CHECK(RtcppSame(pow(Base, 3.0), { 8.0, 27.0 }));
    RTCPP_CHECK(RtcppSame(pow(2.0, Base), { 4.0, 8.0 }));
    RTCPP_CHECK(RtcppSame(atan2(valarray<double>{ 0.0, 1.0 }, valarray<double>{ 1.0, 0.0 }), { 0.0, atan2(1.0, 0.0) }));
    RTCPP_CHECK(RtcppSame(atan2(valarray<double>{ 0.0 }, 1.0), { 0.0 }));
    RTCPP_CHECK(RtcppSame(atan2(0.0, valarray<double>{ -1.0 }), { atan2(0.0, -1.0) }));
    RTCPP_CHECK(RtcppSame(pow(valarray<float>{ 2.0f }, 3.0f), { 8.0f }));

    const valarray<RtcppDual> Duals{ { 8.0, 1.0 } };
    RTCPP_CHECK(RtcppSame(sqrt(Duals), { RtcppDual{ 4.0, 1.0 } }));
    RTCPP_CHECK(RtcppSame(pow(Duals, RtcppDual{ 1.0, 0.0 }), { RtcppDual{ 9.0, 0.0 } }));
}

RTCPP_TEST(ValarraySlice)
{
    valarray<int> Values = RtcppIota(10);

    RTCPP_CHECK(slice(1, 3, 2) == slice(1, 3, 2));
    RTCPP_CHECK(!(slice(1, 3, 2) == slice(1, 3, 3)));
    RTCPP_CHECK(slice().size() == 0 && slice(4, 5, 6).start() == 4 && slice(4, 5, 6).stride() == 6);

    const valarray<int> &Constant = Values;
    RTCPP_CHECK(RtcppSame(Constant[slice(1, 4, 2)], { 1, 3, 5, 7 }));
    RTCPP_CHECK(RtcppSame(valarray<int>(Values[slice(0, 3, 3)]), { 0, 3, 6 }));

    Values[slice(0, 5, 2)] = 0;
    RTCPP_CHECK(RtcppSame(Values, { 0, 1, 0, 3, 0, 5, 0, 7, 0, 9 }));

    Values[slice(0, 5, 2)] = valarray<int>{ 10, 20, 30, 40, 50 };
    Values[slice(1, 5, 2)] += valarray<int>{ 1, 1, 1, 1, 1 };
    Values[slice(1, 2, 1)] *= valarray<int>{ 3, 4 };
    RTCPP_CHECK(RtcppSame(Values, { 10, 6, 80, 4, 30, 6, 40, 8, 50, 10 }));

    /* Overlapping source and destination behave as if the source were read first */
    valarray<int> Overlap = RtcppIota(6);
    Overlap[slice(1, 5, 1)] = Overlap[slice(0, 5, 1)];
    RTCPP_CHECK(RtcppSame(Overlap, { 0, 0, 1, 2, 3, 4 }));

    valarray<int> Self = RtcppIota(4);
    Self[slice(1, 3, 1)] = Self;
    RTCPP_CHECK(RtcppSame(Self, { 0, 0, 1, 2 }));

    valarray<int> Shrink = RtcppIota(6);
    Shrink = Shrink[slice(2, 3, 1)];
    RTCPP_CHECK(RtcppSame(Shrink, { 2, 3, 4 }));

    valarray<int> Compound = RtcppIota(4);
    Compound[slice(0, 2, 2)] -= valarray<int>{ 5, 5 };
    Compound[slice(1, 2, 2)] /= valarray<int>{ 1, 3 };
    Compound[slice(0, 4, 1)] %= valarray<int>{ 100, 100, 100, 1 };
    Compound[slice(0, 1, 1)] <<= valarray<int>{ 2 };
    Compound[slice(1, 1, 1)] >>= valarray<int>{ 1 };
    Compound[slice(2, 1, 1)] ^= valarray<int>{ 1 };
    Compound[slice(2, 1, 1)] &= valarray<int>{ ~0 };
    Compound[slice(3, 1, 1)] |= valarray<int>{ 8 };
    RTCPP_CHECK(RtcppSame(Compound, { -20, 0, -4, 8 }));
}

RTCPP_TEST(ValarrayGslice)
{
    /* The worked example from the standard: start 3, lengths 2 4 3, strides 19 4 1 */
    valarray<size_t> Indices(40);
    for (size_t Index = 0; Index < Indices.size(); Index++)
        Indices[Index] = Index;

    const size_t LengthData[] = { 2, 4, 3 };
    const size_t StrideData[] = { 19, 4, 1 };
    const gslice Selection(3, valarray<size_t>(LengthData, 3), valarray<size_t>(StrideData, 3));
    RTCPP_CHECK(Selection.start() == 3);
    RTCPP_CHECK(RtcppSame(Selection.size(), { size_t(2), size_t(4), size_t(3) }));
    RTCPP_CHECK(RtcppSame(Selection.stride(), { size_t(19), size_t(4), size_t(1) }));

    const valarray<size_t> &Constant = Indices;
    valarray<size_t> Picked = Constant[Selection];
    const size_t Expected[] = { 3, 4, 5, 7, 8, 9, 11, 12, 13, 15, 16, 17, 22, 23, 24, 26, 27, 28, 30, 31, 32, 34, 35, 36 };
    bool Match = Picked.size() == 24;
    for (size_t Index = 0; Match && Index < 24; Index++)
        Match = Picked[Index] == Expected[Index];
    RTCPP_CHECK(Match);

    RTCPP_CHECK(Constant[gslice()].size() == 0);

    valarray<int> Grid = RtcppIota(12);
    const size_t GridLengths[] = { 2, 2 };
    const size_t GridStrides[] = { 6, 1 };
    const gslice Corner(1, valarray<size_t>(GridLengths, 2), valarray<size_t>(GridStrides, 2));
    Grid[Corner] = valarray<int>{ -1, -2, -3, -4 };
    RTCPP_CHECK(RtcppSame(Grid, { 0, -1, -2, 3, 4, 5, 6, -3, -4, 9, 10, 11 }));
    Grid[Corner] *= valarray<int>{ -1, -1, -1, -1 };
    Grid[Corner] += valarray<int>{ 100, 100, 100, 100 };
    RTCPP_CHECK(RtcppSame(valarray<int>(Grid[Corner]), { 101, 102, 103, 104 }));
    Grid[Corner] = 0;
    RTCPP_CHECK(Grid.sum() == 0 + 3 + 4 + 5 + 6 + 9 + 10 + 11);

    Grid[Corner] = Grid[gslice(2, valarray<size_t>(GridLengths, 2), valarray<size_t>(GridStrides, 2))];
    RTCPP_CHECK(RtcppSame(Grid, { 0, 0, 3, 3, 4, 5, 6, 0, 9, 9, 10, 11 }));
}

RTCPP_TEST(ValarrayMaskIndirect)
{
    valarray<int> Values = RtcppIota(6);
    const valarray<bool> Even = Values % 2 == 0;

    const valarray<int> &Constant = Values;
    RTCPP_CHECK(RtcppSame(Constant[Even], { 0, 2, 4 }));

    Values[Even] = -1;
    RTCPP_CHECK(RtcppSame(Values, { -1, 1, -1, 3, -1, 5 }));
    Values[Values > 2] += valarray<int>{ 10, 20 };
    RTCPP_CHECK(RtcppSame(Values, { -1, 1, -1, 13, -1, 25 }));
    Values[Even] = valarray<int>{ 7, 8, 9 };
    RTCPP_CHECK(RtcppSame(valarray<int>(Values[Even]), { 7, 8, 9 }));

    const size_t PickData[] = { 5, 0, 3 };
    const valarray<size_t> Pick(PickData, 3);
    RTCPP_CHECK(RtcppSame(Constant[Pick], { 25, 7, 13 }));

    Values[Pick] = valarray<int>{ 1, 2, 3 };
    RTCPP_CHECK(RtcppSame(Values, { 2, 1, 8, 3, 9, 1 }));
    Values[Pick] *= valarray<int>(10, 3);
    RTCPP_CHECK(RtcppSame(Values, { 20, 1, 8, 30, 9, 10 }));

    valarray<int> Copy;
    Copy = Values[Pick];
    RTCPP_CHECK(RtcppSame(Copy, { 10, 20, 30 }));
    Copy = Values[Even];
    RTCPP_CHECK(RtcppSame(Copy, { 20, 8, 9 }));

    /* Source aliasing the target through another selection */
    valarray<int> Rotate{ 1, 2, 3 };
    const size_t BackData[] = { 2, 0, 1 };
    const size_t ForeData[] = { 0, 1, 2 };
    Rotate[valarray<size_t>(ForeData, 3)] = Rotate[valarray<size_t>(BackData, 3)];
    RTCPP_CHECK(RtcppSame(Rotate, { 3, 1, 2 }));

    valarray<int> Through{ 1, 2, 3, 4 };
    Through[Through > 1] = Through;
    RTCPP_CHECK(RtcppSame(Through, { 1, 1, 2, 3 }));
}
