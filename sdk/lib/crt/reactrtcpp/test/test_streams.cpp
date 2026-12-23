/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for ios, streambuf, istream, ostream, sstream, iomanip, fstream, syncstream
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <chrono>
#include <codecvt>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <ios>
#include <iostream>
#include <istream>
#include <limits>
#include <ostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <syncstream>
#include <thread>
#include <vector>
#include <string>
#include <string_view>
#include <cstring>
#include "rtcpptest.h"

namespace
{
    std::string
    Format(
        std::ios_base &(*Manip)(std::ios_base &),
        double Value)
    {
        std::ostringstream Out;
        Out << Manip << Value;
        return Out.str();
    }

    /* Records the events a callback sees */
    int StreamsCallbackEvents[3];

    void
    StreamsCallback(
        std::ios_base::event Event,
        std::ios_base &,
        int Index)
    {
        StreamsCallbackEvents[Event] += Index;
    }

    /* A streambuf with a two character put area, to drive overflow */
    class StreamsTinyBuf : public std::streambuf
    {
    public:
        std::string Sink;

        StreamsTinyBuf()
        {
            setp(Area, Area + 2);
        }

    protected:
        int_type
        overflow(
            int_type Char) override
        {
            Sink.append(pbase(), pptr());
            setp(Area, Area + 2);
            if (!traits_type::eq_int_type(Char, traits_type::eof()))
                Sink.push_back(traits_type::to_char_type(Char));
            return traits_type::not_eof(Char);
        }

        int
        sync() override
        {
            Sink.append(pbase(), pptr());
            setp(Area, Area + 2);
            return 0;
        }

    private:
        char Area[2];
    };
}

RTCPP_TEST(streams_integers)
{
    std::ostringstream Out;

    Out << 0 << ' ' << -42 << ' ' << 123456789012345LL << ' ' << 4294967295U << ' ' << (short)-5;
    RTCPP_CHECK(Out.str() == "0 -42 123456789012345 4294967295 -5");

    Out.str("");
    Out << std::hex << 255 << ' ' << std::showbase << 255 << ' ' << std::uppercase << 255 << ' ' << 0;
    RTCPP_CHECK(Out.str() == "ff 0xff 0XFF 0");

    Out.str("");
    Out << std::nouppercase << std::noshowbase << std::oct << 8 << ' ' << std::showbase << 8 << std::dec;
    RTCPP_CHECK(Out.str() == "10 010");

    Out.str("");
    Out << std::noshowbase << std::hex << -1 << ' ' << (short)-1 << std::dec;
    RTCPP_CHECK(Out.str() == "ffffffff ffff");

    Out.str("");
    Out << std::showpos << 5 << ' ' << -5 << ' ' << 0 << ' ' << 7U << std::noshowpos;
    RTCPP_CHECK(Out.str() == "+5 -5 +0 7");

    Out.str("");
    Out << (std::numeric_limits<long long>::min)() << ' ' << (std::numeric_limits<unsigned long long>::max)();
    RTCPP_CHECK(Out.str() == "-9223372036854775808 18446744073709551615");
}

RTCPP_TEST(streams_padding)
{
    std::ostringstream Out;

    Out.width(6);
    Out << 42;
    RTCPP_CHECK(Out.str() == "    42");

    Out.str("");
    Out << std::left;
    Out.width(6);
    Out << -42 << '|';
    RTCPP_CHECK(Out.str() == "-42   |");

    Out.str("");
    Out << std::internal;
    Out.fill('0');
    Out.width(6);
    Out << -42;
    RTCPP_CHECK(Out.str() == "-00042");

    Out.str("");
    Out << std::hex << std::showbase;
    Out.width(8);
    Out << 255;
    RTCPP_CHECK(Out.str() == "0x0000ff");

    Out.str("");
    Out << std::dec << std::noshowbase << std::right;
    Out.fill('*');
    Out.width(5);
    Out << "ab";
    Out.width(3);
    Out << 'c';
    Out << 7;
    RTCPP_CHECK(Out.str() == "***ab**c7");
    RTCPP_CHECK(Out.width() == 0);

    Out.str("");
    Out.width(4);
    Out << std::string("xy") << std::string_view("z");
    RTCPP_CHECK(Out.str() == "**xyz");
}

RTCPP_TEST(streams_floating)
{
    std::ostringstream Out;

    Out << 3.5 << ' ' << 0.1 << ' ' << 1e20 << ' ' << 1e-5 << ' ' << 123456.0 << ' ' << 1234567.0 << ' ' << -0.0;
    RTCPP_CHECK(Out.str() == "3.5 0.1 1e+20 1e-05 123456 1.23457e+06 -0");

    RTCPP_CHECK(Format(std::fixed, 3.14159) == "3.141590");
    RTCPP_CHECK(Format(std::scientific, 3.14159) == "3.141590e+00");
    RTCPP_CHECK(Format(std::hexfloat, 1.0) == "0x1p+0");
    RTCPP_CHECK(Format(std::hexfloat, -3.0) == "-0x1.8p+1");
    RTCPP_CHECK(Format(std::defaultfloat, 100.0) == "100");

    Out.str("");
    Out.precision(3);
    Out << 3.14159 << ' ' << std::fixed << 2.0 << ' ' << std::scientific << 12345.678;
    RTCPP_CHECK(Out.str() == "3.14 2.000 1.235e+04");

    Out.str("");
    Out << std::defaultfloat << std::showpoint;
    Out.precision(4);
    Out << 2.0 << ' ' << 0.5;
    RTCPP_CHECK(Out.str() == "2.000 0.5000");

    Out.str("");
    Out << std::noshowpoint << std::fixed;
    Out.precision(0);
    Out << 2.5 << ' ' << 3.5 << ' ' << std::showpoint << 1.0;
    RTCPP_CHECK(Out.str() == "2 4 1.");

    Out.str("");
    Out << std::defaultfloat << std::noshowpoint;
    Out.precision(17);
    Out << 0.1;
    RTCPP_CHECK(Out.str() == "0.10000000000000001");

    Out.str("");
    Out.precision(6);
    Out << std::numeric_limits<double>::infinity() << ' ' << -std::numeric_limits<double>::infinity() << ' '
        << std::uppercase << std::numeric_limits<double>::infinity() << std::nouppercase;
    RTCPP_CHECK(Out.str() == "inf -inf INF");

    Out.str("");
    Out << std::uppercase << std::scientific << 1.5e-10 << std::nouppercase << std::defaultfloat;
    RTCPP_CHECK(Out.str() == "1.500000E-10");

    Out.str("");
    Out << std::showpos << 1.5 << std::noshowpos << ' ' << 1.5f;
    RTCPP_CHECK(Out.str() == "+1.5 1.5");
}

