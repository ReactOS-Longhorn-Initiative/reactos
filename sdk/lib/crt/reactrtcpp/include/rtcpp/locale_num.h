/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     num_get and num_put; the digits come from <charconv>, so values round trip exactly
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/locale_core.h>
#include <charconv>
#include <ios>
#include <iterator>
#include <limits>
#include <string>

namespace std
{
    template <class _Elem, class _InIt = istreambuf_iterator<_Elem>>
    class num_get;

    template <class _Elem, class _OutIt = ostreambuf_iterator<_Elem>>
    class num_put;

    /* Formats an integer as printf would for the stream's flags; returns the length */
    inline size_t
    _Rt_num_int_text(
        char *_Buffer,
        unsigned long long _Magnitude,
        bool _Negative,
        bool _Signed,
        ios_base::fmtflags _Flags)
    {
        const ios_base::fmtflags _Base_flags = _Flags & ios_base::basefield;
        const int _Base = _Base_flags == ios_base::oct ? 8 : (_Base_flags == ios_base::hex ? 16 : 10);
        char _Digits[72];
        size_t _Length = 0;

        const to_chars_result _Converted = to_chars(_Digits, _Digits + sizeof(_Digits), _Magnitude, _Base);
        const size_t _Digit_count = static_cast<size_t>(_Converted.ptr - _Digits);

        if (_Base == 10)
        {
            if (_Negative)
                _Buffer[_Length++] = '-';
            else if (_Signed && (_Flags & ios_base::showpos))
                _Buffer[_Length++] = '+';
        }
        else if ((_Flags & ios_base::showbase) && _Magnitude != 0)
        {
            _Buffer[_Length++] = '0';
            if (_Base == 16)
                _Buffer[_Length++] = (_Flags & ios_base::uppercase) ? 'X' : 'x';
        }

        for (size_t _Index = 0; _Index < _Digit_count; ++_Index)
        {
            char _Char = _Digits[_Index];
            if ((_Flags & ios_base::uppercase) && _Char >= 'a' && _Char <= 'f')
                _Char = static_cast<char>(_Char - 'a' + 'A');
            _Buffer[_Length++] = _Char;
        }
        return _Length;
    }

