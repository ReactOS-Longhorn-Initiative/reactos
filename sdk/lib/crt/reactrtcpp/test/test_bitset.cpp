/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <bitset>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <bitset>
#include <string>
#include <stdexcept>
#include "rtcpptest.h"

using namespace std;

namespace
{
constexpr bitset<10> RtcppConstantBits(0x2A5);
static_assert(RtcppConstantBits[0] && !RtcppConstantBits[1] && RtcppConstantBits[9] && RtcppConstantBits.size() == 10);
static_assert(bitset<0>().size() == 0 && bitset<200>().size() == 200);
constexpr bitset<4> RtcppSmallBits(0x1E);
static_assert(!RtcppSmallBits[0] && RtcppSmallBits[3], "bits past N are dropped");

template <class Bits>
bool
RtcppThrowsOutOfRange(
    Bits &Value,
    size_t Pos)
{
    try
    {
        (void)Value.test(Pos);
    }
    catch (const out_of_range &)
    {
        return true;
    }
    return false;
}
}

RTCPP_TEST(BitsetBasics)
{
    bitset<8> Bits(0xA5);
    RTCPP_CHECK(Bits.count() == 4 && Bits.to_ulong() == 0xA5 && Bits.to_string() == "10100101");
    RTCPP_CHECK(Bits.test(0) && !Bits.test(1) && Bits.any() && !Bits.none() && !Bits.all());

    Bits.set(1);
    Bits.reset(0);
    Bits.flip(7);
    RTCPP_CHECK(Bits.to_string() == "00100110");
    Bits.set(3, false);
    Bits.set(4, true);
    RTCPP_CHECK(Bits.to_ulong() == 0x36);

    Bits[0] = true;
    Bits[1] = Bits[0];
    Bits[2].flip();
    RTCPP_CHECK(Bits[0] && Bits[1] && !Bits[2] && ~Bits[2]);
    bool Read = Bits[4];
    RTCPP_CHECK(Read);

    RTCPP_CHECK(Bits.set().all() && Bits.count() == 8 && Bits.reset().none() && Bits.flip().all());
    RTCPP_CHECK((~Bits).none() && Bits == bitset<8>(0xFF) && Bits != bitset<8>(0xFE));

    RTCPP_CHECK(RtcppThrowsOutOfRange(Bits, 8) && !RtcppThrowsOutOfRange(Bits, 7));
    bool Threw = false;
    try
    {
        Bits.set(9);
    }
    catch (const out_of_range &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);

    bitset<0> Empty;
    RTCPP_CHECK(Empty.none() && Empty.all() && !Empty.any() && Empty.count() == 0 && Empty.to_string().empty() && Empty.to_ullong() == 0);
    Empty.set();
    Empty <<= 3;
    RTCPP_CHECK(Empty.none());
}

RTCPP_TEST(BitsetOperators)
{
    bitset<12> Left(0b1100'1010'0110);
    bitset<12> Right(0b1010'0101'0011);
    RTCPP_CHECK((Left & Right).to_ulong() == 0b1000'0000'0010);
    RTCPP_CHECK((Left | Right).to_ulong() == 0b1110'1111'0111);
    RTCPP_CHECK((Left ^ Right).to_ulong() == 0b0110'1111'0101);

    RTCPP_CHECK((Left << 4).to_ulong() == 0b1010'0110'0000 && (Left >> 4).to_ulong() == 0b0000'1100'1010);
    RTCPP_CHECK((Left << 12).none() && (Left >> 100).none() && (Left << 0) == Left);

    /* Shifts across word boundaries */
    bitset<150> Wide;
    Wide.set(0);
    Wide.set(63);
    Wide.set(64);
    Wide.set(149);
    bitset<150> Shifted = Wide << 70;
    RTCPP_CHECK(Shifted.count() == 3 && Shifted[70] && Shifted[133] && Shifted[134]);
    Shifted >>= 70;
    RTCPP_CHECK(Shifted.count() == 3 && Shifted[0] && Shifted[63] && Shifted[64] && !Shifted[149]);
    bitset<150> Down = Wide >> 1;
    RTCPP_CHECK(Down.count() == 3 && Down[62] && Down[63] && Down[148]);
    bitset<150> Up = Wide << 1;
    RTCPP_CHECK(Up.count() == 3 && Up[1] && Up[64] && Up[65]);
    RTCPP_CHECK(Wide.count() == 4 && (~Wide).count() == 146 && bitset<150>().flip().all());

    /* Bits past 64 do not fit in to_ullong */
    bool Threw = false;
    try
    {
        (void)Wide.to_ullong();
    }
    catch (const overflow_error &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);
    bitset<150> Small(0xFFFF'FFFF'FFFF'FFFFull);
    RTCPP_CHECK(Small.to_ullong() == 0xFFFF'FFFF'FFFF'FFFFull && Small.count() == 64);

    /* unsigned long is 32 bits here */
    bitset<40> Forty(0x1'0000'0000ull);
    Threw = false;
    try
    {
        (void)Forty.to_ulong();
    }
    catch (const overflow_error &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw == (sizeof(unsigned long) < 8) && Forty.to_ullong() == 0x1'0000'0000ull);

    Left &= Right;
    Left |= bitset<12>(1);
    Left ^= bitset<12>(3);
    RTCPP_CHECK(Left.to_ulong() == 0b1000'0000'0000);
}

RTCPP_TEST(BitsetStrings)
{
    bitset<8> FromText(string("1101"));
    RTCPP_CHECK(FromText.to_ulong() == 0b1101);
    bitset<8> Partial(string("xx110011yy"), 2, 6);
    RTCPP_CHECK(Partial.to_ulong() == 0b110011);
    bitset<4> Truncated(string("101111"));
    RTCPP_CHECK(Truncated.to_ulong() == 0b1011);
    bitset<8> Custom(string("..XX.X"), 0, string::npos, '.', 'X');
    RTCPP_CHECK(Custom.to_ulong() == 0b001101);
    bitset<8> FromPointer("0110");
    RTCPP_CHECK(FromPointer.to_ulong() == 0b0110);
    bitset<8> Counted("111000", 3);
    RTCPP_CHECK(Counted.to_ulong() == 0b111);
    bitset<8> Wide(L"ab", 2, L'a', L'b');
    RTCPP_CHECK(Wide.to_ulong() == 0b01);

    bool Threw = false;
    try
    {
        bitset<8> Bad(string("10201"));
    }
    catch (const invalid_argument &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);
    Threw = false;
    try
    {
        bitset<8> Past(string("10"), 3);
    }
    catch (const out_of_range &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);

    bitset<6> Bits(0b100101);
    RTCPP_CHECK(Bits.to_string() == "100101");
    RTCPP_CHECK(Bits.to_string('o', 'i') == "iooioi");
    RTCPP_CHECK(Bits.to_string<wchar_t>() == L"100101" && Bits.to_string<wchar_t>(L'-', L'+') == L"+--+-+");
    RTCPP_CHECK((Bits.to_string<char, char_traits<char>, allocator<char>>() == "100101"));
}

RTCPP_TEST(BitsetHash)
{
    hash<bitset<70>> Hasher;
    bitset<70> First;
    First.set(65);
    bitset<70> Second;
    Second.set(65);
    RTCPP_CHECK(Hasher(First) == Hasher(Second));
    Second.set(1);
    RTCPP_CHECK(Hasher(First) != Hasher(Second));
}
