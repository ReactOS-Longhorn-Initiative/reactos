/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <format>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <format>
#include <string>
#include <string_view>
#include <iterator>
#include <limits>
#include <chrono>
#include "rtcpptest.h"

using namespace std;

namespace
{
struct RtcppPoint
{
    int X;
    int Y;
};

struct RtcppWrapped
{
    int Value;
};

/* Only formattable as a non-const lvalue, which P2418 allows */
struct RtcppMutable
{
    int Calls = 0;
};

template <class... Args>
bool
RtcppThrows(
    string_view Format,
    Args &&...Values)
{
    try
    {
        (void)vformat(Format, make_format_args(Values...));
    }
    catch (const format_error &)
    {
        return true;
    }
    return false;
}

template <class... Args>
bool
RtcppThrowsWide(
    wstring_view Format,
    Args &&...Values)
{
    try
    {
        (void)vformat(Format, make_wformat_args(Values...));
    }
    catch (const format_error &)
    {
        return true;
    }
    return false;
}
}

template <>
struct std::formatter<RtcppPoint>
{
    constexpr format_parse_context::iterator
    parse(
        format_parse_context &Context)
    {
        return Context.begin();
    }

    format_context::iterator
    format(
        const RtcppPoint &Point,
        format_context &Context) const
    {
        return format_to(Context.out(), "({}, {})", Point.X, Point.Y);
    }
};

template <>
struct std::formatter<RtcppWrapped> : std::formatter<int>
{
    format_context::iterator
    format(
        const RtcppWrapped &Wrapped,
        format_context &Context) const
    {
        return std::formatter<int>::format(Wrapped.Value, Context);
    }
};

template <>
struct std::formatter<RtcppMutable>
{
    constexpr format_parse_context::iterator
    parse(
        format_parse_context &Context)
    {
        return Context.begin();
    }

    format_context::iterator
    format(
        RtcppMutable &Object,
        format_context &Context) const
    {
        Object.Calls++;
        return format_to(Context.out(), "calls={}", Object.Calls);
    }
};

RTCPP_TEST(FormatBasics)
{
    RTCPP_CHECK(format("") == "");
    RTCPP_CHECK(format("plain") == "plain");
    RTCPP_CHECK(format("{}", 42) == "42");
    RTCPP_CHECK(format("{} {}", "a", 'b') == "a b");
    RTCPP_CHECK(format("{1}{0}", 'a', 'b') == "ba");
    RTCPP_CHECK(format("{0}{0}{1}", 1, 2) == "112");
    RTCPP_CHECK(format("{{}}") == "{}");
    RTCPP_CHECK(format("a{{b}}c{}", 1) == "a{b}c1");
    RTCPP_CHECK(format("{}", string("str")) == "str");
    RTCPP_CHECK(format("{}", string_view("view")) == "view");
    const char *Pointer = "cstr";
    RTCPP_CHECK(format("{}", Pointer) == "cstr");
    char Mutable[] = "array";
    RTCPP_CHECK(format("{}", Mutable) == "array");
    RTCPP_CHECK(format("{}", true) == "true");
    RTCPP_CHECK(format("{}", false) == "false");
}

RTCPP_TEST(FormatIntegers)
{
    RTCPP_CHECK(format("{}", -42) == "-42");
    RTCPP_CHECK(format("{}", numeric_limits<long long>::min()) == "-9223372036854775808");
    RTCPP_CHECK(format("{}", numeric_limits<unsigned long long>::max()) == "18446744073709551615");
    RTCPP_CHECK(format("{}", static_cast<short>(-7)) == "-7");
    RTCPP_CHECK(format("{}", static_cast<unsigned char>(200)) == "200");
    RTCPP_CHECK(format("{}", static_cast<signed char>(-100)) == "-100");
    RTCPP_CHECK(format("{:5}", 42) == "   42");
    RTCPP_CHECK(format("{:<5}", 42) == "42   ");
    RTCPP_CHECK(format("{:^5}", 42) == " 42  ");
    RTCPP_CHECK(format("{:>5}", 42) == "   42");
    RTCPP_CHECK(format("{:*^6}", 42) == "**42**");
    RTCPP_CHECK(format("{:+}", 5) == "+5");
    RTCPP_CHECK(format("{: }", 5) == " 5");
    RTCPP_CHECK(format("{:-}", 5) == "5");
    RTCPP_CHECK(format("{: }", -5) == "-5");
    RTCPP_CHECK(format("{:b}", 5) == "101");
    RTCPP_CHECK(format("{:#b}", 5) == "0b101");
    RTCPP_CHECK(format("{:#B}", 5) == "0B101");
    RTCPP_CHECK(format("{:o}", 8) == "10");
    RTCPP_CHECK(format("{:#o}", 8) == "010");
    RTCPP_CHECK(format("{:#o}", 0) == "0");
    RTCPP_CHECK(format("{:x}", 255) == "ff");
    RTCPP_CHECK(format("{:#x}", 255) == "0xff");
    RTCPP_CHECK(format("{:#X}", 255) == "0XFF");
    RTCPP_CHECK(format("{:#x}", -255) == "-0xff");
    RTCPP_CHECK(format("{:d}", 17) == "17");
    RTCPP_CHECK(format("{:05}", 42) == "00042");
    RTCPP_CHECK(format("{:05}", -42) == "-0042");
    RTCPP_CHECK(format("{:+05}", 42) == "+0042");
    RTCPP_CHECK(format("{:#010x}", 255) == "0x000000ff");
    RTCPP_CHECK(format("{:<05}", 42) == "42   ");
    RTCPP_CHECK(format("{:c}", 65) == "A");
    RTCPP_CHECK(format("{:3c}", 65) == "A  ");
    RTCPP_CHECK(format("{:#b}", 0) == "0b0");
    RTCPP_CHECK(format("{:L}", 1234567) == "1234567");
    RTCPP_CHECK(format("{:x}", numeric_limits<unsigned long long>::max()) == "ffffffffffffffff");
    RTCPP_CHECK(format("{:b}", numeric_limits<long long>::min()) == "-1000000000000000000000000000000000000000000000000000000000000000");
}

