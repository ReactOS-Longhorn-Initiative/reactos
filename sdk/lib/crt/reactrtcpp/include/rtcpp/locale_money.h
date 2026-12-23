/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     moneypunct, money_get, money_put and messages
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/locale_core.h>
#include <rtcpp/locale_num.h>
#include <charconv>
#include <ios>
#include <iterator>
#include <string>

namespace std
{
    class money_base
    {
    public:
        enum part
        {
            none,
            space,
            symbol,
            sign,
            value
        };

        struct pattern
        {
            char field[4];
        };
    };

    template <class _Elem, bool _Intl = false>
    class moneypunct : public locale::facet, public money_base
    {
    public:
        using char_type = _Elem;
        using string_type = basic_string<_Elem>;

        explicit moneypunct(
            size_t _Refs = 0) : locale::facet(_Refs), _Decimal(static_cast<_Elem>('.')), _Thousands(static_cast<_Elem>(',')), _Frac(0)
        {
            _Negative.push_back(static_cast<_Elem>('-'));
            _Pos_format = { { symbol, sign, none, value } };
            _Neg_format = { { symbol, sign, none, value } };
        }

        _RTCPP_NODISCARD char_type decimal_point() const { return do_decimal_point(); }
        _RTCPP_NODISCARD char_type thousands_sep() const { return do_thousands_sep(); }
        _RTCPP_NODISCARD string grouping() const { return do_grouping(); }
        _RTCPP_NODISCARD string_type curr_symbol() const { return do_curr_symbol(); }
        _RTCPP_NODISCARD string_type positive_sign() const { return do_positive_sign(); }
        _RTCPP_NODISCARD string_type negative_sign() const { return do_negative_sign(); }
        _RTCPP_NODISCARD int frac_digits() const { return do_frac_digits(); }
        _RTCPP_NODISCARD pattern pos_format() const { return do_pos_format(); }
        _RTCPP_NODISCARD pattern neg_format() const { return do_neg_format(); }

        static locale::id id;
        static const bool intl = _Intl;

    protected:
        ~moneypunct() override = default;

        virtual char_type do_decimal_point() const { return _Decimal; }
        virtual char_type do_thousands_sep() const { return _Thousands; }
        virtual string do_grouping() const { return _Grouping; }
        virtual string_type do_curr_symbol() const { return _Symbol; }
        virtual string_type do_positive_sign() const { return _Positive; }
        virtual string_type do_negative_sign() const { return _Negative; }
        virtual int do_frac_digits() const { return _Frac; }
        virtual pattern do_pos_format() const { return _Pos_format; }
        virtual pattern do_neg_format() const { return _Neg_format; }

        _Elem _Decimal;
        _Elem _Thousands;
        string _Grouping;
        string_type _Symbol;
        string_type _Positive;
        string_type _Negative;
        int _Frac;
        pattern _Pos_format;
        pattern _Neg_format;
    };

    template <class _Elem, bool _Intl>
    locale::id moneypunct<_Elem, _Intl>::id;

    template <class _Elem, bool _Intl>
    const bool moneypunct<_Elem, _Intl>::intl;

    /* Patterns for LOCALE_ICURRENCY and LOCALE_INEGCURR; the parenthesized forms use "()" as the sign */
    inline money_base::pattern
    _Rt_money_positive_pattern(
        int _Code)
    {
        using _Mb = money_base;
        switch (_Code)
        {
        case 1:
            return { { _Mb::sign, _Mb::value, _Mb::symbol, _Mb::none } };
        case 2:
            return { { _Mb::sign, _Mb::symbol, _Mb::space, _Mb::value } };
        case 3:
            return { { _Mb::sign, _Mb::value, _Mb::space, _Mb::symbol } };
        default:
            return { { _Mb::sign, _Mb::symbol, _Mb::value, _Mb::none } };
        }
    }