RTCPP_TEST(streams_round_trip)
{
    const double Values[] = { 0.1, 1.0 / 3.0, 6.02214076e23, 4.9406564584124654e-324, 1.7976931348623157e308, -2.5e-300 };

    for (double Value : Values)
    {
        std::stringstream Stream;
        double Back = 0;

        Stream.precision(std::numeric_limits<double>::max_digits10);
        Stream << Value;
        Stream >> Back;
        RTCPP_CHECK(Back == Value);
    }

    std::stringstream Stream;
    float Single = 0;
    Stream.precision(9);
    Stream << 0.1f;
    Stream >> Single;
    RTCPP_CHECK(Single == 0.1f);
}

RTCPP_TEST(streams_bool_pointer)
{
    std::ostringstream Out;

    Out << true << false << ' ' << std::boolalpha << true << ' ' << false;
    RTCPP_CHECK(Out.str() == "10 true false");

    Out.str("");
    Out << nullptr;
    RTCPP_CHECK(Out.str() == "nullptr");

    Out.str("");
    int Local = 0;
    Out << static_cast<const void *>(&Local);
    std::istringstream In(Out.str());
    void *Back = nullptr;
    In >> Back;
    RTCPP_CHECK(Back == &Local);

    std::istringstream Words("true false maybe 1 0 2");
    bool Flag = false;
    Words >> std::boolalpha >> Flag;
    RTCPP_CHECK(Flag);
    Words >> Flag;
    RTCPP_CHECK(!Flag && Words.good());
    Words >> Flag;
    RTCPP_CHECK(Words.fail());
    Words.clear();
    Words.ignore(5);
    Words >> std::noboolalpha >> Flag;
    RTCPP_CHECK(Flag && Words.good());
    Words >> Flag;
    RTCPP_CHECK(!Flag);
    Words >> Flag;
    RTCPP_CHECK(Flag && Words.fail());
}

RTCPP_TEST(streams_extract_numbers)
{
    std::istringstream In("  42 -17 0x1F 017 3.25e2 -0.5 junk");
    int A = 0;
    long B = 0;
    unsigned C = 0;
    int D = 0;
    double E = 0;
    float F = 0;

    In >> A >> B;
    RTCPP_CHECK(A == 42 && B == -17);
    In >> std::hex >> C >> std::oct >> D >> std::dec >> E >> F;
    RTCPP_CHECK(C == 0x1F && D == 017 && E == 325.0 && F == -0.5f);
    In >> A;
    RTCPP_CHECK(In.fail() && A == 0);

    std::istringstream Auto("0x10 010 10");
    Auto.unsetf(std::ios_base::basefield);
    int X = 0;
    int Y = 0;
    int Z = 0;
    Auto >> X >> Y >> Z;
    RTCPP_CHECK(X == 16 && Y == 8 && Z == 10);

    std::istringstream Overflow("99999999999 -99999999999 70000 -1");
    int Big = 0;
    Overflow >> Big;
    RTCPP_CHECK(Overflow.fail() && Big == (std::numeric_limits<int>::max)());
    Overflow.clear();
    Overflow >> Big;
    RTCPP_CHECK(Overflow.fail() && Big == (std::numeric_limits<int>::min)());
    Overflow.clear();
    short Small = 0;
    Overflow >> Small;
    RTCPP_CHECK(Overflow.fail() && Small == 32767);
    Overflow.clear();
    unsigned Unsigned = 0;
    Overflow >> Unsigned;
    RTCPP_CHECK(!Overflow.fail() && Unsigned == 4294967295U);
    RTCPP_CHECK(Overflow.eof());

    std::istringstream Edge("1e");
    double Bad = 7;
    Edge >> Bad;
    RTCPP_CHECK(Edge.fail());
}

RTCPP_TEST(streams_extract_text)
{
    std::istringstream In("hello world\nsecond line\nthird");
    std::string Word;
    std::string Line;

    In >> Word;
    RTCPP_CHECK(Word == "hello");
    std::getline(In, Line);
    RTCPP_CHECK(Line == " world");
    std::getline(In, Line);
    RTCPP_CHECK(Line == "second line");
    std::getline(In, Line);
    RTCPP_CHECK(Line == "third" && In.eof() && !In.fail());
    std::getline(In, Line);
    RTCPP_CHECK(In.fail());

    std::istringstream Chars("ab cd");
    char First = 0;
    char Second = 0;
    char Third = 0;
    Chars >> First >> Second >> Third;
    RTCPP_CHECK(First == 'a' && Second == 'b' && Third == 'c');
    Chars >> std::noskipws >> Third;
    RTCPP_CHECK(Third == 'd');

    std::istringstream Arrays("abcdefgh xyz");
    char Buffer[4];
    Arrays >> Buffer;
    RTCPP_CHECK(std::strcmp(Buffer, "abc") == 0);
    Arrays.width(3);
    Arrays >> Buffer;
    RTCPP_CHECK(std::strcmp(Buffer, "de") == 0);

    std::istringstream Width("abcdef");
    Width.width(2);
    Width >> Word;
    RTCPP_CHECK(Word == "ab");
    std::getline(Width, Word, 'e');
    RTCPP_CHECK(Word == "cd");
    RTCPP_CHECK(Width.get() == 'f');
    RTCPP_CHECK(Width.get() == std::char_traits<char>::eof() && Width.eof() && Width.fail());
}