RTCPP_TEST(FormatCharsAndBools)
{
    RTCPP_CHECK(format("{}", 'x') == "x");
    RTCPP_CHECK(format("{:3}", 'x') == "x  ");
    RTCPP_CHECK(format("{:>3}", 'x') == "  x");
    RTCPP_CHECK(format("{:c}", 'x') == "x");
    RTCPP_CHECK(format("{:d}", 'A') == "65");
    RTCPP_CHECK(format("{:#x}", 'A') == "0x41");
    RTCPP_CHECK(format("{:4d}", 'A') == "  65");
    RTCPP_CHECK(format("{:d}", static_cast<char>(-1)) == "255");
    RTCPP_CHECK(format("{:6}", true) == "true  ");
    RTCPP_CHECK(format("{:>6}", false) == " false");
    RTCPP_CHECK(format("{:s}", true) == "true");
    RTCPP_CHECK(format("{:d}", true) == "1");
    RTCPP_CHECK(format("{:#x}", true) == "0x1");
    RTCPP_CHECK(format("{:3d}", false) == "  0");
    RTCPP_CHECK(format("{:L}", true) == "true");
}

RTCPP_TEST(FormatStrings)
{
    RTCPP_CHECK(format("{:10}", "hi") == "hi        ");
    RTCPP_CHECK(format("{:>10}", "hi") == "        hi");
    RTCPP_CHECK(format("{:^10}", "hi") == "    hi    ");
    RTCPP_CHECK(format("{:*^7}", "ab") == "**ab***");
    RTCPP_CHECK(format("{:.3}", "abcdef") == "abc");
    RTCPP_CHECK(format("{:>8.3}", "abcdef") == "     abc");
    RTCPP_CHECK(format("{:.0}", "abc") == "");
    RTCPP_CHECK(format("{:.10}", "abc") == "abc");
    RTCPP_CHECK(format("{:s}", string_view("sv")) == "sv");
    RTCPP_CHECK(format("{:2}", "longer") == "longer");
    RTCPP_CHECK(format("{:<<5}", "a") == "a<<<<");
    RTCPP_CHECK(format("{:^^5}", "a") == "^^a^^");
}

RTCPP_TEST(FormatPointers)
{
    RTCPP_CHECK(format("{}", nullptr) == "0x0");
    RTCPP_CHECK(format("{:p}", reinterpret_cast<void *>(0x1234)) == "0x1234");
    RTCPP_CHECK(format("{}", reinterpret_cast<const void *>(0xabcdef)) == "0xabcdef");
    RTCPP_CHECK(format("{:>8}", nullptr) == "     0x0");
    RTCPP_CHECK(format("{:<6}", nullptr) == "0x0   ");
}

RTCPP_TEST(FormatFloatShortest)
{
    RTCPP_CHECK(format("{}", 1.0) == "1");
    RTCPP_CHECK(format("{}", 0.1) == "0.1");
    RTCPP_CHECK(format("{}", -2.5) == "-2.5");
    RTCPP_CHECK(format("{}", 1e20) == "1e+20");
    RTCPP_CHECK(format("{}", 1e21) == "1e+21");
    RTCPP_CHECK(format("{}", 123456789.0) == "123456789");
    RTCPP_CHECK(format("{}", 1.5e-7) == "1.5e-07");
    RTCPP_CHECK(format("{}", 0.0001) == "1e-04");
    RTCPP_CHECK(format("{}", 1.0 / 3) == "0.3333333333333333");
    RTCPP_CHECK(format("{}", 0.1f) == "0.1");
    RTCPP_CHECK(format("{}", 3.14f) == "3.14");
    RTCPP_CHECK(format("{}", 1.5L) == "1.5");
    RTCPP_CHECK(format("{}", -0.0) == "-0");
    RTCPP_CHECK(format("{:+}", 0.0) == "+0");
    RTCPP_CHECK(format("{: }", 1.5) == " 1.5");
    RTCPP_CHECK(format("{}", numeric_limits<double>::max()) == "1.7976931348623157e+308");
    RTCPP_CHECK(format("{}", numeric_limits<double>::denorm_min()) == "5e-324");
    RTCPP_CHECK(format("{}", numeric_limits<float>::max()) == "3.4028235e+38");
    RTCPP_CHECK(format("{:8}", 1.5) == "     1.5");
    RTCPP_CHECK(format("{:<8}", 1.5) == "1.5     ");
    RTCPP_CHECK(format("{:08}", -1.5) == "-00001.5");
}

