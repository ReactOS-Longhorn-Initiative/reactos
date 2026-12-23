/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Locale queries behind the L option of <format> and the chrono formatters
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <string>
#include <ctime>

namespace std
{
    class locale;

    /* What the L option needs from a numpunct facet */
    template <class _Elem>
    struct _Rt_format_numpunct
    {
        string _Grouping;
        _Elem _Thousands_sep = static_cast<_Elem>(',');
        _Elem _Decimal_point = static_cast<_Elem>('.');
        basic_string<_Elem> _Truename;
        basic_string<_Elem> _Falsename;
    };

    /*
     * Defined in src/format_locale.cpp. A null _Locale means the global locale. Without <locale> these
     * report the C locale; the <locale> implementation replaces them with numpunct and time_put lookups.
     */
    void
    _Rt_format_get_numpunct(
        const locale *_Locale,
        _Rt_format_numpunct<char> &_Info);

    void
    _Rt_format_get_numpunct(
        const locale *_Locale,
        _Rt_format_numpunct<wchar_t> &_Info);

    /* Appends the locale's form of %_Modifier_Spec for _Time; false leaves _Out alone and the caller uses the C locale */
    bool
    _Rt_format_get_time(
        const locale *_Locale,
        const tm &_Time,
        char _Spec,
        char _Modifier,
        string &_Out);

    bool
    _Rt_format_get_time(
        const locale *_Locale,
        const tm &_Time,
        char _Spec,
        char _Modifier,
        wstring &_Out);
}
