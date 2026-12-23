/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <locale> and <codecvt>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <codecvt>
#include <ctime>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include "rtcpptest.h"

namespace
{
    /* A numpunct with grouping, to drive the separators through num_put and num_get */
    class LocaleGroupedPunct : public std::numpunct<char>
    {
    protected:
        char do_thousands_sep() const override { return '\''; }
        std::string do_grouping() const override { return "\3"; }
        char do_decimal_point() const override { return ','; }
        std::string do_truename() const override { return "yes"; }
        std::string do_falsename() const override { return "no"; }
    };

    /* A facet of its own, with its own id */
    class LocaleTagFacet : public std::locale::facet
    {
    public:
        static std::locale::id id;
        int Tag;

        explicit LocaleTagFacet(
            int Value) : Tag(Value)
        {
        }
    };

    std::locale::id LocaleTagFacet::id;

    /* Destruction counter for facet ownership */
    int LocaleFacetsAlive;

    class LocaleCountedFacet : public std::locale::facet
    {
    public:
        static std::locale::id id;

        LocaleCountedFacet()
        {
            LocaleFacetsAlive++;
        }

    protected:
        ~LocaleCountedFacet() override
        {
            LocaleFacetsAlive--;
        }
    };

    std::locale::id LocaleCountedFacet::id;

    /* A codecvt the tests may delete, as wstring_convert does */
    class LocaleUtf8Cvt : public std::codecvt<char32_t, char8_t, std::mbstate_t>
    {
    public:
        ~LocaleUtf8Cvt() override = default;
    };

    /* Facets have protected destructors; local ones need a derived class */
    struct LocaleLocalPut : std::num_put<char, char *>
    {
    };

    struct LocaleLocalGet : std::num_get<char, const char *>
    {
    };

    bool
    LocaleTryNamed(
        const char *Name,
        std::locale &Result)
    {
        try
        {
            Result = std::locale(Name);
            return true;
        }
        catch (const std::runtime_error &)
        {
            return false;
        }
    }

    std::string
    LocalePutTime(
        const std::locale &Loc,
        const char *Pattern)
    {
        std::tm Time = {};
        Time.tm_year = 126;
        Time.tm_mon = 9;
        Time.tm_mday = 22;
        Time.tm_wday = 4;
        Time.tm_hour = 9;
        Time.tm_min = 7;
        Time.tm_isdst = -1;

        std::ostringstream Out;
        Out.imbue(Loc);
        Out << std::put_time(&Time, Pattern);
        return Out.str();
    }
}

RTCPP_TEST(locale_classic)
{
    const std::locale &Classic = std::locale::classic();

    RTCPP_CHECK(Classic.name() == "C");
    RTCPP_CHECK(std::locale() == Classic);
    RTCPP_CHECK(std::locale("C") == Classic);
    RTCPP_CHECK(std::locale("POSIX").name() == "C");
    RTCPP_CHECK(std::has_facet<std::ctype<char>>(Classic));
    RTCPP_CHECK(std::has_facet<std::num_put<wchar_t>>(Classic));
    RTCPP_CHECK(std::has_facet<std::time_get<char>>(Classic));
    RTCPP_CHECK(std::has_facet<std::messages<wchar_t>>(Classic));
    RTCPP_CHECK((std::has_facet<std::codecvt<char32_t, char8_t, std::mbstate_t>>(Classic)));
    RTCPP_CHECK(!std::has_facet<LocaleTagFacet>(Classic));

    bool Thrown = false;
    try
    {
        (void)std::use_facet<LocaleTagFacet>(Classic);
    }
    catch (const std::bad_cast &)
    {
        Thrown = true;
    }
    RTCPP_CHECK(Thrown);

    Thrown = false;
    try
    {
        std::locale Bad("no-such-locale-name");
    }
    catch (const std::runtime_error &)
    {
        Thrown = true;
    }
    RTCPP_CHECK(Thrown);

    const std::numpunct<char> &Punct = std::use_facet<std::numpunct<char>>(Classic);
    RTCPP_CHECK(Punct.decimal_point() == '.' && Punct.thousands_sep() == ',' && Punct.grouping().empty());
    RTCPP_CHECK(Punct.truename() == "true" && Punct.falsename() == "false");

    const std::moneypunct<char> &Money = std::use_facet<std::moneypunct<char>>(Classic);
    RTCPP_CHECK(Money.frac_digits() == 0 && Money.negative_sign() == "-" && Money.curr_symbol().empty());
    RTCPP_CHECK(Money.pos_format().field[0] == std::money_base::symbol && Money.pos_format().field[3] == std::money_base::value);
}