RTCPP_TEST(FormatFloatPrecision)
{
    RTCPP_CHECK(format("{:.3}", 3.14159) == "3.14");
    RTCPP_CHECK(format("{:.0}", 1.5) == "2");
    RTCPP_CHECK(format("{:.1}", 0.25) == "0.2");
    RTCPP_CHECK(format("{:e}", 1234.5) == "1.234500e+03");
    RTCPP_CHECK(format("{:E}", 1234.5) == "1.234500E+03");
    RTCPP_CHECK(format("{:.2e}", 0.0) == "0.00e+00");
    RTCPP_CHECK(format("{:.0e}", 25.0) == "2e+01");
    RTCPP_CHECK(format("{:f}", 1.0 / 3) == "0.333333");
    RTCPP_CHECK(format("{:.10f}", 0.1) == "0.1000000000");
    RTCPP_CHECK(format("{:.20f}", 0.1) == "0.10000000000000000555");
    RTCPP_CHECK(format("{:.0f}", 2.5) == "2");
    RTCPP_CHECK(format("{:.0f}", 3.5) == "4");
    RTCPP_CHECK(format("{:.2f}", 1e300).size() == 304);
    RTCPP_CHECK(format("{:F}", 1.5) == "1.500000");
    RTCPP_CHECK(format("{:g}", 1e-5) == "1e-05");
    RTCPP_CHECK(format("{:g}", 123456789.0) == "1.23457e+08");
    RTCPP_CHECK(format("{:g}", 100000.0) == "100000");
    RTCPP_CHECK(format("{:g}", 1000000.0) == "1e+06");
    RTCPP_CHECK(format("{:G}", 1e-10) == "1E-10");
    RTCPP_CHECK(format("{:.3g}", 0.0001234) == "0.000123");
    RTCPP_CHECK(format("{:.10}", 3.14f) == "3.140000105");
    RTCPP_CHECK(format("{:06.2f}", 3.14159) == "003.14");
    RTCPP_CHECK(format("{:+08.2f}", 3.14159) == "+0003.14");
    RTCPP_CHECK(format("{:<08.2f}", 3.14159) == "3.14    ");
    RTCPP_CHECK(format("{:08.3f}", -3.14159) == "-003.142");
    RTCPP_CHECK(format("{:^9.1f}", 2.25) == "   2.2   ");
    RTCPP_CHECK(format("{:.150f}", 1.0).size() == 152);
    RTCPP_CHECK(format("{:.3e}", 9.9996) == "1.000e+01");
}

RTCPP_TEST(FormatFloatAlternateAndHex)
{
    RTCPP_CHECK(format("{:#}", 1.0) == "1.");
    RTCPP_CHECK(format("{:#}", 1e300) == "1.e+300");
    RTCPP_CHECK(format("{:#.3}", 1.0) == "1.");
    RTCPP_CHECK(format("{:#g}", 1.0) == "1.00000");
    RTCPP_CHECK(format("{:#g}", 100.0) == "100.000");
    RTCPP_CHECK(format("{:#g}", 0.0001) == "0.000100000");
    RTCPP_CHECK(format("{:#g}", 0.0) == "0.00000");
    RTCPP_CHECK(format("{:#.3g}", 1e20) == "1.00e+20");
    RTCPP_CHECK(format("{:#.0e}", 1.0) == "1.e+00");
    RTCPP_CHECK(format("{:#.0f}", 2.0) == "2.");
    RTCPP_CHECK(format("{:#.2f}", 2.0) == "2.00");
    RTCPP_CHECK(format("{:a}", 1.0) == "1p+0");
    RTCPP_CHECK(format("{:a}", 0.5) == "1p-1");
    RTCPP_CHECK(format("{:a}", 3.0) == "1.8p+1");
    RTCPP_CHECK(format("{:a}", -0.1) == "-1.999999999999ap-4");
    RTCPP_CHECK(format("{:.3a}", 1.0) == "1.000p+0");
    RTCPP_CHECK(format("{:.1a}", 1.96875) == "2.0p+0");
    RTCPP_CHECK(format("{:A}", 255.0) == "1.FEP+7");
    RTCPP_CHECK(format("{:#a}", 1.0) == "1.p+0");
    RTCPP_CHECK(format("{:a}", 0.0) == "0p+0");
    RTCPP_CHECK(format("{:a}", 1.5f) == "1.8p+0");
    RTCPP_CHECK(format("{:010a}", 1.0) == "0000001p+0");
}

