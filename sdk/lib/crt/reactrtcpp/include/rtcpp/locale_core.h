/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     locale, facet bookkeeping, ctype, codecvt, numpunct and collate
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/throw.h>
#include <climits>
#include <cstring>
#include <cwchar>
#include <iosfwd>
#include <string>
#include <string_view>
#include <intrin.h>

namespace std
{
    class locale;
    struct _Rt_locale_impl;

    template <class _Facet>
    const _Facet &use_facet(const locale &_Loc);

    template <class _Facet>
    bool has_facet(const locale &_Loc) noexcept;

    /* Hands out facet id slots; the slot is written once with a compare exchange */
    size_t
    _Rt_locale_assign_id(
        long *_Slot) noexcept;

    /* What a named locale resolved to; a zero _Lcid is the C locale, code page 0 maps bytes to U+0000..U+00FF */
    struct _Rt_locale_desc
    {
        unsigned long _Lcid = 0;
        unsigned int _Code_page = 0;
    };

    inline constexpr unsigned int _Rt_cp_utf8 = 65001;

    class locale
    {
    public:
        class facet;
        class id;
        using category = int;

        static constexpr category none = 0;
        static constexpr category collate = 0x01;
        static constexpr category ctype = 0x02;
        static constexpr category monetary = 0x04;
        static constexpr category numeric = 0x08;
        static constexpr category time = 0x10;
        static constexpr category messages = 0x20;
        static constexpr category all = collate | ctype | monetary | numeric | time | messages;

        class facet
        {
        protected:
            explicit facet(
                size_t _Refs = 0) noexcept : _Uses(0), _Owned(_Refs == 0)
            {
            }

            virtual ~facet() = default;

        public:
            facet(const facet &) = delete;
            facet &operator=(const facet &) = delete;

            void _Rt_acquire() const noexcept { _InterlockedIncrement(&_Uses); }

            void
            _Rt_release() const noexcept
            {
                if (_InterlockedDecrement(&_Uses) == 0 && _Owned)
                    delete this;
            }

        private:
            mutable long _Uses;
            bool _Owned;
        };

        class id
        {
        public:
            constexpr id() noexcept : _Index(0)
            {
            }

            id(const id &) = delete;
            void operator=(const id &) = delete;

            _RTCPP_NODISCARD size_t
            _Rt_get() const noexcept
            {
                const long _Value = *static_cast<volatile long *>(&_Index);
                return _Value ? static_cast<size_t>(_Value) : _Rt_locale_assign_id(&_Index);
            }

        private:
            mutable long _Index;
        };

        locale() noexcept;

        locale(
            const locale &_Other) noexcept;

        explicit locale(
            const char *_Name);

        explicit locale(
            const string &_Name) : locale(_Name.c_str())
        {
        }

        locale(
            const locale &_Other,
            const char *_Name,
            category _Cats);

        locale(
            const locale &_Other,
            const string &_Name,
            category _Cats) : locale(_Other, _Name.c_str(), _Cats)
        {
        }

        template <class _Facet>
        locale(
            const locale &_Other,
            _Facet *_New);

        locale(
            const locale &_Other,
            const locale &_One,
            category _Cats);

        ~locale();

        const locale &
        operator=(
            const locale &_Other) noexcept;

        template <class _Facet>
        _RTCPP_NODISCARD locale
        combine(
            const locale &_Other) const;

        _RTCPP_NODISCARD string name() const;

        _RTCPP_NODISCARD bool
        operator==(
            const locale &_Other) const;

        template <class _Elem, class _Traits, class _Alloc>
        _RTCPP_NODISCARD bool
        operator()(
            const basic_string<_Elem, _Traits, _Alloc> &_Left,
            const basic_string<_Elem, _Traits, _Alloc> &_Right) const;

        static locale
        global(
            const locale &_Loc);

        static const locale &classic();

        /* Library internals */
        explicit locale(
            _Rt_locale_impl *_Impl_ptr) noexcept : _Impl(_Impl_ptr)
        {
        }

        _RTCPP_NODISCARD const facet *
        _Rt_find(
            size_t _Index) const noexcept;

        _RTCPP_NODISCARD _Rt_locale_impl *_Rt_impl() const noexcept { return _Impl; }

    private:
        _Rt_locale_impl *_Impl;
    };

    /* Shared body of a locale: facets indexed by id, and the name of each category */
    struct _Rt_locale_impl
    {
        long _Refs;
        bool _Permanent;
        size_t _Count;
        const locale::facet **_Facets;
        string _Names[6];
    };

    /* Defined in src/locale.cpp */
    _Rt_locale_impl *
    _Rt_locale_with_facet(
        const _Rt_locale_impl *_Source,
        const locale::facet *_New,
        size_t _Index);

    void
    _Rt_locale_destroy(
        _Rt_locale_impl *_Impl) noexcept;

    inline void
    _Rt_locale_acquire(
        _Rt_locale_impl *_Impl) noexcept
    {
        if (!_Impl->_Permanent)
            _InterlockedIncrement(&_Impl->_Refs);
    }

    inline void
    _Rt_locale_release(
        _Rt_locale_impl *_Impl) noexcept
    {
        if (!_Impl->_Permanent && _InterlockedDecrement(&_Impl->_Refs) == 0)
            _Rt_locale_destroy(_Impl);
    }

    inline
    locale::locale(
        const locale &_Other) noexcept : _Impl(_Other._Impl)
    {
        _Rt_locale_acquire(_Impl);
    }

    inline locale::~locale()
    {
        if (_Impl)
            _Rt_locale_release(_Impl);
    }

    inline const locale &
    locale::operator=(
        const locale &_Other) noexcept
    {
        _Rt_locale_acquire(_Other._Impl);
        _Rt_locale_release(_Impl);
        _Impl = _Other._Impl;
        return *this;
    }

    inline const locale::facet *
    locale::_Rt_find(
        size_t _Index) const noexcept
    {
        return _Index < _Impl->_Count ? _Impl->_Facets[_Index] : nullptr;
    }

    template <class _Facet>
    locale::locale(
        const locale &_Other,
        _Facet *_New)
    {
        if (_New)
        {
            _Impl = _Rt_locale_with_facet(_Other._Impl, _New, _Facet::id._Rt_get());
        }
        else
        {
            _Impl = _Other._Impl;
            _Rt_locale_acquire(_Impl);
        }
    }

    template <class _Facet>
    locale
    locale::combine(
        const locale &_Other) const
    {
        const facet *_Found = _Other._Rt_find(_Facet::id._Rt_get());

        if (!_Found)
            _Rt_throw_runtime_error("locale::combine: facet not present");
        return locale(_Rt_locale_with_facet(_Impl, _Found, _Facet::id._Rt_get()));
    }

    template <class _Facet>
    const _Facet &
    use_facet(
        const locale &_Loc)
    {
        const locale::facet *_Found = _Loc._Rt_find(_Facet::id._Rt_get());

        if (!_Found)
            _Rt_throw_bad_cast();
        return static_cast<const _Facet &>(*_Found);
    }

    template <class _Facet>
    bool
    has_facet(
        const locale &_Loc) noexcept
    {
        return _Loc._Rt_find(_Facet::id._Rt_get()) != nullptr;
    }

    /* Lookups into Windows NLS data, all in src/locale_nls.cpp */
    enum class _Rt_locale_item
    {
        decimal_point,
        thousands_sep,
        grouping,
        currency_symbol,
        intl_currency_symbol,
        mon_decimal_point,
        mon_thousands_sep,
        mon_grouping,
        positive_sign,
        negative_sign,
        frac_digits,
        intl_frac_digits,
        currency_position,
        negative_currency_format,
        am,
        pm,
        short_date,
        time_format,
        day_name,
        day_abbrev = day_name + 7,
        month_name = day_abbrev + 7,
        month_abbrev = month_name + 12,
        end = month_abbrev + 12
    };

    /* Resolves a locale name; false when Windows does not know it */
    bool
    _Rt_locale_lookup(
        const char *_Name,
        _Rt_locale_desc &_Desc,
        string *_Canonical);

    /* Resolves a name or throws runtime_error, as the _byname constructors must */
    _Rt_locale_desc
    _Rt_locale_lookup_or_throw(
        const char *_Name);

    wstring
    _Rt_locale_text(
        const _Rt_locale_desc &_Desc,
        _Rt_locale_item _Item);