RTCPP_TEST(locale_ctype_classic)
{
    const std::locale &Classic = std::locale::classic();
    const std::ctype<char> &Narrow = std::use_facet<std::ctype<char>>(Classic);

    RTCPP_CHECK(Narrow.is(std::ctype_base::alpha, 'a') && !Narrow.is(std::ctype_base::alpha, '1'));
    RTCPP_CHECK(Narrow.is(std::ctype_base::space, '\t') && Narrow.is(std::ctype_base::blank, ' ') && !Narrow.is(std::ctype_base::blank, '\n'));
    RTCPP_CHECK(Narrow.is(std::ctype_base::xdigit, 'F') && !Narrow.is(std::ctype_base::xdigit, 'g'));
    RTCPP_CHECK(Narrow.is(std::ctype_base::punct, '!') && Narrow.is(std::ctype_base::graph, '!') && !Narrow.is(std::ctype_base::print, '\x7F'));
    RTCPP_CHECK(!Narrow.is(std::ctype_base::alpha, '\xE9'));
    RTCPP_CHECK(Narrow.toupper('q') == 'Q' && Narrow.tolower('Q') == 'q' && Narrow.toupper('1') == '1');
    RTCPP_CHECK(Narrow.table() == std::ctype<char>::classic_table());

    char Text[] = "Mixed Case 1";
    Narrow.toupper(Text, Text + sizeof(Text) - 1);
    RTCPP_CHECK(std::string(Text) == "MIXED CASE 1");

    const char Sample[] = "ab 12";
    std::ctype_base::mask Masks[5];
    Narrow.is(Sample, Sample + 5, Masks);
    RTCPP_CHECK((Masks[0] & std::ctype_base::lower) && (Masks[2] & std::ctype_base::space) && (Masks[4] & std::ctype_base::digit));
    RTCPP_CHECK(Narrow.scan_is(std::ctype_base::digit, Sample, Sample + 5) == Sample + 3);
    RTCPP_CHECK(Narrow.scan_not(std::ctype_base::alpha, Sample, Sample + 5) == Sample + 2);

    const std::ctype<wchar_t> &Wide = std::use_facet<std::ctype<wchar_t>>(Classic);
    RTCPP_CHECK(Wide.is(std::ctype_base::alpha, L'z') && Wide.is(std::ctype_base::upper, L'Z'));
    RTCPP_CHECK(Wide.is(std::ctype_base::alpha, L'\x00E9') && Wide.is(std::ctype_base::lower, L'\x00E9'));
    RTCPP_CHECK(Wide.is(std::ctype_base::alpha, L'\x65E5') && !Wide.is(std::ctype_base::digit, L'\x65E5'));
    RTCPP_CHECK(Wide.widen('A') == L'A' && Wide.narrow(L'B', '?') == 'B' && Wide.narrow(L'\x65E5', '?') == '?');
    RTCPP_CHECK(Wide.toupper(L'a') == L'A');

    RTCPP_CHECK(std::isalpha('x', Classic) && std::isdigit('7', Classic) && std::isspace(' ', Classic));
    RTCPP_CHECK(std::isupper(L'Q', Classic) && std::islower('q', Classic) && std::ispunct(',', Classic));
    RTCPP_CHECK(std::isxdigit('c', Classic) && std::isalnum('9', Classic) && std::isgraph('#', Classic));
    RTCPP_CHECK(std::iscntrl('\n', Classic) && std::isprint(' ', Classic) && std::isblank('\t', Classic));
    RTCPP_CHECK(std::toupper('m', Classic) == 'M' && std::tolower(L'M', Classic) == L'm');
}

