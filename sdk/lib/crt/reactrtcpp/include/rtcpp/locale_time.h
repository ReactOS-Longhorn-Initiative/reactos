/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     time_get and time_put
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/locale_core.h>
#include <ctime>
#include <ios>
#include <iterator>
#include <string>

namespace std
{
    /* Time zone of the machine, from src/locale_nls.cpp */
    long
    _Rt_time_zone_bias(
        bool _Daylight) noexcept;

    wstring
    _Rt_time_zone_name(
        bool _Daylight);

    /* Turns an NLS date or time picture such as "M/d/yyyy" into a strftime pattern */
    wstring
    _Rt_nls_picture_pattern(
        const wstring &_Picture);

    class time_base
    {
    public:
        enum dateorder
        {
            no_order,
            dmy,
            mdy,
            ymd,
            ydm
        };
    };

    /* Names and patterns a time facet works from; the C locale fills them in the constructor */
    template <class _Elem>
    struct _Rt_time_names
    {
        basic_string<_Elem> _Days[7];
        basic_string<_Elem> _Days_abbr[7];
        basic_string<_Elem> _Months[12];
        basic_string<_Elem> _Months_abbr[12];
        basic_string<_Elem> _Am;
        basic_string<_Elem> _Pm;
        basic_string<_Elem> _Date;
        basic_string<_Elem> _Time;
        basic_string<_Elem> _Date_time;
        basic_string<_Elem> _Time_12;
        time_base::dateorder _Order = time_base::mdy;

        static basic_string<_Elem>
        _Rt_literal(
            const char *_Text)
        {
            basic_string<_Elem> _Result;

            for (; *_Text; ++_Text)
                _Result.push_back(static_cast<_Elem>(*_Text));
            return _Result;
        }

