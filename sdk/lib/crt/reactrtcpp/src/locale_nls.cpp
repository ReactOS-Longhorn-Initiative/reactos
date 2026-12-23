/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Windows NLS data behind the named locales, code page conversion and time zones
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <locale>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <intrin.h>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>
#include <winnls.h>

namespace
{
    typedef LCID (WINAPI *PRTCPP_LOCALE_NAME_TO_LCID)(LPCWSTR, DWORD);

    /* Serializes EnumSystemLocalesW, whose callback has no context */
    long RtcppEnumLock;
    const wchar_t *RtcppEnumWanted;
    LCID RtcppEnumFound;

    /* The ISO name of an LCID, such as "en-US" */
    std::wstring
    RtcppLcidTag(
        LCID Lcid)
    {
        wchar_t Language[16];
        wchar_t Country[16];
        std::wstring Tag;

        if (!GetLocaleInfoW(Lcid, LOCALE_SISO639LANGNAME, Language, 16))
            return Tag;
        Tag = Language;
        if (GetLocaleInfoW(Lcid, LOCALE_SISO3166CTRYNAME, Country, 16) && Country[0])
        {
            Tag += L'-';
            Tag += Country;
        }
        return Tag;
    }

    BOOL
    CALLBACK
    RtcppEnumLocale(
        LPWSTR Text)
    {
        const LCID Lcid = static_cast<LCID>(wcstoul(Text, nullptr, 16));

        if (_wcsicmp(RtcppLcidTag(Lcid).c_str(), RtcppEnumWanted) == 0)
        {
            RtcppEnumFound = Lcid;
            return FALSE;
        }
        return TRUE;
    }

    /* Tag to LCID; LocaleNameToLCID when the system has it, a scan of the installed locales otherwise */
    LCID
    RtcppTagToLcid(
        const std::wstring &Tag)
    {
        static PRTCPP_LOCALE_NAME_TO_LCID NameToLcid;
        static bool Looked;

        if (!Looked)
        {
            HMODULE Kernel = GetModuleHandleW(L"kernel32.dll");
            NameToLcid = Kernel ? reinterpret_cast<PRTCPP_LOCALE_NAME_TO_LCID>(GetProcAddress(Kernel, "LocaleNameToLCID")) : nullptr;
            Looked = true;
        }

        if (NameToLcid)
        {
            const LCID Lcid = NameToLcid(Tag.c_str(), 0);
            if (Lcid)
                return Lcid;
        }

        while (_InterlockedCompareExchange(&RtcppEnumLock, 1, 0) != 0)
            SwitchToThread();
        RtcppEnumWanted = Tag.c_str();
        RtcppEnumFound = 0;
        EnumSystemLocalesW(RtcppEnumLocale, LCID_SUPPORTED);
        const LCID Found = RtcppEnumFound;
        _InterlockedExchange(&RtcppEnumLock, 0);
        return Found;
    }

    bool
    RtcppIsUtf8Name(
        const char *Text)
    {
        return _stricmp(Text, "UTF-8") == 0 || _stricmp(Text, "UTF8") == 0 || _stricmp(Text, "65001") == 0;
    }

    UINT
    RtcppAnsiCodePage(
        LCID Lcid)
    {
        wchar_t Text[8];

        if (GetLocaleInfoW(Lcid, LOCALE_IDEFAULTANSICODEPAGE, Text, 8))
        {
            const UINT CodePage = static_cast<UINT>(wcstoul(Text, nullptr, 10));
            if (CodePage)
                return CodePage;
        }
        return GetACP();
    }

    int
    RtcppMaxCharSize(
        UINT CodePage)
    {
        CPINFO Info;

        if (CodePage == CP_UTF8)
            return 4;
        if (!GetCPInfo(CodePage, &Info))
            return 1;
        return static_cast<int>(Info.MaxCharSize);
    }