RTCPP_TEST(locale_combine_and_facets)
{
    const std::locale Base = std::locale::classic();
    const std::locale Tagged(Base, new LocaleTagFacet(7));

    RTCPP_CHECK(std::has_facet<LocaleTagFacet>(Tagged));
    RTCPP_CHECK(std::use_facet<LocaleTagFacet>(Tagged).Tag == 7);
    RTCPP_CHECK(Tagged.name() == "*");
    RTCPP_CHECK(!(Tagged == Base));
    RTCPP_CHECK(Tagged == Tagged);

    const std::locale Copy = Tagged;
    RTCPP_CHECK(Copy == Tagged);

    const std::locale Combined = Base.combine<LocaleTagFacet>(Tagged);
    RTCPP_CHECK(std::use_facet<LocaleTagFacet>(Combined).Tag == 7);

    bool Thrown = false;
    try
    {
        (void)Tagged.combine<LocaleCountedFacet>(Base);
    }
    catch (const std::runtime_error &)
    {
        Thrown = true;
    }
    RTCPP_CHECK(Thrown);

    const std::locale Unchanged(Base, static_cast<LocaleTagFacet *>(nullptr));
    RTCPP_CHECK(Unchanged == Base);

    /* A facet created with refs 0 dies with the last locale holding it */
    LocaleFacetsAlive = 0;
    {
        std::locale Holder(Base, new LocaleCountedFacet);
        RTCPP_CHECK(LocaleFacetsAlive == 1);
        std::locale Second = Holder;
        Holder = Base;
        RTCPP_CHECK(LocaleFacetsAlive == 1);
    }
    RTCPP_CHECK(LocaleFacetsAlive == 0);

    /* Category replacement takes every facet of the category from the other locale */
    const std::locale Grouped(Base, new LocaleGroupedPunct);
    const std::locale Mixed(Base, Grouped, std::locale::numeric);
    RTCPP_CHECK(std::use_facet<std::numpunct<char>>(Mixed).thousands_sep() == '\'');
    const std::locale Back(Mixed, Base, std::locale::numeric);
    RTCPP_CHECK(std::use_facet<std::numpunct<char>>(Back).thousands_sep() == ',');

    /* The comparison operator collates */
    RTCPP_CHECK(Base(std::string("abc"), std::string("abd")));
    RTCPP_CHECK(!Base(std::string("b"), std::string("a")));
}

RTCPP_TEST(locale_global)
{
    const std::locale Tagged(std::locale::classic(), new LocaleTagFacet(3));
    const std::locale Previous = std::locale::global(Tagged);

    RTCPP_CHECK(Previous == std::locale::classic());
    RTCPP_CHECK(std::has_facet<LocaleTagFacet>(std::locale()));

    std::ostringstream Stream;
    RTCPP_CHECK(std::has_facet<LocaleTagFacet>(Stream.getloc()));

    const std::locale Restored = std::locale::global(Previous);
    RTCPP_CHECK(std::has_facet<LocaleTagFacet>(Restored));
    RTCPP_CHECK(std::locale() == std::locale::classic());
}

RTCPP_TEST(locale_numpunct_grouping)
{
    const std::locale Grouped(std::locale::classic(), new LocaleGroupedPunct);
    std::ostringstream Out;

    Out.imbue(Grouped);
    Out << 1234567 << ' ' << -1000 << ' ' << 999 << ' ' << 1234.5 << ' ' << std::boolalpha << true << ' ' << false;
    RTCPP_CHECK(Out.str() == "1'234'567 -1'000 999 1'234,5 yes no");

    Out.str("");
    Out << std::fixed << std::setprecision(2) << 9876543.21;
    RTCPP_CHECK(Out.str() == "9'876'543,21");

    std::istringstream In("1'234'567 12'34 3'000,25 yes no");
    In.imbue(Grouped);
    long Value = 0;
    In >> Value;
    RTCPP_CHECK(Value == 1234567 && !In.fail());
    In >> Value;
    RTCPP_CHECK(In.fail() && Value == 1234);
    In.clear();
    double Real = 0;
    In >> Real;
    RTCPP_CHECK(Real == 3000.25 && !In.fail());
    bool Flag = false;
    In >> std::boolalpha >> Flag;
    RTCPP_CHECK(Flag);
    In >> Flag;
    RTCPP_CHECK(!Flag && !In.fail());

    /* num_put and num_get through their own iterators */
    const LocaleLocalPut Put;
    char Buffer[32];
    std::ostringstream Format;
    char *End = Put.put(Buffer, Format, ' ', 255UL);
    RTCPP_CHECK(std::string(Buffer, End) == "255");

    const LocaleLocalGet Get;
    const char Digits[] = "-12345xyz";
    std::ios_base::iostate Err = std::ios_base::goodbit;
    long long Parsed = 0;
    const char *Stop = Get.get(Digits, Digits + 9, Format, Err, Parsed);
    RTCPP_CHECK(Parsed == -12345 && Stop == Digits + 6 && Err == std::ios_base::goodbit);
    Err = std::ios_base::goodbit;
    Get.get(Digits, Digits + 6, Format, Err, Parsed);
    RTCPP_CHECK(Err == std::ios_base::eofbit);
}