    /* Formats a floating value as printf's f, e, g or a conversion would for the stream's flags */
    inline string
    _Rt_num_float_text(
        double _Value,
        ios_base::fmtflags _Flags,
        streamsize _Precision)
    {
        const ios_base::fmtflags _Field = _Flags & ios_base::floatfield;
        const bool _Upper = (_Flags & ios_base::uppercase) != 0;
        const bool _Point = (_Flags & ios_base::showpoint) != 0;
        long long _Digits_wanted = _Precision < 0 ? 6 : static_cast<long long>(_Precision);
        string _Text;
        bool _Strip = false;

        if (_Digits_wanted > 100000)
            _Digits_wanted = 100000;

        const size_t _Room = static_cast<size_t>(_Digits_wanted) + 340;
        _Text.resize(_Room);
        char *const _First = _Text.data();
        char *const _Last = _First + _Room;
        to_chars_result _Result;

        if (_Value != _Value || _Value - _Value != 0)
        {
            _Result = to_chars(_First, _Last, _Value);
        }
        else if (_Field == ios_base::fixed)
        {
            _Result = to_chars(_First, _Last, _Value, chars_format::fixed, static_cast<int>(_Digits_wanted));
        }
        else if (_Field == ios_base::scientific)
        {
            _Result = to_chars(_First, _Last, _Value, chars_format::scientific, static_cast<int>(_Digits_wanted));
        }
        else if (_Field == (ios_base::fixed | ios_base::scientific))
        {
            /* Hex float with the 0x prefix printf puts in front */
            size_t _At = 0;
            if (_Value < 0 || (_Value == 0 && 1 / _Value < 0))
                _First[_At++] = '-';
            _First[_At++] = '0';
            _First[_At++] = 'x';
            _Result = to_chars(_First + _At, _Last, _Value < 0 ? -_Value : (_Value == 0 ? 0.0 : _Value), chars_format::hex);
        }
        else
        {
            /* %g: pick the style from the exponent the e style would show */
            const long long _Significant = _Digits_wanted == 0 ? 1 : _Digits_wanted;
            _Result = to_chars(_First, _Last, _Value, chars_format::scientific, static_cast<int>(_Significant - 1));

            const char *_Exp = _Result.ptr;
            while (_Exp != _First && *_Exp != 'e')
                --_Exp;

            int _Exponent = 0;
            from_chars(_Exp + (_Exp[1] == '+' ? 2 : 1), _Result.ptr, _Exponent);
            if (_Significant > _Exponent && _Exponent >= -4)
                _Result = to_chars(_First, _Last, _Value, chars_format::fixed, static_cast<int>(_Significant - 1 - _Exponent));
            _Strip = !_Point;
        }

        _Text.resize(static_cast<size_t>(_Result.ptr - _First));

        const bool _Finite = !(_Value != _Value || _Value - _Value != 0);
        const bool _Hex = _Field == (ios_base::fixed | ios_base::scientific);
        if (_Finite && !_Hex)
        {
            size_t _Exp_at = _Text.find('e');
            if (_Exp_at == string::npos)
                _Exp_at = _Text.size();
            const size_t _Dot = _Text.find('.');

            if (_Strip && _Dot != string::npos)
            {
                size_t _Trim = _Exp_at;
                while (_Trim > _Dot + 1 && _Text[_Trim - 1] == '0')
                    --_Trim;
                if (_Trim == _Dot + 1)
                    --_Trim;
                _Text.erase(_Trim, _Exp_at - _Trim);
            }
            else if (_Point && _Dot == string::npos)
            {
                _Text.insert(_Exp_at, 1, '.');
            }
        }

        if ((_Flags & ios_base::showpos) && !_Text.empty() && _Text[0] != '-')
            _Text.insert(0, 1, '+');

        if (_Upper)
        {
            for (char &_Char : _Text)
            {
                if (_Char >= 'a' && _Char <= 'z')
                    _Char = static_cast<char>(_Char - 'a' + 'A');
            }
        }
        return _Text;
    }

    /* Inserts thousands separators into _Count digits; _Marks gets the positions that need one */
    inline size_t
    _Rt_group_marks(
        const string &_Grouping,
        size_t _Count,
        bool *_Marks)
    {
        size_t _Placed = 0;
        size_t _Group_index = 0;
        size_t _Remaining = _Count;

        for (size_t _Index = 0; _Index < _Count; ++_Index)
            _Marks[_Index] = false;

        while (_Remaining > 0)
        {
            const char _Size = _Group_index < _Grouping.size() ? _Grouping[_Group_index] : _Grouping.back();
            if (_Size <= 0 || _Size == CHAR_MAX || static_cast<size_t>(_Size) >= _Remaining)
                break;
            _Remaining -= static_cast<size_t>(_Size);
            _Marks[_Remaining] = true;
            ++_Placed;
            if (_Group_index < _Grouping.size())
                ++_Group_index;
        }
        return _Placed;
    }

    template <class _Elem, class _OutIt>
    class num_put : public locale::facet
    {
    public:
        using char_type = _Elem;
        using iter_type = _OutIt;

        explicit num_put(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            bool _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            long _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            long long _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            unsigned long _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            unsigned long long _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            double _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            long double _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        iter_type
        put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            const void *_Value) const
        {
            return do_put(_Dest, _Stream, _Fill, _Value);
        }

        static locale::id id;

