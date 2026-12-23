/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Uninitialized memory algorithms, std and ranges forms, plus the allocator-aware ones containers use
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/iterator_core.h>
#include <rtcpp/pointer_traits.h>
#include <rtcpp/range_access.h>
#include <rtcpp/allocator.h>
#include <cstring>

namespace std
{
    template <class _Iter>
    constexpr void *
    _Rt_voidify(
        _Iter &_Where) noexcept
    {
        return const_cast<void *>(static_cast<const volatile void *>(std::addressof(*_Where)));
    }

    /* Copying between pointers to the same trivially copyable type can be a memmove */
    template <class _Src, class _Dest>
    inline constexpr bool _Rt_memmove_copyable =
        is_pointer_v<_Src> && is_pointer_v<_Dest> &&
        is_same_v<remove_cv_t<remove_pointer_t<_Src>>, remove_cv_t<remove_pointer_t<_Dest>>> &&
        is_trivially_copyable_v<remove_cv_t<remove_pointer_t<_Dest>>> && !is_volatile_v<remove_pointer_t<_Src>> &&
        !is_volatile_v<remove_pointer_t<_Dest>>;

    template <class _Iter>
    constexpr void
    destroy(
        _Iter _First,
        _Iter _Last)
    {
        if constexpr (!is_trivially_destructible_v<typename iterator_traits<_Iter>::value_type>)
        {
            for (; _First != _Last; ++_First)
                std::destroy_at(std::addressof(*_First));
        }
    }

    template <class _Iter, class _Size>
    constexpr _Iter
    destroy_n(
        _Iter _First,
        _Size _Count)
    {
        for (; _Count > 0; ++_First, (void)--_Count)
            std::destroy_at(std::addressof(*_First));
        return _First;
    }

    /* Rolls back what was constructed so far when an element constructor throws */
    template <class _Iter>
    struct _Rt_construction_rollback
    {
        _Iter _First;
        _Iter &_Current;
        bool _Done = false;

        constexpr ~_Rt_construction_rollback()
        {
            if (!_Done)
                std::destroy(_First, _Current);
        }
    };

    template <class _In, class _Out>
    _Out
    uninitialized_copy(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        if constexpr (_Rt_memmove_copyable<_In, _Out>)
        {
            const size_t _Count = static_cast<size_t>(_Last - _First);
            if (_Count)
                memmove(_Dest, _First, _Count * sizeof(*_First));
            return _Dest + _Count;
        }
        else
        {
            _Out _Current = _Dest;
            _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

            for (; _First != _Last; ++_First, (void)++_Current)
                ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type(*_First);
            _Guard._Done = true;
            return _Current;
        }
    }

    template <class _In, class _Size, class _Out>
    _Out
    uninitialized_copy_n(
        _In _First,
        _Size _Count,
        _Out _Dest)
    {
        _Out _Current = _Dest;
        _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

        for (; _Count > 0; ++_First, (void)++_Current, --_Count)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type(*_First);
        _Guard._Done = true;
        return _Current;
    }

    template <class _In, class _Out>
    _Out
    uninitialized_move(
        _In _First,
        _In _Last,
        _Out _Dest)
    {
        if constexpr (_Rt_memmove_copyable<_In, _Out>)
        {
            return std::uninitialized_copy(_First, _Last, _Dest);
        }
        else
        {
            _Out _Current = _Dest;
            _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

            for (; _First != _Last; ++_First, (void)++_Current)
                ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type(ranges::iter_move(_First));
            _Guard._Done = true;
            return _Current;
        }
    }

    template <class _In, class _Size, class _Out>
    pair<_In, _Out>
    uninitialized_move_n(
        _In _First,
        _Size _Count,
        _Out _Dest)
    {
        _Out _Current = _Dest;
        _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

        for (; _Count > 0; ++_First, (void)++_Current, --_Count)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type(ranges::iter_move(_First));
        _Guard._Done = true;
        return { _First, _Current };
    }

    template <class _Out, class _Ty>
    void
    uninitialized_fill(
        _Out _First,
        _Out _Last,
        const _Ty &_Value)
    {
        _Out _Current = _First;
        _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

        for (; _Current != _Last; ++_Current)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type(_Value);
        _Guard._Done = true;
    }

