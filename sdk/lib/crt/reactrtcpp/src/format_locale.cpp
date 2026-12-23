/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Locale queries for the L option of <format> and the chrono formatters
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <rtcpp/format_locale.h>
#include <iterator>
#include <locale>
#include <sstream>

namespace
{
    template <class Elem>
    void
    RtcppGetNumpunct(
        const std::locale *Locale,
        std::_Rt_format_numpunct<Elem> &Info)
    {
        const std::locale Chosen = Locale ? *Locale : std::locale();
        const std::numpunct<Elem> &Punct = std::use_facet<std::numpunct<Elem>>(Chosen);

        Info._Grouping = Punct.grouping();
        Info._Thousands_sep = Punct.thousands_sep();
        Info._Decimal_point = Punct.decimal_point();
        Info._Truename = Punct.truename();
        Info._Falsename = Punct.falsename();
    }

    /* The classic locale keeps the C forms the chrono writer already produces */
    template <class Elem>
    bool
    RtcppGetTime(
        const std::locale *Locale,
        const tm &Time,
        char Spec,
        char Modifier,
        std::basic_string<Elem> &Out)
    {
        const std::locale Chosen = Locale ? *Locale : std::locale();

        if (Chosen == std::locale::classic())
            return false;

        std::basic_ostringstream<Elem> Stream;
        Stream.imbue(Chosen);
        std::use_facet<std::time_put<Elem>>(Chosen).put(std::ostreambuf_iterator<Elem>(Stream), Stream, Stream.fill(), &Time, Spec, Modifier);
        Out += Stream.str();
        return true;
    }
}

void
std::_Rt_format_get_numpunct(
    const locale *Locale,
    _Rt_format_numpunct<char> &Info)
{
    RtcppGetNumpunct(Locale, Info);
}

void
std::_Rt_format_get_numpunct(
    const locale *Locale,
    _Rt_format_numpunct<wchar_t> &Info)
{
    RtcppGetNumpunct(Locale, Info);
}

bool
std::_Rt_format_get_time(
    const locale *Locale,
    const tm &Time,
    char Spec,
    char Modifier,
    string &Out)
{
    return RtcppGetTime(Locale, Time, Spec, Modifier, Out);
}

bool
std::_Rt_format_get_time(
    const locale *Locale,
    const tm &Time,
    char Spec,
    char Modifier,
    wstring &Out)
{
    return RtcppGetTime(Locale, Time, Spec, Modifier, Out);
}
