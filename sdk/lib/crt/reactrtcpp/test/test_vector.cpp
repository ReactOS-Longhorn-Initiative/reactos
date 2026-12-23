/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <vector>, <array> and <span>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <vector>
#include <array>
#include <span>
#include <string>
#include "rtcpptest.h"

using namespace std;

namespace
{
int RtcppAlive;
int RtcppCopiesUntilThrow = -1;

/* Counts live objects and can throw from its copy constructor on demand */
struct RtcppItem
{
    int Value;

    RtcppItem(int Initial = 0) : Value(Initial) { RtcppAlive++; }

    RtcppItem(const RtcppItem &Other) : Value(Other.Value)
    {
        if (RtcppCopiesUntilThrow == 0)
            throw 42;
        if (RtcppCopiesUntilThrow > 0)
            RtcppCopiesUntilThrow--;
        RtcppAlive++;
    }

    RtcppItem &operator=(const RtcppItem &) = default;
    ~RtcppItem() { RtcppAlive--; }
};

constexpr int
RtcppConstexprVector()
{
    vector<int> Values;
    for (int Index = 0; Index < 50; Index++)
        Values.push_back(Index);
    Values.insert(Values.begin() + 10, 3, -1);
    Values.erase(Values.begin(), Values.begin() + 5);
    vector<int> Copy = Values;
    Copy.resize(10);
    int Sum = 0;
    for (int Value : Copy)
        Sum += Value;
    return Sum;
}
static_assert(RtcppConstexprVector() == 5 + 6 + 7 + 8 + 9 - 3 + 10 + 11);

static_assert(contiguous_iterator<vector<int>::iterator> && random_access_iterator<vector<bool>::iterator>);
static_assert(is_nothrow_move_constructible_v<vector<string>> && sizeof(vector<int>) == 3 * sizeof(void *));
static_assert(array{ 1, 2, 3 }.size() == 3 && to_array({ 4, 5 })[1] == 5 && get<1>(array<int, 2>{ 7, 8 }) == 8);
static_assert(span<int, 3>::extent == 3 && sizeof(span<int, 3>) == sizeof(int *));
}

RTCPP_TEST(VectorBasics)
{
    vector<string> Words = { "alpha", "beta" };
    Words.emplace_back(3, 'g');
    Words.insert(Words.begin(), "zero");
    RTCPP_CHECK(Words.size() == 4 && Words[0] == "zero" && Words[3] == "ggg");

    /* Inserting an element of the vector into itself, with and without growth */
    vector<string> Self = { "a", "b", "c" };
    Self.shrink_to_fit();
    Self.insert(Self.begin(), Self[2]);
    Self.push_back(Self[0]);
    Self.insert(Self.begin() + 1, Self.begin(), Self.end());
    RTCPP_CHECK(Self.size() == 10 && Self[0] == "c" && Self[1] == "c" && Self[9] == "c");

    vector<int> Numbers(5, 7);
    Numbers.insert(Numbers.begin() + 2, 3, 1);
    RTCPP_CHECK(Numbers == vector<int>({ 7, 7, 1, 1, 1, 7, 7, 7 }));
    RTCPP_CHECK(std::erase(Numbers, 1) == 3 && Numbers.size() == 5);
    RTCPP_CHECK((vector<int>{ 1, 2 } <=> vector<int>{ 1, 3 }) < 0);

    vector<int> Big(1000);
    vector<int> Small(1);
    Big.swap(Small);
    RTCPP_CHECK(Big.size() == 1 && Small.size() == 1000);
}