RTCPP_TEST(streams_unformatted)
{
    std::istringstream In("line one\nline two\nabc");
    char Buffer[32];

    In.getline(Buffer, sizeof(Buffer));
    RTCPP_CHECK(std::strcmp(Buffer, "line one") == 0 && In.gcount() == 9);
    In.get(Buffer, sizeof(Buffer));
    RTCPP_CHECK(std::strcmp(Buffer, "line two") == 0 && In.gcount() == 8);
    RTCPP_CHECK(In.peek() == '\n');
    In.ignore();
    RTCPP_CHECK(In.gcount() == 1);
    char Small[3];
    In.getline(Small, 3);
    RTCPP_CHECK(std::strcmp(Small, "ab") == 0 && In.fail());
    In.clear();
    RTCPP_CHECK(In.get() == 'c');
    In.unget();
    RTCPP_CHECK(In.get() == 'c');
    In.putback('c');
    RTCPP_CHECK(In.get() == 'c');

    std::istringstream Block("0123456789");
    char Data[4];
    Block.read(Data, 4);
    RTCPP_CHECK(std::memcmp(Data, "0123", 4) == 0 && Block.gcount() == 4);
    RTCPP_CHECK(Block.readsome(Data, 3) == 3 && std::memcmp(Data, "456", 3) == 0);
    Block.ignore(std::numeric_limits<std::streamsize>::max(), '8');
    RTCPP_CHECK(Block.gcount() == 2 && Block.get() == '9');
    Block.read(Data, 2);
    RTCPP_CHECK(Block.eof() && Block.fail() && Block.gcount() == 0);

    std::istringstream Seek("abcdef");
    Seek.seekg(3);
    RTCPP_CHECK(Seek.get() == 'd' && Seek.tellg() == 4);
    Seek.seekg(-2, std::ios_base::end);
    RTCPP_CHECK(Seek.get() == 'e');
    Seek.seekg(-3, std::ios_base::cur);
    RTCPP_CHECK(Seek.get() == 'c');
    Seek.seekg(100);
    RTCPP_CHECK(Seek.fail());

    std::istringstream Ws("   x");
    Ws >> std::ws;
    RTCPP_CHECK(Ws.get() == 'x');
    Ws >> std::ws;
    RTCPP_CHECK(Ws.eof() && !Ws.fail());
}

RTCPP_TEST(streams_ostream_members)
{
    std::ostringstream Out;

    Out.put('a').write("bcd", 3);
    RTCPP_CHECK(Out.str() == "abcd" && Out.tellp() == 4);
    Out.seekp(1);
    Out << 'X';
    RTCPP_CHECK(Out.str() == "aXcd");
    Out.seekp(0, std::ios_base::end);
    Out << "e" << std::ends;
    RTCPP_CHECK(Out.str() == std::string("aXcde\0", 6));

    StreamsTinyBuf Tiny;
    std::ostream Through(&Tiny);
    Through << "hello " << 12345 << std::flush;
    RTCPP_CHECK(Tiny.Sink == "hello 12345");
    Through << "x" << std::endl;
    RTCPP_CHECK(Tiny.Sink == "hello 12345x\n");

    std::istringstream Source("copied text");
    std::ostringstream Copy;
    Copy << Source.rdbuf();
    RTCPP_CHECK(Copy.str() == "copied text");

    std::istringstream Empty("");
    std::ostringstream None;
    None << Empty.rdbuf();
    RTCPP_CHECK(None.fail());
}

RTCPP_TEST(streams_state_exceptions)
{
    std::istringstream In("x");
    int Value = 0;

    In >> Value;
    RTCPP_CHECK(In.fail() && !In.bad() && !In.eof());
    RTCPP_CHECK(!In && !static_cast<bool>(In));
    In.clear();
    RTCPP_CHECK(In.good());

    bool Thrown = false;
    In.exceptions(std::ios_base::failbit);
    try
    {
        In >> Value;
    }
    catch (const std::ios_base::failure &Error)
    {
        Thrown = true;
        RTCPP_CHECK(Error.code() == std::io_errc::stream);
        RTCPP_CHECK(Error.code().category() == std::iostream_category());
    }
    RTCPP_CHECK(Thrown);

    std::ostringstream Out;
    Thrown = false;
    Out.setstate(std::ios_base::badbit);
    try
    {
        Out.exceptions(std::ios_base::badbit);
    }
    catch (const std::ios_base::failure &)
    {
        Thrown = true;
    }
    RTCPP_CHECK(Thrown);

    std::ostream Null(nullptr);
    RTCPP_CHECK(Null.bad());
    Null << 5;
    RTCPP_CHECK(Null.bad());

    const std::error_code Code = std::make_error_code(std::io_errc::stream);
    RTCPP_CHECK(Code.value() == 1 && std::string(Code.category().name()) == "iostream");
}