    protected:
        ~num_put() override = default;

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            bool _Value) const
        {
            if (!(_Stream.flags() & ios_base::boolalpha))
                return do_put(_Dest, _Stream, _Fill, static_cast<long>(_Value));

            const numpunct<_Elem> &_Punct = use_facet<numpunct<_Elem>>(_Stream.getloc());
            const basic_string<_Elem> _Name = _Value ? _Punct.truename() : _Punct.falsename();
            return _Rt_pad_out(_Dest, _Stream, _Fill, _Name.data(), _Name.size(), 0);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            long _Value) const
        {
            return _Rt_put_integer(_Dest, _Stream, _Fill, _Value);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            long long _Value) const
        {
            return _Rt_put_integer(_Dest, _Stream, _Fill, _Value);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            unsigned long _Value) const
        {
            return _Rt_put_integer(_Dest, _Stream, _Fill, _Value);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            unsigned long long _Value) const
        {
            return _Rt_put_integer(_Dest, _Stream, _Fill, _Value);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            double _Value) const
        {
            const string _Text = _Rt_num_float_text(_Value, _Stream.flags(), _Stream.precision());
            const bool _Hex = (_Stream.flags() & ios_base::floatfield) == (ios_base::fixed | ios_base::scientific);
            return _Rt_put_localized(_Dest, _Stream, _Fill, _Text.data(), _Text.size(), !_Hex, true);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            long double _Value) const
        {
            return do_put(_Dest, _Stream, _Fill, static_cast<double>(_Value));
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            const void *_Value) const
        {
            /* Same shape as the C runtime's %p: every hex digit of the pointer, upper case */
            char _Text[2 * sizeof(void *)];
            unsigned long long _Bits = reinterpret_cast<unsigned long long>(_Value);

            for (size_t _Index = sizeof(_Text); _Index > 0; --_Index)
            {
                _Text[_Index - 1] = "0123456789ABCDEF"[_Bits & 0xF];
                _Bits >>= 4;
            }
            return _Rt_put_localized(_Dest, _Stream, _Fill, _Text, sizeof(_Text), false, false);
        }

    private:
        template <class _Ty>
        iter_type
        _Rt_put_integer(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            _Ty _Value) const
        {
            using _Unsigned = make_unsigned_t<_Ty>;
            const ios_base::fmtflags _Flags = _Stream.flags();
            const bool _Decimal = (_Flags & ios_base::basefield) != ios_base::oct && (_Flags & ios_base::basefield) != ios_base::hex;
            bool _Negative = false;
            unsigned long long _Magnitude = static_cast<_Unsigned>(_Value);
            char _Text[80];

            if constexpr (is_signed_v<_Ty>)
            {
                if (_Decimal && _Value < 0)
                {
                    _Negative = true;
                    _Magnitude = static_cast<_Unsigned>(static_cast<_Unsigned>(0) - static_cast<_Unsigned>(_Value));
                }
            }

            const size_t _Length = _Rt_num_int_text(_Text, _Magnitude, _Negative, is_signed_v<_Ty>, _Flags);
            return _Rt_put_localized(_Dest, _Stream, _Fill, _Text, _Length, true, false);
        }

        /* Widens the printf form, applies numpunct and pads to the field width */
        iter_type
        _Rt_put_localized(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            const char *_Text,
            size_t _Length,
            bool _Group,
            bool _Floating) const
        {
            const locale _Loc = _Stream.getloc();
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Loc);
            const numpunct<_Elem> &_Punct = use_facet<numpunct<_Elem>>(_Loc);
            const string _Grouping = _Group ? _Punct.grouping() : string();
            basic_string<_Elem> _Out;
            size_t _Prefix = 0;
            size_t _At = 0;

            _Out.reserve(_Length * 2);

            /* Sign and base prefix stay in front of internal padding */
            if (_At < _Length && (_Text[_At] == '+' || _Text[_At] == '-'))
                ++_At;
            if (_At + 1 < _Length && _Text[_At] == '0' && (_Text[_At + 1] == 'x' || _Text[_At + 1] == 'X'))
                _At += 2;
            _Prefix = _At;

            for (size_t _Index = 0; _Index < _Prefix; ++_Index)
                _Out.push_back(_Ctype.widen(_Text[_Index]));