    const LCTYPE RtcppItemTypes[] = {
        LOCALE_SDECIMAL, LOCALE_STHOUSAND, LOCALE_SGROUPING, LOCALE_SCURRENCY, LOCALE_SINTLSYMBOL,
        LOCALE_SMONDECIMALSEP, LOCALE_SMONTHOUSANDSEP, LOCALE_SMONGROUPING, LOCALE_SPOSITIVESIGN,
        LOCALE_SNEGATIVESIGN, LOCALE_ICURRDIGITS, LOCALE_IINTLCURRDIGITS, LOCALE_ICURRENCY, LOCALE_INEGCURR,
        LOCALE_S1159, LOCALE_S2359, LOCALE_SSHORTDATE, LOCALE_STIMEFORMAT,
        /* Sunday first; NLS numbers the days from Monday */
        LOCALE_SDAYNAME7, LOCALE_SDAYNAME1, LOCALE_SDAYNAME2, LOCALE_SDAYNAME3, LOCALE_SDAYNAME4, LOCALE_SDAYNAME5, LOCALE_SDAYNAME6,
        LOCALE_SABBREVDAYNAME7, LOCALE_SABBREVDAYNAME1, LOCALE_SABBREVDAYNAME2, LOCALE_SABBREVDAYNAME3,
        LOCALE_SABBREVDAYNAME4, LOCALE_SABBREVDAYNAME5, LOCALE_SABBREVDAYNAME6,
        LOCALE_SMONTHNAME1, LOCALE_SMONTHNAME2, LOCALE_SMONTHNAME3, LOCALE_SMONTHNAME4, LOCALE_SMONTHNAME5, LOCALE_SMONTHNAME6,
        LOCALE_SMONTHNAME7, LOCALE_SMONTHNAME8, LOCALE_SMONTHNAME9, LOCALE_SMONTHNAME10, LOCALE_SMONTHNAME11, LOCALE_SMONTHNAME12,
        LOCALE_SABBREVMONTHNAME1, LOCALE_SABBREVMONTHNAME2, LOCALE_SABBREVMONTHNAME3, LOCALE_SABBREVMONTHNAME4,
        LOCALE_SABBREVMONTHNAME5, LOCALE_SABBREVMONTHNAME6, LOCALE_SABBREVMONTHNAME7, LOCALE_SABBREVMONTHNAME8,
        LOCALE_SABBREVMONTHNAME9, LOCALE_SABBREVMONTHNAME10, LOCALE_SABBREVMONTHNAME11, LOCALE_SABBREVMONTHNAME12,
    };

    static_assert(sizeof(RtcppItemTypes) / sizeof(RtcppItemTypes[0]) == static_cast<size_t>(std::_Rt_locale_item::end),
                  "one LCTYPE per locale item");
}

/*
 * Accepted names: "C", "POSIX", "C.UTF-8", "" (the user default), ".<code page>" or ".UTF-8" (user
 * default language), and "<language>[-_]<country>[.<code page>|.UTF-8]".
 */
bool
std::_Rt_locale_lookup(
    const char *Name,
    _Rt_locale_desc &Desc,
    string *Canonical)
{
    const char *Dot = strchr(Name, '.');
    const string Language = Dot ? string(Name, static_cast<size_t>(Dot - Name)) : string(Name);
    const char *CodePageText = Dot ? Dot + 1 : nullptr;

    if (Language == "C" || Language == "POSIX")
    {
        Desc._Lcid = 0;
        if (!CodePageText)
        {
            Desc._Code_page = 0;
        }
        else if (RtcppIsUtf8Name(CodePageText))
        {
            Desc._Code_page = _Rt_cp_utf8;
        }
        else
        {
            return false;
        }
        if (Canonical)
            *Canonical = Desc._Code_page ? "C.UTF-8" : "C";
        return true;
    }

    LCID Lcid;
    if (Language.empty())
    {
        Lcid = GetUserDefaultLCID();
    }
    else
    {
        wstring Tag;
        for (char Char : Language)
        {
            if (static_cast<unsigned char>(Char) >= 128)
                return false;
            Tag.push_back(Char == '_' ? L'-' : static_cast<wchar_t>(Char));
        }
        Lcid = RtcppTagToLcid(Tag);
        if (!Lcid || !IsValidLocale(Lcid, LCID_SUPPORTED))
            return false;
    }

    UINT CodePage;
    if (!CodePageText)
    {
        CodePage = RtcppAnsiCodePage(Lcid);
    }
    else if (RtcppIsUtf8Name(CodePageText))
    {
        CodePage = CP_UTF8;
    }
    else
    {
        char *End;
        CodePage = static_cast<UINT>(strtoul(CodePageText, &End, 10));
        if (*End || !CodePage || !IsValidCodePage(CodePage))
            return false;
    }

    Desc._Lcid = Lcid;
    Desc._Code_page = CodePage;

    if (Canonical)
    {
        const wstring Tag = RtcppLcidTag(Lcid);
        Canonical->clear();
        for (wchar_t Char : Tag)
            Canonical->push_back(static_cast<char>(Char));
        Canonical->push_back('.');
        if (CodePage == CP_UTF8)
        {
            Canonical->append("UTF-8");
        }
        else
        {
            char Number[16];
            const to_chars_result Result = to_chars(Number, Number + sizeof(Number), CodePage);
            Canonical->append(Number, Result.ptr);
        }
    }
    return true;
}