RTCPP_TEST(streams_ios_base_storage)
{
    const int Index = std::ios_base::xalloc();
    const int Other = std::ios_base::xalloc();
    RTCPP_CHECK(Other == Index + 1);

    std::ostringstream Out;
    Out.iword(Index) = 42;
    Out.pword(Other) = &Out;
    RTCPP_CHECK(Out.iword(Index) == 42 && Out.pword(Other) == &Out);
    RTCPP_CHECK(Out.iword(Other) == 0);

    StreamsCallbackEvents[0] = StreamsCallbackEvents[1] = StreamsCallbackEvents[2] = 0;
    {
        std::ostringstream Watched;
        Watched.register_callback(StreamsCallback, 5);
        Watched.imbue(std::locale::classic());
        RTCPP_CHECK(StreamsCallbackEvents[std::ios_base::imbue_event] == 5);

        std::ostringstream Copy;
        Copy.copyfmt(Watched);
        RTCPP_CHECK(StreamsCallbackEvents[std::ios_base::copyfmt_event] == 5);
        RTCPP_CHECK(StreamsCallbackEvents[std::ios_base::erase_event] == 0);
    }
    RTCPP_CHECK(StreamsCallbackEvents[std::ios_base::erase_event] == 10);

    std::ostringstream Formats;
    Formats << std::hex << std::showbase;
    Formats.precision(3);
    Formats.iword(Index) = 9;
    std::ostringstream Target;
    Target.copyfmt(Formats);
    RTCPP_CHECK((Target.flags() & std::ios_base::hex) && Target.precision() == 3 && Target.iword(Index) == 9);

    std::ios_base::fmtflags Old = Target.setf(std::ios_base::left, std::ios_base::adjustfield);
    RTCPP_CHECK((Old & std::ios_base::left) == 0 && (Target.flags() & std::ios_base::left));
    Target.unsetf(std::ios_base::left);
    RTCPP_CHECK((Target.flags() & std::ios_base::left) == 0);
}

RTCPP_TEST(streams_stringbuf)
{
    std::stringbuf Buffer("abc");
    RTCPP_CHECK(Buffer.str() == "abc");
    RTCPP_CHECK(Buffer.sgetc() == 'a');
    RTCPP_CHECK(Buffer.sputc('X') == 'X');
    RTCPP_CHECK(Buffer.str() == "Xbc");
    RTCPP_CHECK(Buffer.in_avail() == 3);

    std::stringbuf Append("abc", std::ios_base::out | std::ios_base::app);
    Append.sputn("def", 3);
    RTCPP_CHECK(Append.str() == "abcdef");

    std::stringbuf Ate("abc", std::ios_base::out | std::ios_base::ate);
    Ate.sputc('d');
    RTCPP_CHECK(Ate.str() == "abcd");

    std::stringstream Both;
    Both << "12345";
    int Value = 0;
    Both >> Value;
    RTCPP_CHECK(Value == 12345);
    Both.clear();
    Both << " 6";
    Both >> Value;
    RTCPP_CHECK(Value == 6);

    std::ostringstream Long;
    for (int Index = 0; Index < 1000; Index++)
        Long << Index % 10;
    RTCPP_CHECK(Long.str().size() == 1000 && Long.view().substr(995) == "56789");

    std::ostringstream Moved;
    Moved << "keep this";
    const std::string Taken = std::move(Moved).str();
    RTCPP_CHECK(Taken == "keep this" && Moved.view().empty());
    Moved << "next";
    RTCPP_CHECK(Moved.str() == "next");

    std::string Source = "source text";
    std::istringstream From(std::move(Source));
    std::string Word;
    From >> Word;
    RTCPP_CHECK(Word == "source");

    std::ostringstream First;
    First << "one";
    std::ostringstream Second(std::move(First));
    Second << " two";
    RTCPP_CHECK(Second.str() == "one two");
    First = std::move(Second);
    First << " three";
    RTCPP_CHECK(First.str() == "one two three");

    std::stringstream Left("left");
    std::stringstream Right("right");
    Left.swap(Right);
    RTCPP_CHECK(Left.str() == "right" && Right.str() == "left");

    std::stringbuf Seeker("hello world");
    RTCPP_CHECK(Seeker.pubseekoff(6, std::ios_base::beg, std::ios_base::in) == 6);
    RTCPP_CHECK(Seeker.sgetc() == 'w');
    RTCPP_CHECK(Seeker.pubseekoff(0, std::ios_base::cur, std::ios_base::in | std::ios_base::out) == -1);
    RTCPP_CHECK(Seeker.pubseekpos(20) == -1);

    std::stringbuf Back("ab");
    Back.sbumpc();
    RTCPP_CHECK(Back.sputbackc('Z') == 'Z' && Back.str() == "Zb");

    std::istringstream ReadOnly("ro");
    ReadOnly.rdbuf()->sbumpc();
    RTCPP_CHECK(ReadOnly.rdbuf()->sputbackc('Q') == std::char_traits<char>::eof());

    std::wostringstream Wide;
    Wide << L"wide " << 42 << L' ' << 1.5 << ' ' << "narrow";
    RTCPP_CHECK(Wide.str() == L"wide 42 1.5 narrow");

    std::wistringstream WideIn(L"7 word");
    int WideValue = 0;
    std::wstring WideWord;
    WideIn >> WideValue >> WideWord;
    RTCPP_CHECK(WideValue == 7 && WideWord == L"word");
}

