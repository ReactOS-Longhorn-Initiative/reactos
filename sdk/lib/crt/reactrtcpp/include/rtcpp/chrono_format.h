/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     formatter specializations and stream insertion for the <chrono> types, included by <format>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <chrono>
#include <ctime>

namespace std
{
    /* What a chrono type can supply to the conversion specifiers */
    enum : unsigned
    {
        _Rt_cf_year = 0x01,
        _Rt_cf_month = 0x02,
        _Rt_cf_day = 0x04,
        _Rt_cf_weekday = 0x08,
        _Rt_cf_full_date = 0x10,
        _Rt_cf_time = 0x20,
        _Rt_cf_duration = 0x40,
        _Rt_cf_zone = 0x80,
        _Rt_cf_date = _Rt_cf_year | _Rt_cf_month | _Rt_cf_day | _Rt_cf_weekday | _Rt_cf_full_date,
        _Rt_cf_time_point = _Rt_cf_date | _Rt_cf_time | _Rt_cf_zone
    };

    /* Fields needed by %_Spec, or ~0u when the specifier does not exist */
    _RTCPP_NODISCARD constexpr unsigned
    _Rt_chrono_needs(
        char _Spec) noexcept
    {
        switch (_Spec)
        {
            case 'a':
            case 'A':
            case 'u':
            case 'w':
                return _Rt_cf_weekday;
            case 'b':
            case 'B':
            case 'h':
            case 'm':
                return _Rt_cf_month;
            case 'C':
            case 'y':
            case 'Y':
                return _Rt_cf_year;
            case 'd':
            case 'e':
                return _Rt_cf_day;
            case 'D':
            case 'F':
            case 'x':
                return _Rt_cf_year | _Rt_cf_month | _Rt_cf_day;
            case 'U':
            case 'W':
            case 'V':
            case 'G':
            case 'g':
                return _Rt_cf_full_date;
            case 'H':
            case 'I':
            case 'M':
            case 'S':
            case 'p':
            case 'r':
            case 'R':
            case 'T':
            case 'X':
                return _Rt_cf_time;
            case 'c':
                return _Rt_cf_full_date | _Rt_cf_time;
            case 'Q':
            case 'q':
                return _Rt_cf_duration;
            case 'z':
            case 'Z':
                return _Rt_cf_zone;
            case 'j':
            case 'n':
            case 't':
            case '%':
                return 0;
            default:
                return ~0u;
        }
    }

    /* Parses chrono-format-spec; the chrono-specs part is returned through _Specs_first and _Specs_last */
    template <class _Elem>
    constexpr const _Elem *
    _Rt_parse_chrono_spec(
        basic_format_parse_context<_Elem> &_Parse,
        _Rt_format_spec<_Elem> &_Spec,
        const _Elem *&_Specs_first,
        const _Elem *&_Specs_last,
        unsigned _Fields,
        bool _Allow_precision)
    {
        const _Elem *_It = _Parse.begin();
        const _Elem *const _End = _Parse.end();

        _Specs_first = _It;
        _Specs_last = _It;
        if (_It == _End || *_It == static_cast<_Elem>('}'))
            return _It;

        _It = std::_Rt_parse_fill_align(_It, _End, _Spec);
        _It = std::_Rt_parse_width(_It, _End, _Parse, _Spec);
        _It = std::_Rt_parse_precision(_It, _End, _Parse, _Spec);
        if (!_Allow_precision && (_Spec._Precision >= 0 || _Spec._Precision_arg >= 0))
            _Rt_throw_format_error("precision is only valid for durations with a floating point representation");

        if (_It != _End && *_It == static_cast<_Elem>('L'))
        {
            _Spec._Localized = true;
            ++_It;
        }

        _Specs_first = _It;
        if (_It != _End && *_It != static_cast<_Elem>('}') && *_It != static_cast<_Elem>('%'))
            _Rt_throw_format_error("chrono format specification must start with a conversion specifier");

        while (_It != _End && *_It != static_cast<_Elem>('}'))
        {
            if (*_It == static_cast<_Elem>('{'))
                _Rt_throw_format_error("'{' is not allowed in a chrono format specification");

            if (*_It != static_cast<_Elem>('%'))
            {
                ++_It;
                continue;
            }

            ++_It;
            if (_It == _End)
                _Rt_throw_format_error("missing conversion specifier after '%'");

            char _Modifier = 0;
            if (*_It == static_cast<_Elem>('E') || *_It == static_cast<_Elem>('O'))
            {
                _Modifier = static_cast<char>(*_It++);
                if (_It == _End)
                    _Rt_throw_format_error("missing conversion specifier after modifier");
            }

            if (static_cast<unsigned int>(*_It) >= 0x80)
                _Rt_throw_format_error("invalid conversion specifier");

            const char _Type = static_cast<char>(*_It++);
            const unsigned _Needs = std::_Rt_chrono_needs(_Type);
            if (_Needs == ~0u)
                _Rt_throw_format_error("invalid conversion specifier");

            if (_Modifier == 'E' && !std::_Rt_is_one_of(_Type, "cCxXyYz"))
                _Rt_throw_format_error("invalid use of the E modifier");
            if (_Modifier == 'O' && !std::_Rt_is_one_of(_Type, "deHImMSuUVwWyz"))
                _Rt_throw_format_error("invalid use of the O modifier");

            if (_Type == 'j')
            {
                if (!(_Fields & (_Rt_cf_full_date | _Rt_cf_duration)))
                    _Rt_throw_format_error("%j needs a date or a duration");
            }
            else if ((_Fields & _Needs) != _Needs)
            {
                _Rt_throw_format_error("conversion specifier needs information the type does not have");
            }
        }

        _Specs_last = _It;
        return _It;
    }