std::_Rt_locale_desc
std::_Rt_locale_lookup_or_throw(
    const char *Name)
{
    _Rt_locale_desc Desc;

    if (!Name || !_Rt_locale_lookup(Name, Desc, nullptr))
        _Rt_throw_runtime_error("locale name not valid");
    return Desc;
}

std::wstring
std::_Rt_locale_text(
    const _Rt_locale_desc &Desc,
    _Rt_locale_item Item)
{
    wchar_t Buffer[128];
    const int Length = GetLocaleInfoW(Desc._Lcid, RtcppItemTypes[static_cast<int>(Item)], Buffer, 128);

    if (Length <= 1)
        return wstring();
    return wstring(Buffer, static_cast<size_t>(Length - 1));
}

unsigned short
std::_Rt_wide_ctype_mask(
    wchar_t Char) noexcept
{
    WORD Type = 0;
    unsigned short Mask = 0;

    if (!GetStringTypeW(CT_CTYPE1, &Char, 1, &Type))
        return 0;

    if (Type & C1_UPPER)
        Mask |= ctype_base::upper;
    if (Type & C1_LOWER)
        Mask |= ctype_base::lower;
    if (Type & C1_DIGIT)
        Mask |= ctype_base::digit;
    if (Type & C1_SPACE)
        Mask |= ctype_base::space;
    if (Type & C1_PUNCT)
        Mask |= ctype_base::punct;
    if (Type & C1_CNTRL)
        Mask |= ctype_base::cntrl;
    if (Type & C1_BLANK)
        Mask |= ctype_base::blank;
    if (Type & C1_XDIGIT)
        Mask |= ctype_base::xdigit;
    if (Type & C1_ALPHA)
        Mask |= ctype_base::alpha;
    if ((Type & (C1_ALPHA | C1_DIGIT | C1_PUNCT)) || ((Type & C1_BLANK) && !(Type & C1_CNTRL)))
        Mask |= ctype_base::print;
    return Mask;
}

wchar_t
std::_Rt_wide_case(
    const _Rt_locale_desc &Desc,
    wchar_t Char,
    bool Upper) noexcept
{
    wchar_t Result = Char;

    if (LCMapStringW(Desc._Lcid, Upper ? LCMAP_UPPERCASE : LCMAP_LOWERCASE, &Char, 1, &Result, 1) != 1)
        return Char;
    return Result;
}

void
std::_Rt_locale_char_table(
    const _Rt_locale_desc &Desc,
    unsigned short *Table,
    char *Upper,
    char *Lower)
{
    for (unsigned int Byte = 0; Byte < 256; Byte++)
    {
        const char Char = static_cast<char>(Byte);

        Table[Byte] = _Rt_classic_ctype._Table[Byte];
        Upper[Byte] = Byte >= 'a' && Byte <= 'z' ? static_cast<char>(Byte - 'a' + 'A') : Char;
        Lower[Byte] = Byte >= 'A' && Byte <= 'Z' ? static_cast<char>(Byte - 'A' + 'a') : Char;

        if (Byte < 128 || Desc._Code_page == 0 || Desc._Code_page == CP_UTF8)
            continue;
        if (IsDBCSLeadByteEx(Desc._Code_page, static_cast<BYTE>(Byte)))
            continue;

        wchar_t Wide;
        if (MultiByteToWideChar(Desc._Code_page, MB_ERR_INVALID_CHARS, &Char, 1, &Wide, 1) != 1)
            continue;
        Table[Byte] = _Rt_wide_ctype_mask(Wide);

        /* Case pairs only count when they come back to one byte */
        for (int Pass = 0; Pass < 2; Pass++)
        {
            const wchar_t Mapped = _Rt_wide_case(Desc, Wide, Pass == 0);
            char Narrow;
            BOOL Lossy = FALSE;

            if (Mapped != Wide &&
                WideCharToMultiByte(Desc._Code_page, WC_NO_BEST_FIT_CHARS, &Mapped, 1, &Narrow, 1, nullptr, &Lossy) == 1 && !Lossy)
            {
                (Pass == 0 ? Upper : Lower)[Byte] = Narrow;
            }
        }
    }
}