RTCPP_TEST(VectorExceptionSafety)
{
    RtcppAlive = 0;
    {
        vector<RtcppItem> Items;
        for (int Index = 0; Index < 8; Index++)
            Items.emplace_back(Index);
        Items.shrink_to_fit();

        /* Growth must leave the vector unchanged when a copy throws (RtcppItem cannot move without throwing) */
        RtcppCopiesUntilThrow = 3;
        bool Threw = false;
        try
        {
            Items.push_back(RtcppItem(99));
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppCopiesUntilThrow = -1;
        RTCPP_CHECK(Threw && Items.size() == 8 && Items[7].Value == 7 && RtcppAlive == 8);

        RtcppCopiesUntilThrow = 2;
        Threw = false;
        try
        {
            vector<RtcppItem> Copy = Items;
        }
        catch (int)
        {
            Threw = true;
        }
        RtcppCopiesUntilThrow = -1;
        RTCPP_CHECK(Threw && RtcppAlive == 8);

        Items.insert(Items.begin() + 3, 4, RtcppItem(5));
        Items.erase(Items.begin(), Items.begin() + 2);
        RTCPP_CHECK(Items.size() == 10 && Items[1].Value == 5 && RtcppAlive == 10);
    }
    RTCPP_CHECK(RtcppAlive == 0);
}

RTCPP_TEST(VectorDifferential)
{
    /* Mirror random edits on a plain array model */
    vector<int> Values;
    int Model[4096];
    int Count = 0;
    unsigned Seed = 12345;

    for (int Step = 0; Step < 3000; Step++)
    {
        Seed = Seed * 1103515245 + 12345;
        const int Action = (Seed >> 16) % 5;
        const int Where = Count ? static_cast<int>((Seed >> 8) % (Count + 1)) : 0;

        if (Action <= 1 && Count < 4000)
        {
            Values.insert(Values.begin() + Where, Step);
            for (int Move = Count; Move > Where; Move--)
                Model[Move] = Model[Move - 1];
            Model[Where] = Step;
            Count++;
        }
        else if (Action == 2 && Count)
        {
            const int Erase = Where == Count ? Count - 1 : Where;
            Values.erase(Values.begin() + Erase);
            for (int Move = Erase; Move + 1 < Count; Move++)
                Model[Move] = Model[Move + 1];
            Count--;
        }
        else if (Action == 3)
        {
            Values.push_back(-Step);
            Model[Count++] = -Step;
        }
        else if (Count)
        {
            Values.pop_back();
            Count--;
        }
    }

    bool Same = static_cast<int>(Values.size()) == Count;
    for (int Index = 0; Same && Index < Count; Index++)
        Same = Values[Index] == Model[Index];
    RTCPP_CHECK(Same);
}

RTCPP_TEST(VectorBool)
{
    vector<bool> Bits(70, false);
    Bits[3] = true;
    Bits[69] = true;
    Bits.push_back(true);
    RTCPP_CHECK(Bits.size() == 71 && Bits[3] && Bits[69] && Bits.back() && !Bits[68]);

    Bits.flip();
    RTCPP_CHECK(!Bits[3] && Bits[4]);
    Bits.insert(Bits.begin(), 2, true);
    Bits.erase(Bits.begin() + 2);
    RTCPP_CHECK(Bits.size() == 72 && Bits[0] && Bits[1] && Bits[2]);

    int Ones = 0;
    for (bool Bit : Bits)
        Ones += Bit;
    RTCPP_CHECK(Ones == 72 - 3);

    vector<bool> Copy = Bits;
    RTCPP_CHECK(Copy == Bits && hash<vector<bool>>()(Copy) == hash<vector<bool>>()(Bits));
    vector<bool>::swap(Copy[0], Copy[71]);
    RTCPP_CHECK(Copy[0] == Bits[71]);
}

RTCPP_TEST(ArrayAndSpan)
{
    array<int, 4> Values = { 4, 3, 2, 1 };
    span<int> All(Values);
    span<int, 2> Front = All.first<2>();
    span<const int> Back = All.last(2);

    Front[1] = 30;
    RTCPP_CHECK(Values[1] == 30 && Back[0] == 2 && All.subspan(1, 2).size() == 2 && All.size_bytes() == 16);

    vector<int> Dynamic = { 1, 2, 3 };
    span Deduced(Dynamic);
    RTCPP_CHECK(Deduced.size() == 3 && as_bytes(Deduced).size() == 12);

    bool Threw = false;
    try
    {
        (void)Values.at(4);
    }
    catch (const out_of_range &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw && (array<int, 2>{ 1, 2 } < array<int, 2>{ 1, 3 }));
}