        _Rt_time_names()
        {
            static const char *const _Day_names[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
            static const char *const _Month_names[12] = { "January", "February", "March", "April", "May", "June", "July",
                                                          "August", "September", "October", "November", "December" };

            for (int _Index = 0; _Index < 7; ++_Index)
            {
                _Days[_Index] = _Rt_literal(_Day_names[_Index]);
                _Days_abbr[_Index] = _Days[_Index].substr(0, 3);
            }
            for (int _Index = 0; _Index < 12; ++_Index)
            {
                _Months[_Index] = _Rt_literal(_Month_names[_Index]);
                _Months_abbr[_Index] = _Months[_Index].substr(0, 3);
            }
            _Am = _Rt_literal("AM");
            _Pm = _Rt_literal("PM");
            _Date = _Rt_literal("%m/%d/%y");
            _Time = _Rt_literal("%H:%M:%S");
            _Date_time = _Rt_literal("%a %b %e %H:%M:%S %Y");
            _Time_12 = _Rt_literal("%I:%M:%S %p");
        }

        /* Loads the names of a named locale; the C locale keeps the defaults */
        void
        _Rt_load(
            const char *_Name)
        {
            const _Rt_locale_desc _Desc = _Rt_locale_lookup_or_throw(_Name);

            if (!_Desc._Lcid)
                return;

            for (int _Index = 0; _Index < 7; ++_Index)
            {
                _Days[_Index] = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, static_cast<_Rt_locale_item>(static_cast<int>(_Rt_locale_item::day_name) + _Index)));
                _Days_abbr[_Index] = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, static_cast<_Rt_locale_item>(static_cast<int>(_Rt_locale_item::day_abbrev) + _Index)));
            }
            for (int _Index = 0; _Index < 12; ++_Index)
            {
                _Months[_Index] = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, static_cast<_Rt_locale_item>(static_cast<int>(_Rt_locale_item::month_name) + _Index)));
                _Months_abbr[_Index] = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, static_cast<_Rt_locale_item>(static_cast<int>(_Rt_locale_item::month_abbrev) + _Index)));
            }

            const wstring _Am_text = _Rt_locale_text(_Desc, _Rt_locale_item::am);
            const wstring _Pm_text = _Rt_locale_text(_Desc, _Rt_locale_item::pm);
            if (!_Am_text.empty())
                _Am = _Rt_locale_string<_Elem>(_Desc, _Am_text);
            if (!_Pm_text.empty())
                _Pm = _Rt_locale_string<_Elem>(_Desc, _Pm_text);

            const wstring _Date_picture = _Rt_locale_text(_Desc, _Rt_locale_item::short_date);
            const wstring _Time_picture = _Rt_locale_text(_Desc, _Rt_locale_item::time_format);
            _Date = _Rt_locale_string<_Elem>(_Desc, _Rt_nls_picture_pattern(_Date_picture));
            _Time = _Rt_locale_string<_Elem>(_Desc, _Rt_nls_picture_pattern(_Time_picture));
            _Date_time = _Date + static_cast<_Elem>(' ') + _Time;

            /* The order of the first d, M and y letters in the short date picture */
            int _Day_at = -1;
            int _Month_at = -1;
            int _Year_at = -1;
            for (size_t _Index = 0; _Index < _Date_picture.size(); ++_Index)
            {
                const wchar_t _Char = _Date_picture[_Index];
                if (_Char == L'd' && _Day_at < 0)
                    _Day_at = static_cast<int>(_Index);
                else if (_Char == L'M' && _Month_at < 0)
                    _Month_at = static_cast<int>(_Index);
                else if (_Char == L'y' && _Year_at < 0)
                    _Year_at = static_cast<int>(_Index);
            }
            if (_Day_at < 0 || _Month_at < 0 || _Year_at < 0)
                _Order = time_base::no_order;
            else if (_Day_at < _Month_at && _Month_at < _Year_at)
                _Order = time_base::dmy;
            else if (_Month_at < _Day_at && _Day_at < _Year_at)
                _Order = time_base::mdy;
            else if (_Year_at < _Month_at && _Month_at < _Day_at)
                _Order = time_base::ymd;
            else if (_Year_at < _Day_at && _Day_at < _Month_at)
                _Order = time_base::ydm;
            else
                _Order = time_base::no_order;
        }
    };

    template <class _Elem, class _InIt = istreambuf_iterator<_Elem>>
    class time_get : public locale::facet, public time_base
    {
    public:
        using char_type = _Elem;
        using iter_type = _InIt;

        explicit time_get(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        _RTCPP_NODISCARD dateorder date_order() const { return do_date_order(); }

        iter_type
        get_time(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get_time(_First, _Last, _Stream, _Err, _Time);
        }

        iter_type
        get_date(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get_date(_First, _Last, _Stream, _Err, _Time);
        }

        iter_type
        get_weekday(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get_weekday(_First, _Last, _Stream, _Err, _Time);
        }

        iter_type
        get_monthname(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get_monthname(_First, _Last, _Stream, _Err, _Time);
        }

        iter_type
        get_year(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get_year(_First, _Last, _Stream, _Err, _Time);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time,
            char _Format,
            char _Modifier = 0) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Time, _Format, _Modifier);
        }

        /* Follows the pattern; whitespace matches any run of whitespace and literals compare case blind */
        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time,
            const char_type *_Fmt,
            const char_type *_Fmt_end) const
        {
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());

            _Err = ios_base::goodbit;
            while (_Fmt != _Fmt_end && _Err == ios_base::goodbit)
            {
                if (_First == _Last)
                {
                    _Err = ios_base::eofbit | ios_base::failbit;
                    break;
                }

                if (_Ctype.narrow(*_Fmt, 0) == '%' && _Fmt + 1 != _Fmt_end)
                {
                    char _Spec = _Ctype.narrow(_Fmt[1], 0);
                    char _Modifier = 0;
                    _Fmt += 2;
                    if ((_Spec == 'E' || _Spec == 'O') && _Fmt != _Fmt_end)
                    {
                        _Modifier = _Spec;
                        _Spec = _Ctype.narrow(*_Fmt++, 0);
                    }
                    _First = do_get(_First, _Last, _Stream, _Err, _Time, _Spec, _Modifier);
                }
                else if (_Ctype.is(ctype_base::space, *_Fmt))
                {
                    while (_Fmt != _Fmt_end && _Ctype.is(ctype_base::space, *_Fmt))
                        ++_Fmt;
                    while (_First != _Last && _Ctype.is(ctype_base::space, *_First))
                        ++_First;
                }
                else if (_Ctype.toupper(*_First) == _Ctype.toupper(*_Fmt))
                {
                    ++_First;
                    ++_Fmt;
                }
                else
                {
                    _Err = ios_base::failbit;
                }
            }
            if (_First == _Last)
                _Err |= ios_base::eofbit;
            return _First;
        }

        static locale::id id;

    protected:
        ~time_get() override = default;

        virtual dateorder do_date_order() const { return _Names._Order; }

        virtual iter_type
        do_get_time(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            static constexpr _Elem _Pattern[] = { '%', 'H', ':', '%', 'M', ':', '%', 'S' };
            return _Rt_get_checked(_First, _Last, _Stream, _Err, _Time, _Pattern, _Pattern + 8);
        }

        virtual iter_type
        do_get_date(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            static constexpr _Elem _Dmy[] = { '%', 'd', '/', '%', 'm', '/', '%', 'y' };
            static constexpr _Elem _Mdy[] = { '%', 'm', '/', '%', 'd', '/', '%', 'y' };
            static constexpr _Elem _Ymd[] = { '%', 'y', '/', '%', 'm', '/', '%', 'd' };
            static constexpr _Elem _Ydm[] = { '%', 'y', '/', '%', 'd', '/', '%', 'm' };
            const _Elem *_Pattern;

            switch (do_date_order())
            {
            case dmy:
                _Pattern = _Dmy;
                break;
            case ymd:
                _Pattern = _Ymd;
                break;
            case ydm:
                _Pattern = _Ydm;
                break;
            default:
                _Pattern = _Mdy;
                break;
            }

            /* The year may come in four digits as well as two */
            return _Rt_get_checked(_First, _Last, _Stream, _Err, _Time, _Pattern, _Pattern + 8);
        }

        virtual iter_type
        do_get_weekday(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Time, 'a', 0);
        }

        virtual iter_type
        do_get_monthname(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Time, 'b', 0);
        }

        virtual iter_type
        do_get_year(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time) const
        {
            int _Value = 0;
            int _Digits = 0;

            _First = _Rt_read_number(_First, _Last, _Stream, _Value, 4, _Digits, true);
            if (_Digits == 0)
                _Err |= ios_base::failbit;
            else if (_Digits <= 2)
                _Time->tm_year = _Value < 69 ? _Value + 100 : _Value;
            else
                _Time->tm_year = _Value - 1900;
            if (_First == _Last)
                _Err |= ios_base::eofbit;
            return _First;
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time,
            char _Format,
            char _Modifier) const
        {
            (void)_Modifier;
            return _Rt_get_one(_First, _Last, _Stream, _Err, _Time, _Format);
        }

        _Rt_time_names<_Elem> _Names;

    private:
        iter_type
        _Rt_get_checked(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time,
            const _Elem *_Fmt,
            const _Elem *_Fmt_end) const
        {
            ios_base::iostate _Local = ios_base::goodbit;

            _First = get(_First, _Last, _Stream, _Local, _Time, _Fmt, _Fmt_end);
            _Err |= _Local;
            return _First;
        }

        /* Reads up to _Max digits; a sign is allowed only where _Signed says so */
        static iter_type
        _Rt_read_number(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            int &_Value,
            int _Max,
            int &_Digits,
            bool _Signed)
        {
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());
            bool _Negative = false;

            _Value = 0;
            _Digits = 0;
            while (_First != _Last && _Ctype.is(ctype_base::space, *_First))
                ++_First;
            if (_Signed && _First != _Last && (_Ctype.narrow(*_First, 0) == '-' || _Ctype.narrow(*_First, 0) == '+'))
            {
                _Negative = _Ctype.narrow(*_First, 0) == '-';
                ++_First;
            }
            while (_First != _Last && _Digits < _Max)
            {
                const char _Char = _Ctype.narrow(*_First, 0);
                if (_Char < '0' || _Char > '9')
                    break;
                _Value = _Value * 10 + (_Char - '0');
                ++_Digits;
                ++_First;
            }
            if (_Negative)
                _Value = -_Value;
            return _First;
        }

        /* Reads one of the names case blind; the longest full match at the stopping point wins */
        static iter_type
        _Rt_read_name(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            const basic_string<_Elem> *_Names,
            int _Count,
            int &_Found)
        {
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());
            bool _Live[48];
            size_t _Read = 0;

            for (int _Index = 0; _Index < _Count; ++_Index)
                _Live[_Index] = !_Names[_Index].empty();

            _Found = -1;
            for (;;)
            {
                bool _Longer = false;
                for (int _Index = 0; _Index < _Count; ++_Index)
                {
                    if (_Live[_Index] && _Names[_Index].size() > _Read)
                        _Longer = true;
                }
                if (!_Longer || _First == _Last)
                    break;

                const _Elem _Char = _Ctype.toupper(*_First);
                bool _Next[48];
                bool _Any = false;
                for (int _Index = 0; _Index < _Count; ++_Index)
                {
                    _Next[_Index] = _Live[_Index] && _Names[_Index].size() > _Read && _Ctype.toupper(_Names[_Index][_Read]) == _Char;
                    _Any = _Any || _Next[_Index];
                }
                if (!_Any)
                    break;

                for (int _Index = 0; _Index < _Count; ++_Index)
                    _Live[_Index] = _Next[_Index];
                ++_First;
                ++_Read;
            }

            for (int _Index = 0; _Index < _Count && _Read > 0; ++_Index)
            {
                if (_Live[_Index] && _Names[_Index].size() == _Read)
                {
                    _Found = _Index;
                    break;
                }
            }
            return _First;
        }

        iter_type
        _Rt_get_one(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            tm *_Time,
            char _Format) const
        {
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());
            int _Value = 0;
            int _Digits = 0;

            auto _Number = [&](int _Max, int _Low, int _High, int &_Out, int _Adjust) {
                _First = _Rt_read_number(_First, _Last, _Stream, _Value, _Max, _Digits, false);
                if (_Digits == 0 || _Value < _Low || _Value > _High)
                    _Err |= ios_base::failbit;
                else
                    _Out = _Value + _Adjust;
            };
            auto _Pattern = [&](const basic_string<_Elem> &_Fmt) {
                ios_base::iostate _Local = ios_base::goodbit;
                _First = get(_First, _Last, _Stream, _Local, _Time, _Fmt.data(), _Fmt.data() + _Fmt.size());
                _Err |= _Local & ~ios_base::eofbit;
            };
            auto _Literal = [&](const char *_Fmt) {
                _Elem _Wide[16];
                size_t _Length = 0;
                for (; *_Fmt; ++_Fmt)
                    _Wide[_Length++] = _Ctype.widen(*_Fmt);
                ios_base::iostate _Local = ios_base::goodbit;
                _First = get(_First, _Last, _Stream, _Local, _Time, _Wide, _Wide + _Length);
                _Err |= _Local & ~ios_base::eofbit;
            };

            switch (_Format)
            {
            case 'a':
            case 'A':
            {
                basic_string<_Elem> _All[14];
                int _Found;
                for (int _Index = 0; _Index < 7; ++_Index)
                {
                    _All[_Index] = _Names._Days[_Index];
                    _All[_Index + 7] = _Names._Days_abbr[_Index];
                }
                _First = _Rt_read_name(_First, _Last, _Stream, _All, 14, _Found);
                if (_Found < 0)
                    _Err |= ios_base::failbit;
                else
                    _Time->tm_wday = _Found % 7;
                break;
            }
            case 'b':
            case 'B':
            case 'h':
            {
                basic_string<_Elem> _All[24];
                int _Found;
                for (int _Index = 0; _Index < 12; ++_Index)
                {
                    _All[_Index] = _Names._Months[_Index];
                    _All[_Index + 12] = _Names._Months_abbr[_Index];
                }
                _First = _Rt_read_name(_First, _Last, _Stream, _All, 24, _Found);
                if (_Found < 0)
                    _Err |= ios_base::failbit;
                else
                    _Time->tm_mon = _Found % 12;
                break;
            }
            case 'c':
                _Pattern(_Names._Date_time);
                break;
            case 'C':
            {
                int _Century = 0;
                _Number(2, 0, 99, _Century, 0);
                if (!(_Err & ios_base::failbit))
                    _Time->tm_year = _Century * 100 - 1900 + _Time->tm_year % 100;
                break;
            }
            case 'd':
            case 'e':
                _Number(2, 1, 31, _Time->tm_mday, 0);
                break;
            case 'D':
                _Literal("%m/%d/%y");
                break;
            case 'F':
                _Literal("%Y-%m-%d");
                break;
            case 'H':
                _Number(2, 0, 23, _Time->tm_hour, 0);
                break;
            case 'I':
                _Number(2, 1, 12, _Time->tm_hour, 0);
                break;
            case 'j':
                _Number(3, 1, 366, _Time->tm_yday, -1);
                break;
            case 'm':
                _Number(2, 1, 12, _Time->tm_mon, -1);
                break;
            case 'M':
                _Number(2, 0, 59, _Time->tm_min, 0);
                break;
            case 'n':
            case 't':
                while (_First != _Last && _Ctype.is(ctype_base::space, *_First))
                    ++_First;
                break;
            case 'p':
            {
                basic_string<_Elem> _All[2] = { _Names._Am, _Names._Pm };
                int _Found;
                _First = _Rt_read_name(_First, _Last, _Stream, _All, 2, _Found);
                if (_Found < 0)
                    _Err |= ios_base::failbit;
                else if (_Found == 1 && _Time->tm_hour < 12)
                    _Time->tm_hour += 12;
                else if (_Found == 0 && _Time->tm_hour == 12)
                    _Time->tm_hour = 0;
                break;
            }
            case 'r':
                _Pattern(_Names._Time_12);
                break;
            case 'R':
                _Literal("%H:%M");
                break;
            case 'S':
                _Number(2, 0, 60, _Time->tm_sec, 0);
                break;
            case 'T':
                _Literal("%H:%M:%S");
                break;
            case 'u':
            {
                int _Day = 0;
                _Number(1, 1, 7, _Day, 0);
                if (!(_Err & ios_base::failbit))
                    _Time->tm_wday = _Day % 7;
                break;
            }
            case 'w':
                _Number(1, 0, 6, _Time->tm_wday, 0);
                break;
            case 'U':
            case 'V':
            case 'W':
            {
                int _Week = 0;
                _Number(2, 0, 53, _Week, 0);
                break;
            }
            case 'g':
            case 'G':
            {
                int _Year = 0;
                _Number(_Format == 'g' ? 2 : 4, 0, 9999, _Year, 0);
                break;
            }
            case 'x':
                _Pattern(_Names._Date);
                break;
            case 'X':
                _Pattern(_Names._Time);
                break;
            case 'y':
            {
                int _Year = 0;
                _Number(2, 0, 99, _Year, 0);
                if (!(_Err & ios_base::failbit))
                    _Time->tm_year = _Year < 69 ? _Year + 100 : _Year;
                break;
            }
            case 'Y':
            {
                int _Year = 0;
                _First = _Rt_read_number(_First, _Last, _Stream, _Year, 4, _Digits, true);
                if (_Digits == 0)
                    _Err |= ios_base::failbit;
                else
                    _Time->tm_year = _Year - 1900;
                break;
            }
            case 'z':
            {
                /* +hhmm, read and checked but not stored: tm has no offset field */
                int _Offset = 0;
                _First = _Rt_read_number(_First, _Last, _Stream, _Offset, 4, _Digits, true);
                if (_Digits != 4)
                    _Err |= ios_base::failbit;
                break;
            }
            case 'Z':
                while (_First != _Last && _Ctype.is(ctype_base::alpha, *_First))
                    ++_First;
                break;
            case '%':
                if (_First != _Last && _Ctype.narrow(*_First, 0) == '%')
                    ++_First;
                else
                    _Err |= ios_base::failbit;
                break;
            default:
                _Err |= ios_base::failbit;
                break;
            }

            if (_First == _Last)
                _Err |= ios_base::eofbit;
            return _First;
        }
    };

    template <class _Elem, class _InIt>
    locale::id time_get<_Elem, _InIt>::id;

    template <class _Elem, class _InIt = istreambuf_iterator<_Elem>>
    class time_get_byname : public time_get<_Elem, _InIt>
    {
    public:
        using dateorder = time_base::dateorder;
        using iter_type = _InIt;

        explicit time_get_byname(
            const char *_Name,
            size_t _Refs = 0) : time_get<_Elem, _InIt>(_Refs)
        {
            this->_Names._Rt_load(_Name);
        }

        explicit time_get_byname(
            const string &_Name,
            size_t _Refs = 0) : time_get_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~time_get_byname() override = default;
    };

    template <class _Elem, class _OutIt = ostreambuf_iterator<_Elem>>
    class time_put : public locale::facet
    {
    public:
        using char_type = _Elem;
        using iter_type = _OutIt;

        explicit time_put(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            const tm *_Time,
            const _Elem *_Fmt,
            const _Elem *_Fmt_end) const
        {
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());

            while (_Fmt != _Fmt_end)
            {
                if (_Ctype.narrow(*_Fmt, 0) != '%' || _Fmt + 1 == _Fmt_end)
                {
                    *_Dest = *_Fmt++;
                    ++_Dest;
                    continue;
                }

                char _Spec = _Ctype.narrow(_Fmt[1], 0);
                char _Modifier = 0;
                _Fmt += 2;
                if ((_Spec == 'E' || _Spec == 'O') && _Fmt != _Fmt_end)
                {
                    _Modifier = _Spec;
                    _Spec = _Ctype.narrow(*_Fmt++, 0);
                }
                _Dest = do_put(_Dest, _Stream, _Fill, _Time, _Spec, _Modifier);
            }
            return _Dest;
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            const tm *_Time,
            char _Format,
            char _Modifier = 0) const
        {
            return do_put(_Dest, _Stream, _Fill, _Time, _Format, _Modifier);
        }

        static locale::id id;

    protected:
        ~time_put() override = default;

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type,
            const tm *_Time,
            char _Format,
            char) const
        {
            const basic_string<_Elem> _Text = _Rt_format(_Stream, *_Time, _Format);

            for (_Elem _Char : _Text)
            {
                *_Dest = _Char;
                ++_Dest;
            }
            return _Dest;
        }

        _Rt_time_names<_Elem> _Names;

    private:
        /* ISO 8601 week based year and week number */
        static void
        _Rt_iso_week(
            const tm &_Time,
            int &_Year,
            int &_Week)
        {
            const int _Wday = (_Time.tm_wday + 6) % 7;
            _Year = _Time.tm_year + 1900;
            _Week = (_Time.tm_yday - _Wday + 10) / 7;

            auto _Weeks_in = [](int _Full_year) {
                auto _Jan1 = [](int _Y) {
                    const int _Prev = _Y - 1;
                    return (1 + 5 * (_Prev % 4) + 4 * (_Prev % 100) + 6 * (_Prev % 400)) % 7;
                };
                const int _Day = _Jan1(_Full_year);
                const bool _Leap = (_Full_year % 4 == 0 && _Full_year % 100 != 0) || _Full_year % 400 == 0;
                return (_Day == 4 || (_Leap && _Day == 3)) ? 53 : 52;
            };

            if (_Week < 1)
            {
                --_Year;
                _Week = _Weeks_in(_Year);
            }
            else if (_Week > _Weeks_in(_Year))
            {
                ++_Year;
                _Week = 1;
            }
        }

        basic_string<_Elem>
        _Rt_format(
            ios_base &_Stream,
            const tm &_Time,
            char _Format) const
        {
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());
            basic_string<_Elem> _Out;

            auto _Narrow_text = [&](const char *_Text) {
                for (; *_Text; ++_Text)
                    _Out.push_back(_Ctype.widen(*_Text));
            };
            auto _Number = [&](long long _Value, int _Width, char _Pad) {
                char _Buffer[24];
                int _Length = 0;
                const bool _Negative = _Value < 0;
                unsigned long long _Magnitude = _Negative ? 0ULL - static_cast<unsigned long long>(_Value) : static_cast<unsigned long long>(_Value);

                do
                {
                    _Buffer[_Length++] = static_cast<char>('0' + _Magnitude % 10);
                    _Magnitude /= 10;
                } while (_Magnitude);
                if (_Negative)
                    _Out.push_back(_Ctype.widen('-'));
                for (int _Index = _Length; _Index < _Width; ++_Index)
                    _Out.push_back(_Ctype.widen(_Pad));
                while (_Length > 0)
                    _Out.push_back(_Ctype.widen(_Buffer[--_Length]));
            };
            auto _Pattern = [&](const basic_string<_Elem> &_Fmt) {
                for (size_t _Index = 0; _Index < _Fmt.size(); ++_Index)
                {
                    if (_Ctype.narrow(_Fmt[_Index], 0) == '%' && _Index + 1 < _Fmt.size())
                    {
                        char _Spec = _Ctype.narrow(_Fmt[++_Index], 0);
                        if ((_Spec == 'E' || _Spec == 'O') && _Index + 1 < _Fmt.size())
                            _Spec = _Ctype.narrow(_Fmt[++_Index], 0);
                        _Out += _Rt_format(_Stream, _Time, _Spec);
                    }
                    else
                    {
                        _Out.push_back(_Fmt[_Index]);
                    }
                }
            };
            auto _Hour12 = [&]() { return _Time.tm_hour % 12 == 0 ? 12 : _Time.tm_hour % 12; };
            const int _Wday = _Time.tm_wday >= 0 && _Time.tm_wday < 7 ? _Time.tm_wday : 0;
            const int _Mon = _Time.tm_mon >= 0 && _Time.tm_mon < 12 ? _Time.tm_mon : 0;
            const long long _Year = static_cast<long long>(_Time.tm_year) + 1900;

            switch (_Format)
            {
            case 'a':
                _Out = _Names._Days_abbr[_Wday];
                break;
            case 'A':
                _Out = _Names._Days[_Wday];
                break;
            case 'b':
            case 'h':
                _Out = _Names._Months_abbr[_Mon];
                break;
            case 'B':
                _Out = _Names._Months[_Mon];
                break;
            case 'c':
                _Pattern(_Names._Date_time);
                break;
            case 'C':
                _Number(_Year >= 0 ? _Year / 100 : -((-_Year + 99) / 100), 2, '0');
                break;
            case 'd':
                _Number(_Time.tm_mday, 2, '0');
                break;
            case 'D':
                _Pattern(_Names._Rt_literal("%m/%d/%y"));
                break;
            case 'e':
                _Number(_Time.tm_mday, 2, ' ');
                break;
            case 'F':
                _Number(_Year, 4, '0');
                _Out.push_back(_Ctype.widen('-'));
                _Number(_Time.tm_mon + 1, 2, '0');
                _Out.push_back(_Ctype.widen('-'));
                _Number(_Time.tm_mday, 2, '0');
                break;
            case 'g':
            case 'G':
            case 'V':
            {
                int _Iso_year;
                int _Week;
                _Rt_iso_week(_Time, _Iso_year, _Week);
                if (_Format == 'g')
                    _Number(((_Iso_year % 100) + 100) % 100, 2, '0');
                else if (_Format == 'G')
                    _Number(_Iso_year, 4, '0');
                else
                    _Number(_Week, 2, '0');
                break;
            }
            case 'H':
                _Number(_Time.tm_hour, 2, '0');
                break;
            case 'I':
                _Number(_Hour12(), 2, '0');
                break;
            case 'j':
                _Number(_Time.tm_yday + 1, 3, '0');
                break;
            case 'm':
                _Number(_Time.tm_mon + 1, 2, '0');
                break;
            case 'M':
                _Number(_Time.tm_min, 2, '0');
                break;
            case 'n':
                _Out.push_back(_Ctype.widen('\n'));
                break;
            case 'p':
                _Out = _Time.tm_hour < 12 ? _Names._Am : _Names._Pm;
                break;
            case 'r':
                _Pattern(_Names._Time_12);
                break;
            case 'R':
                _Pattern(_Names._Rt_literal("%H:%M"));
                break;
            case 'S':
                _Number(_Time.tm_sec, 2, '0');
                break;
            case 't':
                _Out.push_back(_Ctype.widen('\t'));
                break;
            case 'T':
                _Pattern(_Names._Rt_literal("%H:%M:%S"));
                break;
            case 'u':
                _Number(_Wday == 0 ? 7 : _Wday, 1, '0');
                break;
            case 'U':
                _Number((_Time.tm_yday + 7 - _Wday) / 7, 2, '0');
                break;
            case 'w':
                _Number(_Wday, 1, '0');
                break;
            case 'W':
                _Number((_Time.tm_yday + 7 - (_Wday + 6) % 7) / 7, 2, '0');
                break;
            case 'x':
                _Pattern(_Names._Date);
                break;
            case 'X':
                _Pattern(_Names._Time);
                break;
            case 'y':
                _Number(((_Year % 100) + 100) % 100, 2, '0');
                break;
            case 'Y':
                _Number(_Year, 1, '0');
                break;
            case 'z':
            {
                if (_Time.tm_isdst < 0)
                    break;
                const long _Bias = -_Rt_time_zone_bias(_Time.tm_isdst > 0);
                _Out.push_back(_Ctype.widen(_Bias < 0 ? '-' : '+'));
                const long _Magnitude = _Bias < 0 ? -_Bias : _Bias;
                _Number(_Magnitude / 60 * 100 + _Magnitude % 60, 4, '0');
                break;
            }
            case 'Z':
            {
                if (_Time.tm_isdst < 0)
                    break;
                const wstring _Zone = _Rt_time_zone_name(_Time.tm_isdst > 0);
                for (wchar_t _Char : _Zone)
                    _Out.push_back(_Ctype.widen(_Char < 128 ? static_cast<char>(_Char) : '?'));
                break;
            }
            case '%':
                _Out.push_back(_Ctype.widen('%'));
                break;
            default:
                _Out.push_back(_Ctype.widen('%'));
                _Out.push_back(_Ctype.widen(_Format));
                break;
            }
            (void)_Narrow_text;
            return _Out;
        }
    };

    template <class _Elem, class _OutIt>
    locale::id time_put<_Elem, _OutIt>::id;

    template <class _Elem, class _OutIt = ostreambuf_iterator<_Elem>>
    class time_put_byname : public time_put<_Elem, _OutIt>
    {
    public:
        using char_type = _Elem;
        using iter_type = _OutIt;

        explicit time_put_byname(
            const char *_Name,
            size_t _Refs = 0) : time_put<_Elem, _OutIt>(_Refs)
        {
            this->_Names._Rt_load(_Name);
        }

        explicit time_put_byname(
            const string &_Name,
            size_t _Refs = 0) : time_put_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~time_put_byname() override = default;
    };
}