int
std::_Rt_cp_decode(
    unsigned int CodePage,
    const char *First,
    size_t Avail,
    wchar_t *Out,
    int *OutCount) noexcept
{
    if (Avail == 0)
        return 0;

    if (CodePage == CP_UTF8)
    {
        char32_t Code;
        const int Used = _Rt_utf8_decode_one(First, First + Avail, Code);
        if (Used <= 0)
            return Used;
        if (Code >= 0x10000)
        {
            Code -= 0x10000;
            Out[0] = static_cast<wchar_t>(0xD800 + (Code >> 10));
            Out[1] = static_cast<wchar_t>(0xDC00 + (Code & 0x3FF));
            *OutCount = 2;
        }
        else
        {
            Out[0] = static_cast<wchar_t>(Code);
            *OutCount = 1;
        }
        return Used;
    }

    const int MaxSize = RtcppMaxCharSize(CodePage);
    if (MaxSize == 2)
    {
        const int Need = IsDBCSLeadByteEx(CodePage, static_cast<BYTE>(*First)) ? 2 : 1;
        if (static_cast<size_t>(Need) > Avail)
            return 0;

        const int Count = MultiByteToWideChar(CodePage, MB_ERR_INVALID_CHARS, First, Need, Out, 2);
        if (Count <= 0)
            return -1;
        *OutCount = Count;
        return Need;
    }

    /* Single byte or longer sequences: the shortest prefix that converts is the character */
    for (int Length = 1; Length <= MaxSize && static_cast<size_t>(Length) <= Avail; Length++)
    {
        int Count = MultiByteToWideChar(CodePage, MB_ERR_INVALID_CHARS, First, Length, Out, 2);
        if (Count <= 0 && GetLastError() == ERROR_INVALID_FLAGS)
            Count = MultiByteToWideChar(CodePage, 0, First, Length, Out, 2);
        if (Count > 0)
        {
            *OutCount = Count;
            return Length;
        }
    }
    return Avail < static_cast<size_t>(MaxSize) ? 0 : -1;
}

int
std::_Rt_cp_encode(
    unsigned int CodePage,
    const wchar_t *Units,
    int Count,
    char *Out) noexcept
{
    if (CodePage == CP_UTF8)
    {
        char32_t Code = Units[0];
        if (Count == 2)
            Code = 0x10000 + ((Code - 0xD800) << 10) + (Units[1] - 0xDC00);
        else if (Code >= 0xD800 && Code <= 0xDFFF)
            return -1;
        return _Rt_utf8_encode_one(Code, Out);
    }

    BOOL Lossy = FALSE;
    int Length = WideCharToMultiByte(CodePage, WC_NO_BEST_FIT_CHARS, Units, Count, Out, 8, nullptr, &Lossy);
    if (Length <= 0 && GetLastError() == ERROR_INVALID_FLAGS)
    {
        Lossy = FALSE;
        Length = WideCharToMultiByte(CodePage, 0, Units, Count, Out, 8, nullptr, nullptr);
    }
    if (Length <= 0 || Lossy)
        return -1;
    return Length;
}

int
std::_Rt_cp_max_length(
    unsigned int CodePage) noexcept
{
    return RtcppMaxCharSize(CodePage);
}

int
std::_Rt_locale_compare(
    const _Rt_locale_desc &Desc,
    const wchar_t *Left,
    size_t LeftCount,
    const wchar_t *Right,
    size_t RightCount) noexcept
{
    const int Result = CompareStringW(Desc._Lcid, 0, Left, static_cast<int>(LeftCount), Right, static_cast<int>(RightCount));

    if (Result == CSTR_LESS_THAN)
        return -1;
    if (Result == CSTR_GREATER_THAN)
        return 1;
    if (Result == CSTR_EQUAL)
        return 0;

    /* The call failed; fall back to code unit order */
    const int Plain = wmemcmp(Left, Right, LeftCount < RightCount ? LeftCount : RightCount);
    if (Plain)
        return Plain < 0 ? -1 : 1;
    return LeftCount < RightCount ? -1 : (LeftCount > RightCount ? 1 : 0);
}

