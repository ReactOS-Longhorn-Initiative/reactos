/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     String numeric conversions: stoi and friends, to_string and to_wstring
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <string>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <rtcpp/throw.h>

namespace
{
    /* Runs a strto* style parser and turns its failures into the exceptions stoi and friends throw */
    template <class Result, class Elem, class Parse>
    Result
    RtcppParse(
        const std::basic_string<Elem> &Text,
        std::size_t *Index,
        const char *Name,
        Parse Parser)
    {
        const Elem *Start = Text.c_str();
        Elem *End = nullptr;
        const int SavedErrno = errno;

        errno = 0;
        const auto Value = Parser(Start, &End);
        const int Error = errno;
        errno = Error ? Error : SavedErrno;

        if (End == Start)
            std::_Rt_throw_invalid_argument(Name);
        if (Error == ERANGE)
            std::_Rt_throw_out_of_range(Name);
        if (Index)
            *Index = static_cast<std::size_t>(End - Start);
        return static_cast<Result>(Value);
    }

    /* Narrowing from long to int must also report out of range */
    template <class Elem>
    int
    RtcppParseInt(
        const std::basic_string<Elem> &Text,
        std::size_t *Index,
        int Base,
        long (*Parser)(const Elem *, Elem **, int))
    {
        const long Value = RtcppParse<long>(Text, Index, "stoi", [Base, Parser](const Elem *Start, Elem **End) {
            return Parser(Start, End, Base);
        });

        if (Value < INT_MIN || Value > INT_MAX)
            std::_Rt_throw_out_of_range("stoi");
        return static_cast<int>(Value);
    }

    template <class Value>
    std::string
    RtcppFormat(
        const char *Format,
        Value Number)
    {
        char Buffer[512];
        int Length = _snprintf(Buffer, sizeof(Buffer), Format, Number);

        if (Length < 0)
            Length = 0;
        if (Length >= static_cast<int>(sizeof(Buffer)))
            Length = sizeof(Buffer) - 1;
        return std::string(Buffer, static_cast<std::size_t>(Length));
    }

    std::wstring
    RtcppWiden(
        const std::string &Text)
    {
        return std::wstring(Text.begin(), Text.end());
    }
}

int std::stoi(const string &Text, size_t *Index, int Base) { return RtcppParseInt<char>(Text, Index, Base, strtol); }
int std::stoi(const wstring &Text, size_t *Index, int Base) { return RtcppParseInt<wchar_t>(Text, Index, Base, wcstol); }

long
std::stol(
    const string &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<long>(Text, Index, "stol", [Base](const char *Start, char **End) { return strtol(Start, End, Base); });
}

long
std::stol(
    const wstring &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<long>(Text, Index, "stol", [Base](const wchar_t *Start, wchar_t **End) { return wcstol(Start, End, Base); });
}

unsigned long
std::stoul(
    const string &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<unsigned long>(Text, Index, "stoul", [Base](const char *Start, char **End) { return strtoul(Start, End, Base); });
}

unsigned long
std::stoul(
    const wstring &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<unsigned long>(Text, Index, "stoul",
                                     [Base](const wchar_t *Start, wchar_t **End) { return wcstoul(Start, End, Base); });
}

long long
std::stoll(
    const string &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<long long>(Text, Index, "stoll", [Base](const char *Start, char **End) { return _strtoi64(Start, End, Base); });
}

long long
std::stoll(
    const wstring &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<long long>(Text, Index, "stoll",
                                 [Base](const wchar_t *Start, wchar_t **End) { return _wcstoi64(Start, End, Base); });
}

unsigned long long
std::stoull(
    const string &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<unsigned long long>(Text, Index, "stoull",
                                          [Base](const char *Start, char **End) { return _strtoui64(Start, End, Base); });
}

unsigned long long
std::stoull(
    const wstring &Text,
    size_t *Index,
    int Base)
{
    return RtcppParse<unsigned long long>(Text, Index, "stoull",
                                          [Base](const wchar_t *Start, wchar_t **End) { return _wcstoui64(Start, End, Base); });
}

/* msvcrt has no strtof; parse as double and range check the narrowing */
float
std::stof(
    const string &Text,
    size_t *Index)
{
    const double Value = RtcppParse<double>(Text, Index, "stof", [](const char *Start, char **End) { return strtod(Start, End); });
    if (Value == Value && (Value > 3.402823466e+38 || Value < -3.402823466e+38))
        _Rt_throw_out_of_range("stof");
    return static_cast<float>(Value);
}

float
std::stof(
    const wstring &Text,
    size_t *Index)
{
    const double Value = RtcppParse<double>(Text, Index, "stof", [](const wchar_t *Start, wchar_t **End) { return wcstod(Start, End); });
    if (Value == Value && (Value > 3.402823466e+38 || Value < -3.402823466e+38))
        _Rt_throw_out_of_range("stof");
    return static_cast<float>(Value);
}

double
std::stod(
    const string &Text,
    size_t *Index)
{
    return RtcppParse<double>(Text, Index, "stod", [](const char *Start, char **End) { return strtod(Start, End); });
}

double
std::stod(
    const wstring &Text,
    size_t *Index)
{
    return RtcppParse<double>(Text, Index, "stod", [](const wchar_t *Start, wchar_t **End) { return wcstod(Start, End); });
}

long double std::stold(const string &Text, size_t *Index) { return stod(Text, Index); }
long double std::stold(const wstring &Text, size_t *Index) { return stod(Text, Index); }

std::string std::to_string(int Value) { return RtcppFormat("%d", Value); }
std::string std::to_string(unsigned int Value) { return RtcppFormat("%u", Value); }
std::string std::to_string(long Value) { return RtcppFormat("%ld", Value); }
std::string std::to_string(unsigned long Value) { return RtcppFormat("%lu", Value); }
std::string std::to_string(long long Value) { return RtcppFormat("%I64d", Value); }
std::string std::to_string(unsigned long long Value) { return RtcppFormat("%I64u", Value); }
std::string std::to_string(float Value) { return RtcppFormat("%f", static_cast<double>(Value)); }
std::string std::to_string(double Value) { return RtcppFormat("%f", Value); }
std::string std::to_string(long double Value) { return RtcppFormat("%f", static_cast<double>(Value)); }

std::wstring std::to_wstring(int Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(unsigned int Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(long Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(unsigned long Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(long long Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(unsigned long long Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(float Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(double Value) { return RtcppWiden(to_string(Value)); }
std::wstring std::to_wstring(long double Value) { return RtcppWiden(to_string(Value)); }