    unsigned short
    _Rt_wide_ctype_mask(
        wchar_t _Char) noexcept;

    wchar_t
    _Rt_wide_case(
        const _Rt_locale_desc &_Desc,
        wchar_t _Char,
        bool _Upper) noexcept;

    void
    _Rt_locale_char_table(
        const _Rt_locale_desc &_Desc,
        unsigned short *_Table,
        char *_Upper,
        char *_Lower);

    /* Code page conversion of one character: bytes used, 0 when more input is needed, -1 when invalid */
    int
    _Rt_cp_decode(
        unsigned int _Code_page,
        const char *_First,
        size_t _Avail,
        wchar_t *_Out,
        int *_Out_count) noexcept;

    /* One character of one or two UTF-16 units to bytes; returns the byte count or -1 */
    int
    _Rt_cp_encode(
        unsigned int _Code_page,
        const wchar_t *_Units,
        int _Count,
        char *_Out) noexcept;

    int
    _Rt_cp_max_length(
        unsigned int _Code_page) noexcept;

    int
    _Rt_locale_compare(
        const _Rt_locale_desc &_Desc,
        const wchar_t *_Left,
        size_t _Left_count,
        const wchar_t *_Right,
        size_t _Right_count) noexcept;

    string
    _Rt_locale_sort_key(
        const _Rt_locale_desc &_Desc,
        const wchar_t *_Text,
        size_t _Count);

    /* Narrows NLS text into the locale's code page */
    string
    _Rt_locale_narrow(
        const _Rt_locale_desc &_Desc,
        const wstring &_Text);

    wstring
    _Rt_locale_widen(
        const _Rt_locale_desc &_Desc,
        const char *_Text,
        size_t _Count);

    /* ctype */

    struct ctype_base
    {
        using mask = unsigned short;

        static constexpr mask space = 0x0001;
        static constexpr mask print = 0x0002;
        static constexpr mask cntrl = 0x0004;
        static constexpr mask upper = 0x0008;
        static constexpr mask lower = 0x0010;
        static constexpr mask alpha = 0x0020;
        static constexpr mask digit = 0x0040;
        static constexpr mask punct = 0x0080;
        static constexpr mask xdigit = 0x0100;
        static constexpr mask blank = 0x0200;
        static constexpr mask alnum = alpha | digit;
        static constexpr mask graph = alnum | punct;
    };

    /* Classification of a code point below 128 in the C locale */
    _RTCPP_NODISCARD constexpr ctype_base::mask
    _Rt_ascii_mask(
        unsigned int _Code) noexcept
    {
        if (_Code >= 128)
            return 0;
        if (_Code == 0x7F || _Code < 0x20)
        {
            ctype_base::mask _Result = ctype_base::cntrl;
            if (_Code >= 0x09 && _Code <= 0x0D)
                _Result |= ctype_base::space;
            if (_Code == 0x09)
                _Result |= ctype_base::blank;
            return _Result;
        }
        if (_Code == 0x20)
            return ctype_base::space | ctype_base::print | ctype_base::blank;
        if (_Code >= '0' && _Code <= '9')
            return ctype_base::digit | ctype_base::xdigit | ctype_base::print;
        if (_Code >= 'A' && _Code <= 'Z')
            return static_cast<ctype_base::mask>(ctype_base::upper | ctype_base::alpha | ctype_base::print | (_Code <= 'F' ? ctype_base::xdigit : 0));
        if (_Code >= 'a' && _Code <= 'z')
            return static_cast<ctype_base::mask>(ctype_base::lower | ctype_base::alpha | ctype_base::print | (_Code <= 'f' ? ctype_base::xdigit : 0));
        return ctype_base::punct | ctype_base::print;
    }

    struct _Rt_classic_table_holder
    {
        ctype_base::mask _Table[256];

        constexpr _Rt_classic_table_holder() noexcept : _Table()
        {
            for (unsigned int _Code = 0; _Code < 256; ++_Code)
                _Table[_Code] = _Rt_ascii_mask(_Code);
        }
    };

    inline constexpr _Rt_classic_table_holder _Rt_classic_ctype{};

    template <class _Elem>
    class ctype : public locale::facet, public ctype_base
    {
    public:
        using char_type = _Elem;

        explicit ctype(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        _RTCPP_NODISCARD bool
        is(
            mask _Mask,
            _Elem _Char) const
        {
            return do_is(_Mask, _Char);
        }

        const _Elem *
        is(
            const _Elem *_First,
            const _Elem *_Last,
            mask *_Vec) const
        {
            return do_is(_First, _Last, _Vec);
        }

        const _Elem *
        scan_is(
            mask _Mask,
            const _Elem *_First,
            const _Elem *_Last) const
        {
            return do_scan_is(_Mask, _First, _Last);
        }

        const _Elem *
        scan_not(
            mask _Mask,
            const _Elem *_First,
            const _Elem *_Last) const
        {
            return do_scan_not(_Mask, _First, _Last);
        }

        _RTCPP_NODISCARD _Elem
        toupper(
            _Elem _Char) const
        {
            return do_toupper(_Char);
        }

        const _Elem *
        toupper(
            _Elem *_First,
            const _Elem *_Last) const
        {
            return do_toupper(_First, _Last);
        }

        _RTCPP_NODISCARD _Elem
        tolower(
            _Elem _Char) const
        {
            return do_tolower(_Char);
        }

        const _Elem *
        tolower(
            _Elem *_First,
            const _Elem *_Last) const
        {
            return do_tolower(_First, _Last);
        }

        _RTCPP_NODISCARD _Elem
        widen(
            char _Char) const
        {
            return do_widen(_Char);
        }

        const char *
        widen(
            const char *_First,
            const char *_Last,
            _Elem *_Dest) const
        {
            return do_widen(_First, _Last, _Dest);
        }

        _RTCPP_NODISCARD char
        narrow(
            _Elem _Char,
            char _Default) const
        {
            return do_narrow(_Char, _Default);
        }

        const _Elem *
        narrow(
            const _Elem *_First,
            const _Elem *_Last,
            char _Default,
            char *_Dest) const
        {
            return do_narrow(_First, _Last, _Default, _Dest);
        }

        static locale::id id;

    protected:
        ~ctype() override = default;

        static unsigned int
        _Rt_code(
            _Elem _Char) noexcept
        {
            return static_cast<unsigned int>(static_cast<make_unsigned_t<_Elem>>(_Char));
        }

        virtual bool
        do_is(
            mask _Mask,
            _Elem _Char) const
        {
            return (_Rt_ascii_mask(_Rt_code(_Char)) & _Mask) != 0;
        }

        virtual const _Elem *
        do_is(
            const _Elem *_First,
            const _Elem *_Last,
            mask *_Vec) const
        {
            for (; _First != _Last; ++_First, ++_Vec)
                *_Vec = _Rt_ascii_mask(_Rt_code(*_First));
            return _Last;
        }

        virtual const _Elem *
        do_scan_is(
            mask _Mask,
            const _Elem *_First,
            const _Elem *_Last) const
        {
            while (_First != _Last && !do_is(_Mask, *_First))
                ++_First;
            return _First;
        }

        virtual const _Elem *
        do_scan_not(
            mask _Mask,
            const _Elem *_First,
            const _Elem *_Last) const
        {
            while (_First != _Last && do_is(_Mask, *_First))
                ++_First;
            return _First;
        }

        virtual _Elem
        do_toupper(
            _Elem _Char) const
        {
            const unsigned int _Code = _Rt_code(_Char);
            return _Code >= 'a' && _Code <= 'z' ? static_cast<_Elem>(_Code - 'a' + 'A') : _Char;
        }

        virtual const _Elem *
        do_toupper(
            _Elem *_First,
            const _Elem *_Last) const
        {
            for (; _First != _Last; ++_First)
                *_First = do_toupper(*_First);
            return _Last;
        }

        virtual _Elem
        do_tolower(
            _Elem _Char) const
        {
            const unsigned int _Code = _Rt_code(_Char);
            return _Code >= 'A' && _Code <= 'Z' ? static_cast<_Elem>(_Code - 'A' + 'a') : _Char;
        }

        virtual const _Elem *
        do_tolower(
            _Elem *_First,
            const _Elem *_Last) const
        {
            for (; _First != _Last; ++_First)
                *_First = do_tolower(*_First);
            return _Last;
        }

        virtual _Elem
        do_widen(
            char _Char) const
        {
            return static_cast<_Elem>(static_cast<unsigned char>(_Char));
        }

        virtual const char *
        do_widen(
            const char *_First,
            const char *_Last,
            _Elem *_Dest) const
        {
            for (; _First != _Last; ++_First, ++_Dest)
                *_Dest = do_widen(*_First);
            return _Last;
        }

        virtual char
        do_narrow(
            _Elem _Char,
            char _Default) const
        {
            const unsigned int _Code = _Rt_code(_Char);
            return _Code < 128 ? static_cast<char>(_Code) : _Default;
        }

        virtual const _Elem *
        do_narrow(
            const _Elem *_First,
            const _Elem *_Last,
            char _Default,
            char *_Dest) const
        {
            for (; _First != _Last; ++_First, ++_Dest)
                *_Dest = do_narrow(*_First, _Default);
            return _Last;
        }
    };