RTCPP_TEST(locale_codecvt_classic)
{
    using Cvt = std::codecvt<wchar_t, char, std::mbstate_t>;
    const Cvt &Facet = std::use_facet<Cvt>(std::locale::classic());
    std::mbstate_t State{};
    const wchar_t Wide[] = L"A\x00E9z";
    const wchar_t *Next = nullptr;
    char Bytes[8];
    char *Out = nullptr;

    RTCPP_CHECK(Facet.out(State, Wide, Wide + 3, Next, Bytes, Bytes + 8, Out) == std::codecvt_base::ok);
    RTCPP_CHECK(std::string(Bytes, Out) == "A\xE9z");
    RTCPP_CHECK(Facet.encoding() == 1 && !Facet.always_noconv() && Facet.max_length() == 1);

    const wchar_t Too[] = L"\x0100";
    RTCPP_CHECK(Facet.out(State, Too, Too + 1, Next, Bytes, Bytes + 8, Out) == std::codecvt_base::error);

    const char Narrow[] = "\xE9!";
    const char *From = nullptr;
    wchar_t Back[4];
    wchar_t *To = nullptr;
    RTCPP_CHECK(Facet.in(State, Narrow, Narrow + 2, From, Back, Back + 4, To) == std::codecvt_base::ok);
    RTCPP_CHECK(To - Back == 2 && Back[0] == 0xE9 && Back[1] == L'!');

    using Same = std::codecvt<char, char, std::mbstate_t>;
    const Same &Plain = std::use_facet<Same>(std::locale::classic());
    RTCPP_CHECK(Plain.always_noconv());
    char Sink[4];
    char *Sink_next = nullptr;
    const char *Plain_next = nullptr;
    RTCPP_CHECK(Plain.in(State, Narrow, Narrow + 2, Plain_next, Sink, Sink + 4, Sink_next) == std::codecvt_base::noconv);

    /* UTF-16 and UTF-32 against UTF-8 */
    using U16 = std::codecvt<char16_t, char8_t, std::mbstate_t>;
    const U16 &Utf16 = std::use_facet<U16>(std::locale::classic());
    const char8_t Encoded[] = { 0x61, 0xC3, 0xA9, 0xF0, 0x9F, 0x98, 0x80 };
    const char8_t *Encoded_next = nullptr;
    char16_t Units[8];
    char16_t *Units_next = nullptr;
    RTCPP_CHECK(Utf16.in(State, Encoded, Encoded + 7, Encoded_next, Units, Units + 8, Units_next) == std::codecvt_base::ok);
    RTCPP_CHECK(Units_next - Units == 4 && Units[1] == 0xE9 && Units[2] == 0xD83D && Units[3] == 0xDE00);
    RTCPP_CHECK(Utf16.length(State, Encoded, Encoded + 7, 2) == 3);
    RTCPP_CHECK(Utf16.in(State, Encoded, Encoded + 5, Encoded_next, Units, Units + 8, Units_next) == std::codecvt_base::partial);

    char8_t Again[16];
    char8_t *Again_next = nullptr;
    const char16_t *Units_from = nullptr;
    RTCPP_CHECK(Utf16.out(State, Units, Units + 4, Units_from, Again, Again + 16, Again_next) == std::codecvt_base::ok);
    RTCPP_CHECK(Again_next - Again == 7 && Again[6] == 0x80);

    using U32 = std::codecvt<char32_t, char, std::mbstate_t>;
    const U32 &Utf32 = std::use_facet<U32>(std::locale::classic());
    const char Bad[] = "\xC0\x80";
    const char *Bad_next = nullptr;
    char32_t Code[2];
    char32_t *Code_next = nullptr;
    RTCPP_CHECK(Utf32.in(State, Bad, Bad + 2, Bad_next, Code, Code + 2, Code_next) == std::codecvt_base::error);
}