RTCPP_TEST(streams_rvalue_and_iterators)
{
    const std::string Text = (std::ostringstream() << "rvalue " << 5).str();
    RTCPP_CHECK(Text == "rvalue 5");

    int Value = 0;
    std::istringstream("77") >> Value;
    RTCPP_CHECK(Value == 77);

    std::istringstream In("1 2 3");
    int Sum = 0;
    for (std::istream_iterator<int> Iter(In), End; Iter != End; ++Iter)
        Sum += *Iter;
    RTCPP_CHECK(Sum == 6);

    std::ostringstream Out;
    std::ostream_iterator<int> Writer(Out, ",");
    *Writer++ = 1;
    *Writer++ = 2;
    RTCPP_CHECK(Out.str() == "1,2,");

    std::istringstream Chars("xyz");
    std::string Copy(std::istreambuf_iterator<char>(Chars), std::istreambuf_iterator<char>{});
    RTCPP_CHECK(Copy == "xyz");
}

RTCPP_TEST(streams_standard_objects)
{
    RTCPP_CHECK(std::cin.tie() == &std::cout);
    RTCPP_CHECK(std::cerr.tie() == &std::cout);
    RTCPP_CHECK((std::cerr.flags() & std::ios_base::unitbuf) != 0);
    RTCPP_CHECK(std::wcin.tie() == &std::wcout);
    RTCPP_CHECK(std::cout.good() && std::wcout.good() && std::clog.good());
    std::cout << std::flush;
    RTCPP_CHECK(std::cout.good());
}

namespace
{
    /* A fresh directory under the temp path, removed again when the test ends */
    class StreamsTempDir
    {
    public:
        StreamsTempDir()
        {
            std::error_code Code;
            const std::filesystem::path Base = std::filesystem::temp_directory_path(Code);
            for (int Attempt = 0; Attempt < 1000; Attempt++)
            {
                std::filesystem::path Candidate = Base / ("rtcpp_streams_" + std::to_string(std::time(nullptr)) + "_" + std::to_string(Attempt));
                if (std::filesystem::create_directory(Candidate, Code))
                {
                    Path = Candidate;
                    break;
                }
            }
        }

        ~StreamsTempDir()
        {
            std::error_code Code;
            if (!Path.empty())
                std::filesystem::remove_all(Path, Code);
        }

        std::filesystem::path Path;
    };

    std::string
    StreamsReadRaw(
        const std::filesystem::path &File)
    {
        std::ifstream In(File, std::ios_base::binary);
        std::ostringstream Out;
        Out << In.rdbuf();
        return Out.str();
    }
}

RTCPP_TEST(streams_iomanip)
{
    std::ostringstream Out;

    Out << std::setw(5) << 42 << '|' << std::setfill('0') << std::setw(4) << 7 << '|' << std::setprecision(3) << 3.14159;
    RTCPP_CHECK(Out.str() == "   42|0007|3.14");

    Out.str("");
    Out << std::setbase(16) << 255 << ' ' << std::setbase(8) << 8 << ' ' << std::setbase(10) << 9;
    RTCPP_CHECK(Out.str() == "ff 10 9");

    Out.str("");
    Out << std::setiosflags(std::ios_base::showpos | std::ios_base::uppercase) << std::hex << 10 << ' ' << 5.0
        << std::resetiosflags(std::ios_base::showpos | std::ios_base::uppercase | std::ios_base::basefield) << ' ' << 10;
    RTCPP_CHECK(Out.str() == "A +5 10");

    Out.str("");
    Out << std::quoted("say \"hi\" \\ now") << ' ' << std::quoted(std::string("a b")) << ' ' << std::quoted(std::string_view("x"), '\'');
    RTCPP_CHECK(Out.str() == "\"say \\\"hi\\\" \\\\ now\" \"a b\" 'x'");

    std::istringstream In("\"quoted \\\"text\\\" here\" plain");
    std::string First;
    std::string Second;
    In >> std::quoted(First) >> std::quoted(Second);
    RTCPP_CHECK(First == "quoted \"text\" here" && Second == "plain");

    std::stringstream Round;
    const std::string Original = "tab\there \"and\" back\\slash";
    std::string Back;
    Round << std::quoted(Original);
    Round >> std::quoted(Back);
    RTCPP_CHECK(Back == Original);

    std::wostringstream Wide;
    Wide << std::quoted(L"w") << std::setfill(L'*') << std::setw(3) << 1;
    RTCPP_CHECK(Wide.str() == L"\"w\"**1");

    Out.str("");
    Out << std::left << std::setfill(' ') << std::setw(6) << std::quoted("q") << '|';
    RTCPP_CHECK(Out.str() == "\"q\"   |");
}

