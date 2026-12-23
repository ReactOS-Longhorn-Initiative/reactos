/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <string_view>, <string>, <stdexcept> and <system_error>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <string>
#include <string_view>
#include <stdexcept>
#include <system_error>
#include <cstring>
#include "rtcpptest.h"

using namespace std;
using namespace std::literals;

namespace
{
/* basic_string is usable in constant evaluation */
constexpr bool
RtcppConstexprString()
{
    string Text = "constexpr";
    Text += " string that is long enough to leave the small buffer";
    Text.replace(0, 9, "compile time");
    Text.insert(0, 2, '>');
    string Copy = Text;
    Copy.erase(0, 2);
    return Copy.starts_with("compile time") && Text.size() == Copy.size() + 2 && Copy.find("small") != string::npos;
}
static_assert(RtcppConstexprString());

static_assert(sizeof(string) == 16 + 2 * sizeof(size_t) && sizeof(wstring) == 16 + 2 * sizeof(size_t));
static_assert(is_nothrow_move_constructible_v<string> && is_nothrow_move_assignable_v<string>);
static_assert(ranges::contiguous_range<string> && contiguous_iterator<string::iterator>);
}

RTCPP_TEST(StringBasics)
{
    string Empty;
    RTCPP_CHECK(Empty.empty() && Empty.size() == 0 && Empty.c_str()[0] == 0 && Empty.capacity() == 15);

    string Short = "short";
    string Long(100, 'x');
    RTCPP_CHECK(Short.size() == 5 && Short.capacity() == 15 && Long.size() == 100 && Long.capacity() >= 100);

    string Moved = std::move(Long);
    RTCPP_CHECK(Moved.size() == 100 && Long.empty());

    Short.append(" and long enough to grow past the buffer");
    RTCPP_CHECK(Short == "short and long enough to grow past the buffer" && Short.c_str()[Short.size()] == 0);

    Short.swap(Moved);
    RTCPP_CHECK(Moved.starts_with("short") && Short == string(100, 'x'));

    string Small = "ab";
    string Big(40, 'z');
    Small.swap(Big);
    RTCPP_CHECK(Small.size() == 40 && Big == "ab");

    Small.resize(3);
    Small.shrink_to_fit();
    RTCPP_CHECK(Small == "zzz" && Small.capacity() == 15);
}

RTCPP_TEST(StringEdits)
{
    string Text = "hello world";

    Text.replace(6, 5, "there");
    RTCPP_CHECK(Text == "hello there");
    Text.insert(Text.begin(), '>');
    RTCPP_CHECK(Text == ">hello there");
    Text.erase(Text.begin());
    RTCPP_CHECK(Text == "hello there");

    /* Sources that point into the string itself */
    Text.append(Text.data(), 5);
    RTCPP_CHECK(Text == "hello therehello");
    Text.insert(0, Text, 5, 6);
    RTCPP_CHECK(Text == " therehello therehello");
    Text.replace(0, 1, Text.c_str() + 1, 5);
    RTCPP_CHECK(Text == "therethereHello therehello" || Text == "theretherehello therehello");

    string Joined = "a"s + "b" + 'c' + string("d") + "e"sv.data();
    RTCPP_CHECK(Joined == "abcde" && ("x"s <=> "y"s) < 0 && "abc"s > "abb");

    string Removing = "a-b-c-d";
    RTCPP_CHECK(std::erase(Removing, '-') == 3 && Removing == "abcd");

    bool Threw = false;
    try
    {
        (void)Text.substr(1000);
    }
    catch (const out_of_range &Error)
    {
        Threw = strstr(Error.what(), "basic_string") != nullptr;
    }
    RTCPP_CHECK(Threw);

    wstring Wide = L"wide text";
    Wide += L'!';
    RTCPP_CHECK(Wide == L"wide text!" && Wide.find(L"text") == 5);
    RTCPP_CHECK(hash<string>()("key") == hash<string_view>()("key"sv));
}

RTCPP_TEST(StringConversions)
{
    size_t Used = 0;

    RTCPP_CHECK(stoi("  42xyz", &Used) == 42 && Used == 4);
    RTCPP_CHECK(stoll("-9000000000") == -9000000000LL && stoul("ff", nullptr, 16) == 255);
    RTCPP_CHECK(stod("2.5") == 2.5 && stof(L"0.25") == 0.25f && stoi(L"7") == 7);
    RTCPP_CHECK(to_string(-17) == "-17" && to_string(1234567890123ULL) == "1234567890123" && to_string(1.5) == "1.500000");
    RTCPP_CHECK(to_wstring(99) == L"99");

    bool Invalid = false, Range = false;
    try
    {
        (void)stoi("nope");
    }
    catch (const invalid_argument &)
    {
        Invalid = true;
    }
    try
    {
        (void)stoi("99999999999");
    }
    catch (const out_of_range &)
    {
        Range = true;
    }
    RTCPP_CHECK(Invalid && Range);
}

RTCPP_TEST(SystemError)
{
    error_code Code = make_error_code(errc::no_such_file_or_directory);
    RTCPP_CHECK(Code && Code.category() == generic_category() && Code == errc::no_such_file_or_directory);

    error_code Win32(2, system_category());
    RTCPP_CHECK(Win32 == errc::no_such_file_or_directory && Win32.default_error_condition() == errc::no_such_file_or_directory);
    RTCPP_CHECK(!Win32.message().empty() && strcmp(system_category().name(), "system") == 0);

    bool Caught = false;
    try
    {
        throw system_error(Win32, "opening");
    }
    catch (const system_error &Error)
    {
        Caught = Error.code() == Win32 && strncmp(Error.what(), "opening: ", 9) == 0;
    }
    RTCPP_CHECK(Caught);

    logic_error Logic(string("from a string"));
    logic_error Copy = Logic;
    RTCPP_CHECK(strcmp(Copy.what(), "from a string") == 0);
}