RTCPP_TEST(locale_utf8_locale)
{
    std::locale Utf8;
    RTCPP_CHECK(LocaleTryNamed("C.UTF-8", Utf8));
    RTCPP_CHECK(Utf8.name() == "C.UTF-8");

    using Cvt = std::codecvt<wchar_t, char, std::mbstate_t>;
    const Cvt &Facet = std::use_facet<Cvt>(Utf8);
    std::mbstate_t State{};
    const wchar_t Wide[] = L"\x00E9\xD83D\xDE00";
    const wchar_t *Next = nullptr;
    char Bytes[16];
    char *Out = nullptr;
    RTCPP_CHECK(Facet.out(State, Wide, Wide + 3, Next, Bytes, Bytes + 16, Out) == std::codecvt_base::ok);
    RTCPP_CHECK(std::string(Bytes, Out) == "\xC3\xA9\xF0\x9F\x98\x80");
    RTCPP_CHECK(Facet.encoding() == 0 && Facet.max_length() == 4);

    /* A surrogate pair split by a one unit output buffer comes out through the state */
    const char *From = nullptr;
    wchar_t One[1];
    wchar_t *To = nullptr;
    const char Pair[] = "\xF0\x9F\x98\x80";
    RTCPP_CHECK(Facet.in(State, Pair, Pair + 4, From, One, One + 1, To) == std::codecvt_base::partial);
    RTCPP_CHECK(One[0] == 0xD83D && From == Pair + 4);
    RTCPP_CHECK(Facet.in(State, From, From, From, One, One + 1, To) == std::codecvt_base::ok);
    RTCPP_CHECK(One[0] == 0xDE00 && To == One + 1);

    std::wostringstream Text;
    Text.imbue(Utf8);
    Text << 1.5;
    RTCPP_CHECK(Text.str() == L"1.5");
}

