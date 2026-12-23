/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     mbrtoc8/16/32 and c8/16/32rtomb over the CRT's multibyte functions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <cuchar>
#include <cerrno>
#include <cstdint>
#include <cstring>

/*
 * mbstate_t is a 4 byte int in this CRT, so each function packs what it carries between calls into
 * 32 bits: a high surrogate waiting for its partner, UTF-8 bytes still to hand out, or the bits of a
 * UTF-8 sequence still being collected. wchar_t is UTF-16, and the CRT's code pages stay in the BMP.
 */
namespace
{
    constexpr std::size_t RtcppError = static_cast<std::size_t>(-1);
    constexpr std::size_t RtcppIncomplete = static_cast<std::size_t>(-2);
    constexpr std::size_t RtcppStored = static_cast<std::size_t>(-3);

    /* Internal states for callers passing null, one per function as C specifies */
    std::uint32_t RtcppInternal[4];

    std::uint32_t
    RtcppLoad(
        const mbstate_t *State) noexcept
    {
        std::uint32_t Value;
        memcpy(&Value, State, sizeof(Value));
        return Value;
    }

    void
    RtcppStore(
        mbstate_t *State,
        std::uint32_t Value) noexcept
    {
        memcpy(State, &Value, sizeof(Value));
    }

    mbstate_t *
    RtcppState(
        mbstate_t *State,
        int Which) noexcept
    {
        static_assert(sizeof(mbstate_t) == sizeof(std::uint32_t), "the packed state fills mbstate_t exactly");
        return State ? State : reinterpret_cast<mbstate_t *>(&RtcppInternal[Which]);
    }

    std::size_t
    RtcppEncodeUtf8(
        char32_t Code,
        unsigned char *Out) noexcept
    {
        if (Code < 0x80)
        {
            Out[0] = static_cast<unsigned char>(Code);
            return 1;
        }
        if (Code < 0x800)
        {
            Out[0] = static_cast<unsigned char>(0xC0 | (Code >> 6));
            Out[1] = static_cast<unsigned char>(0x80 | (Code & 0x3F));
            return 2;
        }
        if (Code < 0x10000)
        {
            Out[0] = static_cast<unsigned char>(0xE0 | (Code >> 12));
            Out[1] = static_cast<unsigned char>(0x80 | ((Code >> 6) & 0x3F));
            Out[2] = static_cast<unsigned char>(0x80 | (Code & 0x3F));
            return 3;
        }
        Out[0] = static_cast<unsigned char>(0xF0 | (Code >> 18));
        Out[1] = static_cast<unsigned char>(0x80 | ((Code >> 12) & 0x3F));
        Out[2] = static_cast<unsigned char>(0x80 | ((Code >> 6) & 0x3F));
        Out[3] = static_cast<unsigned char>(0x80 | (Code & 0x3F));
        return 4;
    }
}

std::size_t
std::mbrtoc16(
    char16_t *Out,
    const char *Text,
    size_t Count,
    mbstate_t *State) noexcept
{
    wchar_t Wide;

    State = RtcppState(State, 0);
    if (!Text)
    {
        RtcppStore(State, 0);
        return 0;
    }

    const std::size_t Used = mbrtowc(&Wide, Text, Count, State);
    if (Used == RtcppError || Used == RtcppIncomplete)
        return Used;
    if (Out)
        *Out = static_cast<char16_t>(Wide);
    return Used;
}

std::size_t
std::c16rtomb(
    char *Out,
    char16_t Unit,
    mbstate_t *State) noexcept
{
    char Buffer[16];
    mbstate_t Narrow{};

    State = RtcppState(State, 1);
    if (!Out)
    {
        Out = Buffer;
        Unit = 0;
    }

    const std::uint32_t Pending = RtcppLoad(State);
    if (Unit >= 0xD800 && Unit <= 0xDBFF)
    {
        RtcppStore(State, Unit);
        return 0;
    }
    if (Unit >= 0xDC00 && Unit <= 0xDFFF)
    {
        if (!Pending)
        {
            errno = EILSEQ;
            return RtcppError;
        }
        RtcppStore(State, 0);
        const wchar_t Pair[3] = { static_cast<wchar_t>(Pending), static_cast<wchar_t>(Unit), 0 };
        const wchar_t *Source = Pair;
        const std::size_t Written = wcsrtombs(Out, &Source, sizeof(Buffer), &Narrow);
        return Written;
    }
    if (Pending)
    {
        RtcppStore(State, 0);
        errno = EILSEQ;
        return RtcppError;
    }
    return wcrtomb(Out, static_cast<wchar_t>(Unit), &Narrow);
}