    template <class _Out, class _Size, class _Ty>
    _Out
    uninitialized_fill_n(
        _Out _First,
        _Size _Count,
        const _Ty &_Value)
    {
        _Out _Current = _First;
        _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

        for (; _Count > 0; ++_Current, (void)--_Count)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type(_Value);
        _Guard._Done = true;
        return _Current;
    }

    template <class _Out>
    void
    uninitialized_default_construct(
        _Out _First,
        _Out _Last)
    {
        _Out _Current = _First;
        _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

        for (; _Current != _Last; ++_Current)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type;
        _Guard._Done = true;
    }

    template <class _Out, class _Size>
    _Out
    uninitialized_default_construct_n(
        _Out _First,
        _Size _Count)
    {
        _Out _Current = _First;
        _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

        for (; _Count > 0; ++_Current, (void)--_Count)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type;
        _Guard._Done = true;
        return _Current;
    }

    template <class _Out>
    void
    uninitialized_value_construct(
        _Out _First,
        _Out _Last)
    {
        _Out _Current = _First;
        _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

        for (; _Current != _Last; ++_Current)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type();
        _Guard._Done = true;
    }

    template <class _Out, class _Size>
    _Out
    uninitialized_value_construct_n(
        _Out _First,
        _Size _Count)
    {
        _Out _Current = _First;
        _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

        for (; _Count > 0; ++_Current, (void)--_Count)
            ::new (_Rt_voidify(_Current)) typename iterator_traits<_Out>::value_type();
        _Guard._Done = true;
        return _Current;
    }

    /* ranges forms */

    template <class _Iter>
    concept _Rt_nothrow_input_iterator = input_iterator<_Iter> && is_lvalue_reference_v<iter_reference_t<_Iter>> &&
                                         same_as<remove_cvref_t<iter_reference_t<_Iter>>, iter_value_t<_Iter>>;

    template <class _Sent, class _Iter>
    concept _Rt_nothrow_sentinel_for = sentinel_for<_Sent, _Iter>;

    template <class _Range>
    concept _Rt_nothrow_input_range = ranges::range<_Range> && _Rt_nothrow_input_iterator<ranges::iterator_t<_Range>> &&
                                      _Rt_nothrow_sentinel_for<ranges::sentinel_t<_Range>, ranges::iterator_t<_Range>>;

    template <class _Iter>
    concept _Rt_nothrow_forward_iterator =
        _Rt_nothrow_input_iterator<_Iter> && forward_iterator<_Iter> && _Rt_nothrow_sentinel_for<_Iter, _Iter>;

    template <class _Range>
    concept _Rt_nothrow_forward_range = _Rt_nothrow_input_range<_Range> && _Rt_nothrow_forward_iterator<ranges::iterator_t<_Range>>;

    namespace ranges
    {
        template <class _In, class _Out>
        using uninitialized_copy_result = in_out_result<_In, _Out>;
        template <class _In, class _Out>
        using uninitialized_copy_n_result = in_out_result<_In, _Out>;
        template <class _In, class _Out>
        using uninitialized_move_result = in_out_result<_In, _Out>;
        template <class _In, class _Out>
        using uninitialized_move_n_result = in_out_result<_In, _Out>;

        struct _Rt_construct_at_fn
        {
            template <class _Ty, class... _Args>
                requires requires(_Ty *_Location, _Args &&..._Arguments) {
                    std::construct_at(_Location, static_cast<_Args &&>(_Arguments)...);
                }
            constexpr _Ty *
            operator()(
                _Ty *_Location,
                _Args &&..._Arguments) const
            {
                return std::construct_at(_Location, static_cast<_Args &&>(_Arguments)...);
            }
        };
        inline constexpr _Rt_construct_at_fn construct_at{};

        struct _Rt_destroy_at_fn
        {
            template <destructible _Ty>
            constexpr void
            operator()(
                _Ty *_Location) const noexcept
            {
                std::destroy_at(_Location);
            }
        };
        inline constexpr _Rt_destroy_at_fn destroy_at{};