RTCPP_TEST(FormatFloatSpecialValues)
{
    const double Inf = numeric_limits<double>::infinity();
    const double Nan = numeric_limits<double>::quiet_NaN();

    RTCPP_CHECK(format("{}", Inf) == "inf");
    RTCPP_CHECK(format("{}", -Inf) == "-inf");
    RTCPP_CHECK(format("{:F}", -Inf) == "-INF");
    RTCPP_CHECK(format("{:E}", Inf) == "INF");
    RTCPP_CHECK(format("{}", Nan) == "nan");
    RTCPP_CHECK(format("{:+}", Nan) == "+nan");
    RTCPP_CHECK(format("{:G}", Nan) == "NAN");
    RTCPP_CHECK(format("{:05}", Inf) == "  inf");
    RTCPP_CHECK(format("{:<6}", Inf) == "inf   ");
    RTCPP_CHECK(format("{:#}", Inf) == "inf");
    RTCPP_CHECK(format("{:.3f}", -Inf) == "-inf");
    RTCPP_CHECK(format("{:a}", Inf) == "inf");
}

RTCPP_TEST(FormatUnicode)
{
    /* U+2605 BLACK STAR as fill, three UTF-8 code units */
    RTCPP_CHECK(format("{:\xE2\x98\x85" "^7}", "ab") == "\xE2\x98\x85\xE2\x98\x85" "ab" "\xE2\x98\x85\xE2\x98\x85\xE2\x98\x85");
    RTCPP_CHECK(format("{:\xE2\x98\x85" "<4}", 1) == "1\xE2\x98\x85\xE2\x98\x85\xE2\x98\x85");
    /* U+00E9 as fill with zero ignored once an alignment is given */
    RTCPP_CHECK(format("{:\xC3\xA9" ">05}", 7) == "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9" "7");
    /* U+4E2D is two columns wide */
    RTCPP_CHECK(format("{:6}", "\xE4\xB8\xAD") == "\xE4\xB8\xAD    ");
    RTCPP_CHECK(format("{:.3}", "\xE4\xB8\xAD\xE4\xB8\xAD") == "\xE4\xB8\xAD");
    RTCPP_CHECK(format("{:.4}", "\xE4\xB8\xAD\xE4\xB8\xAD") == "\xE4\xB8\xAD\xE4\xB8\xAD");
    /* e followed by U+0301 COMBINING ACUTE is one column */
    RTCPP_CHECK(format("{:3}", "e\xCC\x81") == "e\xCC\x81  ");
    RTCPP_CHECK(format("{:.1}", "e\xCC\x81x") == "e\xCC\x81");
    /* U+1F600 is two columns, four code units */
    RTCPP_CHECK(format("{:>4}", "\xF0\x9F\x98\x80") == "  \xF0\x9F\x98\x80");

    RTCPP_CHECK(format(L"{:\u2605^7}", L"ab") == L"\u2605\u2605ab\u2605\u2605\u2605");
    RTCPP_CHECK(format(L"{:\U0001F600>4}", 1) == L"\U0001F600\U0001F600\U0001F6001");
    RTCPP_CHECK(format(L"{:4}", L"\U0001F600") == L"\U0001F600  ");
    RTCPP_CHECK(format(L"{:.1}", L"\U0001F600x") == L"");
    RTCPP_CHECK(format(L"{:.2}", L"\U0001F600x") == L"\U0001F600");
    RTCPP_CHECK(format(L"{:5}", L"\x4E2D") == L"\x4E2D   ");
}

RTCPP_TEST(FormatNestedFields)
{
    RTCPP_CHECK(format("{:{}}", 7, 5) == "    7");
    RTCPP_CHECK(format("{0:{1}.{2}f}", 3.14159, 8, 2) == "    3.14");
    RTCPP_CHECK(format("{:*^{}}", "x", 5) == "**x**");
    RTCPP_CHECK(format("{:.{}}", "abcdef", 2) == "ab");
    RTCPP_CHECK(format("{:{}.{}}", 2.0 / 3, 10, 3) == "     0.667");
    RTCPP_CHECK(format("{0:>{1}}|{0:<{1}}", 1, 3u) == "  1|1  ");
    RTCPP_CHECK(format("{:{}}", "w", 0) == "w");
    RTCPP_CHECK(format("{:{}}", 1, 4LL) == "   1");
}

RTCPP_TEST(FormatWide)
{
    RTCPP_CHECK(format(L"{} {}", 42, L"hi") == L"42 hi");
    RTCPP_CHECK(format(L"{}", 'c') == L"c");
    RTCPP_CHECK(format(L"{}", L'w') == L"w");
    RTCPP_CHECK(format(L"{:x}", 255) == L"ff");
    RTCPP_CHECK(format(L"{:>6.2f}", 3.14159) == L"  3.14");
    RTCPP_CHECK(format(L"{}", wstring(L"ws")) == L"ws");
    RTCPP_CHECK(format(L"{}", wstring_view(L"wv")) == L"wv");
    RTCPP_CHECK(format(L"{:*<5}", true) == L"true*");
    RTCPP_CHECK(format(L"{}", nullptr) == L"0x0");
    RTCPP_CHECK(format(L"{{{}}}", 1) == L"{1}");
    RTCPP_CHECK(format(L"{:e}", 1.0) == L"1.000000e+00");
    RTCPP_CHECK(formatted_size(L"{:10}", 1) == 10);
}