RTCPP_TEST(locale_named)
{
    std::locale Us;
    RTCPP_CHECK(LocaleTryNamed("en-US", Us));
    RTCPP_CHECK(Us.name().rfind("en-US.", 0) == 0);
    RTCPP_CHECK(std::locale("en_US") == Us);
    RTCPP_CHECK(std::locale(Us.name()) == Us);

    std::locale UsUtf8;
    RTCPP_CHECK(LocaleTryNamed("en-US.UTF-8", UsUtf8));
    RTCPP_CHECK(UsUtf8.name() == "en-US.UTF-8");

    std::locale User;
    RTCPP_CHECK(LocaleTryNamed("", User));
    RTCPP_CHECK(User.name() != "*" && !User.name().empty());

    std::locale German;
    RTCPP_CHECK(LocaleTryNamed("de-DE", German));
    const std::numpunct<char> &Punct = std::use_facet<std::numpunct<char>>(German);
    RTCPP_CHECK(Punct.decimal_point() == ',' && Punct.thousands_sep() == '.' && Punct.grouping() == "\3");

    std::ostringstream Out;
    Out.imbue(German);
    Out << 1234567.25 << ' ' << std::fixed << std::setprecision(2) << 1234567.25 << ' ' << 1000;
    RTCPP_CHECK(Out.str() == "1,23457e+06 1.234.567,25 1.000");

    std::istringstream In("12.345,5");
    In.imbue(German);
    double Value = 0;
    In >> Value;
    RTCPP_CHECK(Value == 12345.5);

    std::wostringstream Wide;
    Wide.imbue(German);
    Wide << 1234;
    RTCPP_CHECK(Wide.str() == L"1.234");

    RTCPP_CHECK(LocalePutTime(German, "%A %d. %B %Y") == "Donnerstag 22. Oktober 2026");
    RTCPP_CHECK(LocalePutTime(German, "%x") == "22.10.2026");
    RTCPP_CHECK(LocalePutTime(Us, "%B %d") == "October 22");
    RTCPP_CHECK(std::use_facet<std::time_get<char>>(German).date_order() == std::time_base::dmy);
    RTCPP_CHECK(std::use_facet<std::time_get<char>>(Us).date_order() == std::time_base::mdy);

    std::tm Parsed = {};
    std::istringstream Date("Montag 5 Januar");
    Date.imbue(German);
    Date >> std::get_time(&Parsed, "%A %d %B");
    RTCPP_CHECK(!Date.fail() && Parsed.tm_wday == 1 && Parsed.tm_mday == 5 && Parsed.tm_mon == 0);

    /* Mixing categories keeps a composite name that rebuilds the same locale */
    const std::locale Mixed(Us, German, std::locale::numeric);
    RTCPP_CHECK(Mixed.name().find("LC_NUMERIC=de-DE") != std::string::npos);
    RTCPP_CHECK(std::locale(Mixed.name()) == Mixed);
    RTCPP_CHECK(std::use_facet<std::numpunct<char>>(std::locale(Mixed.name())).decimal_point() == ',');

    const std::locale ByName(Us, "de-DE", std::locale::time);
    RTCPP_CHECK(LocalePutTime(ByName, "%B") == "Oktober");
}

RTCPP_TEST(locale_named_ctype_collate)
{
    std::locale Us;
    if (!LocaleTryNamed("en-US.1252", Us))
    {
        RTCPP_CHECK(false);
        return;
    }

    const std::ctype<char> &Narrow = std::use_facet<std::ctype<char>>(Us);
    RTCPP_CHECK(Narrow.is(std::ctype_base::alpha, '\xE9') && Narrow.is(std::ctype_base::lower, '\xE9'));
    RTCPP_CHECK(Narrow.toupper('\xE9') == '\xC9' && Narrow.tolower('\xC9') == '\xE9');
    RTCPP_CHECK(Narrow.toupper('a') == 'A');

    const std::ctype<wchar_t> &Wide = std::use_facet<std::ctype<wchar_t>>(Us);
    RTCPP_CHECK(Wide.toupper(L'\x00E9') == L'\x00C9');
    RTCPP_CHECK(Wide.widen('\x80') == L'\x20AC' && Wide.narrow(L'\x20AC', '?') == '\x80');

    const std::collate<char> &Classic = std::use_facet<std::collate<char>>(std::locale::classic());
    const std::collate<char> &Linguistic = std::use_facet<std::collate<char>>(Us);
    const std::string Apple = "apple";
    const std::string Banana = "Banana";
    RTCPP_CHECK(Classic.compare(Apple.data(), Apple.data() + 5, Banana.data(), Banana.data() + 6) == 1);
    RTCPP_CHECK(Linguistic.compare(Apple.data(), Apple.data() + 5, Banana.data(), Banana.data() + 6) == -1);
    RTCPP_CHECK(Linguistic.compare(Apple.data(), Apple.data() + 5, Apple.data(), Apple.data() + 5) == 0);

    const std::string KeyApple = Linguistic.transform(Apple.data(), Apple.data() + 5);
    const std::string KeyBanana = Linguistic.transform(Banana.data(), Banana.data() + 6);
    RTCPP_CHECK(KeyApple < KeyBanana);
    RTCPP_CHECK(Linguistic.hash(Apple.data(), Apple.data() + 5) == Linguistic.hash(Apple.data(), Apple.data() + 5));
    RTCPP_CHECK(Us(Apple, Banana) && !std::locale::classic()(Apple, Banana));

    const std::collate<wchar_t> &WideCollate = std::use_facet<std::collate<wchar_t>>(Us);
    const std::wstring Lower = L"resume";
    const std::wstring Accent = L"r\x00E9sum\x00E9";
    RTCPP_CHECK(WideCollate.compare(Lower.data(), Lower.data() + Lower.size(), Accent.data(), Accent.data() + Accent.size()) < 0);

    std::locale Japanese;
    if (LocaleTryNamed("ja-JP", Japanese))
    {
        using Cvt = std::codecvt<wchar_t, char, std::mbstate_t>;
        const Cvt &Sjis = std::use_facet<Cvt>(Japanese);
        std::mbstate_t State{};
        const wchar_t Day[] = { 0x65E5, L'A', 0 };
        const wchar_t *Next = nullptr;
        char Bytes[8];
        char *Out = nullptr;
        RTCPP_CHECK(Sjis.out(State, Day, Day + 2, Next, Bytes, Bytes + 8, Out) == std::codecvt_base::ok);
        RTCPP_CHECK(std::string(Bytes, Out) == "\x93\xFA" "A");
        RTCPP_CHECK(Sjis.max_length() == 2 && Sjis.encoding() == 0);

        const char *From = nullptr;
        wchar_t Back[4];
        wchar_t *To = nullptr;
        RTCPP_CHECK(Sjis.in(State, Bytes, Bytes + 1, From, Back, Back + 4, To) == std::codecvt_base::partial);
        RTCPP_CHECK(Sjis.in(State, Bytes, Out, From, Back, Back + 4, To) == std::codecvt_base::ok);
        RTCPP_CHECK(To - Back == 2 && Back[0] == 0x65E5 && Back[1] == L'A');
        RTCPP_CHECK(Sjis.length(State, Bytes, Out, 1) == 2);
    }
}