        struct _Rt_destroy_fn
        {
            template <_Rt_nothrow_input_iterator _Iter, _Rt_nothrow_sentinel_for<_Iter> _Sent>
                requires destructible<iter_value_t<_Iter>>
            constexpr _Iter
            operator()(
                _Iter _First,
                _Sent _Last) const noexcept
            {
                for (; _First != _Last; ++_First)
                    std::destroy_at(std::addressof(*_First));
                return _First;
            }

            template <_Rt_nothrow_input_range _Range>
                requires destructible<range_value_t<_Range>>
            constexpr borrowed_iterator_t<_Range>
            operator()(
                _Range &&_Values) const noexcept
            {
                return (*this)(ranges::begin(_Values), ranges::end(_Values));
            }
        };
        inline constexpr _Rt_destroy_fn destroy{};

        struct _Rt_destroy_n_fn
        {
            template <_Rt_nothrow_input_iterator _Iter>
                requires destructible<iter_value_t<_Iter>>
            constexpr _Iter
            operator()(
                _Iter _First,
                iter_difference_t<_Iter> _Count) const noexcept
            {
                for (; _Count > 0; ++_First, (void)--_Count)
                    std::destroy_at(std::addressof(*_First));
                return _First;
            }
        };
        inline constexpr _Rt_destroy_n_fn destroy_n{};

        /* Shared loop for the ranges constructing algorithms: _Make builds one element at a slot */
        template <class _Out, class _OutSent, class _Make>
        _Out
        _Rt_construct_range(
            _Out _First,
            _OutSent _Last,
            _Make _Construct)
        {
            _Out _Current = _First;
            _Rt_construction_rollback<_Out> _Guard{ _First, _Current };

            for (; _Current != _Last; ++_Current)
                _Construct(_Rt_voidify(_Current));
            _Guard._Done = true;
            return _Current;
        }

        struct _Rt_uninitialized_default_construct_fn
        {
            template <_Rt_nothrow_forward_iterator _Iter, _Rt_nothrow_sentinel_for<_Iter> _Sent>
                requires default_initializable<iter_value_t<_Iter>>
            _Iter
            operator()(
                _Iter _First,
                _Sent _Last) const
            {
                return _Rt_construct_range(_First, _Last, [](void *_Slot) { ::new (_Slot) iter_value_t<_Iter>; });
            }

            template <_Rt_nothrow_forward_range _Range>
                requires default_initializable<range_value_t<_Range>>
            borrowed_iterator_t<_Range>
            operator()(
                _Range &&_Values) const
            {
                return (*this)(ranges::begin(_Values), ranges::end(_Values));
            }
        };
        inline constexpr _Rt_uninitialized_default_construct_fn uninitialized_default_construct{};

        struct _Rt_uninitialized_default_construct_n_fn
        {
            template <_Rt_nothrow_forward_iterator _Iter>
                requires default_initializable<iter_value_t<_Iter>>
            _Iter
            operator()(
                _Iter _First,
                iter_difference_t<_Iter> _Count) const
            {
                return std::uninitialized_default_construct_n(_First, _Count);
            }
        };
        inline constexpr _Rt_uninitialized_default_construct_n_fn uninitialized_default_construct_n{};

        struct _Rt_uninitialized_value_construct_fn
        {
            template <_Rt_nothrow_forward_iterator _Iter, _Rt_nothrow_sentinel_for<_Iter> _Sent>
                requires default_initializable<iter_value_t<_Iter>>
            _Iter
            operator()(
                _Iter _First,
                _Sent _Last) const
            {
                return _Rt_construct_range(_First, _Last, [](void *_Slot) { ::new (_Slot) iter_value_t<_Iter>(); });
            }

            template <_Rt_nothrow_forward_range _Range>
                requires default_initializable<range_value_t<_Range>>
            borrowed_iterator_t<_Range>
            operator()(
                _Range &&_Values) const
            {
                return (*this)(ranges::begin(_Values), ranges::end(_Values));
            }
        };
        inline constexpr _Rt_uninitialized_value_construct_fn uninitialized_value_construct{};