            /* The integer digits run up to the first character that is not a digit */
            size_t _Digits_end = _At;
            while (_Digits_end < _Length && _Text[_Digits_end] >= '0' && _Text[_Digits_end] <= '9')
                ++_Digits_end;
            if (!_Floating)
            {
                while (_Digits_end < _Length && _Text[_Digits_end] != '.')
                    ++_Digits_end;
            }

            const size_t _Digit_count = _Digits_end - _At;
            if (!_Grouping.empty() && _Digit_count > 1)
            {
                bool _Marks_small[64];
                bool *_Marks = _Digit_count <= 64 ? _Marks_small : new bool[_Digit_count];
                const _Elem _Sep = _Punct.thousands_sep();

                _Rt_group_marks(_Grouping, _Digit_count, _Marks);
                for (size_t _Index = 0; _Index < _Digit_count; ++_Index)
                {
                    if (_Marks[_Index])
                        _Out.push_back(_Sep);
                    _Out.push_back(_Ctype.widen(_Text[_At + _Index]));
                }
                if (_Marks != _Marks_small)
                    delete[] _Marks;
            }
            else
            {
                for (size_t _Index = 0; _Index < _Digit_count; ++_Index)
                    _Out.push_back(_Ctype.widen(_Text[_At + _Index]));
            }

            for (size_t _Index = _Digits_end; _Index < _Length; ++_Index)
            {
                if (_Text[_Index] == '.' && _Floating)
                    _Out.push_back(_Punct.decimal_point());
                else
                    _Out.push_back(_Ctype.widen(_Text[_Index]));
            }