RTCPP_TEST(FormatOutputs)
{
    string Text;
    format_to(back_inserter(Text), "{}-{}", 1, 2);
    RTCPP_CHECK(Text == "1-2");

    char Buffer[32] = {};
    char *End = format_to(Buffer, "{:>4}", 12);
    RTCPP_CHECK(End == Buffer + 4);
    RTCPP_CHECK(string(Buffer, End) == "  12");

    char Small[8] = {};
    auto Result = format_to_n(Small, 3, "{}", 123456);
    RTCPP_CHECK(Result.size == 6);
    RTCPP_CHECK(Result.out == Small + 3);
    RTCPP_CHECK(string(Small, 3) == "123");

    auto Zero = format_to_n(Small, 0, "{}", 99);
    RTCPP_CHECK(Zero.size == 2);
    RTCPP_CHECK(Zero.out == Small);

    RTCPP_CHECK(formatted_size("{:10}", 1) == 10);
    RTCPP_CHECK(formatted_size("{}", "") == 0);

    /* Longer than the internal buffers */
    string Long(1000, 'x');
    RTCPP_CHECK(format("{}{}", Long, 1) == Long + "1");
    RTCPP_CHECK(format("{:>1200}", 'y').size() == 1200);
    string Through;
    format_to(back_inserter(Through), "{:-^700}", "mid");
    RTCPP_CHECK(Through.size() == 700 && Through[349] == 'i');
    RTCPP_CHECK(formatted_size("{:1000}{:1000}", 1, 2) == 2000);

    wstring Wide;
    format_to(back_inserter(Wide), L"{:04}", 7);
    RTCPP_CHECK(Wide == L"0007");

    int Value = 5;
    RTCPP_CHECK(vformat("{} {}", make_format_args(Value, "two")) == "5 two");
    RTCPP_CHECK(vformat(L"{}", make_wformat_args(Value)) == L"5");
    string Via;
    vformat_to(back_inserter(Via), "{:x}", make_format_args(Value));
    RTCPP_CHECK(Via == "5");
}

RTCPP_TEST(FormatCustomTypes)
{
    RTCPP_CHECK(format("{}", RtcppPoint{ 1, -2 }) == "(1, -2)");
    RTCPP_CHECK(format("[{}|{}]", RtcppPoint{ 3, 4 }, 5) == "[(3, 4)|5]");
    RTCPP_CHECK(format("{:>5}", RtcppWrapped{ 3 }) == "    3");
    RTCPP_CHECK(format("{:#06x}", RtcppWrapped{ 255 }) == "0x00ff");
    RTCPP_CHECK(format("{1:+}{0}", RtcppWrapped{ 1 }, RtcppWrapped{ 2 }) == "+21");

    RtcppMutable Object;
    RTCPP_CHECK(format("{}", Object) == "calls=1");
    RTCPP_CHECK(format("{} {}", Object, Object) == "calls=2 calls=3");
    RTCPP_CHECK(Object.Calls == 3);

    /* basic_format_arg and visit_format_arg */
    int Number = 9;
    double Real = 2.5;
    auto Store = make_format_args(Number, Real, "s");
    format_args Args(Store);
    RTCPP_CHECK(static_cast<bool>(Args.get(0)));
    RTCPP_CHECK(static_cast<bool>(Args.get(2)));
    RTCPP_CHECK(!Args.get(3));
    RTCPP_CHECK(visit_format_arg([](auto Arg) { return is_same_v<decltype(Arg), int>; }, Args.get(0)));
    RTCPP_CHECK(visit_format_arg([](auto Arg) { return is_same_v<decltype(Arg), double>; }, Args.get(1)));
    RTCPP_CHECK(visit_format_arg([](auto Arg) { return is_same_v<decltype(Arg), const char *>; }, Args.get(2)));
    RTCPP_CHECK(visit_format_arg([](auto Arg) { return is_same_v<decltype(Arg), monostate>; }, Args.get(5)));

    /* A formatter used directly */
    formatter<int> Direct;
    format_parse_context Parse("x}");
    RTCPP_CHECK(*Direct.parse(Parse) == '}');
}