    template <class _Elem>
    locale::id ctype<_Elem>::id;

    template <>
    class ctype<char> : public locale::facet, public ctype_base
    {
    public:
        using char_type = char;

        explicit ctype(
            const mask *_Tab = nullptr,
            bool _Del = false,
            size_t _Refs = 0) : locale::facet(_Refs), _Table(_Tab ? _Tab : classic_table()), _Delete(_Tab ? _Del : false)
        {
        }

        _RTCPP_NODISCARD bool
        is(
            mask _Mask,
            char _Char) const
        {
            return (_Table[static_cast<unsigned char>(_Char)] & _Mask) != 0;
        }

        const char *
        is(
            const char *_First,
            const char *_Last,
            mask *_Vec) const
        {
            for (; _First != _Last; ++_First, ++_Vec)
                *_Vec = _Table[static_cast<unsigned char>(*_First)];
            return _Last;
        }

        const char *
        scan_is(
            mask _Mask,
            const char *_First,
            const char *_Last) const
        {
            while (_First != _Last && !is(_Mask, *_First))
                ++_First;
            return _First;
        }

        const char *
        scan_not(
            mask _Mask,
            const char *_First,
            const char *_Last) const
        {
            while (_First != _Last && is(_Mask, *_First))
                ++_First;
            return _First;
        }

        _RTCPP_NODISCARD char
        toupper(
            char _Char) const
        {
            return do_toupper(_Char);
        }

        const char *
        toupper(
            char *_First,
            const char *_Last) const
        {
            return do_toupper(_First, _Last);
        }

        _RTCPP_NODISCARD char
        tolower(
            char _Char) const
        {
            return do_tolower(_Char);
        }

        const char *
        tolower(
            char *_First,
            const char *_Last) const
        {
            return do_tolower(_First, _Last);
        }

        _RTCPP_NODISCARD char
        widen(
            char _Char) const
        {
            return do_widen(_Char);
        }

        const char *
        widen(
            const char *_First,
            const char *_Last,
            char *_Dest) const
        {
            return do_widen(_First, _Last, _Dest);
        }

        _RTCPP_NODISCARD char
        narrow(
            char _Char,
            char _Default) const
        {
            return do_narrow(_Char, _Default);
        }

        const char *
        narrow(
            const char *_First,
            const char *_Last,
            char _Default,
            char *_Dest) const
        {
            return do_narrow(_First, _Last, _Default, _Dest);
        }

        inline static locale::id id;
        static constexpr size_t table_size = 256;

        _RTCPP_NODISCARD const mask *table() const noexcept { return _Table; }
        _RTCPP_NODISCARD static const mask *classic_table() noexcept { return _Rt_classic_ctype._Table; }

    protected:
        ~ctype() override
        {
            if (_Delete)
                delete[] _Table;
        }

        virtual char
        do_toupper(
            char _Char) const
        {
            return _Char >= 'a' && _Char <= 'z' ? static_cast<char>(_Char - 'a' + 'A') : _Char;
        }

        virtual const char *
        do_toupper(
            char *_First,
            const char *_Last) const
        {
            for (; _First != _Last; ++_First)
                *_First = do_toupper(*_First);
            return _Last;
        }

        virtual char
        do_tolower(
            char _Char) const
        {
            return _Char >= 'A' && _Char <= 'Z' ? static_cast<char>(_Char - 'A' + 'a') : _Char;
        }

        virtual const char *
        do_tolower(
            char *_First,
            const char *_Last) const
        {
            for (; _First != _Last; ++_First)
                *_First = do_tolower(*_First);
            return _Last;
        }

        virtual char
        do_widen(
            char _Char) const
        {
            return _Char;
        }

        virtual const char *
        do_widen(
            const char *_First,
            const char *_Last,
            char *_Dest) const
        {
            if (_First != _Last)
                ::memcpy(_Dest, _First, static_cast<size_t>(_Last - _First));
            return _Last;
        }

        virtual char
        do_narrow(
            char _Char,
            char) const
        {
            return _Char;
        }

        virtual const char *
        do_narrow(
            const char *_First,
            const char *_Last,
            char,
            char *_Dest) const
        {
            if (_First != _Last)
                ::memcpy(_Dest, _First, static_cast<size_t>(_Last - _First));
            return _Last;
        }

    private:
        const mask *_Table;
        bool _Delete;
    };

    /* The C locale maps wide characters below 256 one to one onto bytes; classification follows Unicode */
    template <>
    class ctype<wchar_t> : public locale::facet, public ctype_base
    {
    public:
        using char_type = wchar_t;

        explicit ctype(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        _RTCPP_NODISCARD bool
        is(
            mask _Mask,
            wchar_t _Char) const
        {
            return do_is(_Mask, _Char);
        }

        const wchar_t *
        is(
            const wchar_t *_First,
            const wchar_t *_Last,
            mask *_Vec) const
        {
            return do_is(_First, _Last, _Vec);
        }

        const wchar_t *
        scan_is(
            mask _Mask,
            const wchar_t *_First,
            const wchar_t *_Last) const
        {
            return do_scan_is(_Mask, _First, _Last);
        }

        const wchar_t *
        scan_not(
            mask _Mask,
            const wchar_t *_First,
            const wchar_t *_Last) const
        {
            return do_scan_not(_Mask, _First, _Last);
        }

        _RTCPP_NODISCARD wchar_t
        toupper(
            wchar_t _Char) const
        {
            return do_toupper(_Char);
        }

        const wchar_t *
        toupper(
            wchar_t *_First,
            const wchar_t *_Last) const
        {
            return do_toupper(_First, _Last);
        }

        _RTCPP_NODISCARD wchar_t
        tolower(
            wchar_t _Char) const
        {
            return do_tolower(_Char);
        }

        const wchar_t *
        tolower(
            wchar_t *_First,
            const wchar_t *_Last) const
        {
            return do_tolower(_First, _Last);
        }

        _RTCPP_NODISCARD wchar_t
        widen(
            char _Char) const
        {
            return do_widen(_Char);
        }

        const char *
        widen(
            const char *_First,
            const char *_Last,
            wchar_t *_Dest) const
        {
            return do_widen(_First, _Last, _Dest);
        }

        _RTCPP_NODISCARD char
        narrow(
            wchar_t _Char,
            char _Default) const
        {
            return do_narrow(_Char, _Default);
        }

        const wchar_t *
        narrow(
            const wchar_t *_First,
            const wchar_t *_Last,
            char _Default,
            char *_Dest) const
        {
            return do_narrow(_First, _Last, _Default, _Dest);
        }

        inline static locale::id id;

    protected:
        ~ctype() override = default;

        virtual bool
        do_is(
            mask _Mask,
            wchar_t _Char) const
        {
            return (_Rt_mask_of(_Char) & _Mask) != 0;
        }

        virtual const wchar_t *
        do_is(
            const wchar_t *_First,
            const wchar_t *_Last,
            mask *_Vec) const
        {
            for (; _First != _Last; ++_First, ++_Vec)
                *_Vec = _Rt_mask_of(*_First);
            return _Last;
        }

        virtual const wchar_t *
        do_scan_is(
            mask _Mask,
            const wchar_t *_First,
            const wchar_t *_Last) const
        {
            while (_First != _Last && !do_is(_Mask, *_First))
                ++_First;
            return _First;
        }

        virtual const wchar_t *
        do_scan_not(
            mask _Mask,
            const wchar_t *_First,
            const wchar_t *_Last) const
        {
            while (_First != _Last && do_is(_Mask, *_First))
                ++_First;
            return _First;
        }

        virtual wchar_t
        do_toupper(
            wchar_t _Char) const
        {
            return _Char >= L'a' && _Char <= L'z' ? static_cast<wchar_t>(_Char - L'a' + L'A') : _Char;
        }

        virtual const wchar_t *
        do_toupper(
            wchar_t *_First,
            const wchar_t *_Last) const
        {
            for (; _First != _Last; ++_First)
                *_First = do_toupper(*_First);
            return _Last;
        }

        virtual wchar_t
        do_tolower(
            wchar_t _Char) const
        {
            return _Char >= L'A' && _Char <= L'Z' ? static_cast<wchar_t>(_Char - L'A' + L'a') : _Char;
        }

        virtual const wchar_t *
        do_tolower(
            wchar_t *_First,
            const wchar_t *_Last) const
        {
            for (; _First != _Last; ++_First)
                *_First = do_tolower(*_First);
            return _Last;
        }

        virtual wchar_t
        do_widen(
            char _Char) const
        {
            return static_cast<wchar_t>(static_cast<unsigned char>(_Char));
        }

        virtual const char *
        do_widen(
            const char *_First,
            const char *_Last,
            wchar_t *_Dest) const
        {
            for (; _First != _Last; ++_First, ++_Dest)
                *_Dest = do_widen(*_First);
            return _Last;
        }

        virtual char
        do_narrow(
            wchar_t _Char,
            char _Default) const
        {
            return _Char < 256 ? static_cast<char>(_Char) : _Default;
        }

        virtual const wchar_t *
        do_narrow(
            const wchar_t *_First,
            const wchar_t *_Last,
            char _Default,
            char *_Dest) const
        {
            for (; _First != _Last; ++_First, ++_Dest)
                *_Dest = do_narrow(*_First, _Default);
            return _Last;
        }

        static mask
        _Rt_mask_of(
            wchar_t _Char) noexcept
        {
            return _Char < 128 ? _Rt_classic_ctype._Table[_Char] : _Rt_wide_ctype_mask(_Char);
        }
    };