RTCPP_TEST(streams_time_money_manips)
{
    std::tm Time = {};
    Time.tm_year = 126;
    Time.tm_mon = 9;
    Time.tm_mday = 22;
    Time.tm_hour = 14;
    Time.tm_min = 5;
    Time.tm_sec = 9;
    Time.tm_wday = 4;
    Time.tm_yday = 294;
    Time.tm_isdst = -1;

    std::ostringstream Out;
    Out << std::put_time(&Time, "%Y-%m-%d %H:%M:%S %a %b %j %I%p %%");
    RTCPP_CHECK(Out.str() == "2026-10-22 14:05:09 Thu Oct 295 02PM %");

    Out.str("");
    Out << std::put_time(&Time, "%c|%x|%X|%D|%F|%T|%R|%e|%y|%C|%u|%w|%A|%B");
    RTCPP_CHECK(Out.str() == "Thu Oct 22 14:05:09 2026|10/22/26|14:05:09|10/22/26|2026-10-22|14:05:09|14:05|22|26|20|4|4|Thursday|October");

    Out.str("");
    Out << std::put_time(&Time, "%G %g %V %U %W");
    RTCPP_CHECK(Out.str() == "2026 26 43 42 42");

    std::wostringstream Wide;
    Wide << std::put_time(&Time, L"%d %B");
    RTCPP_CHECK(Wide.str() == L"22 October");

    std::tm Parsed = {};
    std::istringstream In("2024-02-29 23:59:58");
    In >> std::get_time(&Parsed, "%Y-%m-%d %H:%M:%S");
    RTCPP_CHECK(!In.fail());
    RTCPP_CHECK(Parsed.tm_year == 124 && Parsed.tm_mon == 1 && Parsed.tm_mday == 29);
    RTCPP_CHECK(Parsed.tm_hour == 23 && Parsed.tm_min == 59 && Parsed.tm_sec == 58);

    std::tm Names = {};
    std::istringstream Words("Tuesday March 05 1999 PM 07");
    Words >> std::get_time(&Names, "%A %b %d %Y %p %I");
    RTCPP_CHECK(!Words.fail() && Names.tm_wday == 2 && Names.tm_mon == 2 && Names.tm_mday == 5 && Names.tm_year == 99);

    std::tm Short = {};
    std::istringstream Abbrev("mar 7");
    Abbrev >> std::get_time(&Short, "%b %d");
    RTCPP_CHECK(!Abbrev.fail() && Short.tm_mon == 2 && Short.tm_mday == 7);

    std::tm Bad = {};
    std::istringstream Wrong("2024-13-01");
    Wrong >> std::get_time(&Bad, "%Y-%m-%d");
    RTCPP_CHECK(Wrong.fail());

    Out.str("");
    Out << std::put_money(12345.0L) << ' ' << std::put_money(std::string("-678")) << ' ' << std::showbase << std::put_money(5.0L, true);
    RTCPP_CHECK(Out.str() == "12345 -678 5");

    long double Units = 0;
    std::string Digits;
    std::istringstream Money("1234 -56");
    Money >> std::get_money(Units) >> std::get_money(Digits);
    RTCPP_CHECK(Units == 1234.0L && Digits == "-56");
}

RTCPP_TEST(streams_fstream)
{
    StreamsTempDir Dir;
    RTCPP_CHECK(!Dir.Path.empty());
    if (Dir.Path.empty())
        return;

    const std::filesystem::path Text = Dir.Path / "text.txt";
    {
        std::ofstream Out(Text);
        RTCPP_CHECK(Out.is_open());
        Out << "line one\n" << 42 << ' ' << 2.5 << "\nlast";
    }
    RTCPP_CHECK(StreamsReadRaw(Text) == "line one\r\n42 2.5\r\nlast");

    {
        std::ifstream In(Text);
        std::string Line;
        int Number = 0;
        double Value = 0;
        std::getline(In, Line);
        RTCPP_CHECK(Line == "line one");
        const std::streampos After = In.tellg();
        RTCPP_CHECK(After == 10);
        In >> Number >> Value;
        RTCPP_CHECK(Number == 42 && Value == 2.5);
        In.seekg(After);
        In >> Number;
        RTCPP_CHECK(Number == 42);
        std::getline(In, Line);
        std::getline(In, Line);
        RTCPP_CHECK(Line == "last" && In.eof());
    }

    const std::filesystem::path Binary = Dir.Path / "binary.bin";
    {
        std::ofstream Out(Binary.string(), std::ios_base::binary);
        const char Bytes[] = { 'a', '\n', '\r', '\0', 'b' };
        Out.write(Bytes, sizeof(Bytes));
        RTCPP_CHECK(Out.good());
    }
    RTCPP_CHECK(StreamsReadRaw(Binary) == std::string("a\n\r\0b", 5));

    {
        std::ofstream Append(Binary.wstring().c_str(), std::ios_base::app | std::ios_base::binary);
        Append << "XY";
    }
    RTCPP_CHECK(StreamsReadRaw(Binary) == std::string("a\n\r\0bXY", 7));

    {
        std::fstream Both(Binary, std::ios_base::in | std::ios_base::out | std::ios_base::binary);
        RTCPP_CHECK(Both.is_open());
        Both.seekp(1);
        Both.put('Z');
        Both.seekg(0);
        char Got[3] = {};
        Both.read(Got, 3);
        RTCPP_CHECK(Got[0] == 'a' && Got[1] == 'Z' && Got[2] == '\r');
        Both.seekg(0, std::ios_base::end);
        RTCPP_CHECK(Both.tellg() == 7);
    }

    std::ifstream Missing(Dir.Path / "missing.txt");
    RTCPP_CHECK(!Missing.is_open() && Missing.fail());

    std::filebuf Buffer;
    RTCPP_CHECK(Buffer.open(Dir.Path / "trunc.txt", std::ios_base::trunc) == nullptr);
    RTCPP_CHECK(Buffer.open(Dir.Path / "trunc.txt", std::ios_base::out | std::ios_base::trunc) == &Buffer);
    RTCPP_CHECK(Buffer.open(Dir.Path / "again.txt", std::ios_base::out) == nullptr);
    RTCPP_CHECK(Buffer.close() == &Buffer && Buffer.close() == nullptr);

    /* Large text output crosses the internal buffer several times */
    const std::filesystem::path Large = Dir.Path / "large.txt";
    {
        std::ofstream Out(Large);
        for (int Index = 0; Index < 5000; Index++)
            Out << Index << '\n';
    }
    {
        std::ifstream In(Large);
        int Value = -1;
        int Count = 0;
        bool Ordered = true;
        while (In >> Value)
        {
            Ordered = Ordered && Value == Count;
            Count++;
        }
        RTCPP_CHECK(Count == 5000 && Ordered);
    }
    RTCPP_CHECK(std::filesystem::file_size(Large) == 5000 * 2 + 10 * 1 + 90 * 2 + 900 * 3 + 4000 * 4);

    /* Moving keeps the file attached */
    std::ofstream First(Dir.Path / "moved.txt");
    std::ofstream Second(std::move(First));
    Second << "moved";
    Second.close();
    RTCPP_CHECK(StreamsReadRaw(Dir.Path / "moved.txt") == "moved");
}