        struct _Rt_uninitialized_value_construct_n_fn
        {
            template <_Rt_nothrow_forward_iterator _Iter>
                requires default_initializable<iter_value_t<_Iter>>
            _Iter
            operator()(
                _Iter _First,
                iter_difference_t<_Iter> _Count) const
            {
                return std::uninitialized_value_construct_n(_First, _Count);
            }
        };
        inline constexpr _Rt_uninitialized_value_construct_n_fn uninitialized_value_construct_n{};

        struct _Rt_uninitialized_fill_fn
        {
            template <_Rt_nothrow_forward_iterator _Iter, _Rt_nothrow_sentinel_for<_Iter> _Sent, class _Ty>
                requires constructible_from<iter_value_t<_Iter>, const _Ty &>
            _Iter
            operator()(
                _Iter _First,
                _Sent _Last,
                const _Ty &_Value) const
            {
                return _Rt_construct_range(_First, _Last, [&_Value](void *_Slot) { ::new (_Slot) iter_value_t<_Iter>(_Value); });
            }

            template <_Rt_nothrow_forward_range _Range, class _Ty>
                requires constructible_from<range_value_t<_Range>, const _Ty &>
            borrowed_iterator_t<_Range>
            operator()(
                _Range &&_Values,
                const _Ty &_Value) const
            {
                return (*this)(ranges::begin(_Values), ranges::end(_Values), _Value);
            }
        };
        inline constexpr _Rt_uninitialized_fill_fn uninitialized_fill{};

        struct _Rt_uninitialized_fill_n_fn
        {
            template <_Rt_nothrow_forward_iterator _Iter, class _Ty>
                requires constructible_from<iter_value_t<_Iter>, const _Ty &>
            _Iter
            operator()(
                _Iter _First,
                iter_difference_t<_Iter> _Count,
                const _Ty &_Value) const
            {
                return std::uninitialized_fill_n(_First, _Count, _Value);
            }
        };
        inline constexpr _Rt_uninitialized_fill_n_fn uninitialized_fill_n{};

        struct _Rt_uninitialized_copy_fn
        {
            template <input_iterator _In, sentinel_for<_In> _InSent, _Rt_nothrow_forward_iterator _Out,
                      _Rt_nothrow_sentinel_for<_Out> _OutSent>
                requires constructible_from<iter_value_t<_Out>, iter_reference_t<_In>>
            uninitialized_copy_result<_In, _Out>
            operator()(
                _In _First,
                _InSent _Last,
                _Out _Dest,
                _OutSent _Dest_last) const
            {
                _Out _Current = _Dest;
                _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

                for (; _First != _Last && _Current != _Dest_last; ++_First, (void)++_Current)
                    ::new (_Rt_voidify(_Current)) iter_value_t<_Out>(*_First);
                _Guard._Done = true;
                return { static_cast<_In &&>(_First), _Current };
            }

            template <input_range _InRange, _Rt_nothrow_forward_range _OutRange>
                requires constructible_from<range_value_t<_OutRange>, range_reference_t<_InRange>>
            uninitialized_copy_result<borrowed_iterator_t<_InRange>, borrowed_iterator_t<_OutRange>>
            operator()(
                _InRange &&_Source,
                _OutRange &&_Dest) const
            {
                return (*this)(ranges::begin(_Source), ranges::end(_Source), ranges::begin(_Dest), ranges::end(_Dest));
            }
        };
        inline constexpr _Rt_uninitialized_copy_fn uninitialized_copy{};

        struct _Rt_uninitialized_copy_n_fn
        {
            template <input_iterator _In, _Rt_nothrow_forward_iterator _Out, _Rt_nothrow_sentinel_for<_Out> _OutSent>
                requires constructible_from<iter_value_t<_Out>, iter_reference_t<_In>>
            uninitialized_copy_n_result<_In, _Out>
            operator()(
                _In _First,
                iter_difference_t<_In> _Count,
                _Out _Dest,
                _OutSent _Dest_last) const
            {
                _Out _Current = _Dest;
                _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

                for (; _Count > 0 && _Current != _Dest_last; ++_First, (void)++_Current, --_Count)
                    ::new (_Rt_voidify(_Current)) iter_value_t<_Out>(*_First);
                _Guard._Done = true;
                return { static_cast<_In &&>(_First), _Current };
            }
        };
        inline constexpr _Rt_uninitialized_copy_n_fn uninitialized_copy_n{};