    /* Everything a conversion specifier may read, filled in by each formatter */
    template <class _Elem>
    struct _Rt_chrono_data
    {
        int _Year = 0;
        unsigned _Month = 0;
        unsigned _Day = 0;
        unsigned _Weekday = 0;
        bool _Has_weekday = false;
        bool _Has_full_date = false;
        long long _Day_count = 0;
        bool _Negative = false;
        long long _Hours = 0;
        int _Minutes = 0;
        int _Seconds = 0;
        unsigned long long _Subseconds = 0;
        unsigned _Fraction_width = 0;
        bool _Is_duration = false;
        long long _Duration_days = 0;
        const char *_Zone = nullptr;
        basic_string<_Elem> _Count;
        basic_string<_Elem> _Unit;
    };

    template <class _Elem>
    void
    _Rt_chrono_set_date(
        _Rt_chrono_data<_Elem> &_Data,
        const chrono::year_month_day &_Date)
    {
        _Data._Year = static_cast<int>(_Date.year());
        _Data._Month = static_cast<unsigned>(_Date.month());
        _Data._Day = static_cast<unsigned>(_Date.day());
        if (_Date.ok())
        {
            _Data._Has_full_date = true;
            _Data._Day_count = chrono::sys_days(_Date).time_since_epoch().count();
            _Data._Weekday = chrono::weekday(chrono::sys_days(_Date)).c_encoding();
            _Data._Has_weekday = true;
        }
    }

    template <class _Elem, class _Duration>
    void
    _Rt_chrono_set_time(
        _Rt_chrono_data<_Elem> &_Data,
        const chrono::hh_mm_ss<_Duration> &_Time)
    {
        _Data._Negative = _Time.is_negative();
        _Data._Hours = _Time.hours().count();
        _Data._Minutes = static_cast<int>(_Time.minutes().count());
        _Data._Seconds = static_cast<int>(_Time.seconds().count());
        _Data._Subseconds = static_cast<unsigned long long>(_Time.subseconds().count());
        _Data._Fraction_width = chrono::hh_mm_ss<_Duration>::fractional_width;
    }

    /* Splits a system time into its date and time of day */
    template <class _Elem, class _Duration>
    void
    _Rt_chrono_set_sys(
        _Rt_chrono_data<_Elem> &_Data,
        const chrono::sys_time<_Duration> &_Time)
    {
        using _Tod = common_type_t<_Duration, chrono::seconds>;
        const chrono::sys_days _Day = chrono::floor<chrono::days>(_Time);

        std::_Rt_chrono_set_date(_Data, chrono::year_month_day(_Day));
        std::_Rt_chrono_set_time(_Data, chrono::hh_mm_ss<_Tod>(_Tod(_Time - _Day)));
    }

    /* Applies a numpunct facet to ASCII number text */
    template <class _Elem>
    basic_string<_Elem>
    _Rt_localize_number(
        const char *_First,
        const char *_Last,
        const locale *_Locale)
    {
        _Rt_format_numpunct<_Elem> _Punct;
        basic_string<_Elem> _Text;
        _Rt_fmt_string_buffer<_Elem> _Buffer;
        _Rt_fmt_out<_Elem> _Output(&_Buffer);

        std::_Rt_format_get_numpunct(_Locale, _Punct);
        if (_First != _Last && *_First == '-')
            _Output = std::_Rt_fmt_widen<_Elem>(std::move(_Output), _First++, 1);

        size_t _Digits = 0;
        while (_First + _Digits != _Last && _First[_Digits] >= '0' && _First[_Digits] <= '9')
            ++_Digits;

        if (std::_Rt_grouping_active(_Punct._Grouping))
            _Output = std::_Rt_write_grouped(std::move(_Output), _First, _Digits, _Punct._Grouping, _Punct._Thousands_sep);
        else
            _Output = std::_Rt_fmt_widen<_Elem>(std::move(_Output), _First, _Digits);

        for (const char *_It = _First + _Digits; _It != _Last; ++_It)
        {
            if (*_It == '.')
                _Output = std::_Rt_fmt_repeat(std::move(_Output), _Punct._Decimal_point, 1);
            else
                _Output = std::_Rt_fmt_widen<_Elem>(std::move(_Output), _It, 1);
        }
        return _Buffer._Rt_take();
    }

    /* A duration's count as text: fixed with a precision, else shortest, or six significant digits like a stream */
    template <class _Elem, class _Rep>
    basic_string<_Elem>
    _Rt_chrono_count_text(
        _Rep _Count,
        int _Precision,
        bool _Stream_style,
        bool _Localized,
        const locale *_Locale)
    {
        char _Stack[512];
        string _Heap;
        char *_Buffer = _Stack;
        size_t _Capacity = sizeof(_Stack);
        to_chars_result _Result;

        if constexpr (is_floating_point_v<_Rep>)
        {
            if (_Precision > 100)
            {
                _Capacity = static_cast<size_t>(_Precision) + 512;
                _Heap.resize(_Capacity);
                _Buffer = _Heap.data();
            }

            if (_Precision >= 0)
                _Result = std::to_chars(_Buffer, _Buffer + _Capacity, _Count, chars_format::fixed, _Precision);
            else if (_Stream_style)
                _Result = std::to_chars(_Buffer, _Buffer + _Capacity, _Count, chars_format::general, 6);
            else
                _Result = std::to_chars(_Buffer, _Buffer + _Capacity, _Count);
        }
        else if constexpr (is_signed_v<_Rep>)
        {
            _Result = std::to_chars(_Buffer, _Buffer + _Capacity, static_cast<long long>(_Count));
        }
        else
        {
            _Result = std::to_chars(_Buffer, _Buffer + _Capacity, static_cast<unsigned long long>(_Count));
        }

        if (_Localized)
            return std::_Rt_localize_number<_Elem>(_Buffer, _Result.ptr, _Locale);

        basic_string<_Elem> _Text;
        for (const char *_It = _Buffer; _It != _Result.ptr; ++_It)
            _Text.push_back(static_cast<_Elem>(*_It));
        return _Text;
    }