RTCPP_TEST(FormatErrors)
{
    int One = 1;
    double Half = 0.5;
    int Negative = -1;
    int Big = 300;
    const char *Text = "t";

    RTCPP_CHECK(RtcppThrows("{"));
    RTCPP_CHECK(RtcppThrows("}"));
    RTCPP_CHECK(RtcppThrows("{}"));
    RTCPP_CHECK(RtcppThrows("{1}", One));
    RTCPP_CHECK(RtcppThrows("{0}{}", One));
    RTCPP_CHECK(RtcppThrows("{}{0}", One));
    RTCPP_CHECK(RtcppThrows("{:d}", Text));
    RTCPP_CHECK(RtcppThrows("{:s}", One));
    RTCPP_CHECK(RtcppThrows("{:.2}", One));
    RTCPP_CHECK(RtcppThrows("{:+}", Text));
    RTCPP_CHECK(RtcppThrows("{:#}", Text));
    RTCPP_CHECK(RtcppThrows("{:L}", Text));
    RTCPP_CHECK(RtcppThrows("{:+c}", One));
    RTCPP_CHECK(RtcppThrows("{:c}", Big));
    RTCPP_CHECK(RtcppThrows("{:{}}", One, Half));
    RTCPP_CHECK(RtcppThrows("{:{}}", One, Negative));
    RTCPP_CHECK(RtcppThrows("{:.{}f}", Half, Text));
    RTCPP_CHECK(RtcppThrows("{:{<5}", One));
    RTCPP_CHECK(RtcppThrows("{:01}", One) == false);
    RTCPP_CHECK(RtcppThrows("{:00}", One));
    RTCPP_CHECK(RtcppThrows("{00}", One));
    RTCPP_CHECK(RtcppThrows("{:.}", Half));
    RTCPP_CHECK(RtcppThrows("{:5x5}", One));
    RTCPP_CHECK(RtcppThrows("{:99999999999}", One));
    RTCPP_CHECK(RtcppThrows("{:p}", One));
    RTCPP_CHECK(RtcppThrows("{:+}", nullptr));
    RTCPP_CHECK(RtcppThrows("{:+}", 'c'));
    RTCPP_CHECK(RtcppThrows("{:#}", true));
    RTCPP_CHECK(RtcppThrows("{:.1}", true));
    RTCPP_CHECK(RtcppThrows("{:z}", Half));
    RTCPP_CHECK(RtcppThrowsWide(L"{:\x4E2D}", One));
    RTCPP_CHECK(RtcppThrowsWide(L"{0:{1}}", One, Half));

    bool Caught = false;
    try
    {
        (void)vformat("{:{}}", make_format_args(One, Negative));
    }
    catch (const runtime_error &Error)
    {
        Caught = Error.what() != nullptr;
    }
    RTCPP_CHECK(Caught);
}

namespace
{
using namespace std::chrono;

sys_seconds
RtcppSampleTime()
{
    return sys_days(2024y / March / 15) + 13h + 5min + 9s;
}

template <class Value>
bool
RtcppChronoThrows(
    string_view Format,
    const Value &Object)
{
    try
    {
        (void)vformat(Format, make_format_args(Object));
    }
    catch (const format_error &)
    {
        return true;
    }
    return false;
}
}

RTCPP_TEST(FormatChronoSpecifiers)
{
    const sys_seconds Time = RtcppSampleTime();

    RTCPP_CHECK(format("{:%Y-%m-%d %H:%M:%S}", Time) == "2024-03-15 13:05:09");
    RTCPP_CHECK(format("{:%a %A %b %B %h}", Time) == "Fri Friday Mar March Mar");
    RTCPP_CHECK(format("{:%j %U %W %V %G %g %u %w}", Time) == "075 10 11 11 2024 24 5 5");
    RTCPP_CHECK(format("{:%p %I %r %R %T}", Time) == "PM 01 01:05:09 PM 13:05 13:05:09");
    RTCPP_CHECK(format("{:%x %X %D %F}", Time) == "03/15/24 13:05:09 03/15/24 2024-03-15");
    RTCPP_CHECK(format("{:%e|%y|%C|%z|%Z|%Ez|%Oz|%%}", Time) == "15|24|20|+0000|UTC|+00:00|+00:00|%");
    RTCPP_CHECK(format("{:%Od %OH %OM %OS %Om %Oy %EY %EC %Ey}", Time) == "15 13 05 09 03 24 2024 20 24");
    RTCPP_CHECK(format("{:%n%t%%}", Time) == "\n\t%");
    RTCPP_CHECK(format("{:%H:%M o'clock}", Time) == "13:05 o'clock");
    RTCPP_CHECK(format("{:%U %W %V %j}", 2024y / January / 1) == "00 01 01 001");
    RTCPP_CHECK(format("{:%U %W %V %j}", 2023y / January / 1) == "01 00 52 001");
    RTCPP_CHECK(format("{:%U %W %V %G}", 2020y / December / 31) == "52 52 53 2020");
    RTCPP_CHECK(format("{:%G|%g|%V}", 2021y / January / 1) == "2020|20|53");
    RTCPP_CHECK(format("{:%Y|%C|%y}", year(-1)) == "-0001|-01|99");
    RTCPP_CHECK(format("{:%Y|%C|%y}", year(-12345)) == "-12345|-124|55");
    RTCPP_CHECK(format("{:%Y|%C|%y}", year(5)) == "0005|00|05");
    RTCPP_CHECK(format("{:%d %B}", 2024y / February / last) == "29 February");
    RTCPP_CHECK(format("{:%A %F}", 2024y / March / Monday[1]) == "Monday 2024-03-04");
    RTCPP_CHECK(format("{:%a %d}", 2024y / March / Friday[last]) == "Fri 29");
    RTCPP_CHECK(format("{:%m %b}", March / 3) == "03 Mar");
    RTCPP_CHECK(format("{:%u %w %A}", Sunday) == "7 0 Sunday");
}