RTCPP_TEST(streams_wide_fstream)
{
    StreamsTempDir Dir;
    if (Dir.Path.empty())
        return;

    const std::filesystem::path File = Dir.Path / "wide.txt";
    {
        std::wofstream Out(File);
        Out.imbue(std::locale(std::locale::classic(), new std::codecvt_utf8_utf16<wchar_t>));
        Out << L"caf\x00E9 \U0001F600\n" << 12;
    }
    RTCPP_CHECK(StreamsReadRaw(File) == "caf\xC3\xA9 \xF0\x9F\x98\x80\r\n12");

    {
        std::wifstream In(File);
        In.imbue(std::locale(std::locale::classic(), new std::codecvt_utf8_utf16<wchar_t>));
        std::wstring Line;
        int Number = 0;
        std::getline(In, Line);
        In >> Number;
        RTCPP_CHECK(Line == L"caf\x00E9 \U0001F600" && Number == 12);
    }

    {
        std::wofstream Latin(Dir.Path / "latin.txt");
        Latin << L"\x00E9t\x00E9";
    }
    RTCPP_CHECK(StreamsReadRaw(Dir.Path / "latin.txt") == "\xE9t\xE9");
}

RTCPP_TEST(streams_syncstream)
{
    std::ostringstream Target;
    {
        std::osyncstream Sync(Target);
        Sync << "hello " << 42;
        RTCPP_CHECK(Target.str().empty());
        Sync.emit();
        RTCPP_CHECK(Target.str() == "hello 42");
        Sync << " more" << std::flush;
        RTCPP_CHECK(Target.str() == "hello 42");
        Sync << std::emit_on_flush << '!' << std::flush;
        RTCPP_CHECK(Target.str() == "hello 42 more!");
        Sync << std::noemit_on_flush << '?' << std::flush_emit;
        RTCPP_CHECK(Target.str() == "hello 42 more!?");
        Sync << "tail";
        RTCPP_CHECK(Sync.get_wrapped() == Target.rdbuf());
    }
    RTCPP_CHECK(Target.str() == "hello 42 more!?tail");

    std::syncbuf Empty;
    RTCPP_CHECK(!Empty.emit() && Empty.get_wrapped() == nullptr);

    std::syncbuf Moving(Target.rdbuf());
    Moving.sputn("[m]", 3);
    std::syncbuf Taken(std::move(Moving));
    RTCPP_CHECK(Moving.get_wrapped() == nullptr);
    RTCPP_CHECK(Taken.emit() && Target.str() == "hello 42 more!?tail[m]");

    /* Each thread's lines stay whole */
    std::ostringstream Shared;
    std::vector<std::thread> Threads;
    for (int Thread = 0; Thread < 4; Thread++)
    {
        Threads.emplace_back([&Shared, Thread]() {
            for (int Line = 0; Line < 50; Line++)
                std::osyncstream(Shared) << "thread " << Thread << " line " << Line << '\n';
        });
    }
    for (std::thread &Thread : Threads)
        Thread.join();

    std::istringstream Lines(Shared.str());
    std::string Line;
    int Count = 0;
    bool Whole = true;
    while (std::getline(Lines, Line))
    {
        Count++;
        Whole = Whole && Line.rfind("thread ", 0) == 0 && Line.find(" line ") != std::string::npos && Line.find("thread", 1) == std::string::npos;
    }
    RTCPP_CHECK(Count == 200 && Whole);

    std::wostringstream WideTarget;
    std::wosyncstream(WideTarget) << L"wide";
    RTCPP_CHECK(WideTarget.str() == L"wide");
}

namespace
{
    /* Writes an object, reads it into a fresh one, and checks both compare equal */
    template <class Ty>
    bool
    StreamsRoundTrip(
        const Ty &Value)
    {
        std::stringstream Stream;
        Ty Copy{};

        Stream << Value;
        Stream >> Copy;
        return !Stream.fail() && Copy == Value;
    }

    /* Same for an engine, and the two must keep producing the same numbers */
    template <class Engine>
    bool
    StreamsEngineRoundTrip()
    {
        Engine First;
        First.discard(1000);

        std::stringstream Stream;
        Stream << First;
        Engine Second;
        Stream >> Second;
        if (Stream.fail() || !(First == Second))
            return false;
        for (int Index = 0; Index < 100; Index++)
        {
            if (First() != Second())
                return false;
        }
        return true;
    }

    /* A distribution after a few draws: its state, cached values included, must survive */
    template <class Distribution>
    bool
    StreamsDistributionRoundTrip(
        Distribution First)
    {
        std::mt19937 Gen(5489u);
        for (int Index = 0; Index < 3; Index++)
            (void)First(Gen);

        std::stringstream Stream;
        Stream << First;
        Distribution Second;
        Stream >> Second;
        if (Stream.fail() || !(First == Second))
            return false;

        std::mt19937 GenA(77u);
        std::mt19937 GenB(77u);
        for (int Index = 0; Index < 20; Index++)
        {
            if (First(GenA) != Second(GenB))
                return false;
        }
        return true;
    }
}