    template <class _Elem>
    class ctype_byname : public ctype<_Elem>
    {
    public:
        using mask = typename ctype<_Elem>::mask;

        explicit ctype_byname(
            const char *_Name,
            size_t _Refs = 0) : ctype<_Elem>(_Refs)
        {
            (void)_Rt_locale_lookup_or_throw(_Name);
        }

        explicit ctype_byname(
            const string &_Name,
            size_t _Refs = 0) : ctype_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~ctype_byname() override = default;
    };

    /* Builds the byte table of a named locale before the ctype<char> base takes it */
    struct _Rt_char_ctype_data
    {
        ctype_base::mask *_Table;
        char _Upper[256];
        char _Lower[256];
        _Rt_locale_desc _Desc;

        explicit _Rt_char_ctype_data(
            const char *_Name) : _Table(nullptr)
        {
            _Desc = _Rt_locale_lookup_or_throw(_Name);
            _Table = new ctype_base::mask[256];
            _Rt_locale_char_table(_Desc, _Table, _Upper, _Lower);
        }
    };

    template <>
    class ctype_byname<char> : private _Rt_char_ctype_data, public ctype<char>
    {
    public:
        explicit ctype_byname(
            const char *_Name,
            size_t _Refs = 0) : _Rt_char_ctype_data(_Name), ctype<char>(_Rt_char_ctype_data::_Table, true, _Refs)
        {
        }

        explicit ctype_byname(
            const string &_Name,
            size_t _Refs = 0) : ctype_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~ctype_byname() override = default;

        char
        do_toupper(
            char _Char) const override
        {
            return _Upper[static_cast<unsigned char>(_Char)];
        }

        const char *
        do_toupper(
            char *_First,
            const char *_Last) const override
        {
            for (; _First != _Last; ++_First)
                *_First = _Upper[static_cast<unsigned char>(*_First)];
            return _Last;
        }

        char
        do_tolower(
            char _Char) const override
        {
            return _Lower[static_cast<unsigned char>(_Char)];
        }

        const char *
        do_tolower(
            char *_First,
            const char *_Last) const override
        {
            for (; _First != _Last; ++_First)
                *_First = _Lower[static_cast<unsigned char>(*_First)];
            return _Last;
        }
    };

    template <>
    class ctype_byname<wchar_t> : public ctype<wchar_t>
    {
    public:
        explicit ctype_byname(
            const char *_Name,
            size_t _Refs = 0) : ctype<wchar_t>(_Refs), _Desc(_Rt_locale_lookup_or_throw(_Name))
        {
        }

        explicit ctype_byname(
            const string &_Name,
            size_t _Refs = 0) : ctype_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~ctype_byname() override = default;

        wchar_t
        do_toupper(
            wchar_t _Char) const override
        {
            return _Desc._Lcid ? _Rt_wide_case(_Desc, _Char, true) : ctype<wchar_t>::do_toupper(_Char);
        }

        const wchar_t *
        do_toupper(
            wchar_t *_First,
            const wchar_t *_Last) const override
        {
            for (; _First != _Last; ++_First)
                *_First = do_toupper(*_First);
            return _Last;
        }

        wchar_t
        do_tolower(
            wchar_t _Char) const override
        {
            return _Desc._Lcid ? _Rt_wide_case(_Desc, _Char, false) : ctype<wchar_t>::do_tolower(_Char);
        }

        const wchar_t *
        do_tolower(
            wchar_t *_First,
            const wchar_t *_Last) const override
        {
            for (; _First != _Last; ++_First)
                *_First = do_tolower(*_First);
            return _Last;
        }

        wchar_t
        do_widen(
            char _Char) const override
        {
            wchar_t _Units[2];
            int _Count = 0;

            if (_Desc._Code_page == 0)
                return ctype<wchar_t>::do_widen(_Char);
            if (_Rt_cp_decode(_Desc._Code_page, &_Char, 1, _Units, &_Count) == 1 && _Count == 1)
                return _Units[0];
            return static_cast<wchar_t>(0xFFFF);
        }

        char
        do_narrow(
            wchar_t _Char,
            char _Default) const override
        {
            char _Bytes[8];

            if (_Desc._Code_page == 0)
                return ctype<wchar_t>::do_narrow(_Char, _Default);
            return _Rt_cp_encode(_Desc._Code_page, &_Char, 1, _Bytes) == 1 ? _Bytes[0] : _Default;
        }

    private:
        _Rt_locale_desc _Desc;
    };

