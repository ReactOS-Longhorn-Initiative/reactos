/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Regular expression parser, program and backtracking matcher behind <regex>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace std
{
    namespace regex_constants
    {
        enum syntax_option_type : unsigned int
        {
            icase = 0x0001,
            nosubs = 0x0002,
            optimize = 0x0004,
            collate = 0x0008,
            ECMAScript = 0x0010,
            basic = 0x0020,
            extended = 0x0040,
            awk = 0x0080,
            grep = 0x0100,
            egrep = 0x0200,
            multiline = 0x0400
        };

        enum match_flag_type : unsigned int
        {
            match_default = 0,
            match_not_bol = 0x0001,
            match_not_eol = 0x0002,
            match_not_bow = 0x0004,
            match_not_eow = 0x0008,
            match_any = 0x0010,
            match_not_null = 0x0020,
            match_continuous = 0x0040,
            match_prev_avail = 0x0080,
            format_default = 0,
            format_sed = 0x0100,
            format_no_copy = 0x0200,
            format_first_only = 0x0400
        };

        enum error_type
        {
            error_collate = 1,
            error_ctype,
            error_escape,
            error_backref,
            error_brack,
            error_paren,
            error_brace,
            error_badbrace,
            error_range,
            error_space,
            error_badrepeat,
            error_complexity,
            error_stack
        };

        _RTCPP_NODISCARD constexpr syntax_option_type
        operator&(
            syntax_option_type _Left,
            syntax_option_type _Right) noexcept
        {
            return static_cast<syntax_option_type>(static_cast<unsigned int>(_Left) & static_cast<unsigned int>(_Right));
        }

        _RTCPP_NODISCARD constexpr syntax_option_type
        operator|(
            syntax_option_type _Left,
            syntax_option_type _Right) noexcept
        {
            return static_cast<syntax_option_type>(static_cast<unsigned int>(_Left) | static_cast<unsigned int>(_Right));
        }

        _RTCPP_NODISCARD constexpr syntax_option_type
        operator^(
            syntax_option_type _Left,
            syntax_option_type _Right) noexcept
        {
            return static_cast<syntax_option_type>(static_cast<unsigned int>(_Left) ^ static_cast<unsigned int>(_Right));
        }

        _RTCPP_NODISCARD constexpr syntax_option_type
        operator~(
            syntax_option_type _Value) noexcept
        {
            return static_cast<syntax_option_type>(~static_cast<unsigned int>(_Value) & 0x07FFu);
        }

        constexpr syntax_option_type &
        operator&=(
            syntax_option_type &_Left,
            syntax_option_type _Right) noexcept
        {
            return _Left = _Left & _Right;
        }

        constexpr syntax_option_type &
        operator|=(
            syntax_option_type &_Left,
            syntax_option_type _Right) noexcept
        {
            return _Left = _Left | _Right;
        }

        constexpr syntax_option_type &
        operator^=(
            syntax_option_type &_Left,
            syntax_option_type _Right) noexcept
        {
            return _Left = _Left ^ _Right;
        }

        _RTCPP_NODISCARD constexpr match_flag_type
        operator&(
            match_flag_type _Left,
            match_flag_type _Right) noexcept
        {
            return static_cast<match_flag_type>(static_cast<unsigned int>(_Left) & static_cast<unsigned int>(_Right));
        }

        _RTCPP_NODISCARD constexpr match_flag_type
        operator|(
            match_flag_type _Left,
            match_flag_type _Right) noexcept
        {
            return static_cast<match_flag_type>(static_cast<unsigned int>(_Left) | static_cast<unsigned int>(_Right));
        }

        _RTCPP_NODISCARD constexpr match_flag_type
        operator^(
            match_flag_type _Left,
            match_flag_type _Right) noexcept
        {
            return static_cast<match_flag_type>(static_cast<unsigned int>(_Left) ^ static_cast<unsigned int>(_Right));
        }

        _RTCPP_NODISCARD constexpr match_flag_type
        operator~(
            match_flag_type _Value) noexcept
        {
            return static_cast<match_flag_type>(~static_cast<unsigned int>(_Value) & 0x07FFu);
        }

        constexpr match_flag_type &
        operator&=(
            match_flag_type &_Left,
            match_flag_type _Right) noexcept
        {
            return _Left = _Left & _Right;
        }

        constexpr match_flag_type &
        operator|=(
            match_flag_type &_Left,
            match_flag_type _Right) noexcept
        {
            return _Left = _Left | _Right;
        }

        constexpr match_flag_type &
        operator^=(
            match_flag_type &_Left,
            match_flag_type _Right) noexcept
        {
            return _Left = _Left ^ _Right;
        }
    }

    _RTCPP_NODISCARD inline const char *
    _Rt_regex_message(
        regex_constants::error_type _Code) noexcept
    {
        switch (_Code)
        {
        case regex_constants::error_collate:
            return "regex_error: invalid collating element name";
        case regex_constants::error_ctype:
            return "regex_error: invalid character class name";
        case regex_constants::error_escape:
            return "regex_error: invalid escape or trailing escape";
        case regex_constants::error_backref:
            return "regex_error: invalid back reference";
        case regex_constants::error_brack:
            return "regex_error: mismatched [ and ]";
        case regex_constants::error_paren:
            return "regex_error: mismatched ( and )";
        case regex_constants::error_brace:
            return "regex_error: mismatched { and }";
        case regex_constants::error_badbrace:
            return "regex_error: invalid range in a {} expression";
        case regex_constants::error_range:
            return "regex_error: invalid character range";
        case regex_constants::error_space:
            return "regex_error: not enough memory to build the expression";
        case regex_constants::error_badrepeat:
            return "regex_error: repeat not preceded by a valid expression";
        case regex_constants::error_complexity:
            return "regex_error: match attempt too complex";
        case regex_constants::error_stack:
            return "regex_error: not enough memory to finish the match";
        default:
            return "regex_error";
        }
    }

    class regex_error : public runtime_error
    {
    public:
        explicit regex_error(
            regex_constants::error_type _Code) : runtime_error(_Rt_regex_message(_Code)), _Error(_Code)
        {
        }

        _RTCPP_NODISCARD regex_constants::error_type code() const { return _Error; }

    private:
        regex_constants::error_type _Error;
    };

    /* Defined in src/regex.cpp, so the header stays usable without exceptions */
    _RTCPP_NORETURN void
    _Rt_throw_regex_error(
        regex_constants::error_type _Code);

    inline constexpr size_t _Rt_rx_infinite = static_cast<size_t>(-1);

    /* Nesting deeper than this throws error_stack, which keeps every recursion on the real stack short */
    inline constexpr int _Rt_rx_max_depth = 256;

    /* Instruction count above which a pattern is refused with error_space */
    inline constexpr size_t _Rt_rx_max_code = 1000000;

    /* Backtracking entries kept before a match gives up with error_stack */
    inline constexpr size_t _Rt_rx_max_stack = 4000000;

    /* Unsigned code unit of a character, used for ranges and the class bitmap */
    template <class _Elem>
    _RTCPP_NODISCARD constexpr unsigned long
    _Rt_rx_code(
        _Elem _Char) noexcept
    {
        return static_cast<unsigned long>(static_cast<make_unsigned_t<_Elem>>(_Char));
    }

    template <class _Elem>
    _RTCPP_NODISCARD constexpr bool
    _Rt_rx_line_end(
        _Elem _Char) noexcept
    {
        const unsigned long _Code = _Rt_rx_code(_Char);

        if (_Code == 10 || _Code == 13)
            return true;
        if constexpr (sizeof(_Elem) > 1)
            return _Code == 0x2028 || _Code == 0x2029;
        else
            return false;
    }

    /* Bracket expression */
    template <class _Elem, class _Traits>
    struct _Rt_rx_class
    {
        using _String = typename _Traits::string_type;
        using _Mask = typename _Traits::char_class_type;

        bool _Negate = false;
        vector<_Elem> _Chars;
        vector<pair<_Elem, _Elem>> _Ranges;
        vector<pair<_String, _String>> _Collate_ranges;
        _Mask _Classes{};
        vector<_Mask> _Negated_classes;
        vector<_String> _Equivalents;
        unsigned char _Bits[32] = {};

        _RTCPP_NODISCARD bool
        _Rt_test_slow(
            const _Traits &_Tr,
            _Elem _Char,
            bool _Icase) const
        {
            const _Elem _Translated = _Icase ? _Tr.translate_nocase(_Char) : _Tr.translate(_Char);
            bool _Hit = false;

            for (const _Elem &_Item : _Chars)
            {
                if (_Item == _Translated)
                {
                    _Hit = true;
                    break;
                }
            }

            if (!_Hit && !_Ranges.empty())
            {
                const unsigned long _Raw = _Rt_rx_code(_Char);
                const unsigned long _Folded = _Rt_rx_code(_Translated);

                for (const pair<_Elem, _Elem> &_Range : _Ranges)
                {
                    const unsigned long _Low = _Rt_rx_code(_Range.first);
                    const unsigned long _High = _Rt_rx_code(_Range.second);

                    if ((_Raw >= _Low && _Raw <= _High) || (_Folded >= _Low && _Folded <= _High))
                    {
                        _Hit = true;
                        break;
                    }
                    if (_Icase)
                    {
                        const unsigned long _Low_folded = _Rt_rx_code(_Tr.translate_nocase(_Range.first));
                        const unsigned long _High_folded = _Rt_rx_code(_Tr.translate_nocase(_Range.second));
                        if (_Low_folded <= _High_folded && _Folded >= _Low_folded && _Folded <= _High_folded)
                        {
                            _Hit = true;
                            break;
                        }
                    }
                }
            }

            if (!_Hit && !_Collate_ranges.empty())
            {
                const _String _Key = _Tr.transform(&_Translated, &_Translated + 1);

                for (const pair<_String, _String> &_Range : _Collate_ranges)
                {
                    if (!(_Key < _Range.first) && !(_Range.second < _Key))
                    {
                        _Hit = true;
                        break;
                    }
                }
            }

            if (!_Hit && _Classes != _Mask() && _Tr.isctype(_Char, _Classes))
                _Hit = true;

            if (!_Hit)
            {
                for (const _Mask &_Class : _Negated_classes)
                {
                    if (!_Tr.isctype(_Char, _Class))
                    {
                        _Hit = true;
                        break;
                    }
                }
            }

            if (!_Hit && !_Equivalents.empty())
            {
                const _String _Key = _Tr.transform_primary(&_Char, &_Char + 1);

                for (const _String &_Item : _Equivalents)
                {
                    if (_Item == _Key)
                    {
                        _Hit = true;
                        break;
                    }
                }
            }
            return _Hit != _Negate;
        }

        /* Caches the answer for every code unit below 256 */
        void
        _Rt_fill_bits(
            const _Traits &_Tr,
            bool _Icase)
        {
            for (unsigned int _Code = 0; _Code < 256; ++_Code)
            {
                if (_Rt_test_slow(_Tr, static_cast<_Elem>(_Code), _Icase))
                    _Bits[_Code >> 3] = static_cast<unsigned char>(_Bits[_Code >> 3] | (1u << (_Code & 7)));
            }
        }

        _RTCPP_NODISCARD bool
        _Rt_test(
            const _Traits &_Tr,
            _Elem _Char,
            bool _Icase) const
        {
            const unsigned long _Code = _Rt_rx_code(_Char);

            if (_Code < 256)
                return (_Bits[_Code >> 3] >> (_Code & 7)) & 1;
            return _Rt_test_slow(_Tr, _Char, _Icase);
        }
    };

    template <class _Elem>
    struct _Rt_rx_node
    {
        enum _Kind : unsigned char
        {
            _Empty,
            _Char,
            _Any,
            _Class,
            _Concat,
            _Alt,
            _Group,
            _Repeat,
            _Bol,
            _Eol,
            _Word,
            _Backref,
            _Look
        };

        explicit _Rt_rx_node(
            _Kind _New_type) : _Type(_New_type)
        {
        }

        _Kind _Type;

        /* Capturing for a group, greedy for a repeat, negated for a word boundary or lookahead */
        bool _Flag = false;
        _Elem _Ch = _Elem();
        int _Index = 0;
        size_t _Min = 0;
        size_t _Max = 0;
        int _Group_first = 0;
        int _Group_last = 0;
        vector<unique_ptr<_Rt_rx_node>> _Kids;
    };

    enum class _Rt_rx_op : unsigned char
    {
        _Char,
        _Any,
        _Class,
        _Split,
        _Jump,
        _Save,
        _Bol,
        _Eol,
        _Word,
        _Backref,
        _Look,
        _Look_end,
        _Mark,
        _Check,
        _Clear,
        _Repeat,
        _Match
    };

    template <class _Elem>
    struct _Rt_rx_inst
    {
        _Rt_rx_op _Op;
        bool _Flag;
        _Elem _Ch;
        int _X;
        int _Y;
        size_t _Min;
        size_t _Max;
    };

    template <class _Elem, class _Traits>
    struct _Rt_rx_program
    {
        vector<_Rt_rx_inst<_Elem>> _Code;
        vector<_Rt_rx_class<_Elem, _Traits>> _Classes;
        unsigned int _Marks = 0;
        int _Registers = 0;
        bool _Icase = false;
        bool _Collate = false;
        bool _Ecma = true;
        bool _Multiline = false;
        typename _Traits::char_class_type _Word_class{};

        /* Every match starts with this literal, which lets the search skip ahead */
        bool _Has_first = false;
        _Elem _First = _Elem();
    };

    template <class _Elem, class _Traits>
    class _Rt_rx_parser
    {
    public:
        using _Node = _Rt_rx_node<_Elem>;
        using _Ptr = unique_ptr<_Node>;
        using _Program = _Rt_rx_program<_Elem, _Traits>;
        using _Set = _Rt_rx_class<_Elem, _Traits>;
        using _String = typename _Traits::string_type;
        using _Mask = typename _Traits::char_class_type;

        _Rt_rx_parser(
            const _Elem *_First,
            const _Elem *_Last,
            const _Traits &_Tr_ref,
            regex_constants::syntax_option_type _Flags,
            _Program &_Prog_ref) : _Pos(_First), _End(_Last), _Tr(_Tr_ref), _Prog(_Prog_ref)
        {
            _Icase = (_Flags & regex_constants::icase) != 0;
            _Nosubs = (_Flags & regex_constants::nosubs) != 0;
            _Collate = (_Flags & regex_constants::collate) != 0;

            if (_Flags & regex_constants::basic)
                _Grammar = regex_constants::basic;
            else if (_Flags & regex_constants::extended)
                _Grammar = regex_constants::extended;
            else if (_Flags & regex_constants::awk)
                _Grammar = regex_constants::awk;
            else if (_Flags & regex_constants::grep)
                _Grammar = regex_constants::grep;
            else if (_Flags & regex_constants::egrep)
                _Grammar = regex_constants::egrep;
            else
                _Grammar = regex_constants::ECMAScript;

            _Prog._Icase = _Icase;
            _Prog._Collate = _Collate;
            _Prog._Ecma = _Grammar == regex_constants::ECMAScript;
            _Prog._Multiline = _Prog._Ecma && (_Flags & regex_constants::multiline) != 0;
            const _Elem _Word_name[] = { static_cast<_Elem>('w') };
            _Prog._Word_class = _Tr.lookup_classname(_Word_name, _Word_name + 1, false);
        }

        _Ptr
        _Rt_parse()
        {
            _Ptr _Tree;

            if (_Grammar == regex_constants::grep || _Grammar == regex_constants::egrep)
            {
                /* Each line of the pattern is an alternative */
                _Ptr _Alt = _Rt_make(_Node::_Alt);
                const _Elem *const _Whole_end = _End;

                for (;;)
                {
                    const _Elem *_Line_end = _Pos;
                    while (_Line_end != _Whole_end && *_Line_end != static_cast<_Elem>('\n'))
                        ++_Line_end;

                    _End = _Line_end;
                    _Alt->_Kids.push_back(_Grammar == regex_constants::grep ? _Rt_bre(false) : _Rt_ere_disjunction(false));
                    if (_Pos != _End)
                        _Rt_fail(regex_constants::error_paren);
                    if (_Line_end == _Whole_end)
                        break;
                    _Pos = _Line_end + 1;
                }
                _End = _Whole_end;
                _Tree = _Rt_simplify(std::move(_Alt));
            }
            else if (_Grammar == regex_constants::basic)
            {
                _Tree = _Rt_bre(false);
            }
            else if (_Grammar == regex_constants::ECMAScript)
            {
                _Tree = _Rt_es_disjunction();
            }
            else
            {
                _Tree = _Rt_ere_disjunction(false);
            }

            if (_Pos != _End)
                _Rt_fail(regex_constants::error_paren);
            if (_Max_backref > _Groups)
                _Rt_fail(regex_constants::error_backref);
            _Prog._Marks = _Groups;
            return _Tree;
        }

    private:
        _RTCPP_NORETURN void
        _Rt_fail(
            regex_constants::error_type _Code)
        {
            _Rt_throw_regex_error(_Code);
        }

        static _Ptr
        _Rt_make(
            typename _Node::_Kind _Type)
        {
            return _Ptr(new _Node(_Type));
        }

        _Ptr
        _Rt_make_char(
            _Elem _Char)
        {
            _Ptr _Result = _Rt_make(_Node::_Char);
            _Result->_Ch = _Icase ? _Tr.translate_nocase(_Char) : _Tr.translate(_Char);
            return _Result;
        }

        static _Ptr
        _Rt_simplify(
            _Ptr _Tree)
        {
            if ((_Tree->_Type == _Node::_Concat || _Tree->_Type == _Node::_Alt) && _Tree->_Kids.size() == 1)
                return std::move(_Tree->_Kids[0]);
            if (_Tree->_Type == _Node::_Concat && _Tree->_Kids.empty())
                return _Rt_make(_Node::_Empty);
            return _Tree;
        }

        _RTCPP_NODISCARD bool
        _Rt_at(
            char _Char) const
        {
            return _Pos != _End && *_Pos == static_cast<_Elem>(_Char);
        }

        _RTCPP_NODISCARD bool
        _Rt_at2(
            char _First,
            char _Second) const
        {
            return _Pos != _End && _End - _Pos >= 2 && _Pos[0] == static_cast<_Elem>(_First) && _Pos[1] == static_cast<_Elem>(_Second);
        }

        void
        _Rt_enter()
        {
            if (++_Depth > _Rt_rx_max_depth)
                _Rt_fail(regex_constants::error_stack);
        }

        void _Rt_leave() noexcept { --_Depth; }

        int
        _Rt_digit(
            _Elem _Char,
            int _Radix) const
        {
            return _Tr.value(_Char, _Radix);
        }

        /* Reads {m}, {m,} or {m,n} after the opening brace; BRE closes it with a backslash */
        void
        _Rt_interval(
            bool _Escaped_close,
            size_t &_Min,
            size_t &_Max)
        {
            size_t _Count = 0;
            bool _Any = false;

            while (_Pos != _End && _Rt_digit(*_Pos, 10) >= 0)
            {
                _Count = _Count * 10 + static_cast<size_t>(_Rt_digit(*_Pos, 10));
                if (_Count > 100000)
                    _Rt_fail(regex_constants::error_badbrace);
                _Any = true;
                ++_Pos;
            }
            if (!_Any)
                _Rt_fail(_Pos == _End ? regex_constants::error_brace : regex_constants::error_badbrace);
            _Min = _Count;
            _Max = _Count;

            if (_Rt_at(','))
            {
                ++_Pos;
                _Count = 0;
                _Any = false;
                while (_Pos != _End && _Rt_digit(*_Pos, 10) >= 0)
                {
                    _Count = _Count * 10 + static_cast<size_t>(_Rt_digit(*_Pos, 10));
                    if (_Count > 100000)
                        _Rt_fail(regex_constants::error_badbrace);
                    _Any = true;
                    ++_Pos;
                }
                _Max = _Any ? _Count : _Rt_rx_infinite;
            }

            if (_Escaped_close)
            {
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_brace);
                if (!_Rt_at2('\\', '}'))
                    _Rt_fail(regex_constants::error_badbrace);
                _Pos += 2;
            }
            else
            {
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_brace);
                if (!_Rt_at('}'))
                    _Rt_fail(regex_constants::error_badbrace);
                ++_Pos;
            }

            if (_Max < _Min)
                _Rt_fail(regex_constants::error_badbrace);
        }

        _Ptr
        _Rt_make_repeat(
            _Ptr _Atom,
            size_t _Min,
            size_t _Max,
            bool _Greedy,
            int _Group_first,
            int _Group_last)
        {
            /* Stacked quantifiers nest the tree too, so they count against the same depth limit */
            int _Stacked = 0;
            for (const _Node *_Inner = _Atom.get(); _Inner->_Type == _Node::_Repeat; _Inner = _Inner->_Kids[0].get())
            {
                if (++_Stacked + _Depth > _Rt_rx_max_depth)
                    _Rt_fail(regex_constants::error_stack);
            }

            _Ptr _Result = _Rt_make(_Node::_Repeat);
            _Result->_Min = _Min;
            _Result->_Max = _Max;
            _Result->_Flag = _Greedy;
            _Result->_Group_first = _Group_first;
            _Result->_Group_last = _Group_last;
            _Result->_Kids.push_back(std::move(_Atom));
            return _Result;
        }

        int
        _Rt_new_group()
        {
            if (_Nosubs)
                return 0;
            return static_cast<int>(++_Groups);
        }

        _Ptr
        _Rt_make_group(
            int _Number,
            _Ptr _Body)
        {
            _Ptr _Result = _Rt_make(_Node::_Group);
            _Result->_Index = _Number;
            _Result->_Flag = _Number != 0;
            _Result->_Kids.push_back(std::move(_Body));
            return _Result;
        }

        _Ptr
        _Rt_make_class_escape(
            _Elem _Letter)
        {
            _Ptr _Result = _Rt_make(_Node::_Class);
            _Set _Class;

            _Rt_add_class_escape(_Class, _Letter, false);
            _Result->_Index = _Rt_store_class(std::move(_Class));
            return _Result;
        }

        int
        _Rt_store_class(
            _Set &&_Class)
        {
            _Class._Rt_fill_bits(_Tr, _Icase);
            _Prog._Classes.push_back(std::move(_Class));
            return static_cast<int>(_Prog._Classes.size() - 1);
        }

        _Mask
        _Rt_class_mask(
            const char *_Name)
        {
            _Elem _Wide[16];
            size_t _Count = 0;

            for (; _Name[_Count]; ++_Count)
                _Wide[_Count] = static_cast<_Elem>(_Name[_Count]);
            return _Tr.lookup_classname(_Wide, _Wide + _Count, false);
        }

        /* \d \D \s \S \w \W into a set */
        void
        _Rt_add_class_escape(
            _Set &_Class,
            _Elem _Letter,
            bool _In_bracket)
        {
            const unsigned long _Code = _Rt_rx_code(_Letter);
            const char *const _Name = (_Code == 'd' || _Code == 'D') ? "d" : ((_Code == 's' || _Code == 'S') ? "s" : "w");
            const _Mask _Value = _Rt_class_mask(_Name);
            const bool _Upper = _Code == 'D' || _Code == 'S' || _Code == 'W';

            if (!_Upper)
                _Class._Classes |= _Value;
            else if (_In_bracket)
                _Class._Negated_classes.push_back(_Value);
            else
            {
                _Class._Classes |= _Value;
                _Class._Negate = true;
            }
        }

        static bool
        _Rt_is_class_letter(
            _Elem _Char) noexcept
        {
            const unsigned long _Code = _Rt_rx_code(_Char);
            return _Code == 'd' || _Code == 'D' || _Code == 's' || _Code == 'S' || _Code == 'w' || _Code == 'W';
        }

        /* ECMAScript */

        _Ptr
        _Rt_es_disjunction()
        {
            _Ptr _Alt = _Rt_make(_Node::_Alt);

            _Alt->_Kids.push_back(_Rt_es_alternative());
            while (_Rt_at('|'))
            {
                ++_Pos;
                _Alt->_Kids.push_back(_Rt_es_alternative());
            }
            return _Rt_simplify(std::move(_Alt));
        }

        _Ptr
        _Rt_es_alternative()
        {
            _Ptr _Concat = _Rt_make(_Node::_Concat);

            while (_Pos != _End && !_Rt_at('|') && !_Rt_at(')'))
                _Concat->_Kids.push_back(_Rt_es_term());
            return _Rt_simplify(std::move(_Concat));
        }

        bool
        _Rt_at_quantifier() const
        {
            return _Rt_at('*') || _Rt_at('+') || _Rt_at('?') || _Rt_at('{');
        }

        _Ptr
        _Rt_es_term()
        {
            _Ptr _Assertion;

            if (_Rt_at('^'))
            {
                ++_Pos;
                _Assertion = _Rt_make(_Node::_Bol);
            }
            else if (_Rt_at('$'))
            {
                ++_Pos;
                _Assertion = _Rt_make(_Node::_Eol);
            }
            else if (_Rt_at2('\\', 'b') || _Rt_at2('\\', 'B'))
            {
                _Assertion = _Rt_make(_Node::_Word);
                _Assertion->_Flag = _Pos[1] == static_cast<_Elem>('B');
                _Pos += 2;
            }
            else if (_Rt_at2('(', '?') && _End - _Pos >= 3 && (_Pos[2] == static_cast<_Elem>('=') || _Pos[2] == static_cast<_Elem>('!')))
            {
                _Assertion = _Rt_make(_Node::_Look);
                _Assertion->_Flag = _Pos[2] == static_cast<_Elem>('!');
                _Pos += 3;
                _Rt_enter();
                _Assertion->_Kids.push_back(_Rt_es_disjunction());
                _Rt_leave();
                if (!_Rt_at(')'))
                    _Rt_fail(regex_constants::error_paren);
                ++_Pos;
            }

            if (_Assertion)
            {
                if (_Rt_at_quantifier())
                    _Rt_fail(regex_constants::error_badrepeat);
                return _Assertion;
            }

            const int _Group_first = static_cast<int>(_Groups) + 1;
            _Ptr _Atom = _Rt_es_atom();
            const int _Group_last = static_cast<int>(_Groups) + 1;

            if (!_Rt_at_quantifier())
                return _Atom;

            size_t _Min;
            size_t _Max;
            if (_Rt_at('*'))
            {
                ++_Pos;
                _Min = 0;
                _Max = _Rt_rx_infinite;
            }
            else if (_Rt_at('+'))
            {
                ++_Pos;
                _Min = 1;
                _Max = _Rt_rx_infinite;
            }
            else if (_Rt_at('?'))
            {
                ++_Pos;
                _Min = 0;
                _Max = 1;
            }
            else
            {
                ++_Pos;
                _Rt_interval(false, _Min, _Max);
            }

            bool _Greedy = true;
            if (_Rt_at('?'))
            {
                ++_Pos;
                _Greedy = false;
            }
            return _Rt_make_repeat(std::move(_Atom), _Min, _Max, _Greedy, _Group_first, _Group_last);
        }

        _Ptr
        _Rt_es_atom()
        {
            const _Elem _Char = *_Pos;
            const unsigned long _Code = _Rt_rx_code(_Char);

            switch (_Code)
            {
            case '.':
                ++_Pos;
                return _Rt_make(_Node::_Any);
            case '(':
            {
                ++_Pos;
                int _Number = 0;
                if (_Rt_at('?'))
                {
                    if (!_Rt_at2('?', ':'))
                        _Rt_fail(regex_constants::error_paren);
                    _Pos += 2;
                }
                else
                {
                    _Number = _Rt_new_group();
                }

                _Rt_enter();
                _Ptr _Body = _Rt_es_disjunction();
                _Rt_leave();
                if (!_Rt_at(')'))
                    _Rt_fail(regex_constants::error_paren);
                ++_Pos;
                return _Number ? _Rt_make_group(_Number, std::move(_Body)) : std::move(_Body);
            }
            case '[':
                ++_Pos;
                return _Rt_es_bracket();
            case '\\':
                ++_Pos;
                return _Rt_es_escape();
            case '*':
            case '+':
            case '?':
            case '{':
                _Rt_fail(regex_constants::error_badrepeat);
            default:
                ++_Pos;
                return _Rt_make_char(_Char);
            }
        }

        /* Hex digits for \x and \u */
        _Elem
        _Rt_hex_escape(
            int _Digits)
        {
            unsigned long _Value = 0;

            for (int _Index = 0; _Index < _Digits; ++_Index)
            {
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_escape);
                const int _Digit = _Rt_digit(*_Pos, 16);
                if (_Digit < 0)
                    _Rt_fail(regex_constants::error_escape);
                _Value = _Value * 16 + static_cast<unsigned long>(_Digit);
                ++_Pos;
            }
            if (_Value > _Rt_rx_code(static_cast<_Elem>(~static_cast<make_unsigned_t<_Elem>>(0))))
                _Rt_fail(regex_constants::error_escape);
            return static_cast<_Elem>(_Value);
        }

        /* ECMAScript character escapes shared by atoms and brackets; false when the letter is not one */
        bool
        _Rt_es_char_escape(
            _Elem &_Out)
        {
            const unsigned long _Code = _Rt_rx_code(*_Pos);

            switch (_Code)
            {
            case 'f':
                ++_Pos;
                _Out = static_cast<_Elem>('\f');
                return true;
            case 'n':
                ++_Pos;
                _Out = static_cast<_Elem>('\n');
                return true;
            case 'r':
                ++_Pos;
                _Out = static_cast<_Elem>('\r');
                return true;
            case 't':
                ++_Pos;
                _Out = static_cast<_Elem>('\t');
                return true;
            case 'v':
                ++_Pos;
                _Out = static_cast<_Elem>('\v');
                return true;
            case 'c':
            {
                ++_Pos;
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_escape);
                const unsigned long _Letter = _Rt_rx_code(*_Pos);
                if (!((_Letter >= 'a' && _Letter <= 'z') || (_Letter >= 'A' && _Letter <= 'Z')))
                    _Rt_fail(regex_constants::error_escape);
                ++_Pos;
                _Out = static_cast<_Elem>(_Letter % 32);
                return true;
            }
            case 'x':
                ++_Pos;
                _Out = _Rt_hex_escape(2);
                return true;
            case 'u':
                ++_Pos;
                _Out = _Rt_hex_escape(4);
                return true;
            case '0':
                ++_Pos;
                if (_Pos != _End && _Rt_digit(*_Pos, 10) >= 0)
                    _Rt_fail(regex_constants::error_escape);
                _Out = _Elem();
                return true;
            default:
                break;
            }

            /* Identity escapes: anything that is not a letter or digit */
            if ((_Code >= 'a' && _Code <= 'z') || (_Code >= 'A' && _Code <= 'Z') || (_Code >= '0' && _Code <= '9'))
                return false;
            _Out = *_Pos++;
            return true;
        }

        _Ptr
        _Rt_es_escape()
        {
            if (_Pos == _End)
                _Rt_fail(regex_constants::error_escape);

            const _Elem _Letter = *_Pos;
            const unsigned long _Code = _Rt_rx_code(_Letter);

            if (_Code >= '1' && _Code <= '9')
            {
                unsigned int _Number = 0;
                while (_Pos != _End && _Rt_digit(*_Pos, 10) >= 0)
                {
                    _Number = _Number * 10 + static_cast<unsigned int>(_Rt_digit(*_Pos, 10));
                    if (_Number > 100000)
                        _Rt_fail(regex_constants::error_backref);
                    ++_Pos;
                }
                if (_Number > _Max_backref)
                    _Max_backref = _Number;
                _Ptr _Result = _Rt_make(_Node::_Backref);
                _Result->_Index = static_cast<int>(_Number);
                return _Result;
            }

            if (_Rt_is_class_letter(_Letter))
            {
                ++_Pos;
                return _Rt_make_class_escape(_Letter);
            }

            _Elem _Value;
            if (!_Rt_es_char_escape(_Value))
                _Rt_fail(regex_constants::error_escape);
            return _Rt_make_char(_Value);
        }

        /* One element of a bracket: a character, or a class that cannot end a range */
        struct _Rt_bracket_item
        {
            bool _Is_char = false;
            _Elem _Char = _Elem();
        };

        /* [:name:], [.name.] or [=name=] after the opening '['; returns true for a single collating element */
        bool
        _Rt_posix_element(
            _Set &_Class,
            _Rt_bracket_item &_Item)
        {
            const _Elem _Kind = _Pos[1];
            const _Elem *const _Name_first = _Pos + 2;
            const _Elem *_Name_last = _Name_first;

            while (_Name_last != _End && !(_Name_last + 1 != _End && *_Name_last == _Kind && _Name_last[1] == static_cast<_Elem>(']')))
                ++_Name_last;
            if (_Name_last == _End)
                _Rt_fail(regex_constants::error_brack);
            _Pos = _Name_last + 2;

            if (_Kind == static_cast<_Elem>(':'))
            {
                const _Mask _Value = _Tr.lookup_classname(_Name_first, _Name_last, _Icase);
                if (_Value == _Mask())
                    _Rt_fail(regex_constants::error_ctype);
                _Class._Classes |= _Value;
                return false;
            }

            const _String _Element = _Tr.lookup_collatename(_Name_first, _Name_last);
            if (_Element.empty())
                _Rt_fail(regex_constants::error_collate);

            if (_Kind == static_cast<_Elem>('='))
            {
                _Class._Equivalents.push_back(_Tr.transform_primary(_Element.data(), _Element.data() + _Element.size()));
                return false;
            }

            if (_Element.size() != 1)
                _Rt_fail(regex_constants::error_collate);
            _Item._Is_char = true;
            _Item._Char = _Element[0];
            return true;
        }

        void
        _Rt_add_range(
            _Set &_Class,
            _Elem _Low,
            _Elem _High)
        {
            if (_Collate)
            {
                const _Elem _Low_t = _Tr.translate(_Low);
                const _Elem _High_t = _Tr.translate(_High);
                _String _Low_key = _Tr.transform(&_Low_t, &_Low_t + 1);
                _String _High_key = _Tr.transform(&_High_t, &_High_t + 1);

                if (_High_key < _Low_key)
                    _Rt_fail(regex_constants::error_range);
                _Class._Collate_ranges.emplace_back(std::move(_Low_key), std::move(_High_key));
                return;
            }
            if (_Rt_rx_code(_Low) > _Rt_rx_code(_High))
                _Rt_fail(regex_constants::error_range);
            _Class._Ranges.emplace_back(_Low, _High);
        }

        void
        _Rt_add_char(
            _Set &_Class,
            _Elem _Char)
        {
            _Class._Chars.push_back(_Icase ? _Tr.translate_nocase(_Char) : _Tr.translate(_Char));
        }

        _Ptr
        _Rt_es_bracket()
        {
            _Set _Class;

            if (_Rt_at('^'))
            {
                _Class._Negate = true;
                ++_Pos;
            }

            for (;;)
            {
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_brack);
                if (_Rt_at(']'))
                {
                    ++_Pos;
                    break;
                }

                _Rt_bracket_item _First_item;
                _Rt_es_class_atom(_Class, _First_item);

                if (_Rt_at('-') && _End - _Pos >= 2 && _Pos[1] != static_cast<_Elem>(']'))
                {
                    ++_Pos;
                    _Rt_bracket_item _Second_item;
                    _Rt_es_class_atom(_Class, _Second_item);
                    if (!_First_item._Is_char || !_Second_item._Is_char)
                        _Rt_fail(regex_constants::error_range);
                    _Rt_add_range(_Class, _First_item._Char, _Second_item._Char);
                }
                else if (_First_item._Is_char)
                {
                    _Rt_add_char(_Class, _First_item._Char);
                }
            }

            _Ptr _Result = _Rt_make(_Node::_Class);
            _Result->_Index = _Rt_store_class(std::move(_Class));
            return _Result;
        }

        void
        _Rt_es_class_atom(
            _Set &_Class,
            _Rt_bracket_item &_Item)
        {
            if (_Pos == _End)
                _Rt_fail(regex_constants::error_brack);

            if (_Rt_at('[') && _End - _Pos >= 2 &&
                (_Pos[1] == static_cast<_Elem>(':') || _Pos[1] == static_cast<_Elem>('.') || _Pos[1] == static_cast<_Elem>('=')))
            {
                _Rt_posix_element(_Class, _Item);
                return;
            }

            if (_Rt_at('\\'))
            {
                ++_Pos;
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_escape);

                const _Elem _Letter = *_Pos;
                const unsigned long _Code = _Rt_rx_code(_Letter);
                if (_Code == 'b')
                {
                    ++_Pos;
                    _Item._Is_char = true;
                    _Item._Char = static_cast<_Elem>('\b');
                    return;
                }
                if (_Rt_is_class_letter(_Letter))
                {
                    ++_Pos;
                    _Rt_add_class_escape(_Class, _Letter, true);
                    return;
                }
                if (_Code >= '1' && _Code <= '9')
                    _Rt_fail(regex_constants::error_escape);

                _Elem _Value;
                if (!_Rt_es_char_escape(_Value))
                    _Rt_fail(regex_constants::error_escape);
                _Item._Is_char = true;
                _Item._Char = _Value;
                return;
            }

            _Item._Is_char = true;
            _Item._Char = *_Pos++;
        }

        /* POSIX bracket expressions; awk also takes escapes inside them */
        _Ptr
        _Rt_posix_bracket()
        {
            _Set _Class;

            if (_Rt_at('^'))
            {
                _Class._Negate = true;
                ++_Pos;
            }

            bool _First = true;
            for (;;)
            {
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_brack);
                if (_Rt_at(']') && !_First)
                {
                    ++_Pos;
                    break;
                }

                _Rt_bracket_item _First_item;
                _Rt_posix_class_atom(_Class, _First_item);
                _First = false;

                if (_Rt_at('-') && _End - _Pos >= 2 && _Pos[1] != static_cast<_Elem>(']'))
                {
                    ++_Pos;
                    _Rt_bracket_item _Second_item;
                    _Rt_posix_class_atom(_Class, _Second_item);
                    if (!_First_item._Is_char || !_Second_item._Is_char)
                        _Rt_fail(regex_constants::error_range);
                    _Rt_add_range(_Class, _First_item._Char, _Second_item._Char);
                }
                else if (_First_item._Is_char)
                {
                    _Rt_add_char(_Class, _First_item._Char);
                }
            }

            _Ptr _Result = _Rt_make(_Node::_Class);
            _Result->_Index = _Rt_store_class(std::move(_Class));
            return _Result;
        }

        void
        _Rt_posix_class_atom(
            _Set &_Class,
            _Rt_bracket_item &_Item)
        {
            if (_Pos == _End)
                _Rt_fail(regex_constants::error_brack);

            if (_Rt_at('[') && _End - _Pos >= 2 &&
                (_Pos[1] == static_cast<_Elem>(':') || _Pos[1] == static_cast<_Elem>('.') || _Pos[1] == static_cast<_Elem>('=')))
            {
                _Rt_posix_element(_Class, _Item);
                return;
            }

            if (_Grammar == regex_constants::awk && _Rt_at('\\'))
            {
                ++_Pos;
                if (_Pos == _End)
                    _Rt_fail(regex_constants::error_escape);
                _Item._Is_char = true;
                _Item._Char = _Rt_awk_escape_char();
                return;
            }

            _Item._Is_char = true;
            _Item._Char = *_Pos++;
        }

        /* awk escapes after the backslash: C escapes, octal, and quoting of specials */
        _Elem
        _Rt_awk_escape_char()
        {
            const unsigned long _Code = _Rt_rx_code(*_Pos);

            switch (_Code)
            {
            case 'a':
                ++_Pos;
                return static_cast<_Elem>('\a');
            case 'b':
                ++_Pos;
                return static_cast<_Elem>('\b');
            case 'f':
                ++_Pos;
                return static_cast<_Elem>('\f');
            case 'n':
                ++_Pos;
                return static_cast<_Elem>('\n');
            case 'r':
                ++_Pos;
                return static_cast<_Elem>('\r');
            case 't':
                ++_Pos;
                return static_cast<_Elem>('\t');
            case 'v':
                ++_Pos;
                return static_cast<_Elem>('\v');
            case '"':
            case '/':
            case '\\':
                return *_Pos++;
            default:
                break;
            }

            if (_Code >= '0' && _Code <= '7')
            {
                unsigned long _Value = 0;
                for (int _Index = 0; _Index < 3 && _Pos != _End && _Rt_digit(*_Pos, 8) >= 0; ++_Index)
                    _Value = _Value * 8 + static_cast<unsigned long>(_Rt_digit(*_Pos++, 8));
                return static_cast<_Elem>(_Value);
            }

            if (_Rt_is_ere_special(*_Pos))
                return *_Pos++;
            _Rt_fail(regex_constants::error_escape);
        }

        static bool
        _Rt_is_ere_special(
            _Elem _Char) noexcept
        {
            switch (_Rt_rx_code(_Char))
            {
            case '^':
            case '.':
            case '[':
            case ']':
            case '$':
            case '(':
            case ')':
            case '|':
            case '*':
            case '+':
            case '?':
            case '{':
            case '}':
            case '\\':
                return true;
            default:
                return false;
            }
        }

        /* POSIX basic, used by basic and grep; _Nested means a \) ends it */
        _Ptr
        _Rt_bre(
            bool _Nested)
        {
            _Ptr _Concat = _Rt_make(_Node::_Concat);
            bool _At_start = true;

            for (;;)
            {
                if (_Pos == _End)
                    break;
                if (_Rt_at2('\\', ')'))
                {
                    if (!_Nested)
                        _Rt_fail(regex_constants::error_paren);
                    break;
                }

                if (_At_start && _Rt_at('^'))
                {
                    ++_Pos;
                    _Concat->_Kids.push_back(_Rt_make(_Node::_Bol));
                    continue;
                }
                if (_Rt_at('$') && (_Pos + 1 == _End || (_End - _Pos >= 3 && _Pos[1] == static_cast<_Elem>('\\') && _Pos[2] == static_cast<_Elem>(')'))))
                {
                    ++_Pos;
                    _Concat->_Kids.push_back(_Rt_make(_Node::_Eol));
                    _At_start = false;
                    continue;
                }

                const int _Group_first = static_cast<int>(_Groups) + 1;
                _Ptr _Atom;

                if (_At_start && _Rt_at('*'))
                {
                    ++_Pos;
                    _Atom = _Rt_make_char(static_cast<_Elem>('*'));
                }
                else
                {
                    _Atom = _Rt_bre_atom();
                }
                _At_start = false;
                const int _Group_last = static_cast<int>(_Groups) + 1;

                for (;;)
                {
                    if (_Rt_at('*'))
                    {
                        ++_Pos;
                        _Atom = _Rt_make_repeat(std::move(_Atom), 0, _Rt_rx_infinite, true, _Group_first, _Group_last);
                    }
                    else if (_Rt_at2('\\', '{'))
                    {
                        _Pos += 2;
                        size_t _Min;
                        size_t _Max;
                        _Rt_interval(true, _Min, _Max);
                        _Atom = _Rt_make_repeat(std::move(_Atom), _Min, _Max, true, _Group_first, _Group_last);
                    }
                    else
                    {
                        break;
                    }
                }
                _Concat->_Kids.push_back(std::move(_Atom));
            }
            return _Rt_simplify(std::move(_Concat));
        }

        _Ptr
        _Rt_bre_atom()
        {
            const _Elem _Char = *_Pos;
            const unsigned long _Code = _Rt_rx_code(_Char);

            if (_Code == '.')
            {
                ++_Pos;
                return _Rt_make(_Node::_Any);
            }
            if (_Code == '[')
            {
                ++_Pos;
                return _Rt_posix_bracket();
            }
            if (_Code != '\\')
            {
                ++_Pos;
                return _Rt_make_char(_Char);
            }

            ++_Pos;
            if (_Pos == _End)
                _Rt_fail(regex_constants::error_escape);

            const _Elem _Letter = *_Pos;
            const unsigned long _Letter_code = _Rt_rx_code(_Letter);
            if (_Letter_code == '(')
            {
                ++_Pos;
                const int _Number = _Rt_new_group();
                _Rt_enter();
                _Ptr _Body = _Rt_bre(true);
                _Rt_leave();
                if (!_Rt_at2('\\', ')'))
                    _Rt_fail(regex_constants::error_paren);
                _Pos += 2;
                if (_Number)
                    ++_Closed_groups;
                return _Number ? _Rt_make_group(_Number, std::move(_Body)) : std::move(_Body);
            }
            if (_Letter_code == '{')
                _Rt_fail(regex_constants::error_badrepeat);
            if (_Letter_code >= '1' && _Letter_code <= '9')
            {
                ++_Pos;
                const unsigned int _Number = static_cast<unsigned int>(_Letter_code - '0');
                if (_Number > _Closed_groups)
                    _Rt_fail(regex_constants::error_backref);
                _Ptr _Result = _Rt_make(_Node::_Backref);
                _Result->_Index = static_cast<int>(_Number);
                return _Result;
            }

            switch (_Letter_code)
            {
            case '.':
            case '[':
            case ']':
            case '\\':
            case '*':
            case '^':
            case '$':
                ++_Pos;
                return _Rt_make_char(_Letter);
            default:
                _Rt_fail(regex_constants::error_escape);
            }
        }

        /* POSIX extended, used by extended, egrep and awk */
        _Ptr
        _Rt_ere_disjunction(
            bool _Nested)
        {
            _Ptr _Alt = _Rt_make(_Node::_Alt);

            _Alt->_Kids.push_back(_Rt_ere_branch(_Nested));
            while (_Rt_at('|'))
            {
                ++_Pos;
                _Alt->_Kids.push_back(_Rt_ere_branch(_Nested));
            }
            return _Rt_simplify(std::move(_Alt));
        }

        _Ptr
        _Rt_ere_branch(
            bool _Nested)
        {
            _Ptr _Concat = _Rt_make(_Node::_Concat);

            for (;;)
            {
                if (_Pos == _End || _Rt_at('|'))
                    break;
                if (_Rt_at(')'))
                {
                    if (!_Nested)
                        _Rt_fail(regex_constants::error_paren);
                    break;
                }

                if (_Rt_at('^'))
                {
                    ++_Pos;
                    _Concat->_Kids.push_back(_Rt_make(_Node::_Bol));
                    continue;
                }
                if (_Rt_at('$'))
                {
                    ++_Pos;
                    _Concat->_Kids.push_back(_Rt_make(_Node::_Eol));
                    continue;
                }
                if (_Rt_at('*') || _Rt_at('+') || _Rt_at('?') || _Rt_at('{'))
                    _Rt_fail(regex_constants::error_badrepeat);

                const int _Group_first = static_cast<int>(_Groups) + 1;
                _Ptr _Atom = _Rt_ere_atom();
                const int _Group_last = static_cast<int>(_Groups) + 1;

                for (;;)
                {
                    size_t _Min;
                    size_t _Max;

                    if (_Rt_at('*'))
                    {
                        ++_Pos;
                        _Min = 0;
                        _Max = _Rt_rx_infinite;
                    }
                    else if (_Rt_at('+'))
                    {
                        ++_Pos;
                        _Min = 1;
                        _Max = _Rt_rx_infinite;
                    }
                    else if (_Rt_at('?'))
                    {
                        ++_Pos;
                        _Min = 0;
                        _Max = 1;
                    }
                    else if (_Rt_at('{'))
                    {
                        ++_Pos;
                        _Rt_interval(false, _Min, _Max);
                    }
                    else
                    {
                        break;
                    }
                    _Atom = _Rt_make_repeat(std::move(_Atom), _Min, _Max, true, _Group_first, _Group_last);
                }
                _Concat->_Kids.push_back(std::move(_Atom));
            }
            return _Rt_simplify(std::move(_Concat));
        }

        _Ptr
        _Rt_ere_atom()
        {
            const _Elem _Char = *_Pos;
            const unsigned long _Code = _Rt_rx_code(_Char);

            if (_Code == '.')
            {
                ++_Pos;
                return _Rt_make(_Node::_Any);
            }
            if (_Code == '[')
            {
                ++_Pos;
                return _Rt_posix_bracket();
            }
            if (_Code == '(')
            {
                ++_Pos;
                const int _Number = _Rt_new_group();
                _Rt_enter();
                _Ptr _Body = _Rt_ere_disjunction(true);
                _Rt_leave();
                if (!_Rt_at(')'))
                    _Rt_fail(regex_constants::error_paren);
                ++_Pos;
                return _Number ? _Rt_make_group(_Number, std::move(_Body)) : std::move(_Body);
            }
            if (_Code != '\\')
            {
                ++_Pos;
                return _Rt_make_char(_Char);
            }

            ++_Pos;
            if (_Pos == _End)
                _Rt_fail(regex_constants::error_escape);
            if (_Grammar == regex_constants::awk)
                return _Rt_make_char(_Rt_awk_escape_char());
            if (!_Rt_is_ere_special(*_Pos))
                _Rt_fail(regex_constants::error_escape);
            return _Rt_make_char(*_Pos++);
        }

        const _Elem *_Pos;
        const _Elem *_End;
        const _Traits &_Tr;
        _Program &_Prog;
        regex_constants::syntax_option_type _Grammar;
        bool _Icase;
        bool _Nosubs;
        bool _Collate;
        unsigned int _Groups = 0;
        unsigned int _Closed_groups = 0;
        unsigned int _Max_backref = 0;
        int _Depth = 0;
    };

    /* Turns the tree into the program the matcher runs */
    template <class _Elem, class _Traits>
    class _Rt_rx_emitter
    {
    public:
        using _Node = _Rt_rx_node<_Elem>;
        using _Inst = _Rt_rx_inst<_Elem>;

        explicit _Rt_rx_emitter(
            _Rt_rx_program<_Elem, _Traits> &_Prog_ref) : _Prog(_Prog_ref)
        {
        }

        void
        _Rt_emit_program(
            const _Node &_Tree)
        {
            _Rt_add(_Rt_rx_op::_Save, 0, 0);
            _Rt_emit(_Tree);
            _Rt_add(_Rt_rx_op::_Save, 1, 0);
            _Rt_add(_Rt_rx_op::_Match, 0, 0);
            _Rt_find_first(_Tree);
        }

    private:
        int
        _Rt_add(
            _Rt_rx_op _Op,
            int _X,
            int _Y)
        {
            if (_Prog._Code.size() >= _Rt_rx_max_code)
                _Rt_throw_regex_error(regex_constants::error_space);

            _Inst _New{};
            _New._Op = _Op;
            _New._X = _X;
            _New._Y = _Y;
            _Prog._Code.push_back(_New);
            return static_cast<int>(_Prog._Code.size() - 1);
        }

        int _Rt_here() const noexcept { return static_cast<int>(_Prog._Code.size()); }

        void
        _Rt_emit_single(
            const _Node &_Item)
        {
            if (_Item._Type == _Node::_Char)
            {
                const int _At = _Rt_add(_Rt_rx_op::_Char, 0, 0);
                _Prog._Code[static_cast<size_t>(_At)]._Ch = _Item._Ch;
            }
            else if (_Item._Type == _Node::_Any)
            {
                _Rt_add(_Rt_rx_op::_Any, 0, 0);
            }
            else
            {
                _Rt_add(_Rt_rx_op::_Class, _Item._Index, 0);
            }
        }

        void
        _Rt_emit(
            const _Node &_Item)
        {
            switch (_Item._Type)
            {
            case _Node::_Empty:
                break;
            case _Node::_Char:
            case _Node::_Any:
            case _Node::_Class:
                _Rt_emit_single(_Item);
                break;
            case _Node::_Concat:
                for (const auto &_Kid : _Item._Kids)
                    _Rt_emit(*_Kid);
                break;
            case _Node::_Alt:
            {
                vector<int> _Jumps;
                for (size_t _Index = 0; _Index + 1 < _Item._Kids.size(); ++_Index)
                {
                    const int _Split = _Rt_add(_Rt_rx_op::_Split, 0, 0);
                    _Prog._Code[static_cast<size_t>(_Split)]._X = _Rt_here();
                    _Rt_emit(*_Item._Kids[_Index]);
                    _Jumps.push_back(_Rt_add(_Rt_rx_op::_Jump, 0, 0));
                    _Prog._Code[static_cast<size_t>(_Split)]._Y = _Rt_here();
                }
                _Rt_emit(*_Item._Kids.back());
                for (int _Jump : _Jumps)
                    _Prog._Code[static_cast<size_t>(_Jump)]._X = _Rt_here();
                break;
            }
            case _Node::_Group:
                _Rt_add(_Rt_rx_op::_Save, _Item._Index * 2, 0);
                _Rt_emit(*_Item._Kids[0]);
                _Rt_add(_Rt_rx_op::_Save, _Item._Index * 2 + 1, 0);
                break;
            case _Node::_Repeat:
                _Rt_emit_repeat(_Item);
                break;
            case _Node::_Bol:
                _Rt_add(_Rt_rx_op::_Bol, 0, 0);
                break;
            case _Node::_Eol:
                _Rt_add(_Rt_rx_op::_Eol, 0, 0);
                break;
            case _Node::_Word:
            {
                const int _At = _Rt_add(_Rt_rx_op::_Word, 0, 0);
                _Prog._Code[static_cast<size_t>(_At)]._Flag = _Item._Flag;
                break;
            }
            case _Node::_Backref:
                _Rt_add(_Rt_rx_op::_Backref, _Item._Index, 0);
                break;
            case _Node::_Look:
            {
                const int _At = _Rt_add(_Rt_rx_op::_Look, 0, 0);
                _Prog._Code[static_cast<size_t>(_At)]._Flag = _Item._Flag;
                _Prog._Code[static_cast<size_t>(_At)]._X = _Rt_here();
                _Rt_emit(*_Item._Kids[0]);
                _Rt_add(_Rt_rx_op::_Look_end, 0, 0);
                _Prog._Code[static_cast<size_t>(_At)]._Y = _Rt_here();
                break;
            }
            }
        }

        void
        _Rt_emit_clear(
            const _Node &_Item)
        {
            if (_Item._Group_last > _Item._Group_first)
                _Rt_add(_Rt_rx_op::_Clear, _Item._Group_first, _Item._Group_last);
        }

        /* One optional pass of a loop: the pass fails when it matched nothing */
        void
        _Rt_emit_pass(
            const _Node &_Item)
        {
            const int _Register = _Prog._Registers++;

            _Rt_add(_Rt_rx_op::_Mark, _Register, 0);
            _Rt_emit_clear(_Item);
            _Rt_emit(*_Item._Kids[0]);
            _Rt_add(_Rt_rx_op::_Check, _Register, 0);
        }

        void
        _Rt_emit_repeat(
            const _Node &_Item)
        {
            const _Node &_Body = *_Item._Kids[0];

            if (_Body._Type == _Node::_Char || _Body._Type == _Node::_Any || _Body._Type == _Node::_Class)
            {
                const int _At = _Rt_add(_Rt_rx_op::_Repeat, 0, 0);
                _Rt_emit_single(_Body);
                _Inst &_Repeat = _Prog._Code[static_cast<size_t>(_At)];
                _Repeat._Min = _Item._Min;
                _Repeat._Max = _Item._Max;
                _Repeat._Flag = _Item._Flag;
                _Repeat._Y = _Rt_here();
                return;
            }

            if (_Item._Max == 0)
                return;

            for (size_t _Pass = 0; _Pass < _Item._Min; ++_Pass)
            {
                _Rt_emit_clear(_Item);
                _Rt_emit(_Body);
            }

            if (_Item._Max == _Rt_rx_infinite)
            {
                const int _Split = _Rt_add(_Rt_rx_op::_Split, 0, 0);
                const int _Body_start = _Rt_here();
                _Rt_emit_pass(_Item);
                _Rt_add(_Rt_rx_op::_Jump, _Split, 0);
                _Rt_set_split(_Split, _Body_start, _Rt_here(), _Item._Flag);
                return;
            }

            vector<int> _Splits;
            for (size_t _Pass = _Item._Min; _Pass < _Item._Max; ++_Pass)
            {
                const int _Split = _Rt_add(_Rt_rx_op::_Split, 0, 0);
                _Splits.push_back(_Split);
                _Prog._Code[static_cast<size_t>(_Split)]._X = _Rt_here();
                _Rt_emit_pass(_Item);
            }
            const int _Exit = _Rt_here();
            for (int _Split : _Splits)
                _Rt_set_split(_Split, _Prog._Code[static_cast<size_t>(_Split)]._X, _Exit, _Item._Flag);
        }

        void
        _Rt_set_split(
            int _Split,
            int _Body,
            int _Exit,
            bool _Greedy)
        {
            _Inst &_Target = _Prog._Code[static_cast<size_t>(_Split)];

            _Target._X = _Greedy ? _Body : _Exit;
            _Target._Y = _Greedy ? _Exit : _Body;
        }

        /* A literal that must start every match lets the search skip positions */
        void
        _Rt_find_first(
            const _Node &_Tree)
        {
            const _Node *_Item = &_Tree;

            for (;;)
            {
                if (_Item->_Type == _Node::_Concat && !_Item->_Kids.empty())
                    _Item = _Item->_Kids[0].get();
                else if (_Item->_Type == _Node::_Group)
                    _Item = _Item->_Kids[0].get();
                else if (_Item->_Type == _Node::_Repeat && _Item->_Min > 0)
                    _Item = _Item->_Kids[0].get();
                else
                    break;
            }

            if (_Item->_Type == _Node::_Char && !_Prog._Icase)
            {
                _Prog._Has_first = true;
                _Prog._First = _Item->_Ch;
            }
        }

        _Rt_rx_program<_Elem, _Traits> &_Prog;
    };

    template <class _Elem, class _Traits>
    shared_ptr<const _Rt_rx_program<_Elem, _Traits>>
    _Rt_rx_compile(
        const _Elem *_First,
        const _Elem *_Last,
        const _Traits &_Tr,
        regex_constants::syntax_option_type _Flags)
    {
        shared_ptr<_Rt_rx_program<_Elem, _Traits>> _Prog = make_shared<_Rt_rx_program<_Elem, _Traits>>();
        _Rt_rx_parser<_Elem, _Traits> _Parser(_First, _Last, _Tr, _Flags, *_Prog);
        unique_ptr<_Rt_rx_node<_Elem>> _Tree = _Parser._Rt_parse();
        _Rt_rx_emitter<_Elem, _Traits> _Emitter(*_Prog);

        _Emitter._Rt_emit_program(*_Tree);
        return _Prog;
    }

    /*
     * Backtracking over the program with an explicit stack. Only lookaheads recurse on the real stack,
     * and their nesting is bounded by the parser. A step budget turns runaway patterns into errors.
     */
    template <class _It, class _Elem, class _Traits>
    class _Rt_rx_matcher
    {
    public:
        struct _Cap
        {
            _It _Pos{};
            bool _Set = false;
        };

        _Rt_rx_matcher(
            const _Rt_rx_program<_Elem, _Traits> &_Prog_ref,
            const _Traits &_Tr_ref,
            _It _Begin_pos,
            _It _End_pos,
            regex_constants::match_flag_type _Flags,
            bool _Full_match) : _Prog(_Prog_ref), _Tr(_Tr_ref), _Begin(_Begin_pos), _End(_End_pos), _Full(_Full_match)
        {
            _Prev_avail = (_Flags & regex_constants::match_prev_avail) != 0;
            _Not_bol = !_Prev_avail && (_Flags & regex_constants::match_not_bol) != 0;
            _Not_eol = (_Flags & regex_constants::match_not_eol) != 0;
            _Not_bow = !_Prev_avail && (_Flags & regex_constants::match_not_bow) != 0;
            _Not_eow = (_Flags & regex_constants::match_not_eow) != 0;
            _Not_null = (_Flags & regex_constants::match_not_null) != 0;
            _Longest = !_Prog._Ecma && (_Flags & regex_constants::match_any) == 0;
            _Caps.resize(2 * (static_cast<size_t>(_Prog._Marks) + 1));
            _Registers.resize(static_cast<size_t>(_Prog._Registers));

            _Budget = 20000000;
            if constexpr (is_base_of_v<random_access_iterator_tag, typename iterator_traits<_It>::iterator_category>)
                _Budget += 64 * static_cast<unsigned long long>(_End - _Begin);
            else
                _Budget = 50000000;
        }

        /* Tries one start position; on success _Caps holds the groups */
        bool
        _Rt_try_at(
            _It _Start_pos)
        {
            for (_Cap &_Item : _Caps)
                _Item = _Cap();
            for (_Cap &_Item : _Registers)
                _Item = _Cap();
            _Stack.clear();
            _Steps = 0;
            _Have_best = false;
            _Start = _Start_pos;
            return _Rt_run(0, _Start_pos, 0);
        }

        vector<_Cap> _Caps;

    private:
        enum _Entry_kind : unsigned char
        {
            _Choice,
            _Undo_cap,
            _Undo_reg,
            _Greedy_repeat,
            _Lazy_repeat
        };

        struct _Entry
        {
            _Entry_kind _Kind;
            bool _Set;
            int _Index;
            _It _Pos;
            size_t _Count;
        };

        void
        _Rt_push(
            _Entry_kind _Kind,
            int _Index,
            _It _Pos,
            bool _Set,
            size_t _Count)
        {
            if (_Stack.size() >= _Rt_rx_max_stack)
                _Rt_throw_regex_error(regex_constants::error_stack);
            _Stack.push_back(_Entry{ _Kind, _Set, _Index, _Pos, _Count });
        }

        bool
        _Rt_is_word(
            _Elem _Char) const
        {
            return _Tr.isctype(_Char, _Prog._Word_class);
        }

        bool
        _Rt_single(
            const _Rt_rx_inst<_Elem> &_Inst,
            _Elem _Char) const
        {
            switch (_Inst._Op)
            {
            case _Rt_rx_op::_Char:
                return (_Prog._Icase ? _Tr.translate_nocase(_Char) : _Tr.translate(_Char)) == _Inst._Ch;
            case _Rt_rx_op::_Any:
                if (_Prog._Ecma)
                    return !_Rt_rx_line_end(_Char);
                return _Char != _Elem();
            default:
                return _Prog._Classes[static_cast<size_t>(_Inst._X)]._Rt_test(_Tr, _Char, _Prog._Icase);
            }
        }

        bool
        _Rt_at_bol(
            _It _Pos) const
        {
            if (_Pos == _Begin && !_Prev_avail)
                return !_Not_bol;
            if (!_Prog._Multiline)
                return false;
            _It _Before = _Pos;
            --_Before;
            return _Rt_rx_line_end(*_Before);
        }

        bool
        _Rt_at_eol(
            _It _Pos) const
        {
            if (_Pos == _End)
                return !_Not_eol;
            return _Prog._Multiline && _Rt_rx_line_end(*_Pos);
        }

        bool
        _Rt_at_word_boundary(
            _It _Pos) const
        {
            bool _Before = false;
            bool _After = false;

            if (_Pos != _Begin || _Prev_avail)
            {
                _It _Prev = _Pos;
                --_Prev;
                _Before = _Rt_is_word(*_Prev);
            }
            else if (_Not_bow)
            {
                return false;
            }

            if (_Pos != _End)
                _After = _Rt_is_word(*_Pos);
            else if (_Not_eow)
                return false;
            return _Before != _After;
        }

        void
        _Rt_set_cap(
            size_t _Slot,
            _It _Pos)
        {
            _Rt_push(_Undo_cap, static_cast<int>(_Slot), _Caps[_Slot]._Pos, _Caps[_Slot]._Set, 0);
            _Caps[_Slot]._Pos = _Pos;
            _Caps[_Slot]._Set = true;
        }

        /* Drops everything above _Base, applying undo records so captures and registers come back */
        void
        _Rt_unwind(
            size_t _Base)
        {
            while (_Stack.size() > _Base)
            {
                const _Entry &_Top = _Stack.back();
                if (_Top._Kind == _Undo_cap)
                {
                    _Caps[static_cast<size_t>(_Top._Index)]._Pos = _Top._Pos;
                    _Caps[static_cast<size_t>(_Top._Index)]._Set = _Top._Set;
                }
                else if (_Top._Kind == _Undo_reg)
                {
                    _Registers[static_cast<size_t>(_Top._Index)]._Pos = _Top._Pos;
                    _Registers[static_cast<size_t>(_Top._Index)]._Set = _Top._Set;
                }
                _Stack.pop_back();
            }
        }

        /* After a lookahead succeeds its choices go away, but its undo records stay for the outer match */
        void
        _Rt_commit(
            size_t _Base)
        {
            size_t _Keep = _Base;

            for (size_t _Index = _Base; _Index < _Stack.size(); ++_Index)
            {
                if (_Stack[_Index]._Kind == _Undo_cap || _Stack[_Index]._Kind == _Undo_reg)
                {
                    if (_Keep != _Index)
                        _Stack[_Keep] = _Stack[_Index];
                    ++_Keep;
                }
            }
            _Stack.resize(_Keep);
        }

        void
        _Rt_step()
        {
            if (++_Steps > _Budget)
                _Rt_throw_regex_error(regex_constants::error_complexity);
        }

        bool
        _Rt_run(
            int _Pc,
            _It _Pos,
            size_t _Base)
        {
            const vector<_Rt_rx_inst<_Elem>> &_Code = _Prog._Code;

            for (;;)
            {
                _Rt_step();
                const _Rt_rx_inst<_Elem> &_Inst = _Code[static_cast<size_t>(_Pc)];
                bool _Ok = true;

                switch (_Inst._Op)
                {
                case _Rt_rx_op::_Char:
                case _Rt_rx_op::_Any:
                case _Rt_rx_op::_Class:
                    if (_Pos != _End && _Rt_single(_Inst, *_Pos))
                    {
                        ++_Pos;
                        ++_Pc;
                    }
                    else
                    {
                        _Ok = false;
                    }
                    break;
                case _Rt_rx_op::_Split:
                    _Rt_push(_Choice, _Inst._Y, _Pos, false, 0);
                    _Pc = _Inst._X;
                    break;
                case _Rt_rx_op::_Jump:
                    _Pc = _Inst._X;
                    break;
                case _Rt_rx_op::_Save:
                    _Rt_set_cap(static_cast<size_t>(_Inst._X), _Pos);
                    ++_Pc;
                    break;
                case _Rt_rx_op::_Bol:
                    _Ok = _Rt_at_bol(_Pos);
                    ++_Pc;
                    break;
                case _Rt_rx_op::_Eol:
                    _Ok = _Rt_at_eol(_Pos);
                    ++_Pc;
                    break;
                case _Rt_rx_op::_Word:
                    _Ok = _Rt_at_word_boundary(_Pos) != _Inst._Flag;
                    ++_Pc;
                    break;
                case _Rt_rx_op::_Backref:
                {
                    const _Cap &_Open = _Caps[static_cast<size_t>(_Inst._X) * 2];
                    const _Cap &_Close = _Caps[static_cast<size_t>(_Inst._X) * 2 + 1];

                    ++_Pc;
                    if (!_Open._Set || !_Close._Set)
                    {
                        _Ok = _Prog._Ecma;
                        break;
                    }
                    for (_It _Scan = _Open._Pos; _Scan != _Close._Pos; ++_Scan, ++_Pos)
                    {
                        if (_Pos == _End)
                        {
                            _Ok = false;
                            break;
                        }
                        const bool _Same = _Prog._Icase ? _Tr.translate_nocase(*_Scan) == _Tr.translate_nocase(*_Pos)
                                                        : _Tr.translate(*_Scan) == _Tr.translate(*_Pos);
                        if (!_Same)
                        {
                            _Ok = false;
                            break;
                        }
                    }
                    break;
                }
                case _Rt_rx_op::_Look:
                {
                    const size_t _Inner_base = _Stack.size();
                    const bool _Found = _Rt_run(_Inst._X, _Pos, _Inner_base);

                    if (_Found && !_Inst._Flag)
                        _Rt_commit(_Inner_base);
                    else if (_Found)
                        _Rt_unwind(_Inner_base);
                    _Ok = _Found != _Inst._Flag;
                    _Pc = _Inst._Y;
                    break;
                }
                case _Rt_rx_op::_Look_end:
                    return true;
                case _Rt_rx_op::_Mark:
                {
                    _Cap &_Register = _Registers[static_cast<size_t>(_Inst._X)];
                    _Rt_push(_Undo_reg, _Inst._X, _Register._Pos, _Register._Set, 0);
                    _Register._Pos = _Pos;
                    _Register._Set = true;
                    ++_Pc;
                    break;
                }
                case _Rt_rx_op::_Check:
                    _Ok = _Pos != _Registers[static_cast<size_t>(_Inst._X)]._Pos;
                    ++_Pc;
                    break;
                case _Rt_rx_op::_Clear:
                    for (int _Group = _Inst._X; _Group < _Inst._Y; ++_Group)
                    {
                        for (size_t _Slot = static_cast<size_t>(_Group) * 2; _Slot < static_cast<size_t>(_Group) * 2 + 2; ++_Slot)
                        {
                            if (_Caps[_Slot]._Set)
                            {
                                _Rt_push(_Undo_cap, static_cast<int>(_Slot), _Caps[_Slot]._Pos, true, 0);
                                _Caps[_Slot]._Set = false;
                            }
                        }
                    }
                    ++_Pc;
                    break;
                case _Rt_rx_op::_Repeat:
                {
                    const _Rt_rx_inst<_Elem> &_Item = _Code[static_cast<size_t>(_Pc) + 1];
                    size_t _Count = 0;

                    if (_Inst._Flag)
                    {
                        while (_Count < _Inst._Max && _Pos != _End && _Rt_single(_Item, *_Pos))
                        {
                            ++_Pos;
                            ++_Count;
                        }
                        if (_Count < _Inst._Min)
                        {
                            _Ok = false;
                            break;
                        }
                        if (_Count > _Inst._Min)
                            _Rt_push(_Greedy_repeat, _Pc, _Pos, false, _Count);
                    }
                    else
                    {
                        while (_Count < _Inst._Min)
                        {
                            if (_Pos == _End || !_Rt_single(_Item, *_Pos))
                                break;
                            ++_Pos;
                            ++_Count;
                        }
                        if (_Count < _Inst._Min)
                        {
                            _Ok = false;
                            break;
                        }
                        if (_Count < _Inst._Max)
                            _Rt_push(_Lazy_repeat, _Pc, _Pos, false, _Count);
                    }
                    _Pc = _Inst._Y;
                    break;
                }
                case _Rt_rx_op::_Match:
                    if ((_Full && _Pos != _End) || (_Not_null && _Pos == _Start))
                    {
                        _Ok = false;
                        break;
                    }
                    if (!_Longest)
                        return true;

                    {
                        const size_t _Length = static_cast<size_t>(std::distance(_Start, _Pos));
                        if (!_Have_best || _Length > _Best_length)
                        {
                            _Best = _Caps;
                            _Best_length = _Length;
                            _Have_best = true;
                        }
                    }
                    if (_Pos == _End)
                        return true;
                    _Ok = false;
                    break;
                }

                if (_Ok)
                    continue;

                /* Backtrack to the most recent choice */
                for (;;)
                {
                    if (_Stack.size() == _Base)
                    {
                        if (_Base == 0 && _Have_best)
                        {
                            _Caps = _Best;
                            return true;
                        }
                        return false;
                    }

                    _Rt_step();
                    _Entry &_Top = _Stack.back();
                    if (_Top._Kind == _Undo_cap)
                    {
                        _Caps[static_cast<size_t>(_Top._Index)]._Pos = _Top._Pos;
                        _Caps[static_cast<size_t>(_Top._Index)]._Set = _Top._Set;
                        _Stack.pop_back();
                        continue;
                    }
                    if (_Top._Kind == _Undo_reg)
                    {
                        _Registers[static_cast<size_t>(_Top._Index)]._Pos = _Top._Pos;
                        _Registers[static_cast<size_t>(_Top._Index)]._Set = _Top._Set;
                        _Stack.pop_back();
                        continue;
                    }
                    if (_Top._Kind == _Choice)
                    {
                        _Pc = _Top._Index;
                        _Pos = _Top._Pos;
                        _Stack.pop_back();
                        break;
                    }

                    const _Rt_rx_inst<_Elem> &_Repeat = _Code[static_cast<size_t>(_Top._Index)];
                    if (_Top._Kind == _Greedy_repeat)
                    {
                        /* Give back one character */
                        --_Top._Pos;
                        --_Top._Count;
                        _Pos = _Top._Pos;
                        _Pc = _Repeat._Y;
                        if (_Top._Count <= _Repeat._Min)
                            _Stack.pop_back();
                        break;
                    }

                    /* Lazy: take one more character if it fits */
                    const _Rt_rx_inst<_Elem> &_Item = _Code[static_cast<size_t>(_Top._Index) + 1];
                    if (_Top._Pos == _End || !_Rt_single(_Item, *_Top._Pos))
                    {
                        _Stack.pop_back();
                        continue;
                    }
                    ++_Top._Pos;
                    ++_Top._Count;
                    _Pos = _Top._Pos;
                    _Pc = _Repeat._Y;
                    if (_Top._Count >= _Repeat._Max)
                        _Stack.pop_back();
                    break;
                }
            }
        }

        const _Rt_rx_program<_Elem, _Traits> &_Prog;
        const _Traits &_Tr;
        _It _Begin;
        _It _End;
        _It _Start{};
        bool _Full;
        bool _Prev_avail;
        bool _Not_bol;
        bool _Not_eol;
        bool _Not_bow;
        bool _Not_eow;
        bool _Not_null;
        bool _Longest;
        bool _Have_best = false;
        size_t _Best_length = 0;
        unsigned long long _Steps = 0;
        unsigned long long _Budget;
        vector<_Cap> _Registers;
        vector<_Cap> _Best;
        vector<_Entry> _Stack;
    };
}