RTCPP_TEST(locale_money)
{
    std::locale Us;
    RTCPP_CHECK(LocaleTryNamed("en-US", Us));

    const std::moneypunct<char> &Punct = std::use_facet<std::moneypunct<char>>(Us);
    const std::moneypunct<char, true> &Intl = std::use_facet<std::moneypunct<char, true>>(Us);
    RTCPP_CHECK(Punct.curr_symbol() == "$" && Punct.frac_digits() == 2 && Punct.decimal_point() == '.');
    RTCPP_CHECK(Intl.curr_symbol() == "USD " && Intl.frac_digits() == 2);

    std::ostringstream Out;
    Out.imbue(Us);
    Out << std::showbase << std::put_money(123456.0L) << ' ' << std::put_money(std::string("5"));
    RTCPP_CHECK(Out.str() == "$1,234.56 $0.05");

    Out.str("");
    Out << std::noshowbase << std::put_money(-1999.0L);
    RTCPP_CHECK(Out.str() == "-19.99" || Out.str() == "(19.99)");

    Out.str("");
    Out << std::showbase << std::put_money(250.0L, true);
    RTCPP_CHECK(Out.str() == "USD 2.50");

    std::stringstream Round;
    Round.imbue(Us);
    Round << std::showbase << std::put_money(-98765.0L);
    long double Units = 0;
    Round >> std::get_money(Units);
    RTCPP_CHECK(!Round.fail() && Units == -98765.0L);

    std::istringstream Plain("12.5");
    Plain.imbue(Us);
    std::string Digits;
    Plain >> std::get_money(Digits);
    RTCPP_CHECK(Digits == "1250");

    std::locale German;
    RTCPP_CHECK(LocaleTryNamed("de-DE", German));
    std::wostringstream Euro;
    Euro.imbue(German);
    Euro << std::showbase << std::put_money(123456.0L);
    RTCPP_CHECK(Euro.str() == L"1.234,56 \x20AC");

    std::wistringstream EuroIn(L"9.876,54 \x20AC");
    EuroIn.imbue(German);
    EuroIn >> std::showbase >> std::get_money(Units);
    RTCPP_CHECK(!EuroIn.fail() && Units == 987654.0L);
}

RTCPP_TEST(locale_messages)
{
    const std::messages<char> &Catalogs = std::use_facet<std::messages<char>>(std::locale::classic());
    const std::messages_base::catalog Cat = Catalogs.open("anything", std::locale::classic());
    RTCPP_CHECK(Cat < 0);
    RTCPP_CHECK(Catalogs.get(Cat, 1, 2, "fallback") == "fallback");
    Catalogs.close(Cat);

    const std::messages<wchar_t> &Wide = std::use_facet<std::messages<wchar_t>>(std::locale::classic());
    RTCPP_CHECK(Wide.get(-1, 0, 0, L"wide") == L"wide");
}