        struct _Rt_uninitialized_move_fn
        {
            template <input_iterator _In, sentinel_for<_In> _InSent, _Rt_nothrow_forward_iterator _Out,
                      _Rt_nothrow_sentinel_for<_Out> _OutSent>
                requires constructible_from<iter_value_t<_Out>, iter_rvalue_reference_t<_In>>
            uninitialized_move_result<_In, _Out>
            operator()(
                _In _First,
                _InSent _Last,
                _Out _Dest,
                _OutSent _Dest_last) const
            {
                _Out _Current = _Dest;
                _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

                for (; _First != _Last && _Current != _Dest_last; ++_First, (void)++_Current)
                    ::new (_Rt_voidify(_Current)) iter_value_t<_Out>(ranges::iter_move(_First));
                _Guard._Done = true;
                return { static_cast<_In &&>(_First), _Current };
            }

            template <input_range _InRange, _Rt_nothrow_forward_range _OutRange>
                requires constructible_from<range_value_t<_OutRange>, range_rvalue_reference_t<_InRange>>
            uninitialized_move_result<borrowed_iterator_t<_InRange>, borrowed_iterator_t<_OutRange>>
            operator()(
                _InRange &&_Source,
                _OutRange &&_Dest) const
            {
                return (*this)(ranges::begin(_Source), ranges::end(_Source), ranges::begin(_Dest), ranges::end(_Dest));
            }
        };
        inline constexpr _Rt_uninitialized_move_fn uninitialized_move{};

        struct _Rt_uninitialized_move_n_fn
        {
            template <input_iterator _In, _Rt_nothrow_forward_iterator _Out, _Rt_nothrow_sentinel_for<_Out> _OutSent>
                requires constructible_from<iter_value_t<_Out>, iter_rvalue_reference_t<_In>>
            uninitialized_move_n_result<_In, _Out>
            operator()(
                _In _First,
                iter_difference_t<_In> _Count,
                _Out _Dest,
                _OutSent _Dest_last) const
            {
                _Out _Current = _Dest;
                _Rt_construction_rollback<_Out> _Guard{ _Dest, _Current };

                for (; _Count > 0 && _Current != _Dest_last; ++_First, (void)++_Current, --_Count)
                    ::new (_Rt_voidify(_Current)) iter_value_t<_Out>(ranges::iter_move(_First));
                _Guard._Done = true;
                return { static_cast<_In &&>(_First), _Current };
            }
        };
        inline constexpr _Rt_uninitialized_move_n_fn uninitialized_move_n{};
    }

    /* Allocator-aware forms for the containers; constexpr, and they roll back through the allocator */

    template <class _Alloc>
    constexpr void
    _Rt_destroy_range_a(
        _Alloc &_Allocator,
        typename allocator_traits<_Alloc>::value_type *_First,
        typename allocator_traits<_Alloc>::value_type *_Last) noexcept
    {
        using _Value = typename allocator_traits<_Alloc>::value_type;

        if constexpr (!is_trivially_destructible_v<_Value> || requires { _Allocator.destroy(_First); })
        {
            for (; _First != _Last; ++_First)
                allocator_traits<_Alloc>::destroy(_Allocator, _First);
        }
    }

    template <class _Alloc>
    struct _Rt_rollback_a
    {
        using _Value = typename allocator_traits<_Alloc>::value_type;

        _Alloc &_Allocator;
        _Value *_First;
        _Value *_Current;

        constexpr ~_Rt_rollback_a()
        {
            _Rt_destroy_range_a(_Allocator, _First, _Current);
        }

        constexpr _Value *
        _Release() noexcept
        {
            _Value *_Result = _Current;
            _First = _Current;
            return _Result;
        }
    };