RTCPP_TEST(streams_random_round_trip)
{
    RTCPP_CHECK(StreamsEngineRoundTrip<std::minstd_rand0>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::minstd_rand>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::mt19937>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::mt19937_64>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::ranlux24_base>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::ranlux48_base>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::ranlux24>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::ranlux48>());
    RTCPP_CHECK(StreamsEngineRoundTrip<std::knuth_b>());
    RTCPP_CHECK((StreamsEngineRoundTrip<std::independent_bits_engine<std::mt19937, 12, unsigned>>()));

    RTCPP_CHECK(StreamsDistributionRoundTrip(std::uniform_int_distribution<int>(-5, 100)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::uniform_real_distribution<double>(0.25, 7.5)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::bernoulli_distribution(0.3)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::binomial_distribution<int>(20, 0.4)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::geometric_distribution<int>(0.2)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::negative_binomial_distribution<int>(3, 0.6)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::poisson_distribution<int>(4.5)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::exponential_distribution<double>(1.5)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::gamma_distribution<double>(2.0, 0.5)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::weibull_distribution<double>(1.5, 2.0)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::extreme_value_distribution<double>(0.5, 2.0)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::normal_distribution<double>(1.0, 0.1)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::lognormal_distribution<double>(0.0, 0.5)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::chi_squared_distribution<double>(3.0)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::cauchy_distribution<double>(0.0, 2.0)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::fisher_f_distribution<double>(2.0, 5.0)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::student_t_distribution<double>(4.0)));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::discrete_distribution<int>({ 1.0, 2.0, 3.0 })));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::piecewise_constant_distribution<double>({ 0.0, 1.0, 3.0 }, [](double X) { return X + 1; })));
    RTCPP_CHECK(StreamsDistributionRoundTrip(std::piecewise_linear_distribution<double>({ 0.0, 1.0, 3.0 }, [](double X) { return X + 1; })));

    /* The stream's flags and fill come back as they were */
    std::ostringstream Out;
    Out << std::hex << std::left;
    Out.fill('#');
    Out << std::mt19937();
    RTCPP_CHECK((Out.flags() & std::ios_base::hex) && (Out.flags() & std::ios_base::left) && Out.fill() == '#');
    RTCPP_CHECK(StreamsRoundTrip(std::normal_distribution<float>(2.0f, 0.5f)));
}

RTCPP_TEST(streams_chrono_insert)
{
    using namespace std::chrono;
    std::ostringstream Out;

    Out << seconds(5) << ' ' << milliseconds(-30) << ' ' << duration<double, std::milli>(1.5) << ' ' << minutes(2) << ' ' << hours(3);
    RTCPP_CHECK(Out.str() == "5s -30ms 1.5ms 2min 3h");

    Out.str("");
    Out << sys_days(year(2026) / October / 22) << ' ' << year_month_day(year(2026) / 10 / 22) << ' ' << weekday(4) << ' ' << October;
    RTCPP_CHECK(Out.str() == "2026-10-22 2026-10-22 Thu Oct");

    Out.str("");
    Out << sys_seconds(sys_days(year(2000) / 1 / 1)) + hours(13) + minutes(4) + seconds(5);
    RTCPP_CHECK(Out.str() == "2000-01-01 13:04:05");

    Out.str("");
    Out << hh_mm_ss<seconds>(seconds(3725));
    RTCPP_CHECK(Out.str() == "01:02:05");

    std::wostringstream Wide;
    Wide << seconds(9) << L' ' << year(1999);
    RTCPP_CHECK(Wide.str() == L"9s 1999");

    std::locale German;
    try
    {
        German = std::locale("de-DE");
    }
    catch (const std::runtime_error &)
    {
        RTCPP_CHECK(false);
        return;
    }

    std::ostringstream Local;
    Local.imbue(German);
    Local << duration<double>(1234.5) << ' ' << seconds(1234567);
    RTCPP_CHECK(Local.str() == "1.234,5s 1.234.567s");

    Local.str("");
    Local << October << ' ' << weekday(4);
    RTCPP_CHECK(Local.str() == "Okt Do" || Local.str() == "Okt. Do.");
}

RTCPP_TEST(streams_format_locale)
{
    std::locale German;
    try
    {
        German = std::locale("de-DE");
    }
    catch (const std::runtime_error &)
    {
        RTCPP_CHECK(false);
        return;
    }

    RTCPP_CHECK(std::format(German, "{:L}", 1234567) == "1.234.567");
    RTCPP_CHECK(std::format(German, "{:L}", 1234.5) == "1.234,5");
    RTCPP_CHECK(std::format(German, "{}", 1234.5) == "1234.5");
    RTCPP_CHECK(std::format(std::locale::classic(), "{:L}", 1234567) == "1234567");
    RTCPP_CHECK(std::format(German, L"{:L}", 98765) == L"98.765");

    const std::chrono::sys_days Day = std::chrono::year(2026) / std::chrono::October / 22;
    RTCPP_CHECK(std::format(German, "{:L%B %A}", Day) == "Oktober Donnerstag");
    RTCPP_CHECK(std::format(German, "{:%B}", Day) == "October");
    RTCPP_CHECK(std::format(std::locale::classic(), "{:L%B}", Day) == "October");

    const std::locale Previous = std::locale::global(German);
    RTCPP_CHECK(std::format("{:L}", 4321) == "4.321");
    std::locale::global(Previous);
    RTCPP_CHECK(std::format("{:L}", 4321) == "4321");
}

namespace
{
    /* Runs during dynamic initialization of this file, before main */
    bool
    StreamsUseAtStartup()
    {
        std::ostringstream Local;
        Local << std::hex << 255;
        return std::cout.good() && std::cin.tie() == &std::cout && (std::cerr.flags() & std::ios_base::unitbuf) && Local.str() == "ff" &&
               std::locale().name() == "C";
    }

    const bool StreamsReadyAtStartup = StreamsUseAtStartup();
}

RTCPP_TEST(streams_static_init)
{
    RTCPP_CHECK(StreamsReadyAtStartup);
}