    /* Convenience classification */

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isspace(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::space, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isprint(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::print, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    iscntrl(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::cntrl, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isupper(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::upper, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    islower(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::lower, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isalpha(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::alpha, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isdigit(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::digit, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    ispunct(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::punct, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isxdigit(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::xdigit, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isalnum(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::alnum, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isgraph(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::graph, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD bool
    isblank(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).is(ctype_base::blank, _Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD _Elem
    toupper(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).toupper(_Char);
    }

    template <class _Elem>
    _RTCPP_NODISCARD _Elem
    tolower(
        _Elem _Char,
        const locale &_Loc)
    {
        return use_facet<ctype<_Elem>>(_Loc).tolower(_Char);
    }

    /* codecvt */

    class codecvt_base
    {
    public:
        enum result
        {
            ok,
            partial,
            error,
            noconv
        };
    };

    /* UTF-8 decode of one sequence: bytes used, 0 when the input ends inside it, -1 when invalid */
    template <class _Byte>
    int
    _Rt_utf8_decode_one(
        const _Byte *_First,
        const _Byte *_Last,
        char32_t &_Code) noexcept
    {
        const unsigned int _Lead = static_cast<unsigned char>(*_First);
        int _Need;
        char32_t _Value;
        char32_t _Least;

        if (_Lead < 0x80)
        {
            _Code = _Lead;
            return 1;
        }
        if (_Lead < 0xC2)
            return -1;
        if (_Lead < 0xE0)
        {
            _Need = 2;
            _Value = _Lead & 0x1F;
            _Least = 0x80;
        }
        else if (_Lead < 0xF0)
        {
            _Need = 3;
            _Value = _Lead & 0x0F;
            _Least = 0x800;
        }
        else if (_Lead < 0xF5)
        {
            _Need = 4;
            _Value = _Lead & 0x07;
            _Least = 0x10000;
        }
        else
        {
            return -1;
        }

        for (int _Index = 1; _Index < _Need; ++_Index)
        {
            if (_First + _Index == _Last)
                return 0;

            const unsigned int _Next = static_cast<unsigned char>(_First[_Index]);
            if ((_Next & 0xC0) != 0x80)
                return -1;
            _Value = (_Value << 6) | (_Next & 0x3F);
        }

        if (_Value < _Least || _Value > 0x10FFFF || (_Value >= 0xD800 && _Value <= 0xDFFF))
            return -1;
        _Code = _Value;
        return _Need;
    }

    /* Writes up to four bytes and returns how many */
    template <class _Byte>
    int
    _Rt_utf8_encode_one(
        char32_t _Code,
        _Byte *_Out) noexcept
    {
        if (_Code < 0x80)
        {
            _Out[0] = static_cast<_Byte>(_Code);
            return 1;
        }
        if (_Code < 0x800)
        {
            _Out[0] = static_cast<_Byte>(0xC0 | (_Code >> 6));
            _Out[1] = static_cast<_Byte>(0x80 | (_Code & 0x3F));
            return 2;
        }
        if (_Code < 0x10000)
        {
            _Out[0] = static_cast<_Byte>(0xE0 | (_Code >> 12));
            _Out[1] = static_cast<_Byte>(0x80 | ((_Code >> 6) & 0x3F));
            _Out[2] = static_cast<_Byte>(0x80 | (_Code & 0x3F));
            return 3;
        }
        _Out[0] = static_cast<_Byte>(0xF0 | (_Code >> 18));
        _Out[1] = static_cast<_Byte>(0x80 | ((_Code >> 12) & 0x3F));
        _Out[2] = static_cast<_Byte>(0x80 | ((_Code >> 6) & 0x3F));
        _Out[3] = static_cast<_Byte>(0x80 | (_Code & 0x3F));
        return 4;
    }

    /*
     * UTF-8 to UTF-16. A low surrogate that did not fit waits in _State. _Max_code limits the accepted code
     * points; _Ucs2 refuses anything that needs a surrogate pair.
     */
    template <class _Byte, class _Unit>
    codecvt_base::result
    _Rt_utf8_to_utf16(
        int &_State,
        const _Byte *_From,
        const _Byte *_From_end,
        const _Byte *&_From_next,
        _Unit *_To,
        _Unit *_To_end,
        _Unit *&_To_next,
        char32_t _Max_code,
        bool _Ucs2) noexcept
    {
        codecvt_base::result _Result = codecvt_base::ok;

        if (_State)
        {
            if (_To == _To_end)
            {
                _From_next = _From;
                _To_next = _To;
                return codecvt_base::partial;
            }
            *_To++ = static_cast<_Unit>(_State);
            _State = 0;
        }

        while (_From != _From_end)
        {
            char32_t _Code;

            if (_To == _To_end)
            {
                _Result = codecvt_base::partial;
                break;
            }

            const int _Used = _Rt_utf8_decode_one(_From, _From_end, _Code);
            if (_Used == 0)
            {
                _Result = codecvt_base::partial;
                break;
            }
            if (_Used < 0 || _Code > _Max_code || (_Ucs2 && _Code >= 0x10000))
            {
                _Result = codecvt_base::error;
                break;
            }

            if (_Code >= 0x10000)
            {
                _Code -= 0x10000;
                *_To++ = static_cast<_Unit>(0xD800 + (_Code >> 10));
                const int _Low = static_cast<int>(0xDC00 + (_Code & 0x3FF));
                if (_To == _To_end)
                    _State = _Low;
                else
                    *_To++ = static_cast<_Unit>(_Low);
            }
            else
            {
                *_To++ = static_cast<_Unit>(_Code);
            }
            _From += _Used;
        }

        if (_Result == codecvt_base::ok && _State)
            _Result = codecvt_base::partial;
        _From_next = _From;
        _To_next = _To;
        return _Result;
    }

    template <class _Unit, class _Byte>
    codecvt_base::result
    _Rt_utf16_to_utf8(
        const _Unit *_From,
        const _Unit *_From_end,
        const _Unit *&_From_next,
        _Byte *_To,
        _Byte *_To_end,
        _Byte *&_To_next,
        char32_t _Max_code,
        bool _Ucs2) noexcept
    {
        codecvt_base::result _Result = codecvt_base::ok;

        while (_From != _From_end)
        {
            char32_t _Code = static_cast<char32_t>(static_cast<make_unsigned_t<_Unit>>(*_From));
            int _Used = 1;

            if (_Code >= 0xD800 && _Code <= 0xDBFF && !_Ucs2)
            {
                if (_From + 1 == _From_end)
                {
                    _Result = codecvt_base::partial;
                    break;
                }

                const char32_t _Low = static_cast<char32_t>(static_cast<make_unsigned_t<_Unit>>(_From[1]));
                if (_Low < 0xDC00 || _Low > 0xDFFF)
                {
                    _Result = codecvt_base::error;
                    break;
                }
                _Code = 0x10000 + ((_Code - 0xD800) << 10) + (_Low - 0xDC00);
                _Used = 2;
            }
            else if (_Code >= 0xD800 && _Code <= 0xDFFF)
            {
                _Result = codecvt_base::error;
                break;
            }

            if (_Code > _Max_code)
            {
                _Result = codecvt_base::error;
                break;
            }

            _Byte _Bytes[4];
            const int _Length = _Rt_utf8_encode_one(_Code, _Bytes);
            if (_To_end - _To < _Length)
            {
                _Result = codecvt_base::partial;
                break;
            }
            for (int _Index = 0; _Index < _Length; ++_Index)
                *_To++ = _Bytes[_Index];
            _From += _Used;
        }

        _From_next = _From;
        _To_next = _To;
        return _Result;
    }

    template <class _Byte, class _Unit>
    codecvt_base::result
    _Rt_utf8_to_utf32(
        const _Byte *_From,
        const _Byte *_From_end,
        const _Byte *&_From_next,
        _Unit *_To,
        _Unit *_To_end,
        _Unit *&_To_next,
        char32_t _Max_code) noexcept
    {
        codecvt_base::result _Result = codecvt_base::ok;

        while (_From != _From_end)
        {
            char32_t _Code;

            if (_To == _To_end)
            {
                _Result = codecvt_base::partial;
                break;
            }

            const int _Used = _Rt_utf8_decode_one(_From, _From_end, _Code);
            if (_Used == 0)
            {
                _Result = codecvt_base::partial;
                break;
            }
            if (_Used < 0 || _Code > _Max_code)
            {
                _Result = codecvt_base::error;
                break;
            }
            *_To++ = static_cast<_Unit>(_Code);
            _From += _Used;
        }

        _From_next = _From;
        _To_next = _To;
        return _Result;
    }

    template <class _Unit, class _Byte>
    codecvt_base::result
    _Rt_utf32_to_utf8(
        const _Unit *_From,
        const _Unit *_From_end,
        const _Unit *&_From_next,
        _Byte *_To,
        _Byte *_To_end,
        _Byte *&_To_next,
        char32_t _Max_code) noexcept
    {
        codecvt_base::result _Result = codecvt_base::ok;

        while (_From != _From_end)
        {
            const char32_t _Code = static_cast<char32_t>(*_From);

            if (_Code > _Max_code || _Code > 0x10FFFF || (_Code >= 0xD800 && _Code <= 0xDFFF))
            {
                _Result = codecvt_base::error;
                break;
            }

            _Byte _Bytes[4];
            const int _Length = _Rt_utf8_encode_one(_Code, _Bytes);
            if (_To_end - _To < _Length)
            {
                _Result = codecvt_base::partial;
                break;
            }
            for (int _Index = 0; _Index < _Length; ++_Index)
                *_To++ = _Bytes[_Index];
            ++_From;
        }

        _From_next = _From;
        _To_next = _To;
        return _Result;
    }

    /* Bytes of UTF-8 that make up at most _Max characters of the internal form; _Units_per_pair is 2 for UTF-16 */
    template <class _Byte>
    int
    _Rt_utf8_length(
        const _Byte *_From,
        const _Byte *_From_end,
        size_t _Max,
        char32_t _Max_code,
        int _Units_per_pair) noexcept
    {
        const _Byte *const _Start = _From;
        size_t _Produced = 0;

        while (_From != _From_end && _Produced < _Max)
        {
            char32_t _Code;
            const int _Used = _Rt_utf8_decode_one(_From, _From_end, _Code);

            if (_Used <= 0 || _Code > _Max_code)
                break;

            const size_t _Units = _Code >= 0x10000 ? static_cast<size_t>(_Units_per_pair) : 1;
            if (_Units > 1 && _Produced + _Units > _Max)
                break;
            _Produced += _Units;
            _From += _Used;
        }
        return static_cast<int>(_From - _Start);
    }

    template <class _Intern, class _Extern, class _State>
    class codecvt : public locale::facet, public codecvt_base
    {
    public:
        using intern_type = _Intern;
        using extern_type = _Extern;
        using state_type = _State;

        explicit codecvt(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        result
        out(
            state_type &_St,
            const intern_type *_From,
            const intern_type *_From_end,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_out(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        result
        unshift(
            state_type &_St,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_unshift(_St, _To, _To_end, _To_next);
        }

        result
        in(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_From_end,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *_To_end,
            intern_type *&_To_next) const
        {
            return do_in(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        _RTCPP_NODISCARD int encoding() const noexcept { return do_encoding(); }
        _RTCPP_NODISCARD bool always_noconv() const noexcept { return do_always_noconv(); }

        _RTCPP_NODISCARD int
        length(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            return do_length(_St, _From, _End, _Max);
        }

        _RTCPP_NODISCARD int max_length() const noexcept { return do_max_length(); }

        static locale::id id;

    protected:
        ~codecvt() override = default;

        virtual result
        do_out(
            state_type &,
            const intern_type *_From,
            const intern_type *,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *,
            extern_type *&_To_next) const
        {
            _From_next = _From;
            _To_next = _To;
            return noconv;
        }

        virtual result
        do_unshift(
            state_type &,
            extern_type *_To,
            extern_type *,
            extern_type *&_To_next) const
        {
            _To_next = _To;
            return noconv;
        }

        virtual result
        do_in(
            state_type &,
            const extern_type *_From,
            const extern_type *,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *,
            intern_type *&_To_next) const
        {
            _From_next = _From;
            _To_next = _To;
            return noconv;
        }

        virtual int do_encoding() const noexcept { return 1; }
        virtual bool do_always_noconv() const noexcept { return true; }

        virtual int
        do_length(
            state_type &,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            const size_t _Avail = static_cast<size_t>(_End - _From);
            return static_cast<int>(_Avail < _Max ? _Avail : _Max);
        }

        virtual int do_max_length() const noexcept { return 1; }
    };

    template <class _Intern, class _Extern, class _State>
    locale::id codecvt<_Intern, _Extern, _State>::id;

    /* Shared shape of the Unicode specializations: UTF-8 bytes on the outside */
    template <class _Intern, class _Extern, bool _Utf16>
    class _Rt_codecvt_utf8_base : public locale::facet, public codecvt_base
    {
    public:
        using intern_type = _Intern;
        using extern_type = _Extern;
        using state_type = mbstate_t;

        explicit _Rt_codecvt_utf8_base(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        result
        out(
            state_type &_St,
            const intern_type *_From,
            const intern_type *_From_end,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_out(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        result
        unshift(
            state_type &_St,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_unshift(_St, _To, _To_end, _To_next);
        }

        result
        in(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_From_end,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *_To_end,
            intern_type *&_To_next) const
        {
            return do_in(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        _RTCPP_NODISCARD int encoding() const noexcept { return do_encoding(); }
        _RTCPP_NODISCARD bool always_noconv() const noexcept { return do_always_noconv(); }

        _RTCPP_NODISCARD int
        length(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            return do_length(_St, _From, _End, _Max);
        }

        _RTCPP_NODISCARD int max_length() const noexcept { return do_max_length(); }

    protected:
        ~_Rt_codecvt_utf8_base() override = default;

        virtual result
        do_out(
            state_type &,
            const intern_type *_From,
            const intern_type *_From_end,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            if constexpr (_Utf16)
                return _Rt_utf16_to_utf8(_From, _From_end, _From_next, _To, _To_end, _To_next, 0x10FFFF, false);
            else
                return _Rt_utf32_to_utf8(_From, _From_end, _From_next, _To, _To_end, _To_next, 0x10FFFF);
        }

        virtual result
        do_unshift(
            state_type &,
            extern_type *_To,
            extern_type *,
            extern_type *&_To_next) const
        {
            _To_next = _To;
            return noconv;
        }

        virtual result
        do_in(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_From_end,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *_To_end,
            intern_type *&_To_next) const
        {
            if constexpr (_Utf16)
                return _Rt_utf8_to_utf16(_St, _From, _From_end, _From_next, _To, _To_end, _To_next, 0x10FFFF, false);
            else
                return _Rt_utf8_to_utf32(_From, _From_end, _From_next, _To, _To_end, _To_next, 0x10FFFF);
        }

        virtual int do_encoding() const noexcept { return 0; }
        virtual bool do_always_noconv() const noexcept { return false; }

        virtual int
        do_length(
            state_type &,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            return _Rt_utf8_length(_From, _End, _Max, 0x10FFFF, _Utf16 ? 2 : 1);
        }

        virtual int do_max_length() const noexcept { return 4; }
    };

    template <>
    class codecvt<char, char, mbstate_t> : public locale::facet, public codecvt_base
    {
    public:
        using intern_type = char;
        using extern_type = char;
        using state_type = mbstate_t;

        explicit codecvt(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        result
        out(
            state_type &_St,
            const intern_type *_From,
            const intern_type *_From_end,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_out(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        result
        unshift(
            state_type &_St,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_unshift(_St, _To, _To_end, _To_next);
        }

        result
        in(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_From_end,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *_To_end,
            intern_type *&_To_next) const
        {
            return do_in(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        _RTCPP_NODISCARD int encoding() const noexcept { return do_encoding(); }
        _RTCPP_NODISCARD bool always_noconv() const noexcept { return do_always_noconv(); }

        _RTCPP_NODISCARD int
        length(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            return do_length(_St, _From, _End, _Max);
        }

        _RTCPP_NODISCARD int max_length() const noexcept { return do_max_length(); }

        inline static locale::id id;

    protected:
        ~codecvt() override = default;

        virtual result
        do_out(
            state_type &,
            const intern_type *_From,
            const intern_type *,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *,
            extern_type *&_To_next) const
        {
            _From_next = _From;
            _To_next = _To;
            return noconv;
        }

        virtual result
        do_unshift(
            state_type &,
            extern_type *_To,
            extern_type *,
            extern_type *&_To_next) const
        {
            _To_next = _To;
            return noconv;
        }

        virtual result
        do_in(
            state_type &,
            const extern_type *_From,
            const extern_type *,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *,
            intern_type *&_To_next) const
        {
            _From_next = _From;
            _To_next = _To;
            return noconv;
        }

        virtual int do_encoding() const noexcept { return 1; }
        virtual bool do_always_noconv() const noexcept { return true; }

        virtual int
        do_length(
            state_type &,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            const size_t _Avail = static_cast<size_t>(_End - _From);
            return static_cast<int>(_Avail < _Max ? _Avail : _Max);
        }

        virtual int do_max_length() const noexcept { return 1; }
    };

    /*
     * Wide text is UTF-16. The narrow side follows the locale: bytes map straight to U+0000..U+00FF in
     * the C locale, UTF-8 for the UTF-8 locales, and the locale's code page otherwise.
     */
    template <>
    class codecvt<wchar_t, char, mbstate_t> : public locale::facet, public codecvt_base
    {
    public:
        using intern_type = wchar_t;
        using extern_type = char;
        using state_type = mbstate_t;

        explicit codecvt(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        result
        out(
            state_type &_St,
            const intern_type *_From,
            const intern_type *_From_end,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_out(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        result
        unshift(
            state_type &_St,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            return do_unshift(_St, _To, _To_end, _To_next);
        }

        result
        in(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_From_end,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *_To_end,
            intern_type *&_To_next) const
        {
            return do_in(_St, _From, _From_end, _From_next, _To, _To_end, _To_next);
        }

        _RTCPP_NODISCARD int encoding() const noexcept { return do_encoding(); }
        _RTCPP_NODISCARD bool always_noconv() const noexcept { return do_always_noconv(); }

        _RTCPP_NODISCARD int
        length(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            return do_length(_St, _From, _End, _Max);
        }

        _RTCPP_NODISCARD int max_length() const noexcept { return do_max_length(); }

        inline static locale::id id;

    protected:
        ~codecvt() override = default;

        virtual result
        do_out(
            state_type &,
            const intern_type *_From,
            const intern_type *_From_end,
            const intern_type *&_From_next,
            extern_type *_To,
            extern_type *_To_end,
            extern_type *&_To_next) const
        {
            if (_Desc._Code_page == _Rt_cp_utf8)
                return _Rt_utf16_to_utf8(_From, _From_end, _From_next, _To, _To_end, _To_next, 0x10FFFF, false);

            result _Result = ok;
            while (_From != _From_end)
            {
                if (_Desc._Code_page == 0)
                {
                    if (*_From > 0xFF)
                    {
                        _Result = error;
                        break;
                    }
                    if (_To == _To_end)
                    {
                        _Result = partial;
                        break;
                    }
                    *_To++ = static_cast<char>(*_From++);
                    continue;
                }

                int _Units = 1;
                if (*_From >= 0xD800 && *_From <= 0xDBFF)
                {
                    if (_From + 1 == _From_end)
                    {
                        _Result = partial;
                        break;
                    }
                    _Units = 2;
                }

                char _Bytes[8];
                const int _Length = _Rt_cp_encode(_Desc._Code_page, _From, _Units, _Bytes);
                if (_Length < 0)
                {
                    _Result = error;
                    break;
                }
                if (_To_end - _To < _Length)
                {
                    _Result = partial;
                    break;
                }
                for (int _Index = 0; _Index < _Length; ++_Index)
                    *_To++ = _Bytes[_Index];
                _From += _Units;
            }

            _From_next = _From;
            _To_next = _To;
            return _Result;
        }

        virtual result
        do_unshift(
            state_type &,
            extern_type *_To,
            extern_type *,
            extern_type *&_To_next) const
        {
            _To_next = _To;
            return noconv;
        }

        virtual result
        do_in(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_From_end,
            const extern_type *&_From_next,
            intern_type *_To,
            intern_type *_To_end,
            intern_type *&_To_next) const
        {
            if (_Desc._Code_page == _Rt_cp_utf8)
                return _Rt_utf8_to_utf16(_St, _From, _From_end, _From_next, _To, _To_end, _To_next, 0x10FFFF, false);

            result _Result = ok;
            if (_St)
            {
                if (_To == _To_end)
                {
                    _From_next = _From;
                    _To_next = _To;
                    return partial;
                }
                *_To++ = static_cast<wchar_t>(_St);
                _St = 0;
            }

            while (_From != _From_end)
            {
                if (_To == _To_end)
                {
                    _Result = partial;
                    break;
                }
                if (_Desc._Code_page == 0)
                {
                    *_To++ = static_cast<wchar_t>(static_cast<unsigned char>(*_From++));
                    continue;
                }

                wchar_t _Units[2];
                int _Count = 0;
                const int _Used = _Rt_cp_decode(_Desc._Code_page, _From, static_cast<size_t>(_From_end - _From), _Units, &_Count);
                if (_Used == 0)
                {
                    _Result = partial;
                    break;
                }
                if (_Used < 0)
                {
                    _Result = error;
                    break;
                }
                *_To++ = _Units[0];
                if (_Count == 2)
                {
                    if (_To == _To_end)
                        _St = _Units[1];
                    else
                        *_To++ = _Units[1];
                }
                _From += _Used;
            }

            if (_Result == ok && _St)
                _Result = partial;
            _From_next = _From;
            _To_next = _To;
            return _Result;
        }

        virtual int
        do_encoding() const noexcept
        {
            if (_Desc._Code_page == 0)
                return 1;
            if (_Desc._Code_page == _Rt_cp_utf8)
                return 0;
            return _Rt_cp_max_length(_Desc._Code_page) == 1 ? 1 : 0;
        }

        virtual bool do_always_noconv() const noexcept { return false; }

        virtual int
        do_length(
            state_type &_St,
            const extern_type *_From,
            const extern_type *_End,
            size_t _Max) const
        {
            if (_Desc._Code_page == _Rt_cp_utf8)
                return _Rt_utf8_length(_From, _End, _Max, 0x10FFFF, 2);
            if (do_encoding() == 1)
            {
                const size_t _Avail = static_cast<size_t>(_End - _From);
                return static_cast<int>(_Avail < _Max ? _Avail : _Max);
            }

            const extern_type *const _Start = _From;
            size_t _Produced = _St ? 1 : 0;
            while (_From != _End && _Produced < _Max)
            {
                wchar_t _Units[2];
                int _Count = 0;
                const int _Used = _Rt_cp_decode(_Desc._Code_page, _From, static_cast<size_t>(_End - _From), _Units, &_Count);

                if (_Used <= 0 || _Produced + static_cast<size_t>(_Count) > _Max)
                    break;
                _Produced += static_cast<size_t>(_Count);
                _From += _Used;
            }
            return static_cast<int>(_From - _Start);
        }

        virtual int
        do_max_length() const noexcept
        {
            if (_Desc._Code_page == 0)
                return 1;
            if (_Desc._Code_page == _Rt_cp_utf8)
                return 4;
            return _Rt_cp_max_length(_Desc._Code_page);
        }

        _Rt_locale_desc _Desc;
    };

    template <>
    class codecvt<char16_t, char, mbstate_t> : public _Rt_codecvt_utf8_base<char16_t, char, true>
    {
    public:
        explicit codecvt(
            size_t _Refs = 0) : _Rt_codecvt_utf8_base(_Refs)
        {
        }

        inline static locale::id id;

    protected:
        ~codecvt() override = default;
    };

    template <>
    class codecvt<char16_t, char8_t, mbstate_t> : public _Rt_codecvt_utf8_base<char16_t, char8_t, true>
    {
    public:
        explicit codecvt(
            size_t _Refs = 0) : _Rt_codecvt_utf8_base(_Refs)
        {
        }

        inline static locale::id id;

    protected:
        ~codecvt() override = default;
    };

    template <>
    class codecvt<char32_t, char, mbstate_t> : public _Rt_codecvt_utf8_base<char32_t, char, false>
    {
    public:
        explicit codecvt(
            size_t _Refs = 0) : _Rt_codecvt_utf8_base(_Refs)
        {
        }

        inline static locale::id id;

    protected:
        ~codecvt() override = default;
    };

    template <>
    class codecvt<char32_t, char8_t, mbstate_t> : public _Rt_codecvt_utf8_base<char32_t, char8_t, false>
    {
    public:
        explicit codecvt(
            size_t _Refs = 0) : _Rt_codecvt_utf8_base(_Refs)
        {
        }

        inline static locale::id id;

    protected:
        ~codecvt() override = default;
    };

    template <class _Intern, class _Extern, class _State>
    class codecvt_byname : public codecvt<_Intern, _Extern, _State>
    {
    public:
        explicit codecvt_byname(
            const char *_Name,
            size_t _Refs = 0) : codecvt<_Intern, _Extern, _State>(_Refs)
        {
            const _Rt_locale_desc _Found = _Rt_locale_lookup_or_throw(_Name);

            (void)_Found;

            if constexpr (is_same_v<_Intern, wchar_t> && is_same_v<_Extern, char>)
                this->_Desc = _Found;
        }

        explicit codecvt_byname(
            const string &_Name,
            size_t _Refs = 0) : codecvt_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~codecvt_byname() override = default;
    };

    /* numpunct */

    template <class _Elem>
    class numpunct : public locale::facet
    {
    public:
        using char_type = _Elem;
        using string_type = basic_string<_Elem>;

        explicit numpunct(
            size_t _Refs = 0) : locale::facet(_Refs), _Decimal(static_cast<_Elem>('.')), _Thousands(static_cast<_Elem>(',')),
                                _True(_Rt_literal("true")), _False(_Rt_literal("false"))
        {
        }

        _RTCPP_NODISCARD char_type decimal_point() const { return do_decimal_point(); }
        _RTCPP_NODISCARD char_type thousands_sep() const { return do_thousands_sep(); }
        _RTCPP_NODISCARD string grouping() const { return do_grouping(); }
        _RTCPP_NODISCARD string_type truename() const { return do_truename(); }
        _RTCPP_NODISCARD string_type falsename() const { return do_falsename(); }

        static locale::id id;

    protected:
        ~numpunct() override = default;

        virtual char_type do_decimal_point() const { return _Decimal; }
        virtual char_type do_thousands_sep() const { return _Thousands; }
        virtual string do_grouping() const { return _Grouping; }
        virtual string_type do_truename() const { return _True; }
        virtual string_type do_falsename() const { return _False; }

        static string_type
        _Rt_literal(
            const char *_Text)
        {
            string_type _Result;

            for (; *_Text; ++_Text)
                _Result.push_back(static_cast<_Elem>(*_Text));
            return _Result;
        }

        _Elem _Decimal;
        _Elem _Thousands;
        string _Grouping;
        string_type _True;
        string_type _False;
    };

    template <class _Elem>
    locale::id numpunct<_Elem>::id;

    /* First character of NLS text in the facet's character type, or _Default when there is none */
    template <class _Elem>
    basic_string<_Elem>
    _Rt_locale_string(
        const _Rt_locale_desc &_Desc,
        const wstring &_Text)
    {
        if constexpr (is_same_v<_Elem, wchar_t>)
            return _Text;
        else if constexpr (is_same_v<_Elem, char>)
            return _Rt_locale_narrow(_Desc, _Text);
        else
            return basic_string<_Elem>(_Text.begin(), _Text.end());
    }

    /* NLS grouping "3;2;0" to the numpunct form "\3\2" */
    inline string
    _Rt_locale_grouping(
        const wstring &_Text)
    {
        string _Result;
        unsigned int _Value = 0;
        bool _Have = false;

        for (wchar_t _Char : _Text)
        {
            if (_Char >= L'0' && _Char <= L'9')
            {
                _Value = _Value * 10 + static_cast<unsigned int>(_Char - L'0');
                _Have = true;
            }
            else if (_Char == L';')
            {
                if (_Have)
                    _Result.push_back(static_cast<char>(_Value));
                _Value = 0;
                _Have = false;
            }
        }
        if (_Have)
            _Result.push_back(static_cast<char>(_Value));

        /* A trailing 0 repeats the last group, which is what numpunct does by default */
        if (!_Result.empty() && _Result.back() == 0)
            _Result.pop_back();
        else if (!_Result.empty())
            _Result.push_back(CHAR_MAX);
        return _Result;
    }

    template <class _Elem>
    class numpunct_byname : public numpunct<_Elem>
    {
    public:
        using char_type = _Elem;
        using string_type = basic_string<_Elem>;

        explicit numpunct_byname(
            const char *_Name,
            size_t _Refs = 0) : numpunct<_Elem>(_Refs)
        {
            const _Rt_locale_desc _Desc = _Rt_locale_lookup_or_throw(_Name);

            if (!_Desc._Lcid)
                return;

            const string_type _Point = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::decimal_point));
            const string_type _Sep = _Rt_locale_string<_Elem>(_Desc, _Rt_locale_text(_Desc, _Rt_locale_item::thousands_sep));

            if (!_Point.empty())
                this->_Decimal = _Point[0];
            if (!_Sep.empty())
                this->_Thousands = _Sep[0];
            this->_Grouping = _Rt_locale_grouping(_Rt_locale_text(_Desc, _Rt_locale_item::grouping));
        }

        explicit numpunct_byname(
            const string &_Name,
            size_t _Refs = 0) : numpunct_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~numpunct_byname() override = default;
    };

    /* collate */

    template <class _Elem>
    class collate : public locale::facet
    {
    public:
        using char_type = _Elem;
        using string_type = basic_string<_Elem>;

        explicit collate(
            size_t _Refs = 0) : locale::facet(_Refs)
        {
        }

        _RTCPP_NODISCARD int
        compare(
            const _Elem *_Low1,
            const _Elem *_High1,
            const _Elem *_Low2,
            const _Elem *_High2) const
        {
            return do_compare(_Low1, _High1, _Low2, _High2);
        }

        _RTCPP_NODISCARD string_type
        transform(
            const _Elem *_Low,
            const _Elem *_High) const
        {
            return do_transform(_Low, _High);
        }

        _RTCPP_NODISCARD long
        hash(
            const _Elem *_Low,
            const _Elem *_High) const
        {
            return do_hash(_Low, _High);
        }

        static locale::id id;

    protected:
        ~collate() override = default;

        virtual int
        do_compare(
            const _Elem *_Low1,
            const _Elem *_High1,
            const _Elem *_Low2,
            const _Elem *_High2) const
        {
            for (; _Low1 != _High1 && _Low2 != _High2; ++_Low1, ++_Low2)
            {
                if (char_traits<_Elem>::lt(*_Low1, *_Low2))
                    return -1;
                if (char_traits<_Elem>::lt(*_Low2, *_Low1))
                    return 1;
            }
            if (_Low1 != _High1)
                return 1;
            return _Low2 != _High2 ? -1 : 0;
        }

        virtual string_type
        do_transform(
            const _Elem *_Low,
            const _Elem *_High) const
        {
            return string_type(_Low, _High);
        }

        virtual long
        do_hash(
            const _Elem *_Low,
            const _Elem *_High) const
        {
            unsigned long _Hash = 0;

            for (; _Low != _High; ++_Low)
                _Hash = (_Hash << 5 | _Hash >> 27) ^ static_cast<unsigned long>(static_cast<make_unsigned_t<_Elem>>(*_Low));
            return static_cast<long>(_Hash);
        }
    };

    template <class _Elem>
    locale::id collate<_Elem>::id;

    template <class _Elem>
    class collate_byname : public collate<_Elem>
    {
    public:
        using string_type = basic_string<_Elem>;

        explicit collate_byname(
            const char *_Name,
            size_t _Refs = 0) : collate<_Elem>(_Refs), _Desc(_Rt_locale_lookup_or_throw(_Name))
        {
        }

        explicit collate_byname(
            const string &_Name,
            size_t _Refs = 0) : collate_byname(_Name.c_str(), _Refs)
        {
        }

    protected:
        ~collate_byname() override = default;

        int
        do_compare(
            const _Elem *_Low1,
            const _Elem *_High1,
            const _Elem *_Low2,
            const _Elem *_High2) const override
        {
            if (!_Desc._Lcid)
                return collate<_Elem>::do_compare(_Low1, _High1, _Low2, _High2);

            const wstring _Left = _Rt_wide(_Low1, _High1);
            const wstring _Right = _Rt_wide(_Low2, _High2);
            return _Rt_locale_compare(_Desc, _Left.data(), _Left.size(), _Right.data(), _Right.size());
        }

        string_type
        do_transform(
            const _Elem *_Low,
            const _Elem *_High) const override
        {
            if (!_Desc._Lcid)
                return collate<_Elem>::do_transform(_Low, _High);

            const wstring _Text = _Rt_wide(_Low, _High);
            const string _Key = _Rt_locale_sort_key(_Desc, _Text.data(), _Text.size());
            string_type _Result;

            _Result.reserve(_Key.size());
            for (char _Byte : _Key)
                _Result.push_back(static_cast<_Elem>(static_cast<unsigned char>(_Byte)));
            return _Result;
        }

        long
        do_hash(
            const _Elem *_Low,
            const _Elem *_High) const override
        {
            if (!_Desc._Lcid)
                return collate<_Elem>::do_hash(_Low, _High);

            const string_type _Key = do_transform(_Low, _High);
            return collate<_Elem>::do_hash(_Key.data(), _Key.data() + _Key.size());
        }

    private:
        wstring
        _Rt_wide(
            const _Elem *_Low,
            const _Elem *_High) const
        {
            if constexpr (is_same_v<_Elem, wchar_t>)
                return wstring(_Low, _High);
            else if constexpr (is_same_v<_Elem, char>)
                return _Rt_locale_widen(_Desc, _Low, static_cast<size_t>(_High - _Low));
            else
                return wstring(_Low, _High);
        }

        _Rt_locale_desc _Desc;
    };

    template <class _Elem, class _Traits, class _Alloc>
    bool
    locale::operator()(
        const basic_string<_Elem, _Traits, _Alloc> &_Left,
        const basic_string<_Elem, _Traits, _Alloc> &_Right) const
    {
        return use_facet<std::collate<_Elem>>(*this).compare(_Left.data(), _Left.data() + _Left.size(),
                                                             _Right.data(), _Right.data() + _Right.size()) < 0;
    }
}