    template <class _Elem>
    basic_string<_Elem>
    _Rt_ascii_text(
        const char *_Text)
    {
        basic_string<_Elem> _Result;

        for (; *_Text; ++_Text)
            _Result.push_back(static_cast<_Elem>(static_cast<unsigned char>(*_Text)));
        return _Result;
    }

    /* The units suffix of [time.duration.io] */
    template <class _Period, class _Elem>
    basic_string<_Elem>
    _Rt_unit_suffix()
    {
        using _Ratio = typename _Period::type;

        if constexpr (is_same_v<_Ratio, atto>)
            return std::_Rt_ascii_text<_Elem>("as");
        else if constexpr (is_same_v<_Ratio, femto>)
            return std::_Rt_ascii_text<_Elem>("fs");
        else if constexpr (is_same_v<_Ratio, pico>)
            return std::_Rt_ascii_text<_Elem>("ps");
        else if constexpr (is_same_v<_Ratio, nano>)
            return std::_Rt_ascii_text<_Elem>("ns");
        else if constexpr (is_same_v<_Ratio, micro>)
        {
            if constexpr (is_same_v<_Elem, wchar_t>)
                return basic_string<_Elem>(L"\x00B5s");
#if defined(_MSVC_EXECUTION_CHARACTER_SET) && _MSVC_EXECUTION_CHARACTER_SET != 65001
            else
                return std::_Rt_ascii_text<_Elem>("us");
#else
            else
                return std::_Rt_ascii_text<_Elem>("\xC2\xB5s");
#endif
        }
        else if constexpr (is_same_v<_Ratio, milli>)
            return std::_Rt_ascii_text<_Elem>("ms");
        else if constexpr (is_same_v<_Ratio, centi>)
            return std::_Rt_ascii_text<_Elem>("cs");
        else if constexpr (is_same_v<_Ratio, deci>)
            return std::_Rt_ascii_text<_Elem>("ds");
        else if constexpr (is_same_v<_Ratio, ratio<1>>)
            return std::_Rt_ascii_text<_Elem>("s");
        else if constexpr (is_same_v<_Ratio, deca>)
            return std::_Rt_ascii_text<_Elem>("das");
        else if constexpr (is_same_v<_Ratio, hecto>)
            return std::_Rt_ascii_text<_Elem>("hs");
        else if constexpr (is_same_v<_Ratio, kilo>)
            return std::_Rt_ascii_text<_Elem>("ks");
        else if constexpr (is_same_v<_Ratio, mega>)
            return std::_Rt_ascii_text<_Elem>("Ms");
        else if constexpr (is_same_v<_Ratio, giga>)
            return std::_Rt_ascii_text<_Elem>("Gs");
        else if constexpr (is_same_v<_Ratio, tera>)
            return std::_Rt_ascii_text<_Elem>("Ts");
        else if constexpr (is_same_v<_Ratio, peta>)
            return std::_Rt_ascii_text<_Elem>("Ps");
        else if constexpr (is_same_v<_Ratio, exa>)
            return std::_Rt_ascii_text<_Elem>("Es");
        else if constexpr (is_same_v<_Ratio, ratio<60>>)
            return std::_Rt_ascii_text<_Elem>("min");
        else if constexpr (is_same_v<_Ratio, ratio<3600>>)
            return std::_Rt_ascii_text<_Elem>("h");
        else if constexpr (is_same_v<_Ratio, ratio<86400>>)
            return std::_Rt_ascii_text<_Elem>("d");
        else
        {
            char _Text[48];
            char *_It = _Text;

            *_It++ = '[';
            _It = std::to_chars(_It, _Text + sizeof(_Text), static_cast<long long>(_Ratio::num)).ptr;
            if constexpr (_Ratio::den != 1)
            {
                *_It++ = '/';
                _It = std::to_chars(_It, _Text + sizeof(_Text), static_cast<long long>(_Ratio::den)).ptr;
            }
            *_It++ = ']';
            *_It++ = 's';
            *_It = '\0';
            return std::_Rt_ascii_text<_Elem>(_Text);
        }
    }