RTCPP_TEST(locale_wstring_convert)
{
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> Utf16;
    const std::string Bytes = "x\xC3\xA9\xF0\x9F\x98\x80";

    const std::wstring Wide = Utf16.from_bytes(Bytes);
    RTCPP_CHECK(Wide == L"x\x00E9\xD83D\xDE00");
    RTCPP_CHECK(Utf16.converted() == Bytes.size());
    RTCPP_CHECK(Utf16.to_bytes(Wide) == Bytes);

    bool Thrown = false;
    try
    {
        (void)Utf16.from_bytes("\xFF");
    }
    catch (const std::range_error &)
    {
        Thrown = true;
    }
    RTCPP_CHECK(Thrown);

    std::wstring_convert<std::codecvt_utf8<wchar_t>> Ucs2("bad bytes", L"bad wide");
    RTCPP_CHECK(Ucs2.from_bytes("\xF0\x9F\x98\x80") == L"bad wide");
    RTCPP_CHECK(Ucs2.to_bytes(L"\xD83D") == "bad bytes");
    RTCPP_CHECK(Ucs2.from_bytes("ok") == L"ok");

    std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t> Utf32;
    RTCPP_CHECK(Utf32.from_bytes(Bytes) == U"x\x00E9\x0001F600");
    RTCPP_CHECK(Utf32.to_bytes(U'\x00E9') == "\xC3\xA9");

    std::wstring_convert<std::codecvt_utf16<char16_t, 0x10FFFF, std::little_endian>, char16_t> Little;
    const std::string LittleBytes = Little.to_bytes(u"AB");
    RTCPP_CHECK(LittleBytes == std::string("A\0B\0", 4));
    RTCPP_CHECK(Little.from_bytes(LittleBytes) == u"AB");

    std::wstring_convert<std::codecvt_utf16<char32_t, 0x10FFFF, std::generate_header>, char32_t> Header;
    const std::string Big = Header.to_bytes(U"\x0001F600");
    RTCPP_CHECK(Big == std::string("\xFE\xFF\xD8\x3D\xDE\x00", 6));

    std::wstring_convert<std::codecvt_utf16<char32_t, 0x10FFFF, std::consume_header>, char32_t> Reader;
    RTCPP_CHECK(Reader.from_bytes(std::string("\xFF\xFE" "A\0", 4)) == U"A");
    RTCPP_CHECK(Reader.from_bytes(std::string("\0B", 2)) == U"B");

    std::wstring_convert<std::codecvt_utf8<char16_t, 0x7F>, char16_t> Ascii("?");
    RTCPP_CHECK(Ascii.to_bytes(u"\x00E9") == "?");

    std::wstring_convert<std::codecvt_utf8<wchar_t, 0x10FFFF, std::consume_header>> Skip;
    RTCPP_CHECK(Skip.from_bytes("\xEF\xBB\xBFhi") == L"hi");

    std::wstring_convert<LocaleUtf8Cvt, char32_t> Owned;
    (void)Owned.converted();
}

RTCPP_TEST(locale_wbuffer_convert)
{
    std::ostringstream Bytes;
    {
        std::wbuffer_convert<std::codecvt_utf8<wchar_t>> Convert(Bytes.rdbuf());
        std::wostream Wide(&Convert);
        Wide << L"caf\x00E9 " << 42;
        Wide.flush();
    }
    RTCPP_CHECK(Bytes.str() == "caf\xC3\xA9 42");

    std::istringstream Source("\xC3\xA9t\xC3\xA9 7");
    std::wbuffer_convert<std::codecvt_utf8<wchar_t>> Reader(Source.rdbuf());
    std::wistream In(&Reader);
    std::wstring Word;
    int Number = 0;
    In >> Word >> Number;
    RTCPP_CHECK(Word == L"\x00E9t\x00E9" && Number == 7);
}