    inline money_base::pattern
    _Rt_money_negative_pattern(
        int _Code,
        bool &_Parens)
    {
        using _Mb = money_base;

        _Parens = _Code == 0 || _Code == 4 || _Code == 14 || _Code == 15;
        switch (_Code)
        {
        case 0:
        case 1:
            return { { _Mb::sign, _Mb::symbol, _Mb::value, _Mb::none } };
        case 2:
            return { { _Mb::symbol, _Mb::sign, _Mb::value, _Mb::none } };
        case 3:
            return { { _Mb::symbol, _Mb::value, _Mb::sign, _Mb::none } };
        case 4:
        case 5:
            return { { _Mb::sign, _Mb::value, _Mb::symbol, _Mb::none } };
        case 6:
            return { { _Mb::value, _Mb::sign, _Mb::symbol, _Mb::none } };
        case 7:
            return { { _Mb::value, _Mb::symbol, _Mb::sign, _Mb::none } };
        case 8:
        case 15:
            return { { _Mb::sign, _Mb::value, _Mb::space, _Mb::symbol } };
        case 9:
        case 14:
            return { { _Mb::sign, _Mb::symbol, _Mb::space, _Mb::value } };
        case 10:
            return { { _Mb::value, _Mb::space, _Mb::symbol, _Mb::sign } };
        case 11:
            return { { _Mb::symbol, _Mb::space, _Mb::value, _Mb::sign } };
        case 12:
            return { { _Mb::symbol, _Mb::space, _Mb::sign, _Mb::value } };
        case 13:
            return { { _Mb::value, _Mb::sign, _Mb::space, _Mb::symbol } };
        default:
            return { { _Mb::sign, _Mb::symbol, _Mb::value, _Mb::none } };
        }
    }

    inline int
    _Rt_locale_int(
        const wstring &_Text,
        int _Default)
    {
        if (_Text.empty())
            return _Default;

        int _Value = 0;
        for (wchar_t _Char : _Text)
        {
            if (_Char < L'0' || _Char > L'9')
                break;
            _Value = _Value * 10 + (_Char - L'0');
        }
        return _Value;
    }

    template <class _Elem, bool _Intl = false>
    class moneypunct_byname : public moneypunct<_Elem, _Intl>
    {
    public:
        using pattern = money_base::pattern;
        using string_type = basic_string<_Elem>;