RTCPP_TEST(FormatChronoDurations)
{
    RTCPP_CHECK(format("{}", 5s) == "5s");
    RTCPP_CHECK(format("{}", -3ms) == "-3ms");
    RTCPP_CHECK(format("{}", 0s) == "0s");
    RTCPP_CHECK(format("{}", duration<double>(1.5)) == "1.5s");
    RTCPP_CHECK(format("{}", duration<double>(1.0 / 3)) == "0.333333s");
    RTCPP_CHECK(format("{}", -1.5s) == "-1.5s");
    RTCPP_CHECK(format("{}", 90min) == "90min");
    RTCPP_CHECK(format("{}", 2h) == "2h");
    RTCPP_CHECK(format("{}", days(3)) == "3d");
    RTCPP_CHECK(format("{}", 7ns) == "7ns");
    RTCPP_CHECK(format("{}", duration<int, ratio<2>>(3)) == "3[2]s");
    RTCPP_CHECK(format("{}", duration<int, ratio<1, 3>>(1)) == "1[1/3]s");
    RTCPP_CHECK(format("{}", duration<long long, ratio<120, 7>>(1)) == "1[120/7]s");
    RTCPP_CHECK(format("{}", duration<int, kilo>(4)) == "4ks");
    const string Micro = format("{}", 5us);
    RTCPP_CHECK(Micro == "5us" || Micro == "5\xC2\xB5s");
    RTCPP_CHECK(format("{:10}", 5s) == "5s        ");
    RTCPP_CHECK(format("{:>10%Q%q}", 5ms) == "       5ms");
    RTCPP_CHECK(format("{:%Q %q}", -5ms) == "-5 ms");
    RTCPP_CHECK(format("{:%H:%M:%S}", 3725s) == "01:02:05");
    RTCPP_CHECK(format("{:%M:%S}", 3725s) == "02:05");
    RTCPP_CHECK(format("{:%T}", -1234ms) == "-00:00:01.234");
    RTCPP_CHECK(format("{:%R}", -90min) == "-01:30");
    RTCPP_CHECK(format("{:%T}", 25h + 61min) == "26:01:00");
    RTCPP_CHECK(format("{:%H}", 30h) == "30");
    RTCPP_CHECK(format("{:%j}", 50h) == "2");
    RTCPP_CHECK(format("{:%S}", 1500ms) == "01.500");
    RTCPP_CHECK(format("{:%S}", duration<double>(1.5)) == "01");
    RTCPP_CHECK(format("{:%S}", duration<double, milli>(1500.25)) == "01.500");
    RTCPP_CHECK(format("{:%T}", duration<float>(61.75f)) == "00:01:01");
    RTCPP_CHECK(format("{:%S}", duration<long long, ratio<1, 3>>(4)) == "01.333333");
    RTCPP_CHECK(format("{:%S}", 123456789ns) == "00.123456789");
    RTCPP_CHECK(format("{}", hh_mm_ss<milliseconds>(12345ms)) == "00:00:12.345");
    RTCPP_CHECK(format("{}", hh_mm_ss<seconds>(-61s)) == "-00:01:01");
    RTCPP_CHECK(format("{:%H %M}", hh_mm_ss<minutes>(125min)) == "02 05");
}

RTCPP_TEST(FormatChronoTimePoints)
{
    const sys_seconds Time = RtcppSampleTime();

    RTCPP_CHECK(format("{}", Time) == "2024-03-15 13:05:09");
    RTCPP_CHECK(format("{}", sys_days(2024y / March / 15)) == "2024-03-15");
    RTCPP_CHECK(format("{}", sys_time<milliseconds>(1500ms)) == "1970-01-01 00:00:01.500");
    RTCPP_CHECK(format("{}", sys_time<minutes>(minutes(-1))) == "1969-12-31 23:59:00");
    RTCPP_CHECK(format("{}", utc_clock::from_sys(Time)) == "2024-03-15 13:05:09");
    RTCPP_CHECK(format("{}", utc_clock::from_sys(sys_days(2017y / January / 1)) - 1s) == "2016-12-31 23:59:60");
    RTCPP_CHECK(format("{:%T}", utc_clock::from_sys(sys_days(2017y / January / 1)) - 500ms) == "23:59:60.500");
    RTCPP_CHECK(format("{}", tai_clock::from_utc(utc_clock::from_sys(Time))) == "2024-03-15 13:05:46");
    RTCPP_CHECK(format("{}", gps_clock::from_utc(utc_clock::from_sys(Time))) == "2024-03-15 13:05:27");
    RTCPP_CHECK(format("{:%Z %z}", tai_clock::from_utc(utc_clock::from_sys(Time))) == "TAI +0000");
    RTCPP_CHECK(format("{:%Z %z}", gps_clock::from_utc(utc_clock::from_sys(Time))) == "GPS +0000");
    RTCPP_CHECK(format("{:%Z}", utc_clock::from_sys(Time)) == "UTC");
    RTCPP_CHECK(format("{}", clock_cast<file_clock>(Time)) == "2024-03-15 13:05:09");
    RTCPP_CHECK(format("{}", local_days(2024y / March / 15)) == "2024-03-15");
    RTCPP_CHECK(format("{:%F}", local_seconds(10s)) == "1970-01-01");
    RTCPP_CHECK(format("{}", local_seconds(10s)) == "1970-01-01 00:00:10");
    RTCPP_CHECK(format("{:*^25}", Time) == "***2024-03-15 13:05:09***");
    RTCPP_CHECK(format("{:>{}%F}", Time, 12) == "  2024-03-15");
#ifdef _RTCPP
    /* The C standard's C locale forms; the MS CRT uses its own */
    RTCPP_CHECK(format("{:%c}", Time) == "Fri Mar 15 13:05:09 2024");
    RTCPP_CHECK(format("{:%c}", sys_days(2024y / March / 5)) == "Tue Mar  5 00:00:00 2024");
#endif
}