    inline constexpr const char *_Rt_weekday_names[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

    inline constexpr const char *_Rt_month_names[] = {
        "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"
    };

    /* Expands chrono-specs into text */
    template <class _Elem>
    class _Rt_chrono_writer
    {
    public:
        _Rt_chrono_writer(
            basic_string<_Elem> &_Out,
            const _Rt_chrono_data<_Elem> &_Data,
            const locale *_Locale,
            bool _Localized) :
            _Text(_Out), _Fields(_Data), _Loc(_Locale), _Use_locale(_Localized), _Sign_pending(_Data._Negative)
        {
        }

        template <class _Spec_char>
        void
        _Rt_write(
            const _Spec_char *_First,
            const _Spec_char *_Last)
        {
            while (_First != _Last)
            {
                if (*_First != static_cast<_Spec_char>('%'))
                {
                    _Text.push_back(static_cast<_Elem>(*_First++));
                    continue;
                }

                ++_First;
                char _Modifier = 0;
                if (*_First == static_cast<_Spec_char>('E') || *_First == static_cast<_Spec_char>('O'))
                    _Modifier = static_cast<char>(*_First++);
                _Rt_convert(static_cast<char>(*_First++), _Modifier);
            }
        }

        void
        _Rt_write_ascii(
            const char *_Spec)
        {
            const char *_Last = _Spec;
            while (*_Last)
                ++_Last;
            _Rt_write(_Spec, _Last);
        }

        void
        _Rt_put_ascii(
            const char *_Source)
        {
            for (; *_Source; ++_Source)
                _Text.push_back(static_cast<_Elem>(static_cast<unsigned char>(*_Source)));
        }

        void
        _Rt_put_count(
            const basic_string<_Elem> &_Source)
        {
            _Text.append(_Source);
        }

        /* Writes the pending '-' of a negative duration before the first conversion */
        void
        _Rt_sign()
        {
            if (_Sign_pending)
            {
                _Text.push_back(static_cast<_Elem>('-'));
                _Sign_pending = false;
            }
        }

    private:
        void
        _Rt_put_number(
            long long _Value,
            int _Min_digits,
            char _Pad = '0')
        {
            char _Digits[24];
            unsigned long long _Magnitude = static_cast<unsigned long long>(_Value);

            if (_Value < 0)
            {
                _Text.push_back(static_cast<_Elem>('-'));
                _Magnitude = 0 - _Magnitude;
            }

            const to_chars_result _Result = std::to_chars(_Digits, _Digits + sizeof(_Digits), _Magnitude);
            for (int _Count = static_cast<int>(_Result.ptr - _Digits); _Count < _Min_digits; ++_Count)
                _Text.push_back(static_cast<_Elem>(_Pad));
            for (const char *_It = _Digits; _It != _Result.ptr; ++_It)
                _Text.push_back(static_cast<_Elem>(*_It));
        }

        static long long
        _Rt_floor_div(
            long long _Value,
            long long _Divisor) noexcept
        {
            return (_Value >= 0 ? _Value : _Value - (_Divisor - 1)) / _Divisor;
        }

        void
        _Rt_need_weekday() const
        {
            if (!_Fields._Has_weekday || _Fields._Weekday > 6)
                _Rt_throw_format_error("the value does not hold a valid weekday");
        }

        void
        _Rt_need_month() const
        {
            if (_Fields._Month < 1 || _Fields._Month > 12)
                _Rt_throw_format_error("the value does not hold a valid month");
        }

        void
        _Rt_need_date() const
        {
            if (!_Fields._Has_full_date)
                _Rt_throw_format_error("the value does not hold a valid date");
        }

        /* Zero based day of the year */
        long long
        _Rt_year_day() const
        {
            return _Fields._Day_count - chrono::_Rt_days_from_civil(_Fields._Year, 1, 1);
        }

        /* ISO 8601 week based year and week, from the Thursday of the date's week */
        void
        _Rt_iso_week(
            int &_Iso_year,
            int &_Week) const
        {
            const long long _Iso_weekday = _Fields._Weekday == 0 ? 7 : _Fields._Weekday;
            const long long _Thursday = _Fields._Day_count - (_Iso_weekday - 1) + 3;
            const chrono::_Rt_civil_date _Civil = chrono::_Rt_civil_from_days(static_cast<int>(_Thursday));

            _Iso_year = _Civil._Year;
            _Week = static_cast<int>((_Thursday - chrono::_Rt_days_from_civil(_Civil._Year, 1, 1)) / 7 + 1);
        }

        /* Asks the locale for the L forms; false means the C locale text should be written */
        bool
        _Rt_try_locale(
            char _Spec,
            char _Modifier)
        {
            if (!_Use_locale)
                return false;

            tm _Time = {};
            _Time.tm_year = _Fields._Year - 1900;
            _Time.tm_mon = static_cast<int>(_Fields._Month) - 1;
            _Time.tm_mday = static_cast<int>(_Fields._Day);
            _Time.tm_wday = static_cast<int>(_Fields._Weekday);
            _Time.tm_hour = static_cast<int>(_Fields._Hours % 24);
            _Time.tm_min = _Fields._Minutes;
            _Time.tm_sec = _Fields._Seconds;
            if (_Fields._Has_full_date)
                _Time.tm_yday = static_cast<int>(_Rt_year_day());

            return std::_Rt_format_get_time(_Loc, _Time, _Spec, _Modifier, _Text);
        }

        void
        _Rt_put_seconds(
            bool _With_fraction)
        {
            _Rt_put_number(_Fields._Seconds, 2);
            if (!_With_fraction || _Fields._Fraction_width == 0)
                return;

            _Elem _Point = static_cast<_Elem>('.');
            if (_Use_locale)
            {
                _Rt_format_numpunct<_Elem> _Punct;
                std::_Rt_format_get_numpunct(_Loc, _Punct);
                _Point = _Punct._Decimal_point;
            }

            _Text.push_back(_Point);
            char _Digits[24];
            const to_chars_result _Result = std::to_chars(_Digits, _Digits + sizeof(_Digits), _Fields._Subseconds);
            for (int _Count = static_cast<int>(_Result.ptr - _Digits); _Count < static_cast<int>(_Fields._Fraction_width); ++_Count)
                _Text.push_back(static_cast<_Elem>('0'));
            for (const char *_It = _Digits; _It != _Result.ptr; ++_It)
                _Text.push_back(static_cast<_Elem>(*_It));
        }

        void
        _Rt_convert(
            char _Spec,
            char _Modifier)
        {
            _Rt_sign();

            switch (_Spec)
            {
                case 'n':
                    _Text.push_back(static_cast<_Elem>('\n'));
                    return;
                case 't':
                    _Text.push_back(static_cast<_Elem>('\t'));
                    return;
                case '%':
                    _Text.push_back(static_cast<_Elem>('%'));
                    return;
                case 'a':
                case 'A':
                    _Rt_need_weekday();
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    if (_Spec == 'A')
                    {
                        _Rt_put_ascii(_Rt_weekday_names[_Fields._Weekday]);
                    }
                    else
                    {
                        char _Short[4] = { _Rt_weekday_names[_Fields._Weekday][0], _Rt_weekday_names[_Fields._Weekday][1],
                                           _Rt_weekday_names[_Fields._Weekday][2], '\0' };
                        _Rt_put_ascii(_Short);
                    }
                    return;
                case 'b':
                case 'h':
                case 'B':
                    _Rt_need_month();
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    if (_Spec == 'B')
                    {
                        _Rt_put_ascii(_Rt_month_names[_Fields._Month - 1]);
                    }
                    else
                    {
                        char _Short[4] = { _Rt_month_names[_Fields._Month - 1][0], _Rt_month_names[_Fields._Month - 1][1],
                                           _Rt_month_names[_Fields._Month - 1][2], '\0' };
                        _Rt_put_ascii(_Short);
                    }
                    return;
                case 'c':
                    _Rt_need_date();
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_write_ascii("%a %b %e ");
                    _Rt_write_ascii("%H:%M:");
                    _Rt_put_seconds(false);
                    _Rt_write_ascii(" %Y");
                    return;
                case 'C':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Rt_floor_div(_Fields._Year, 100), 2);
                    return;
                case 'd':
                case 'e':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Fields._Day, 2, _Spec == 'd' ? '0' : ' ');
                    return;
                case 'D':
                    _Rt_write_ascii("%m/%d/%y");
                    return;
                case 'F':
                    _Rt_write_ascii("%Y-%m-%d");
                    return;
                case 'g':
                case 'G':
                {
                    _Rt_need_date();
                    int _Iso_year;
                    int _Week;
                    _Rt_iso_week(_Iso_year, _Week);
                    if (_Spec == 'G')
                        _Rt_put_number(_Iso_year, 4);
                    else
                        _Rt_put_number(_Iso_year - _Rt_floor_div(_Iso_year, 100) * 100, 2);
                    return;
                }
                case 'H':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Fields._Hours, 2);
                    return;
                case 'I':
                {
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    const long long _Hour = _Fields._Hours % 24;
                    _Rt_put_number(_Hour % 12 == 0 ? 12 : _Hour % 12, 2);
                    return;
                }
                case 'j':
                    if (_Fields._Is_duration)
                    {
                        _Rt_put_number(_Fields._Duration_days, 1);
                        return;
                    }
                    _Rt_need_date();
                    _Rt_put_number(_Rt_year_day() + 1, 3);
                    return;
                case 'm':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Fields._Month, 2);
                    return;
                case 'M':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Fields._Minutes, 2);
                    return;
                case 'p':
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_ascii(_Fields._Hours % 24 < 12 ? "AM" : "PM");
                    return;
                case 'q':
                    _Text.append(_Fields._Unit);
                    return;
                case 'Q':
                    _Text.append(_Fields._Count);
                    return;
                case 'r':
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_write_ascii("%I:%M:");
                    _Rt_put_seconds(false);
                    _Rt_write_ascii(" %p");
                    return;
                case 'R':
                    _Rt_write_ascii("%H:%M");
                    return;
                case 'S':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_seconds(true);
                    return;
                case 'T':
                    _Rt_write_ascii("%H:%M:");
                    _Rt_put_seconds(true);
                    return;
                case 'u':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_need_weekday();
                    _Rt_put_number(_Fields._Weekday == 0 ? 7 : _Fields._Weekday, 1);
                    return;
                case 'w':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_need_weekday();
                    _Rt_put_number(_Fields._Weekday, 1);
                    return;
                case 'U':
                    _Rt_need_date();
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number((_Rt_year_day() + 7 - _Fields._Weekday) / 7, 2);
                    return;
                case 'W':
                    _Rt_need_date();
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number((_Rt_year_day() + 7 - (_Fields._Weekday + 6) % 7) / 7, 2);
                    return;
                case 'V':
                {
                    _Rt_need_date();
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    int _Iso_year;
                    int _Week;
                    _Rt_iso_week(_Iso_year, _Week);
                    _Rt_put_number(_Week, 2);
                    return;
                }
                case 'x':
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_write_ascii("%m/%d/%y");
                    return;
                case 'X':
                    if (_Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_write_ascii("%H:%M:");
                    _Rt_put_seconds(false);
                    return;
                case 'y':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Fields._Year - _Rt_floor_div(_Fields._Year, 100) * 100, 2);
                    return;
                case 'Y':
                    if (_Modifier && _Rt_try_locale(_Spec, _Modifier))
                        return;
                    _Rt_put_number(_Fields._Year, 4);
                    return;
                case 'z':
                    if (!_Fields._Zone)
                        _Rt_throw_format_error("the value has no time zone offset");
                    _Rt_put_ascii(_Modifier ? "+00:00" : "+0000");
                    return;
                case 'Z':
                    if (!_Fields._Zone)
                        _Rt_throw_format_error("the value has no time zone abbreviation");
                    _Rt_put_ascii(_Fields._Zone);
                    return;
                default:
                    _Rt_throw_format_error("invalid conversion specifier");
            }
        }

        basic_string<_Elem> &_Text;
        const _Rt_chrono_data<_Elem> &_Fields;
        const locale *_Loc;
        bool _Use_locale;
        bool _Sign_pending;
    };

    /* Shared parse and output of every chrono formatter */
    template <class _Elem, unsigned _Fields, bool _Float_duration = false>
    struct _Rt_chrono_formatter
    {
        constexpr typename basic_format_parse_context<_Elem>::iterator
        parse(
            basic_format_parse_context<_Elem> &_Parse)
        {
            return std::_Rt_parse_chrono_spec(_Parse, _Rt_spec, _Rt_specs_first, _Rt_specs_last, _Fields, _Float_duration);
        }

        /* _Default writes the type's own form when the chrono-specs are empty */
        template <class _FormatContext, class _Default>
        typename _FormatContext::iterator
        _Rt_format(
            const _Rt_chrono_data<_Elem> &_Data,
            _FormatContext &_Ctx,
            _Default &&_Write_default) const
        {
            _Rt_format_spec<_Elem> _Spec = _Rt_spec;
            basic_string<_Elem> _Text;

            std::_Rt_resolve_dynamic(_Spec, _Ctx);
            _Rt_chrono_writer<_Elem> _Writer(_Text, _Data, _Ctx._Rt_locale, _Spec._Localized);
            if (_Rt_specs_first == _Rt_specs_last)
                _Write_default(_Writer);
            else
                _Writer._Rt_write(_Rt_specs_first, _Rt_specs_last);

            _Spec._Precision = -1;
            return std::_Rt_write_text(_Ctx.out(), _Text.data(), _Text.size(), _Spec);
        }

        _Rt_format_spec<_Elem> _Rt_spec;
        const _Elem *_Rt_specs_first = nullptr;
        const _Elem *_Rt_specs_last = nullptr;
    };

    /* Durations */

    template <class _Rep, class _Period, _Rt_format_char _Elem>
    struct formatter<chrono::duration<_Rep, _Period>, _Elem>
        : _Rt_chrono_formatter<_Elem, _Rt_cf_time | _Rt_cf_duration, chrono::treat_as_floating_point_v<_Rep>>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::duration<_Rep, _Period> &_Value,
            _FormatContext &_Ctx) const
        {
            using _Value_type = chrono::duration<_Rep, _Period>;
            _Rt_chrono_data<_Elem> _Data;
            _Rt_format_spec<_Elem> _Spec = this->_Rt_spec;
            const bool _Default_form = this->_Rt_specs_first == this->_Rt_specs_last;

            _Value_type _Magnitude = _Value;
            if constexpr (is_signed_v<_Rep> || is_floating_point_v<_Rep>)
            {
                if (_Value < _Value_type::zero())
                    _Magnitude = -_Value;
            }

            /* Explicit specifiers get the magnitude; the sign goes before the first conversion */
            std::_Rt_resolve_dynamic(_Spec, _Ctx);
            std::_Rt_chrono_set_time(_Data, chrono::hh_mm_ss<_Value_type>(_Value));
            _Data._Is_duration = true;
            _Data._Duration_days = chrono::duration_cast<chrono::days>(_Magnitude).count();
            _Data._Count = std::_Rt_chrono_count_text<_Elem>(_Default_form ? _Value.count() : _Magnitude.count(), _Spec._Precision,
                                                             _Default_form, _Spec._Localized, _Ctx._Rt_locale);
            _Data._Unit = std::_Rt_unit_suffix<_Period, _Elem>();

            /* The default form carries its own sign in the count */
            if (_Default_form)
                _Data._Negative = false;

            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                _Writer._Rt_put_count(_Data._Count);
                _Writer._Rt_put_count(_Data._Unit);
            });
        }
    };

    /* Time points; the default form is "%F %T", or "%F" for whole days */

    template <class _Duration>
    inline constexpr bool _Rt_whole_days =
        !chrono::treat_as_floating_point_v<typename _Duration::rep> && ratio_greater_equal_v<typename _Duration::period, ratio<86400>>;

    template <class _Elem, class _Duration>
    void
    _Rt_chrono_default_time_point(
        _Rt_chrono_writer<_Elem> &_Writer)
    {
        if constexpr (_Rt_whole_days<_Duration>)
            _Writer._Rt_write_ascii("%F");
        else
            _Writer._Rt_write_ascii("%F %T");
    }

    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::sys_time<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_time_point>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::sys_time<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_sys(_Data, _Value);
            _Data._Zone = "UTC";
            return this->_Rt_format(_Data, _Ctx, &std::_Rt_chrono_default_time_point<_Elem, _Duration>);
        }
    };

    /* A time inside a leap second shows 60 in the seconds field */
    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::utc_time<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_time_point>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::utc_time<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            using _Common = common_type_t<_Duration, chrono::seconds>;
            _Rt_chrono_data<_Elem> _Data;
            const chrono::leap_second_info _Info = chrono::get_leap_second_info(_Value);

            std::_Rt_chrono_set_sys(_Data, chrono::sys_time<_Common>(_Common(_Value.time_since_epoch()) - _Info.elapsed));
            if (_Info.is_leap_second)
                _Data._Seconds += 1;
            _Data._Zone = "UTC";
            return this->_Rt_format(_Data, _Ctx, &std::_Rt_chrono_default_time_point<_Elem, _Duration>);
        }
    };

    /* TAI shows the TAI clock's own reading: its epoch 1958-01-01 lies 4383 days before 1970-01-01 */
    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::tai_time<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_time_point>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::tai_time<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            using _Common = common_type_t<_Duration, chrono::days>;
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_sys(_Data, chrono::sys_time<_Common>(_Common(_Value.time_since_epoch()) - chrono::days(4383)));
            _Data._Zone = "TAI";
            return this->_Rt_format(_Data, _Ctx, &std::_Rt_chrono_default_time_point<_Elem, _Duration>);
        }
    };

    /* GPS shows the GPS clock's own reading: its epoch 1980-01-06 lies 3657 days after 1970-01-01 */
    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::gps_time<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_time_point>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::gps_time<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            using _Common = common_type_t<_Duration, chrono::days>;
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_sys(_Data, chrono::sys_time<_Common>(_Common(_Value.time_since_epoch()) + chrono::days(3657)));
            _Data._Zone = "GPS";
            return this->_Rt_format(_Data, _Ctx, &std::_Rt_chrono_default_time_point<_Elem, _Duration>);
        }
    };

    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::file_time<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_time_point>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::file_time<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_sys(_Data, chrono::file_clock::to_sys(_Value));
            _Data._Zone = "UTC";
            return this->_Rt_format(_Data, _Ctx, &std::_Rt_chrono_default_time_point<_Elem, _Duration>);
        }
    };

    /* Local time has no offset or zone, so %z and %Z are rejected */
    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::local_time<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_date | _Rt_cf_time>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::local_time<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_sys(_Data, chrono::sys_time<_Duration>(_Value.time_since_epoch()));
            return this->_Rt_format(_Data, _Ctx, &std::_Rt_chrono_default_time_point<_Elem, _Duration>);
        }
    };

    /* Calendar types */

    template <_Rt_format_char _Elem>
    struct formatter<chrono::day, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_day>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::day &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Day = static_cast<unsigned>(_Value);
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                _Writer._Rt_write_ascii("%d");
                if (!_Value.ok())
                    _Writer._Rt_put_ascii(" is not a valid day");
            });
        }
    };

    template <class _Elem>
    void
    _Rt_chrono_default_month(
        _Rt_chrono_writer<_Elem> &_Writer,
        const chrono::month &_Value)
    {
        if (_Value.ok())
        {
            _Writer._Rt_write_ascii("%b");
        }
        else
        {
            _Writer._Rt_write_ascii("%m");
            _Writer._Rt_put_ascii(" is not a valid month");
        }
    }

    template <_Rt_format_char _Elem>
    struct formatter<chrono::month, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_month>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::month &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Month = static_cast<unsigned>(_Value);
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_month(_Writer, _Value);
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::year, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_year>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::year &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Year = static_cast<int>(_Value);
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                _Writer._Rt_write_ascii("%Y");
                if (!_Value.ok())
                    _Writer._Rt_put_ascii(" is not a valid year");
            });
        }
    };

    template <class _Elem>
    void
    _Rt_chrono_default_weekday(
        _Rt_chrono_writer<_Elem> &_Writer,
        const chrono::weekday &_Value)
    {
        if (_Value.ok())
        {
            _Writer._Rt_write_ascii("%a");
        }
        else
        {
            char _Digits[8];
            *std::to_chars(_Digits, _Digits + 7, _Value.c_encoding()).ptr = '\0';
            _Writer._Rt_put_ascii(_Digits);
            _Writer._Rt_put_ascii(" is not a valid weekday");
        }
    }

    template <class _Elem>
    void
    _Rt_chrono_default_weekday_indexed(
        _Rt_chrono_writer<_Elem> &_Writer,
        const chrono::weekday_indexed &_Value)
    {
        char _Digits[8];

        std::_Rt_chrono_default_weekday(_Writer, _Value.weekday());
        *std::to_chars(_Digits, _Digits + 7, _Value.index()).ptr = '\0';
        _Writer._Rt_put_ascii("[");
        _Writer._Rt_put_ascii(_Digits);
        _Writer._Rt_put_ascii(_Value.index() >= 1 && _Value.index() <= 5 ? "]" : " is not a valid index]");
    }

    template <class _Elem>
    void
    _Rt_chrono_set_weekday(
        _Rt_chrono_data<_Elem> &_Data,
        const chrono::weekday &_Value)
    {
        _Data._Weekday = _Value.c_encoding();
        _Data._Has_weekday = true;
    }

    template <_Rt_format_char _Elem>
    struct formatter<chrono::weekday, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_weekday>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::weekday &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_weekday(_Data, _Value);
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_weekday(_Writer, _Value);
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::weekday_indexed, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_weekday>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::weekday_indexed &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_weekday(_Data, _Value.weekday());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_weekday_indexed(_Writer, _Value);
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::weekday_last, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_weekday>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::weekday_last &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_weekday(_Data, _Value.weekday());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_weekday(_Writer, _Value.weekday());
                _Writer._Rt_put_ascii("[last]");
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::month_day, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_month | _Rt_cf_day>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::month_day &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Month = static_cast<unsigned>(_Value.month());
            _Data._Day = static_cast<unsigned>(_Value.day());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_write_ascii("/%d");
                if (!_Value.day().ok())
                    _Writer._Rt_put_ascii(" is not a valid day");
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::month_day_last, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_month>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::month_day_last &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Month = static_cast<unsigned>(_Value.month());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_put_ascii("/last");
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::month_weekday, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_month | _Rt_cf_weekday>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::month_weekday &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Month = static_cast<unsigned>(_Value.month());
            std::_Rt_chrono_set_weekday(_Data, _Value.weekday_indexed().weekday());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_weekday_indexed(_Writer, _Value.weekday_indexed());
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::month_weekday_last, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_month | _Rt_cf_weekday>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::month_weekday_last &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Month = static_cast<unsigned>(_Value.month());
            std::_Rt_chrono_set_weekday(_Data, _Value.weekday_last().weekday());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_weekday(_Writer, _Value.weekday_last().weekday());
                _Writer._Rt_put_ascii("[last]");
            });
        }
    };

    template <class _Elem>
    void
    _Rt_chrono_default_year(
        _Rt_chrono_writer<_Elem> &_Writer,
        const chrono::year &_Value)
    {
        _Writer._Rt_write_ascii("%Y");
        if (!_Value.ok())
            _Writer._Rt_put_ascii(" is not a valid year");
    }

    template <_Rt_format_char _Elem>
    struct formatter<chrono::year_month, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_year | _Rt_cf_month>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::year_month &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            _Data._Year = static_cast<int>(_Value.year());
            _Data._Month = static_cast<unsigned>(_Value.month());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_year(_Writer, _Value.year());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_month(_Writer, _Value.month());
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::year_month_day, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_date>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::year_month_day &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_date(_Data, _Value);
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                _Writer._Rt_write_ascii("%F");
                if (!_Value.ok())
                    _Writer._Rt_put_ascii(" is not a valid date");
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::year_month_day_last, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_date>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::year_month_day_last &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_date(_Data, chrono::year_month_day(_Value));
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_year(_Writer, _Value.year());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_put_ascii("/last");
            });
        }
    };

    template <class _Elem>
    void
    _Rt_chrono_set_weekday_date(
        _Rt_chrono_data<_Elem> &_Data,
        bool _Ok,
        const chrono::year &_Year,
        const chrono::month &_Month,
        const chrono::weekday &_Weekday,
        chrono::sys_days _Days)
    {
        if (_Ok)
            std::_Rt_chrono_set_date(_Data, chrono::year_month_day(_Days));
        else
        {
            _Data._Year = static_cast<int>(_Year);
            _Data._Month = static_cast<unsigned>(_Month);
        }
        std::_Rt_chrono_set_weekday(_Data, _Weekday);
    }

    template <_Rt_format_char _Elem>
    struct formatter<chrono::year_month_weekday, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_date>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::year_month_weekday &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_weekday_date(_Data, _Value.ok(), _Value.year(), _Value.month(), _Value.weekday(),
                                             _Value.ok() ? chrono::sys_days(_Value) : chrono::sys_days());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_year(_Writer, _Value.year());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_weekday_indexed(_Writer, _Value.weekday_indexed());
            });
        }
    };

    template <_Rt_format_char _Elem>
    struct formatter<chrono::year_month_weekday_last, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_date>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::year_month_weekday_last &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_weekday_date(_Data, _Value.ok(), _Value.year(), _Value.month(), _Value.weekday(),
                                             _Value.ok() ? chrono::sys_days(_Value) : chrono::sys_days());
            return this->_Rt_format(_Data, _Ctx, [&](_Rt_chrono_writer<_Elem> &_Writer) {
                std::_Rt_chrono_default_year(_Writer, _Value.year());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_month(_Writer, _Value.month());
                _Writer._Rt_put_ascii("/");
                std::_Rt_chrono_default_weekday(_Writer, _Value.weekday());
                _Writer._Rt_put_ascii("[last]");
            });
        }
    };

    template <class _Duration, _Rt_format_char _Elem>
    struct formatter<chrono::hh_mm_ss<_Duration>, _Elem> : _Rt_chrono_formatter<_Elem, _Rt_cf_time>
    {
        template <class _FormatContext>
        typename _FormatContext::iterator
        format(
            const chrono::hh_mm_ss<_Duration> &_Value,
            _FormatContext &_Ctx) const
        {
            _Rt_chrono_data<_Elem> _Data;

            std::_Rt_chrono_set_time(_Data, _Value);
            return this->_Rt_format(_Data, _Ctx, [](_Rt_chrono_writer<_Elem> &_Writer) {
                _Writer._Rt_write_ascii("%T");
            });
        }
    };

    /* Stream insertion, written through format with the stream's locale */

    template <class _Elem, class _Traits, class _Ty>
    basic_ostream<_Elem, _Traits> &
    _Rt_chrono_insert(
        basic_ostream<_Elem, _Traits> &_Stream,
        const _Ty &_Value)
    {
        basic_string<_Elem> _Text;

        if constexpr (is_same_v<_Elem, char>)
            _Text = std::format(_Stream.getloc(), "{:L}", _Value);
        else
            _Text = std::format(_Stream.getloc(), L"{:L}", _Value);
        return _Stream << basic_string_view<_Elem, _Traits>(_Text.data(), _Text.size());
    }

    namespace chrono
    {
        /* As if streamed through an ostringstream sharing the stream's locale and precision */
        template <class _Elem, class _Traits, class _Rep, class _Period>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const duration<_Rep, _Period> &_Value)
        {
            basic_string<_Elem> _Text;

            if constexpr (treat_as_floating_point_v<_Rep>)
            {
                const int _Precision = static_cast<int>(_Stream.precision());
                if constexpr (is_same_v<_Elem, char>)
                    _Text = std::format(_Stream.getloc(), "{:.{}Lg}", _Value.count(), _Precision);
                else
                    _Text = std::format(_Stream.getloc(), L"{:.{}Lg}", _Value.count(), _Precision);
            }
            else
            {
                if constexpr (is_same_v<_Elem, char>)
                    _Text = std::format(_Stream.getloc(), "{:L}", _Value.count());
                else
                    _Text = std::format(_Stream.getloc(), L"{:L}", _Value.count());
            }

            _Text += std::_Rt_unit_suffix<_Period, _Elem>();
            return _Stream << basic_string_view<_Elem, _Traits>(_Text.data(), _Text.size());
        }

        template <class _Elem, class _Traits, class _Duration>
            requires(!treat_as_floating_point_v<typename _Duration::rep> && _Duration{ 1 } < days{ 1 })
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const sys_time<_Duration> &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const sys_days &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits, class _Duration>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const utc_time<_Duration> &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits, class _Duration>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const tai_time<_Duration> &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits, class _Duration>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const gps_time<_Duration> &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits, class _Duration>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const file_time<_Duration> &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits, class _Duration>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const local_time<_Duration> &_Value)
        {
            return _Stream << sys_time<_Duration>(_Value.time_since_epoch());
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const day &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const month &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const year &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const weekday &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const weekday_indexed &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const weekday_last &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const month_day &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const month_day_last &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const month_weekday &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const month_weekday_last &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const year_month &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const year_month_day &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const year_month_day_last &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const year_month_weekday &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const year_month_weekday_last &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }

        template <class _Elem, class _Traits, class _Duration>
        basic_ostream<_Elem, _Traits> &
        operator<<(
            basic_ostream<_Elem, _Traits> &_Stream,
            const hh_mm_ss<_Duration> &_Value)
        {
            return std::_Rt_chrono_insert(_Stream, _Value);
        }
    }
}