    /* Plain allocators construct with construct_at, so trivially copyable values can be copied in bulk */
    template <class _Alloc, class _Value, class... _Args>
    inline constexpr bool _Rt_uses_default_construct =
        !requires(_Alloc &_Allocator, _Value *_Location, _Args &&..._Arguments) {
            _Allocator.construct(_Location, static_cast<_Args &&>(_Arguments)...);
        };

    template <class _Alloc, class _In, class _Sent>
    constexpr typename allocator_traits<_Alloc>::value_type *
    _Rt_uninitialized_copy_a(
        _Alloc &_Allocator,
        _In _First,
        _Sent _Last,
        typename allocator_traits<_Alloc>::value_type *_Dest)
    {
        using _Value = typename allocator_traits<_Alloc>::value_type;

        if constexpr (_Rt_memmove_copyable<_In, _Value *> && is_same_v<_In, _Sent> &&
                      _Rt_uses_default_construct<_Alloc, _Value, decltype(*_First)>)
        {
            if (!is_constant_evaluated())
            {
                const size_t _Count = static_cast<size_t>(_Last - _First);
                if (_Count)
                    memmove(_Dest, _First, _Count * sizeof(_Value));
                return _Dest + _Count;
            }
        }

        _Rt_rollback_a<_Alloc> _Guard{ _Allocator, _Dest, _Dest };
        for (; _First != _Last; ++_First, (void)++_Guard._Current)
            allocator_traits<_Alloc>::construct(_Allocator, _Guard._Current, *_First);
        return _Guard._Release();
    }

    template <class _Alloc, class _In, class _Sent>
    constexpr typename allocator_traits<_Alloc>::value_type *
    _Rt_uninitialized_move_a(
        _Alloc &_Allocator,
        _In _First,
        _Sent _Last,
        typename allocator_traits<_Alloc>::value_type *_Dest)
    {
        using _Value = typename allocator_traits<_Alloc>::value_type;

        if constexpr (_Rt_memmove_copyable<_In, _Value *> && is_same_v<_In, _Sent> &&
                      _Rt_uses_default_construct<_Alloc, _Value, _Value &&>)
        {
            if (!is_constant_evaluated())
            {
                const size_t _Count = static_cast<size_t>(_Last - _First);
                if (_Count)
                    memmove(_Dest, _First, _Count * sizeof(_Value));
                return _Dest + _Count;
            }
        }

        _Rt_rollback_a<_Alloc> _Guard{ _Allocator, _Dest, _Dest };
        for (; _First != _Last; ++_First, (void)++_Guard._Current)
            allocator_traits<_Alloc>::construct(_Allocator, _Guard._Current, ranges::iter_move(_First));
        return _Guard._Release();
    }

    /* Moves when that cannot throw (or copying is impossible), otherwise copies, as reallocation must */
    template <class _Alloc>
    constexpr typename allocator_traits<_Alloc>::value_type *
    _Rt_uninitialized_relocate_a(
        _Alloc &_Allocator,
        typename allocator_traits<_Alloc>::value_type *_First,
        typename allocator_traits<_Alloc>::value_type *_Last,
        typename allocator_traits<_Alloc>::value_type *_Dest)
    {
        using _Value = typename allocator_traits<_Alloc>::value_type;

        if constexpr (is_nothrow_move_constructible_v<_Value> || !is_copy_constructible_v<_Value>)
            return _Rt_uninitialized_move_a(_Allocator, _First, _Last, _Dest);
        else
            return _Rt_uninitialized_copy_a(_Allocator, static_cast<const _Value *>(_First), static_cast<const _Value *>(_Last), _Dest);
    }

    template <class _Alloc, class... _Args>
    constexpr typename allocator_traits<_Alloc>::value_type *
    _Rt_uninitialized_fill_n_a(
        _Alloc &_Allocator,
        typename allocator_traits<_Alloc>::value_type *_Dest,
        size_t _Count,
        const _Args &..._Arguments)
    {
        _Rt_rollback_a<_Alloc> _Guard{ _Allocator, _Dest, _Dest };

        for (; _Count > 0; --_Count, (void)++_Guard._Current)
            allocator_traits<_Alloc>::construct(_Allocator, _Guard._Current, _Arguments...);
        return _Guard._Release();
    }
}