            return _Rt_pad_out(_Dest, _Stream, _Fill, _Out.data(), _Out.size(), _Prefix);
        }

        static iter_type
        _Rt_pad_out(
            iter_type _Dest,
            ios_base &_Stream,
            char_type _Fill,
            const _Elem *_Text,
            size_t _Length,
            size_t _Prefix)
        {
            const streamsize _Width = _Stream.width();
            const ios_base::fmtflags _Adjust = _Stream.flags() & ios_base::adjustfield;
            size_t _Pad = _Width > 0 && static_cast<size_t>(_Width) > _Length ? static_cast<size_t>(_Width) - _Length : 0;
            size_t _Index = 0;

            _Stream.width(0);
            if (_Adjust == ios_base::internal)
            {
                for (; _Index < _Prefix; ++_Index, ++_Dest)
                    *_Dest = _Text[_Index];
            }
            if (_Adjust != ios_base::left)
            {
                for (; _Pad > 0; --_Pad, ++_Dest)
                    *_Dest = _Fill;
            }
            for (; _Index < _Length; ++_Index, ++_Dest)
                *_Dest = _Text[_Index];
            for (; _Pad > 0; --_Pad, ++_Dest)
                *_Dest = _Fill;
            return _Dest;
        }
    };

    template <class _Elem, class _OutIt>
    locale::id num_put<_Elem, _OutIt>::id;

    /* Digit value of a narrow atom for a base, or -1 */
    inline int
    _Rt_atom_digit(
        char _Char,
        int _Base) noexcept
    {
        int _Value;

        if (_Char >= '0' && _Char <= '9')
            _Value = _Char - '0';
        else if (_Char >= 'a' && _Char <= 'f')
            _Value = _Char - 'a' + 10;
        else if (_Char >= 'A' && _Char <= 'F')
            _Value = _Char - 'A' + 10;
        else
            return -1;
        return _Value < _Base ? _Value : -1;
    }

    /* Checks the digit groups read, rightmost first, against a grouping */
    inline bool
    _Rt_grouping_ok(
        const string &_Grouping,
        const size_t *_Groups,
        size_t _Count)
    {
        if (_Count <= 1)
            return true;

        size_t _Group_index = 0;
        for (size_t _Index = 0; _Index + 1 < _Count; ++_Index)
        {
            const char _Size = _Group_index < _Grouping.size() ? _Grouping[_Group_index] : _Grouping.back();
            if (_Size <= 0 || _Size == CHAR_MAX)
                return false;
            if (_Groups[_Index] != static_cast<size_t>(_Size))
                return false;
            if (_Group_index < _Grouping.size())
                ++_Group_index;
        }

        const char _Size = _Group_index < _Grouping.size() ? _Grouping[_Group_index] : _Grouping.back();
        return _Groups[_Count - 1] > 0 && (_Size <= 0 || _Size == CHAR_MAX || _Groups[_Count - 1] <= static_cast<size_t>(_Size));
    }

    template <class _Elem, class _InIt>
    class num_get : public locale::facet
    {
    public:
        using char_type = _Elem;
        using iter_type = _InIt;

        explicit num_get(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            bool &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long long &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned short &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned int &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned long &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned long long &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            float &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            double &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long double &_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            void *&_Value) const
        {
            return do_get(_First, _Last, _Stream, _Err, _Value);
        }

        static locale::id id;

    protected:
        ~num_get() override = default;

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            bool &_Value) const
        {
            if (!(_Stream.flags() & ios_base::boolalpha))
            {
                long _Number = -1;
                ios_base::iostate _Local = ios_base::goodbit;

                _First = do_get(_First, _Last, _Stream, _Local, _Number);
                if (_Local & ios_base::failbit)
                {
                    _Value = false;
                }
                else if (_Number == 0 || _Number == 1)
                {
                    _Value = _Number == 1;
                }
                else
                {
                    _Value = true;
                    _Local |= ios_base::failbit;
                }
                _Err |= _Local;
                return _First;
            }

            const numpunct<_Elem> &_Punct = use_facet<numpunct<_Elem>>(_Stream.getloc());
            const basic_string<_Elem> _True = _Punct.truename();
            const basic_string<_Elem> _False = _Punct.falsename();
            bool _True_live = true;
            bool _False_live = true;
            size_t _Read = 0;

            /* A name drops out at the first character it does not match; the longest full match wins */
            for (;;)
            {
                const bool _True_more = _True_live && _Read < _True.size();
                const bool _False_more = _False_live && _Read < _False.size();

                if (!_True_more && !_False_more)
                    break;
                if (_First == _Last)
                {
                    _Err |= ios_base::eofbit;
                    break;
                }

                const _Elem _Char = *_First;
                const bool _True_match = _True_more && _True[_Read] == _Char;
                const bool _False_match = _False_more && _False[_Read] == _Char;

                if (!_True_match && !_False_match)
                    break;
                _True_live = _True_match;
                _False_live = _False_match;
                ++_First;
                ++_Read;
            }

            const bool _Is_true = _True_live && _True.size() == _Read;
            const bool _Is_false = _False_live && _False.size() == _Read;
            if (_Is_true != _Is_false)
            {
                _Value = _Is_true;
            }
            else
            {
                _Value = false;
                _Err |= ios_base::failbit;
            }
            return _First;
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long &_Value) const
        {
            return _Rt_get_integer(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long long &_Value) const
        {
            return _Rt_get_integer(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned short &_Value) const
        {
            return _Rt_get_integer(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned int &_Value) const
        {
            return _Rt_get_integer(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned long &_Value) const
        {
            return _Rt_get_integer(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            unsigned long long &_Value) const
        {
            return _Rt_get_integer(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            float &_Value) const
        {
            return _Rt_get_floating(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            double &_Value) const
        {
            return _Rt_get_floating(_First, _Last, _Stream, _Err, _Value);
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long double &_Value) const
        {
            double _Parsed = 0;

            _First = _Rt_get_floating(_First, _Last, _Stream, _Err, _Parsed);
            _Value = _Parsed;
            return _First;
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            void *&_Value) const
        {
            const ios_base::fmtflags _Saved = _Stream.flags();
            unsigned long long _Bits = 0;

            _Stream.setf(ios_base::hex, ios_base::basefield);
            _First = _Rt_get_integer(_First, _Last, _Stream, _Err, _Bits);
            _Stream.flags(_Saved);
            _Value = reinterpret_cast<void *>(static_cast<size_t>(_Bits));
            return _First;
        }

    private:
        /* The atoms of stage 2, widened through the locale */
        struct _Rt_atoms
        {
            _Elem _Chars[26];
            _Elem _Point;
            _Elem _Sep;
            string _Grouping;

            /* Narrow form of a character, or 0 when it is not an atom */
            char
            _Rt_narrow(
                _Elem _Char) const
            {
                static constexpr char _Src[] = "0123456789abcdefxABCDEFX+-";

                for (int _Index = 0; _Index < 26; ++_Index)
                {
                    if (_Chars[_Index] == _Char)
                        return _Src[_Index];
                }
                return 0;
            }
        };

        static void
        _Rt_load_atoms(
            ios_base &_Stream,
            _Rt_atoms &_Atoms)
        {
            const locale _Loc = _Stream.getloc();
            const numpunct<_Elem> &_Punct = use_facet<numpunct<_Elem>>(_Loc);

            use_facet<ctype<_Elem>>(_Loc).widen("0123456789abcdefxABCDEFX+-", "0123456789abcdefxABCDEFX+-" + 26, _Atoms._Chars);
            _Atoms._Point = _Punct.decimal_point();
            _Atoms._Sep = _Punct.thousands_sep();
            _Atoms._Grouping = _Punct.grouping();
        }

        /* Stage 2 for integers: sign, base prefix and digits; _Base 0 picks the base from the prefix */
        static iter_type
        _Rt_scan_integer(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            string &_Digits,
            bool &_Negative,
            int &_Base,
            bool &_Grouping_bad)
        {
            _Rt_atoms _Atoms;
            const ios_base::fmtflags _Field = _Stream.flags() & ios_base::basefield;
            size_t _Groups[64];
            size_t _Group_count = 0;
            size_t _Since_sep = 0;
            bool _Saw_sep = false;
            bool _Leading_zero = false;

            _Rt_load_atoms(_Stream, _Atoms);
            _Base = _Field == ios_base::oct ? 8 : (_Field == ios_base::hex ? 16 : (_Field == ios_base::dec ? 10 : 0));
            _Negative = false;
            _Grouping_bad = false;

            if (_First != _Last)
            {
                const char _Char = _Atoms._Rt_narrow(*_First);
                if (_Char == '+' || _Char == '-')
                {
                    _Negative = _Char == '-';
                    ++_First;
                }
            }

            if ((_Base == 16 || _Base == 0) && _First != _Last && _Atoms._Rt_narrow(*_First) == '0')
            {
                ++_First;
                _Leading_zero = true;
                if (_First != _Last && (_Atoms._Rt_narrow(*_First) == 'x' || _Atoms._Rt_narrow(*_First) == 'X'))
                {
                    ++_First;
                    _Leading_zero = false;
                    _Base = 16;
                }
                else
                {
                    _Digits.push_back('0');
                    ++_Since_sep;
                    if (_Base == 0)
                        _Base = 8;
                }
            }
            if (_Base == 0)
                _Base = 10;
            (void)_Leading_zero;

            while (_First != _Last)
            {
                const _Elem _Char = *_First;

                if (!_Atoms._Grouping.empty() && _Char == _Atoms._Sep)
                {
                    if (_Since_sep == 0)
                    {
                        _Grouping_bad = true;
                        break;
                    }
                    if (_Group_count < 64)
                        _Groups[_Group_count++] = _Since_sep;
                    _Since_sep = 0;
                    _Saw_sep = true;
                    ++_First;
                    continue;
                }

                const char _Narrow = _Atoms._Rt_narrow(_Char);
                if (_Narrow == 0 || _Rt_atom_digit(_Narrow, _Base) < 0)
                    break;
                _Digits.push_back(_Narrow);
                ++_Since_sep;
                ++_First;
            }

            if (_First == _Last)
                _Err |= ios_base::eofbit;

            if (_Saw_sep)
            {
                /* Groups are recorded left to right; the check wants them from the right */
                size_t _Reversed[65];
                size_t _Count = 0;

                _Reversed[_Count++] = _Since_sep;
                for (size_t _Index = _Group_count; _Index > 0; --_Index)
                    _Reversed[_Count++] = _Groups[_Index - 1];
                if (_Since_sep == 0 || !_Rt_grouping_ok(_Atoms._Grouping, _Reversed, _Count))
                    _Grouping_bad = true;
            }
            return _First;
        }

        template <class _Ty>
        static iter_type
        _Rt_get_integer(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            _Ty &_Value)
        {
            string _Digits;
            bool _Negative;
            bool _Grouping_bad;
            int _Base;

            _First = _Rt_scan_integer(_First, _Last, _Stream, _Err, _Digits, _Negative, _Base, _Grouping_bad);
            if (_Digits.empty())
            {
                _Value = 0;
                _Err |= ios_base::failbit;
                return _First;
            }

            unsigned long long _Magnitude = 0;
            const from_chars_result _Parsed = from_chars(_Digits.data(), _Digits.data() + _Digits.size(), _Magnitude, _Base);
            const bool _Overflow = _Parsed.ec == errc::result_out_of_range;

            if constexpr (is_signed_v<_Ty>)
            {
                const unsigned long long _Max = static_cast<unsigned long long>(numeric_limits<_Ty>::max());
                if (_Overflow || _Magnitude > _Max + (_Negative ? 1 : 0))
                {
                    _Value = _Negative ? numeric_limits<_Ty>::min() : numeric_limits<_Ty>::max();
                    _Err |= ios_base::failbit;
                }
                else if (_Negative)
                {
                    _Value = static_cast<_Ty>(0 - static_cast<long long>(_Magnitude - 1) - 1);
                }
                else
                {
                    _Value = static_cast<_Ty>(_Magnitude);
                }
            }
            else
            {
                if (_Overflow || _Magnitude > static_cast<unsigned long long>(numeric_limits<_Ty>::max()))
                {
                    _Value = numeric_limits<_Ty>::max();
                    _Err |= ios_base::failbit;
                }
                else
                {
                    _Value = static_cast<_Ty>(_Negative ? static_cast<_Ty>(0) - static_cast<_Ty>(_Magnitude) : static_cast<_Ty>(_Magnitude));
                }
            }

            if (_Grouping_bad)
                _Err |= ios_base::failbit;
            return _First;
        }

        template <class _Ty>
        static iter_type
        _Rt_get_floating(
            iter_type _First,
            iter_type _Last,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            _Ty &_Value)
        {
            _Rt_atoms _Atoms;
            string _Text;
            size_t _Groups[64];
            size_t _Group_count = 0;
            size_t _Since_sep = 0;
            bool _Saw_sep = false;
            bool _Grouping_bad = false;
            bool _Hex = false;
            bool _Any_digit = false;

            _Rt_load_atoms(_Stream, _Atoms);

            if (_First != _Last)
            {
                const char _Char = _Atoms._Rt_narrow(*_First);
                if (_Char == '+' || _Char == '-')
                {
                    if (_Char == '-')
                        _Text.push_back('-');
                    ++_First;
                }
            }

            if (_First != _Last && _Atoms._Rt_narrow(*_First) == '0')
            {
                ++_First;
                if (_First != _Last && (_Atoms._Rt_narrow(*_First) == 'x' || _Atoms._Rt_narrow(*_First) == 'X'))
                {
                    _Hex = true;
                    ++_First;
                }
                else
                {
                    _Text.push_back('0');
                    _Any_digit = true;
                    ++_Since_sep;
                }
            }

            const int _Base = _Hex ? 16 : 10;

            /* Whole part, with separators */
            while (_First != _Last)
            {
                const _Elem _Char = *_First;

                if (!_Atoms._Grouping.empty() && _Char == _Atoms._Sep && !_Hex)
                {
                    if (_Since_sep == 0)
                    {
                        _Grouping_bad = true;
                        break;
                    }
                    if (_Group_count < 64)
                        _Groups[_Group_count++] = _Since_sep;
                    _Since_sep = 0;
                    _Saw_sep = true;
                    ++_First;
                    continue;
                }

                const char _Narrow = _Atoms._Rt_narrow(_Char);
                if (_Narrow == 0 || _Rt_atom_digit(_Narrow, _Base) < 0)
                    break;
                _Text.push_back(_Narrow);
                _Any_digit = true;
                ++_Since_sep;
                ++_First;
            }

            if (_First != _Last && *_First == _Atoms._Point)
            {
                _Text.push_back('.');
                ++_First;
                while (_First != _Last)
                {
                    const char _Narrow = _Atoms._Rt_narrow(*_First);
                    if (_Narrow == 0 || _Rt_atom_digit(_Narrow, _Base) < 0)
                        break;
                    _Text.push_back(_Narrow);
                    _Any_digit = true;
                    ++_First;
                }
            }

            /* Exponent: e for decimal, p for hex */
            if (_First != _Last && _Any_digit)
            {
                const _Elem _Char = *_First;
                const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());
                const char _Narrow = _Ctype.narrow(_Char, 0);
                const bool _Is_exp = _Hex ? (_Narrow == 'p' || _Narrow == 'P') : (_Narrow == 'e' || _Narrow == 'E');

                if (_Is_exp)
                {
                    _Text.push_back(_Hex ? 'p' : 'e');
                    ++_First;
                    if (_First != _Last)
                    {
                        const char _Sign = _Atoms._Rt_narrow(*_First);
                        if (_Sign == '+' || _Sign == '-')
                        {
                            _Text.push_back(_Sign);
                            ++_First;
                        }
                    }
                    while (_First != _Last)
                    {
                        const char _Digit = _Atoms._Rt_narrow(*_First);
                        if (_Digit < '0' || _Digit > '9')
                            break;
                        _Text.push_back(_Digit);
                        ++_First;
                    }
                }
            }

            if (_First == _Last)
                _Err |= ios_base::eofbit;

            if (_Saw_sep)
            {
                size_t _Reversed[65];
                size_t _Count = 0;

                _Reversed[_Count++] = _Since_sep;
                for (size_t _Index = _Group_count; _Index > 0; --_Index)
                    _Reversed[_Count++] = _Groups[_Index - 1];
                if (_Since_sep == 0 || !_Rt_grouping_ok(_Atoms._Grouping, _Reversed, _Count))
                    _Grouping_bad = true;
            }

            if (!_Any_digit && !_Hex)
            {
                _Value = 0;
                _Err |= ios_base::failbit;
                return _First;
            }
            if (_Hex && !_Any_digit)
            {
                /* "0x" alone reads as zero followed by an x */
                _Value = 0;
                _Err |= ios_base::failbit;
                return _First;
            }

            _Ty _Parsed = 0;
            const char *const _Begin = _Text.data();
            const char *const _End = _Begin + _Text.size();
            const chars_format _Format = _Hex ? chars_format::hex : chars_format::general;
            const from_chars_result _Result = from_chars(_Begin, _End, _Parsed, _Format);

            if (_Result.ec == errc::result_out_of_range)
            {
                const size_t _Exp_at = _Text.find_first_of("ep");
                const bool _Tiny = _Exp_at != string::npos && _Exp_at + 1 < _Text.size() && _Text[_Exp_at + 1] == '-';
                const bool _Neg = _Text[0] == '-';

                if (_Tiny)
                    _Value = _Neg ? -static_cast<_Ty>(0) : static_cast<_Ty>(0);
                else
                    _Value = _Neg ? -numeric_limits<_Ty>::max() : numeric_limits<_Ty>::max();
                _Err |= ios_base::failbit;
            }
            else if (_Result.ec != errc{} || _Result.ptr != _End)
            {
                _Value = 0;
                _Err |= ios_base::failbit;
            }
            else
            {
                _Value = _Parsed;
            }

            if (_Grouping_bad)
                _Err |= ios_base::failbit;
            return _First;
        }
    };

    template <class _Elem, class _InIt>
    locale::id num_get<_Elem, _InIt>::id;
}