std::size_t
std::mbrtoc32(
    char32_t *Out,
    const char *Text,
    size_t Count,
    mbstate_t *State) noexcept
{
    char16_t Unit;

    State = RtcppState(State, 2);
    const std::size_t Used = mbrtoc16(&Unit, Text, Count, State);
    if (Used != RtcppError && Used != RtcppIncomplete && Out && Text)
        *Out = Unit;
    return Used;
}

std::size_t
std::c32rtomb(
    char *Out,
    char32_t Code,
    mbstate_t *State) noexcept
{
    char Buffer[16];
    mbstate_t Local{};

    (void)RtcppState(State, 3);
    if (!Out)
        return 1;
    if (Code > 0x10FFFF || (Code >= 0xD800 && Code <= 0xDFFF))
    {
        errno = EILSEQ;
        return RtcppError;
    }
    if (Code < 0x10000)
        return c16rtomb(Out, static_cast<char16_t>(Code), &Local);

    const char32_t Value = Code - 0x10000;
    if (c16rtomb(Buffer, static_cast<char16_t>(0xD800 + (Value >> 10)), &Local) == RtcppError)
        return RtcppError;
    return c16rtomb(Out, static_cast<char16_t>(0xDC00 + (Value & 0x3FF)), &Local);
}

/* Pending UTF-8 units: low three bytes hold them, the top byte how many remain */
std::size_t
std::mbrtoc8(
    char8_t *Out,
    const char *Text,
    size_t Count,
    mbstate_t *State) noexcept
{
    static std::uint32_t Internal;
    mbstate_t *Mine = State ? State : reinterpret_cast<mbstate_t *>(&Internal);
    std::uint32_t Pending = RtcppLoad(Mine);
    unsigned char Bytes[4];
    char32_t Code;
    mbstate_t Local{};

    if (Pending >> 24)
    {
        if (Out)
            *Out = static_cast<char8_t>(Pending & 0xFF);
        const std::uint32_t Remaining = (Pending >> 24) - 1;
        RtcppStore(Mine, Remaining ? (Remaining << 24) | ((Pending & 0xFFFFFF) >> 8) : 0);
        return RtcppStored;
    }
    if (!Text)
        return 0;

    const std::size_t Used = mbrtoc32(&Code, Text, Count, &Local);
    if (Used == RtcppError || Used == RtcppIncomplete)
        return Used;

    const std::size_t Length = RtcppEncodeUtf8(Code, Bytes);
    if (Out)
        *Out = Bytes[0];

    std::uint32_t Rest = 0;
    for (std::size_t Index = Length; Index > 1; --Index)
        Rest = (Rest << 8) | Bytes[Index - 1];
    RtcppStore(Mine, Length > 1 ? (static_cast<std::uint32_t>(Length - 1) << 24) | Rest : 0);
    return Used;
}

/* Collected bits of a UTF-8 sequence: low 21 bits the value so far, top byte the units still expected */
std::size_t
std::c8rtomb(
    char *Out,
    char8_t Unit,
    mbstate_t *State) noexcept
{
    static std::uint32_t Internal;
    mbstate_t *Mine = State ? State : reinterpret_cast<mbstate_t *>(&Internal);
    const std::uint32_t Collected = RtcppLoad(Mine);
    std::uint32_t Expected = Collected >> 24;
    mbstate_t Local{};

    if (Expected == 0)
    {
        if (Unit < 0x80)
            return c32rtomb(Out, Unit, &Local);

        const std::uint32_t Total = Unit >= 0xF0 ? 4 : (Unit >= 0xE0 ? 3 : (Unit >= 0xC0 ? 2 : 0));
        if (Total == 0 || Unit >= 0xF8)
        {
            errno = EILSEQ;
            return RtcppError;
        }
        RtcppStore(Mine, ((Total - 1) << 24) | (Unit & (0x7F >> Total)));
        return 0;
    }

    if ((Unit & 0xC0) != 0x80)
    {
        RtcppStore(Mine, 0);
        errno = EILSEQ;
        return RtcppError;
    }

    const std::uint32_t Value = ((Collected & 0x1FFFFF) << 6) | (Unit & 0x3F);
    if (--Expected)
    {
        RtcppStore(Mine, (Expected << 24) | Value);
        return 0;
    }
    RtcppStore(Mine, 0);
    return c32rtomb(Out, Value, &Local);
}