RTCPP_TEST(FormatChronoCalendar)
{
    RTCPP_CHECK(format("{}", day(3)) == "03");
    RTCPP_CHECK(format("{}", day(40)) == "40 is not a valid day");
    RTCPP_CHECK(format("{}", March) == "Mar");
    RTCPP_CHECK(format("{}", month(13)) == "13 is not a valid month");
    RTCPP_CHECK(format("{}", 2024y) == "2024");
    RTCPP_CHECK(format("{}", year(-32768)) == "-32768 is not a valid year");
    RTCPP_CHECK(format("{}", Monday) == "Mon");
    RTCPP_CHECK(format("{}", weekday(8)) == "8 is not a valid weekday");
    RTCPP_CHECK(format("{}", Monday[2]) == "Mon[2]");
    RTCPP_CHECK(format("{}", Monday[6]) == "Mon[6 is not a valid index]");
    RTCPP_CHECK(format("{}", Monday[last]) == "Mon[last]");
    RTCPP_CHECK(format("{}", March / 3) == "Mar/03");
    RTCPP_CHECK(format("{}", March / last) == "Mar/last");
    RTCPP_CHECK(format("{}", March / Monday[1]) == "Mar/Mon[1]");
    RTCPP_CHECK(format("{}", March / Monday[last]) == "Mar/Mon[last]");
    RTCPP_CHECK(format("{}", 2024y / March) == "2024/Mar");
    RTCPP_CHECK(format("{}", 2024y / March / 3) == "2024-03-03");
    RTCPP_CHECK(format("{}", 2023y / February / 29) == "2023-02-29 is not a valid date");
    RTCPP_CHECK(format("{}", 2024y / February / last) == "2024/Feb/last");
    RTCPP_CHECK(format("{}", 2024y / March / Monday[1]) == "2024/Mar/Mon[1]");
    RTCPP_CHECK(format("{}", 2024y / March / Monday[last]) == "2024/Mar/Mon[last]");
    RTCPP_CHECK(format("{}", 2023y / month(13) / Monday[1]) == "2023/13 is not a valid month/Mon[1]");
    RTCPP_CHECK(format("{:*^12%F}", 2024y / March / 3) == "*2024-03-03*");
    RTCPP_CHECK(format("{:>10}", 2024y / March / 3) == "2024-03-03");
    RTCPP_CHECK(format("{:%Y/%m}", 2024y / March) == "2024/03");
}

RTCPP_TEST(FormatChronoWideAndErrors)
{
    const sys_seconds Time = RtcppSampleTime();

    RTCPP_CHECK(format(L"{:%F %T}", Time) == L"2024-03-15 13:05:09");
    RTCPP_CHECK(format(L"{:>10%Q%q}", 5ms) == L"       5ms");
    RTCPP_CHECK(format(L"{}", 2024y / March / Monday[last]) == L"2024/Mar/Mon[last]");
    RTCPP_CHECK(format(L"{:%A}", Time) == L"Friday");
#ifdef _RTCPP
    RTCPP_CHECK(format(L"{}", 5us) == L"5\x00B5s");
    RTCPP_CHECK(format(L"{:.3}", duration<double>(1.0 / 3)) == L"0.333s");
    RTCPP_CHECK(format("{:.2%Q}", duration<double>(1.0 / 3)) == "0.33");
    RTCPP_CHECK(format("{:%Q}", duration<double>(1.0 / 3)) == "0.3333333333333333");
    RTCPP_CHECK(format("{:%I %p}", 30h) == "06 AM");
#endif

    RTCPP_CHECK(RtcppChronoThrows("{:%a}", weekday(9)));
    RTCPP_CHECK(RtcppChronoThrows("{:%b}", month(13)));
    RTCPP_CHECK(RtcppChronoThrows("{:%j}", 2023y / February / 30));
    RTCPP_CHECK(RtcppChronoThrows("{:%a}", 2023y / February / 30));
    RTCPP_CHECK(RtcppChronoThrows("{:%H}", 2024y));
    RTCPP_CHECK(RtcppChronoThrows("{:%Q}", day(1)));
    RTCPP_CHECK(RtcppChronoThrows("{:%Z}", local_seconds(1s)));
    RTCPP_CHECK(RtcppChronoThrows("{:%Ed}", Time));
    RTCPP_CHECK(RtcppChronoThrows("{:%Oa}", Time));
    RTCPP_CHECK(RtcppChronoThrows("{:%k}", Time));
    RTCPP_CHECK(RtcppChronoThrows("{:%}", Time));
    RTCPP_CHECK(RtcppChronoThrows("{:Y}", Time));
    RTCPP_CHECK(RtcppChronoThrows("{:.2%S}", 1s));
    RTCPP_CHECK(RtcppChronoThrows("{:.2%F}", Time));
    RTCPP_CHECK(!RtcppChronoThrows("{:.2%S}", duration<double>(1)));
}