        explicit moneypunct_byname(
            const char *_Name,
            size_t _Refs = 0) : moneypunct<_Elem, _Intl>(_Refs)
        {
            const _Rt_locale_desc _Desc = _Rt_locale_lookup_or_throw(_Name);

            if (!_Desc._Lcid)
                return;

            const string_type _Point = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::mon_decimal_point));
            const string_type _Sep = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::mon_thousands_sep));
            bool _Parens = false;

            if (!_Point.empty())
                this->_Decimal = _Point[0];
            if (!_Sep.empty())
                this->_Thousands = _Sep[0];
            this->_Grouping = _Rt_locale_grouping(_Rt_locale_text(_Desc, _Rt_locale_item::mon_grouping));

            if (_Intl)
            {
                this->_Symbol = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::intl_currency_symbol));
                this->_Symbol.push_back(static_cast<_Elem>(' '));
                this->_Frac = _Rt_locale_int(_Rt_locale_text(_Desc, _Rt_locale_item::intl_frac_digits), 2);
            }
            else
            {
                this->_Symbol = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::currency_symbol));
                this->_Frac = _Rt_locale_int(_Rt_locale_text(_Desc, _Rt_locale_item::frac_digits), 2);
            }

            this->_Positive = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::positive_sign));
            this->_Pos_format = _Rt_money_positive_pattern(_Rt_locale_int(_Rt_locale_text(_Desc, _Rt_locale_item::currency_position), 0));
            this->_Neg_format = _Rt_money_negative_pattern(_Rt_locale_int(_Rt_locale_text(_Desc, _Rt_locale_item::negative_currency_format), 1), _Parens);
            if (_Parens)
            {
                this->_Negative.clear();
                this->_Negative.push_back(static_cast<_Elem>('('));
                this->_Negative.push_back(static_cast<_Elem>(')'));
            }
            else
            {
                const string_type _Minus = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::negative_sign));
                if (!_Minus.empty())
                    this->_Negative = _Minus;
            }
        }

        explicit moneypunct_byname(
            const string &_Name,
            size_t _Refs = 0) : moneypunct_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~moneypunct_byname() override = default;
    };

    template <class _Elem, class _InIt = istreambuf_iterator<_Elem>>
    class money_get : public locale::facet
    {
    public:
        using char_type = _Elem;
        using iter_type = _InIt;
        using string_type = basic_string<_Elem>;

        explicit money_get(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            bool _Intl,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long double &_Units) const
        {
            return do_get(_First, _Last, _Intl, _Stream, _Err, _Units);
        }

        iter_type
        get(
            iter_type _First,
            iter_type _Last,
            bool _Intl,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            string_type &_Digits) const
        {
            return do_get(_First, _Last, _Intl, _Stream, _Err, _Digits);
        }

        static locale::id id;

    protected:
        ~money_get() override = default;

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            bool _Intl,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            long double &_Units) const
        {
            string _Digits;
            bool _Negative = false;

            _First = _Rt_parse(_First, _Last, _Intl, _Stream, _Err, _Digits, _Negative);
            if (!(_Err & ios_base::failbit))
            {
                double _Value = 0;
                from_chars(_Digits.data(), _Digits.data() + _Digits.size(), _Value);
                _Units = _Negative ? -static_cast<long double>(_Value) : static_cast<long double>(_Value);
            }
            return _First;
        }

        virtual iter_type
        do_get(
            iter_type _First,
            iter_type _Last,
            bool _Intl,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            string_type &_Result) const
        {
            string _Digits;
            bool _Negative = false;

            _First = _Rt_parse(_First, _Last, _Intl, _Stream, _Err, _Digits, _Negative);
            if (!(_Err & ios_base::failbit))
            {
                const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());

                _Result.clear();
                if (_Negative)
                    _Result.push_back(_Ctype.widen('-'));
                for (char _Char : _Digits)
                    _Result.push_back(_Ctype.widen(_Char));
            }
            return _First;
        }

    private:
        struct _Rt_punct
        {
            _Elem _Decimal;
            _Elem _Thousands;
            string _Grouping;
            string_type _Symbol;
            string_type _Positive;
            string_type _Negative;
            int _Frac;
            money_base::pattern _Format;
        };

        template <bool _Is_intl>
        static void
        _Rt_load_punct(
            const locale &_Loc,
            _Rt_punct &_Punct)
        {
            const moneypunct<_Elem, _Is_intl> &_Facet = use_facet<moneypunct<_Elem, _Is_intl>>(_Loc);

            _Punct._Decimal = _Facet.decimal_point();
            _Punct._Thousands = _Facet.thousands_sep();
            _Punct._Grouping = _Facet.grouping();
            _Punct._Symbol = _Facet.curr_symbol();
            _Punct._Positive = _Facet.positive_sign();
            _Punct._Negative = _Facet.negative_sign();
            _Punct._Frac = _Facet.frac_digits();
            _Punct._Format = _Facet.neg_format();
        }

        /* Digits come back without sign or separators, scaled by frac_digits, leading zeros removed */
        static iter_type
        _Rt_parse(
            iter_type _First,
            iter_type _Last,
            bool _Intl,
            ios_base &_Stream,
            ios_base::iostate &_Err,
            string &_Digits,
            bool &_Negative)
        {
            const locale _Loc = _Stream.getloc();
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Loc);
            _Rt_punct _Punct;
            const string_type *_Sign = nullptr;
            bool _Failed = false;
            size_t _Groups[64];
            size_t _Group_count = 0;
            size_t _Since_sep = 0;
            bool _Saw_sep = false;
            string _Whole;
            string _Fraction;

            if (_Intl)
                _Rt_load_punct<true>(_Loc, _Punct);
            else
                _Rt_load_punct<false>(_Loc, _Punct);

            for (int _Part = 0; _Part < 4 && !_Failed; ++_Part)
            {
                switch (_Punct._Format.field[_Part])
                {
                case money_base::symbol:
                {
                    const bool _Required = (_Stream.flags() & ios_base::showbase) != 0;
                    if (_Punct._Symbol.empty())
                        break;
                    if (!_Required && (_First == _Last || *_First != _Punct._Symbol[0]))
                        break;
                    for (size_t _Index = 0; _Index < _Punct._Symbol.size(); ++_Index)
                    {
                        if (_First == _Last || *_First != _Punct._Symbol[_Index])
                        {
                            _Failed = true;
                            break;
                        }
                        ++_First;
                    }
                    break;
                }
                case money_base::sign:
                    if (_First != _Last && !_Punct._Negative.empty() && *_First == _Punct._Negative[0])
                    {
                        _Sign = &_Punct._Negative;
                        _Negative = true;
                        ++_First;
                    }
                    else if (_First != _Last && !_Punct._Positive.empty() && *_First == _Punct._Positive[0])
                    {
                        _Sign = &_Punct._Positive;
                        ++_First;
                    }
                    else if (_Punct._Positive.empty())
                    {
                        _Sign = &_Punct._Positive;
                    }
                    else if (_Punct._Negative.empty())
                    {
                        _Sign = &_Punct._Negative;
                        _Negative = true;
                    }
                    else
                    {
                        _Failed = true;
                    }
                    break;
                case money_base::value:
                    while (_First != _Last)
                    {
                        const _Elem _Char = *_First;
                        if (_Ctype.is(ctype_base::digit, _Char))
                        {
                            _Whole.push_back(_Ctype.narrow(_Char, '0'));
                            ++_Since_sep;
                        }
                        else if (!_Punct._Grouping.empty() && _Char == _Punct._Thousands && _Since_sep > 0)
                        {
                            if (_Group_count < 64)
                                _Groups[_Group_count++] = _Since_sep;
                            _Since_sep = 0;
                            _Saw_sep = true;
                        }
                        else
                        {
                            break;
                        }
                        ++_First;
                    }
                    if (_First != _Last && _Punct._Frac > 0 && *_First == _Punct._Decimal)
                    {
                        ++_First;
                        while (_First != _Last && _Ctype.is(ctype_base::digit, *_First))
                        {
                            _Fraction.push_back(_Ctype.narrow(*_First, '0'));
                            ++_First;
                        }
                    }
                    if (_Whole.empty() && _Fraction.empty())
                        _Failed = true;
                    break;
                case money_base::space:
                    if (_First == _Last || !_Ctype.is(ctype_base::space, *_First))
                    {
                        _Failed = true;
                        break;
                    }
                    [[fallthrough]];
                case money_base::none:
                    if (_Part < 3)
                    {
                        while (_First != _Last && _Ctype.is(ctype_base::space, *_First))
                            ++_First;
                    }
                    break;
                default:
                    break;
                }
            }

            /* The rest of a multi character sign comes after everything else */
            if (!_Failed && _Sign && _Sign->size() > 1)
            {
                for (size_t _Index = 1; _Index < _Sign->size(); ++_Index)
                {
                    if (_First == _Last || *_First != (*_Sign)[_Index])
                    {
                        _Failed = true;
                        break;
                    }
                    ++_First;
                }
            }

            if (!_Failed && _Saw_sep)
            {
                size_t _Reversed[65];
                size_t _Count = 0;

                _Reversed[_Count++] = _Since_sep;
                for (size_t _Index = _Group_count; _Index > 0; --_Index)
                    _Reversed[_Count++] = _Groups[_Index - 1];
                if (_Since_sep == 0 || !_Rt_grouping_ok(_Punct._Grouping, _Reversed, _Count))
                    _Failed = true;
            }

            if (_First == _Last)
                _Err |= ios_base::eofbit;
            if (_Failed)
            {
                _Err |= ios_base::failbit;
                return _First;
            }

            if (static_cast<int>(_Fraction.size()) > _Punct._Frac)
                _Fraction.resize(static_cast<size_t>(_Punct._Frac));
            while (static_cast<int>(_Fraction.size()) < _Punct._Frac)
                _Fraction.push_back('0');
            _Digits = _Whole + _Fraction;

            size_t _Lead = 0;
            while (_Lead + 1 < _Digits.size() && _Digits[_Lead] == '0')
                ++_Lead;
            _Digits.erase(0, _Lead);
            if (_Digits.empty())
                _Digits = "0";
            if (_Digits == "0")
                _Negative = false;
            return _First;
        }
    };

    template <class _Elem, class _InIt>
    locale::id money_get<_Elem, _InIt>::id;

    template <class _Elem, class _OutIt = ostreambuf_iterator<_Elem>>
    class money_put : public locale::facet
    {
    public:
        using char_type = _Elem;
        using iter_type = _OutIt;
        using string_type = basic_string<_Elem>;

        explicit money_put(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        iter_type
        put(
            iter_type _Dest,
            bool _Intl,
            ios_base &_Stream,
            char_type _Fill,
            long double _Units) const
        {
            return do_put(_Dest, _Intl, _Stream, _Fill, _Units);
        }

        iter_type
        put(
            iter_type _Dest,
            bool _Intl,
            ios_base &_Stream,
            char_type _Fill,
            const string_type &_Digits) const
        {
            return do_put(_Dest, _Intl, _Stream, _Fill, _Digits);
        }

        static locale::id id;

    protected:
        ~money_put() override = default;

        virtual iter_type
        do_put(
            iter_type _Dest,
            bool _Intl,
            ios_base &_Stream,
            char_type _Fill,
            long double _Units) const
        {
            char _Text[400];
            const double _Rounded = static_cast<double>(_Units);
            const to_chars_result _Result = to_chars(_Text, _Text + sizeof(_Text), _Rounded, chars_format::fixed, 0);
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Stream.getloc());
            string_type _Digits;

            for (const char *_Char = _Text; _Char != _Result.ptr; ++_Char)
                _Digits.push_back(_Ctype.widen(*_Char));
            return do_put(_Dest, _Intl, _Stream, _Fill, _Digits);
        }

        virtual iter_type
        do_put(
            iter_type _Dest,
            bool _Intl,
            ios_base &_Stream,
            char_type _Fill,
            const string_type &_Digits) const
        {
            const locale _Loc = _Stream.getloc();
            const ctype<_Elem> &_Ctype = use_facet<ctype<_Elem>>(_Loc);
            _Elem _Decimal;
            _Elem _Thousands;
            string _Grouping;
            string_type _Symbol;
            string_type _Sign;
            int _Frac;
            money_base::pattern _Format;
            size_t _At = 0;
            bool _Negative = false;

            if (!_Digits.empty() && _Digits[0] == _Ctype.widen('-'))
            {
                _Negative = true;
                _At = 1;
            }
            if (_Intl)
                _Rt_load<true>(_Loc, _Negative, _Decimal, _Thousands, _Grouping, _Symbol, _Sign, _Frac, _Format);
            else
                _Rt_load<false>(_Loc, _Negative, _Decimal, _Thousands, _Grouping, _Symbol, _Sign, _Frac, _Format);

            /* Only the leading run of digits counts */
            string_type _Raw;
            for (; _At < _Digits.size() && _Ctype.is(ctype_base::digit, _Digits[_At]); ++_At)
                _Raw.push_back(_Digits[_At]);

            const _Elem _Zero = _Ctype.widen('0');
            const size_t _Frac_count = _Frac > 0 ? static_cast<size_t>(_Frac) : 0;
            while (_Raw.size() < _Frac_count + 1)
                _Raw.insert(_Raw.begin(), _Zero);

            const size_t _Whole_count = _Raw.size() - _Frac_count;
            string_type _Value;
            if (!_Grouping.empty() && _Whole_count > 1)
            {
                bool *_Marks = new bool[_Whole_count];
                _Rt_group_marks(_Grouping, _Whole_count, _Marks);
                for (size_t _Index = 0; _Index < _Whole_count; ++_Index)
                {
                    if (_Marks[_Index])
                        _Value.push_back(_Thousands);
                    _Value.push_back(_Raw[_Index]);
                }
                delete[] _Marks;
            }
            else
            {
                _Value.assign(_Raw, 0, _Whole_count);
            }
            if (_Frac_count)
            {
                _Value.push_back(_Decimal);
                _Value.append(_Raw, _Whole_count, _Frac_count);
            }

            /* Assemble the parts; padding goes where the pattern has space or none when internal */
            string_type _Out;
            size_t _Pad_at = string_type::npos;
            const bool _Showbase = (_Stream.flags() & ios_base::showbase) != 0;

            for (int _Part = 0; _Part < 4; ++_Part)
            {
                switch (_Format.field[_Part])
                {
                case money_base::symbol:
                    if (_Showbase)
                        _Out += _Symbol;
                    break;
                case money_base::sign:
                    if (!_Sign.empty())
                        _Out.push_back(_Sign[0]);
                    break;
                case money_base::value:
                    _Out += _Value;
                    break;
                case money_base::space:
                    _Pad_at = _Out.size();
                    _Out.push_back(_Fill);
                    break;
                case money_base::none:
                    _Pad_at = _Out.size();
                    break;
                default:
                    break;
                }
            }
            if (_Sign.size() > 1)
                _Out.append(_Sign, 1, string_type::npos);

            const streamsize _Width = _Stream.width();
            if (_Width > 0 && static_cast<size_t>(_Width) > _Out.size())
            {
                const size_t _Pad = static_cast<size_t>(_Width) - _Out.size();
                const ios_base::fmtflags _Adjust = _Stream.flags() & ios_base::adjustfield;

                if (_Adjust == ios_base::left)
                    _Out.append(_Pad, _Fill);
                else if (_Adjust == ios_base::internal && _Pad_at != string_type::npos)
                    _Out.insert(_Pad_at, _Pad, _Fill);
                else
                    _Out.insert(0, _Pad, _Fill);
            }
            _Stream.width(0);

            for (_Elem _Char : _Out)
            {
                *_Dest = _Char;
                ++_Dest;
            }
            return _Dest;
        }

    private:
        template <bool _Is_intl>
        static void
        _Rt_load(
            const locale &_Loc,
            bool _Negative,
            _Elem &_Decimal,
            _Elem &_Thousands,
            string &_Grouping,
            string_type &_Symbol,
            string_type &_Sign,
            int &_Frac,
            money_base::pattern &_Format)
        {
            const moneypunct<_Elem, _Is_intl> &_Facet = use_facet<moneypunct<_Elem, _Is_intl>>(_Loc);

            _Decimal = _Facet.decimal_point();
            _Thousands = _Facet.thousands_sep();
            _Grouping = _Facet.grouping();
            _Symbol = _Facet.curr_symbol();
            _Sign = _Negative ? _Facet.negative_sign() : _Facet.positive_sign();
            _Frac = _Facet.frac_digits();
            _Format = _Negative ? _Facet.neg_format() : _Facet.pos_format();
        }
    };

    template <class _Elem, class _OutIt>
    locale::id money_put<_Elem, _OutIt>::id;

    /* messages: catalogs are not supported, so open fails and get returns the default text */

    class messages_base
    {
    public:
        using catalog = int;
    };

    template <class _Elem>
    class messages : public locale::facet, public messages_base
    {
    public:
        using char_type = _Elem;
        using string_type = basic_string<_Elem>;

        explicit messages(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        _RTCPP_NODISCARD catalog
        open(
            const string &_Name,
            const locale &_Loc) const
        {
            return do_open(_Name, _Loc);
        }

        _RTCPP_NODISCARD string_type
        get(
            catalog _Cat,
            int _Set,
            int _Msgid,
            const string_type &_Default) const
        {
            return do_get(_Cat, _Set, _Msgid, _Default);
        }

        void
        close(
            catalog _Cat) const
        {
            do_close(_Cat);
        }

        static locale::id id;

    protected:
        ~messages() override = default;

        virtual catalog
        do_open(
            const string &,
            const locale &) const
        {
            return -1;
        }

        virtual string_type
        do_get(
            catalog,
            int,
            int,
            const string_type &_Default) const
        {
            return _Default;
        }

        virtual void
        do_close(
            catalog) const
        {
        }
    };

    template <class _Elem>
    locale::id messages<_Elem>::id;

    template <class _Elem>
    class messages_byname : public messages<_Elem>
    {
    public:
        using catalog = messages_base::catalog;
        using string_type = basic_string<_Elem>;

        explicit messages_byname(
            const char *_Name,
            size_t _Refs = 0) : messages<_Elem>(_Refs)
        {
            (void)_Rt_locale_lookup_or_throw(_Name);
        }

        explicit messages_byname(
            const string &_Name,
            size_t _Refs = 0) : messages_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~messages_byname() override = default;
    };
}