std::string
std::_Rt_locale_sort_key(
    const _Rt_locale_desc &Desc,
    const wchar_t *Text,
    size_t Count)
{
    string Key;

    if (Count == 0)
        return Key;

    const int Size = LCMapStringW(Desc._Lcid, LCMAP_SORTKEY, Text, static_cast<int>(Count), nullptr, 0);
    if (Size <= 0)
        return Key;

    Key.resize(static_cast<size_t>(Size));
    LCMapStringW(Desc._Lcid, LCMAP_SORTKEY, Text, static_cast<int>(Count), reinterpret_cast<LPWSTR>(Key.data()), Size);

    /* The key ends with a zero byte that would only get in the way of comparisons */
    while (!Key.empty() && Key.back() == 0)
        Key.pop_back();
    return Key;
}

std::string
std::_Rt_locale_narrow(
    const _Rt_locale_desc &Desc,
    const wstring &Text)
{
    string Result;

    if (Text.empty())
        return Result;

    if (Desc._Code_page == 0)
    {
        for (wchar_t Char : Text)
            Result.push_back(Char < 256 ? static_cast<char>(Char) : '?');
        return Result;
    }

    const int Size = WideCharToMultiByte(Desc._Code_page, 0, Text.data(), static_cast<int>(Text.size()), nullptr, 0, nullptr, nullptr);
    if (Size <= 0)
        return Result;
    Result.resize(static_cast<size_t>(Size));
    WideCharToMultiByte(Desc._Code_page, 0, Text.data(), static_cast<int>(Text.size()), Result.data(), Size, nullptr, nullptr);
    return Result;
}

std::wstring
std::_Rt_locale_widen(
    const _Rt_locale_desc &Desc,
    const char *Text,
    size_t Count)
{
    wstring Result;

    if (Count == 0)
        return Result;

    if (Desc._Code_page == 0)
    {
        for (size_t Index = 0; Index < Count; Index++)
            Result.push_back(static_cast<wchar_t>(static_cast<unsigned char>(Text[Index])));
        return Result;
    }

    const int Size = MultiByteToWideChar(Desc._Code_page, 0, Text, static_cast<int>(Count), nullptr, 0);
    if (Size <= 0)
        return Result;
    Result.resize(static_cast<size_t>(Size));
    MultiByteToWideChar(Desc._Code_page, 0, Text, static_cast<int>(Count), Result.data(), Size);
    return Result;
}

long
std::_Rt_time_zone_bias(
    bool Daylight) noexcept
{
    TIME_ZONE_INFORMATION Zone;

    if (GetTimeZoneInformation(&Zone) == TIME_ZONE_ID_INVALID)
        return 0;
    return Zone.Bias + (Daylight ? Zone.DaylightBias : Zone.StandardBias);
}

std::wstring
std::_Rt_time_zone_name(
    bool Daylight)
{
    TIME_ZONE_INFORMATION Zone;

    if (GetTimeZoneInformation(&Zone) == TIME_ZONE_ID_INVALID)
        return wstring();
    return wstring(Daylight ? Zone.DaylightName : Zone.StandardName);
}

/* NLS pictures: d dd ddd dddd, M MM MMM MMMM, y yy yyyy, h hh H HH, m mm, s ss, t tt, and 'quoted' text */
std::wstring
std::_Rt_nls_picture_pattern(
    const wstring &Picture)
{
    wstring Pattern;
    size_t Index = 0;

    while (Index < Picture.size())
    {
        const wchar_t Char = Picture[Index];
        size_t Run = 1;

        if (Char == L'\'')
        {
            for (Index++; Index < Picture.size() && Picture[Index] != L'\''; Index++)
            {
                if (Picture[Index] == L'%')
                    Pattern += L'%';
                Pattern += Picture[Index];
            }
            Index++;
            continue;
        }

        while (Index + Run < Picture.size() && Picture[Index + Run] == Char)
            Run++;

        switch (Char)
        {
        case L'd':
            Pattern += Run <= 2 ? L"%d" : (Run == 3 ? L"%a" : L"%A");
            break;
        case L'M':
            Pattern += Run <= 2 ? L"%m" : (Run == 3 ? L"%b" : L"%B");
            break;
        case L'y':
            Pattern += Run <= 2 ? L"%y" : L"%Y";
            break;
        case L'h':
            Pattern += L"%I";
            break;
        case L'H':
            Pattern += L"%H";
            break;
        case L'm':
            Pattern += L"%M";
            break;
        case L's':
            Pattern += L"%S";
            break;
        case L't':
            Pattern += L"%p";
            break;
        case L'g':
            break;
        case L'%':
            Pattern.append(Run * 2, L'%');
            break;
        default:
            Pattern.append(Run, Char);
            break;
        }
        Index += Run;
    }
    return Pattern;
}
