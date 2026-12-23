/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     shared_ptr, weak_ptr, enable_shared_from_this and make_shared
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/allocator.h>
#include <rtcpp/comparisons.h>
#include <rtcpp/hash.h>
#include <rtcpp/pointer_traits.h>
#include <rtcpp/throw.h>
#include <rtcpp/unique_ptr.h>
#include <compare>
#include <exception>
#include <iosfwd>
#include <intrin.h>

namespace std
{
    class bad_weak_ptr : public exception
    {
    public:
        bad_weak_ptr() noexcept : exception("bad_weak_ptr", 1)
        {
        }
    };

    /* An address unique to each type, which get_deleter compares without needing RTTI */
    template <class _Ty>
    struct _Rt_type_token
    {
        static constexpr char _Value = 0;
    };

    template <class _Ty>
    _RTCPP_NODISCARD constexpr const void *
    _Rt_type_id() noexcept
    {
        return &_Rt_type_token<remove_cv_t<_Ty>>::_Value;
    }

    /*
     * Control block. _Weaks counts the weak references plus one for all the shared ones together, so the
     * block outlives the object exactly as long as a weak_ptr can still look at it.
     */
    class _Rt_ref_count_base
    {
    public:
        _Rt_ref_count_base(const _Rt_ref_count_base &) = delete;
        _Rt_ref_count_base &operator=(const _Rt_ref_count_base &) = delete;

        void _Increment_shared() noexcept { _InterlockedIncrement(&_Uses); }
        void _Increment_weak() noexcept { _InterlockedIncrement(&_Weaks); }

        /* Takes a shared reference only while the object is alive, for weak_ptr::lock */
        bool
        _Increment_shared_if_alive() noexcept
        {
            long _Count = _Uses;

            while (_Count != 0)
            {
                const long _Seen = _InterlockedCompareExchange(&_Uses, _Count + 1, _Count);
                if (_Seen == _Count)
                    return true;
                _Count = _Seen;
            }
            return false;
        }

        void
        _Decrement_shared() noexcept
        {
            if (_InterlockedDecrement(&_Uses) == 0)
            {
                _Destroy_object();
                _Decrement_weak();
            }
        }

        void
        _Decrement_weak() noexcept
        {
            if (_InterlockedDecrement(&_Weaks) == 0)
                _Delete_this();
        }

        long _Use_count() const noexcept { return static_cast<long>(_Uses); }

        virtual void *
        _Get_deleter(
            const void *) const noexcept
        {
            return nullptr;
        }

    protected:
        constexpr _Rt_ref_count_base() noexcept = default;
        virtual ~_Rt_ref_count_base() = default;

    private:
        virtual void _Destroy_object() noexcept = 0;
        virtual void _Delete_this() noexcept = 0;

        volatile long _Uses = 1;
        volatile long _Weaks = 1;
    };

    template <class _Ty>
    class _Rt_ref_count_pointer : public _Rt_ref_count_base
    {
    public:
        explicit _Rt_ref_count_pointer(
            _Ty *_Pointer) noexcept : _Object(_Pointer)
        {
        }

    private:
        void _Destroy_object() noexcept override { delete _Object; }
        void _Delete_this() noexcept override { delete this; }

        _Ty *_Object;
    };

    template <class _Pointer, class _Deleter>
    class _Rt_ref_count_deleter : public _Rt_ref_count_base
    {
    public:
        _Rt_ref_count_deleter(
            _Pointer _Object_arg,
            _Deleter _Del) noexcept : _Object(_Object_arg), _Del_value(static_cast<_Deleter &&>(_Del))
        {
        }

        void *
        _Get_deleter(
            const void *_Type) const noexcept override
        {
            return _Type == _Rt_type_id<_Deleter>() ? const_cast<_Deleter *>(std::addressof(_Del_value)) : nullptr;
        }

    private:
        void _Destroy_object() noexcept override { _Del_value(_Object); }
        void _Delete_this() noexcept override { delete this; }

        _Pointer _Object;
        _RTCPP_NO_UNIQUE_ADDRESS _Deleter _Del_value;
    };

    template <class _Pointer, class _Deleter, class _Alloc>
    class _Rt_ref_count_deleter_alloc : public _Rt_ref_count_base
    {
        using _Block_alloc = _Rt_rebind_alloc_t<_Alloc, _Rt_ref_count_deleter_alloc>;

    public:
        _Rt_ref_count_deleter_alloc(
            _Pointer _Object_arg,
            _Deleter _Del,
            const _Alloc &_Allocator) noexcept
            : _Object(_Object_arg), _Del_value(static_cast<_Deleter &&>(_Del)), _Alloc_value(_Allocator)
        {
        }

        void *
        _Get_deleter(
            const void *_Type) const noexcept override
        {
            return _Type == _Rt_type_id<_Deleter>() ? const_cast<_Deleter *>(std::addressof(_Del_value)) : nullptr;
        }

    private:
        void _Destroy_object() noexcept override { _Del_value(_Object); }

        void
        _Delete_this() noexcept override
        {
            _Block_alloc _Allocator(_Alloc_value);
            this->~_Rt_ref_count_deleter_alloc();
            allocator_traits<_Block_alloc>::deallocate(_Allocator, this, 1);
        }

        _Pointer _Object;
        _RTCPP_NO_UNIQUE_ADDRESS _Deleter _Del_value;
        _RTCPP_NO_UNIQUE_ADDRESS _Block_alloc _Alloc_value;
    };

    /* make_shared keeps the object inside the block */
    template <class _Ty>
    class _Rt_ref_count_object : public _Rt_ref_count_base
    {
    public:
        template <class... _Args>
        explicit _Rt_ref_count_object(
            _Args &&..._Arguments)
        {
            ::new (static_cast<void *>(&_Storage)) _Ty(static_cast<_Args &&>(_Arguments)...);
        }

        struct _For_overwrite
        {
        };

        explicit _Rt_ref_count_object(
            _For_overwrite)
        {
            ::new (static_cast<void *>(&_Storage)) _Ty;
        }

        _Ty *_Get() noexcept { return reinterpret_cast<_Ty *>(&_Storage); }

    private:
        void _Destroy_object() noexcept override { std::destroy_at(_Get()); }
        void _Delete_this() noexcept override { delete this; }

        alignas(_Ty) unsigned char _Storage[sizeof(_Ty)];
    };

    template <class _Ty, class _Alloc>
    class _Rt_ref_count_object_alloc : public _Rt_ref_count_base
    {
        using _Block_alloc = _Rt_rebind_alloc_t<_Alloc, _Rt_ref_count_object_alloc>;
        using _Object_alloc = _Rt_rebind_alloc_t<_Alloc, remove_cv_t<_Ty>>;

    public:
        template <class... _Args>
        explicit _Rt_ref_count_object_alloc(
            const _Alloc &_Allocator,
            _Args &&..._Arguments) : _Alloc_value(_Allocator)
        {
            _Object_alloc _Construct_alloc(_Alloc_value);
            allocator_traits<_Object_alloc>::construct(_Construct_alloc, _Get_unqualified(), static_cast<_Args &&>(_Arguments)...);
        }

        struct _For_overwrite
        {
        };

        _Rt_ref_count_object_alloc(
            const _Alloc &_Allocator,
            _For_overwrite) : _Alloc_value(_Allocator)
        {
            ::new (static_cast<void *>(&_Storage)) _Ty;
        }

        _Ty *_Get() noexcept { return reinterpret_cast<_Ty *>(&_Storage); }

    private:
        remove_cv_t<_Ty> *_Get_unqualified() noexcept { return reinterpret_cast<remove_cv_t<_Ty> *>(&_Storage); }

        void
        _Destroy_object() noexcept override
        {
            _Object_alloc _Destroy_alloc(_Alloc_value);
            allocator_traits<_Object_alloc>::destroy(_Destroy_alloc, _Get_unqualified());
        }

        void
        _Delete_this() noexcept override
        {
            _Block_alloc _Allocator(_Alloc_value);
            this->~_Rt_ref_count_object_alloc();
            allocator_traits<_Block_alloc>::deallocate(_Allocator, this, 1);
        }

        alignas(_Ty) unsigned char _Storage[sizeof(_Ty)];
        _RTCPP_NO_UNIQUE_ADDRESS _Block_alloc _Alloc_value;
    };

    /*
     * Arrays for make_shared<T[]> and <T[N]>. The elements live after the block header, flattened to
     * their innermost scalar type, constructed in order and destroyed in reverse.
     */
    template <class _Ty>
    inline constexpr size_t _Rt_flat_count = 1;
    template <class _Ty, size_t _Size>
    inline constexpr size_t _Rt_flat_count<_Ty[_Size]> = _Size * _Rt_flat_count<_Ty>;

    template <class _Scalar, class _Alloc>
    struct _Rt_array_builder
    {
        using _Scalar_alloc = _Rt_rebind_alloc_t<_Alloc, remove_cv_t<_Scalar>>;
        using _Traits = allocator_traits<_Scalar_alloc>;

        _Scalar_alloc _Allocator;
        remove_cv_t<_Scalar> *_First;
        size_t _Built = 0;

        ~_Rt_array_builder()
        {
            while (_Built)
                _Traits::destroy(_Allocator, _First + --_Built);
        }

        void
        _Value_initialize(
            size_t _Count)
        {
            for (; _Built < _Count; ++_Built)
                _Traits::construct(_Allocator, _First + _Built);
        }

        void
        _Default_initialize(
            size_t _Count)
        {
            for (; _Built < _Count; ++_Built)
                ::new (static_cast<void *>(_First + _Built)) remove_cv_t<_Scalar>;
        }

        /* Fills with copies of a pattern of _Period scalars, the flattened initial element */
        void
        _Fill(
            size_t _Count,
            const remove_cv_t<_Scalar> *_Pattern,
            size_t _Period)
        {
            for (; _Built < _Count; ++_Built)
                _Traits::construct(_Allocator, _First + _Built, _Pattern[_Built % _Period]);
        }

        void _Commit() noexcept { _Built = 0; }
    };

    template <class _Scalar, class _Alloc>
    void
    _Rt_destroy_flat_array(
        const _Alloc &_Allocator,
        remove_cv_t<_Scalar> *_First,
        size_t _Count) noexcept
    {
        using _Scalar_alloc = _Rt_rebind_alloc_t<_Alloc, remove_cv_t<_Scalar>>;
        _Scalar_alloc _Destroy_alloc(_Allocator);

        while (_Count)
            allocator_traits<_Scalar_alloc>::destroy(_Destroy_alloc, _First + --_Count);
    }

    template <class _Element, class _Alloc>
    class _Rt_ref_count_array : public _Rt_ref_count_base
    {
        using _Scalar = remove_all_extents_t<_Element>;
        static constexpr size_t _Element_alignment = alignof(_Element) > alignof(max_align_t) ? alignof(_Element) : alignof(max_align_t);

    public:
        /* Allocates header and elements in one block from _Alloc */
        template <class _Init>
        static _Rt_ref_count_array *
        _Create(
            const _Alloc &_Allocator,
            size_t _Count,
            _Init &&_Initialize)
        {
            using _Byte_alloc = _Rt_rebind_alloc_t<_Alloc, _Storage_unit>;
            _Byte_alloc _Bytes(_Allocator);
            const size_t _Units = _Units_for(_Count);
            _Storage_unit *_Raw = allocator_traits<_Byte_alloc>::allocate(_Bytes, _Units);
            _Rt_allocation_guard<_Byte_alloc> _Guard{ _Bytes, _Raw, _Units };

            auto *_Block = ::new (static_cast<void *>(_Raw)) _Rt_ref_count_array(_Allocator, _Count);
            _Rt_array_builder<_Scalar, _Alloc> _Builder{ typename _Rt_array_builder<_Scalar, _Alloc>::_Scalar_alloc(_Allocator),
                                                         reinterpret_cast<remove_cv_t<_Scalar> *>(_Block->_Get()) };
            _Initialize(_Builder, _Count * _Rt_flat_count<_Element>);
            _Builder._Commit();
            _Guard._Release();
            return _Block;
        }

        _Element *_Get() noexcept { return reinterpret_cast<_Element *>(reinterpret_cast<unsigned char *>(this) + _Header_size()); }

    private:
        struct alignas(_Element_alignment) _Storage_unit
        {
            unsigned char _Bytes[_Element_alignment];
        };

        static constexpr size_t
        _Header_size() noexcept
        {
            return (sizeof(_Rt_ref_count_array) + _Element_alignment - 1) / _Element_alignment * _Element_alignment;
        }

        static size_t
        _Units_for(
            size_t _Count)
        {
            if (_Count > (static_cast<size_t>(-1) - _Header_size()) / sizeof(_Element))
                _Rt_throw_bad_array_new_length();
            return (_Header_size() + _Count * sizeof(_Element) + sizeof(_Storage_unit) - 1) / sizeof(_Storage_unit);
        }

        _Rt_ref_count_array(
            const _Alloc &_Allocator,
            size_t _Count) noexcept : _Alloc_value(_Allocator), _Element_count(_Count)
        {
        }

        void
        _Destroy_object() noexcept override
        {
            _Rt_destroy_flat_array<_Scalar>(_Alloc_value, reinterpret_cast<remove_cv_t<_Scalar> *>(_Get()),
                                            _Element_count * _Rt_flat_count<_Element>);
        }

        void
        _Delete_this() noexcept override
        {
            using _Byte_alloc = _Rt_rebind_alloc_t<_Alloc, _Storage_unit>;
            _Byte_alloc _Bytes(_Alloc_value);
            const size_t _Units = _Units_for(_Element_count);

            this->~_Rt_ref_count_array();
            allocator_traits<_Byte_alloc>::deallocate(_Bytes, reinterpret_cast<_Storage_unit *>(this), _Units);
        }

        _RTCPP_NO_UNIQUE_ADDRESS _Alloc _Alloc_value;
        size_t _Element_count;
    };

    template <class _Ty>
    class weak_ptr;

    template <class _Ty>
    class shared_ptr;

    template <class _Ty>
    class enable_shared_from_this;

    /* Y* is compatible with T* when it converts, or for arrays when the element types line up */
    template <class _Other, class _Ty>
    inline constexpr bool _Rt_sp_compatible = is_convertible_v<_Other *, _Ty *>;
    template <class _Other, class _Element, size_t _Size>
    inline constexpr bool _Rt_sp_compatible<_Other, _Element[_Size]> = is_convertible_v<_Other (*)[_Size], _Element (*)[_Size]>;
    template <class _Other, class _Element>
    inline constexpr bool _Rt_sp_compatible<_Other, _Element[]> = is_convertible_v<_Other (*)[], _Element (*)[]>;

    /* The raw pointer constructors need the stricter rule for arrays */
    template <class _Other, class _Ty>
    inline constexpr bool _Rt_sp_convertible = is_convertible_v<_Other *, _Ty *>;
    template <class _Other, class _Element, size_t _Size>
    inline constexpr bool _Rt_sp_convertible<_Other, _Element[_Size]> = is_convertible_v<_Other (*)[_Size], _Element (*)[_Size]>;
    template <class _Other, class _Element>
    inline constexpr bool _Rt_sp_convertible<_Other, _Element[]> = is_convertible_v<_Other (*)[], _Element (*)[]>;

    template <class _Ty>
    concept _Rt_has_shared_from_this =
        requires { typename _Ty::_Rt_esft_type; } &&
        is_convertible_v<_Ty *, const volatile enable_shared_from_this<typename _Ty::_Rt_esft_type> *>;

    /* Shared pieces of shared_ptr and weak_ptr: the stored pointer and the control block */
    template <class _Ty>
    class _Rt_ptr_base
    {
    public:
        using element_type = remove_extent_t<_Ty>;

        _RTCPP_NODISCARD long use_count() const noexcept { return _Control ? _Control->_Use_count() : 0; }

        template <class _Other>
        _RTCPP_NODISCARD bool
        owner_before(
            const _Rt_ptr_base<_Other> &_Other_ptr) const noexcept
        {
            return _Rt_pointer_less(_Control, _Other_ptr._Control);
        }

        _Rt_ptr_base(const _Rt_ptr_base &) = delete;
        _Rt_ptr_base &operator=(const _Rt_ptr_base &) = delete;

    protected:
        constexpr _Rt_ptr_base() noexcept = default;
        ~_Rt_ptr_base() = default;

        _RTCPP_NODISCARD element_type *_Get() const noexcept { return _Pointer; }

        void
        _Swap(
            _Rt_ptr_base &_Other) noexcept
        {
            element_type *_Temp_pointer = _Pointer;
            _Rt_ref_count_base *_Temp_control = _Control;

            _Pointer = _Other._Pointer;
            _Control = _Other._Control;
            _Other._Pointer = _Temp_pointer;
            _Other._Control = _Temp_control;
        }

        template <class _Other>
        void
        _Copy_shared_from(
            const _Rt_ptr_base<_Other> &_Source) noexcept
        {
            if (_Source._Control)
                _Source._Control->_Increment_shared();
            _Pointer = _Source._Pointer;
            _Control = _Source._Control;
        }

        template <class _Other>
        void
        _Move_from(
            _Rt_ptr_base<_Other> &&_Source) noexcept
        {
            _Pointer = _Source._Pointer;
            _Control = _Source._Control;
            _Source._Pointer = nullptr;
            _Source._Control = nullptr;
        }

        template <class _Other>
        void
        _Alias_shared_from(
            const _Rt_ptr_base<_Other> &_Source,
            element_type *_Alias) noexcept
        {
            if (_Source._Control)
                _Source._Control->_Increment_shared();
            _Pointer = _Alias;
            _Control = _Source._Control;
        }

        template <class _Other>
        void
        _Alias_move_from(
            _Rt_ptr_base<_Other> &&_Source,
            element_type *_Alias) noexcept
        {
            _Pointer = _Alias;
            _Control = _Source._Control;
            _Source._Pointer = nullptr;
            _Source._Control = nullptr;
        }

        template <class _Other>
        void
        _Copy_weak_from(
            const _Rt_ptr_base<_Other> &_Source) noexcept
        {
            if (_Source._Control)
                _Source._Control->_Increment_weak();
            _Pointer = _Source._Pointer;
            _Control = _Source._Control;
        }

        /* A weak_ptr made from a weak_ptr to a derived type must not read a pointer whose object may be gone */
        template <class _Other>
        void
        _Copy_weak_converted_from(
            const _Rt_ptr_base<_Other> &_Source) noexcept
        {
            if (_Source._Control)
            {
                _Source._Control->_Increment_weak();
                if (_Source._Control->_Increment_shared_if_alive())
                {
                    _Pointer = _Source._Pointer;
                    _Source._Control->_Decrement_shared();
                }
                else
                {
                    _Pointer = nullptr;
                }
            }
            else
            {
                _Pointer = nullptr;
            }
            _Control = _Source._Control;
        }

        template <class _Other>
        bool
        _Lock_from(
            const _Rt_ptr_base<_Other> &_Source) noexcept
        {
            if (_Source._Control && _Source._Control->_Increment_shared_if_alive())
            {
                _Pointer = _Source._Pointer;
                _Control = _Source._Control;
                return true;
            }
            return false;
        }

        void
        _Release_shared() noexcept
        {
            if (_Control)
                _Control->_Decrement_shared();
        }

        void
        _Release_weak() noexcept
        {
            if (_Control)
                _Control->_Decrement_weak();
        }

        void
        _Set(
            element_type *_Object,
            _Rt_ref_count_base *_Block) noexcept
        {
            _Pointer = _Object;
            _Control = _Block;
        }

        element_type *_Pointer = nullptr;
        _Rt_ref_count_base *_Control = nullptr;

        template <class>
        friend class _Rt_ptr_base;
        template <class>
        friend class shared_ptr;
        template <class>
        friend class weak_ptr;

        template <class _Deleter, class _Other>
        friend _Deleter *get_deleter(const shared_ptr<_Other> &) noexcept;
    };

    /* Calls a deleter held by reference, for shared_ptr from a unique_ptr with a reference deleter */
    template <class _Deleter>
    struct _Rt_deleter_reference
    {
        _Deleter *_Target;

        template <class _Pointer>
        void
        operator()(
            _Pointer _Object) const
        {
            (*_Target)(_Object);
        }
    };

    template <class _Ty>
    class shared_ptr : public _Rt_ptr_base<_Ty>
    {
        using _Base = _Rt_ptr_base<_Ty>;

    public:
        using typename _Base::element_type;
        using weak_type = weak_ptr<_Ty>;

        constexpr shared_ptr() noexcept = default;

        constexpr shared_ptr(
            nullptr_t) noexcept
        {
        }

        template <class _Other>
            requires(_Rt_sp_convertible<_Other, _Ty> &&
                     (is_array_v<_Ty> ? requires(_Other *_Pointer) { delete[] _Pointer; } : requires(_Other *_Pointer) { delete _Pointer; }))
        explicit shared_ptr(
            _Other *_Pointer)
        {
            if constexpr (is_array_v<_Ty>)
                _Take_with_deleter(_Pointer, default_delete<_Other[]>());
            else
                _Take_pointer(_Pointer);
        }

        template <class _Other, class _Deleter>
            requires(_Rt_sp_convertible<_Other, _Ty> && is_move_constructible_v<_Deleter> &&
                     requires(_Deleter &_Del, _Other *_Pointer) { _Del(_Pointer); })
        shared_ptr(
            _Other *_Pointer,
            _Deleter _Del)
        {
            _Take_with_deleter(_Pointer, static_cast<_Deleter &&>(_Del));
        }

        template <class _Other, class _Deleter, class _Alloc>
            requires(_Rt_sp_convertible<_Other, _Ty> && is_move_constructible_v<_Deleter> &&
                     requires(_Deleter &_Del, _Other *_Pointer) { _Del(_Pointer); })
        shared_ptr(
            _Other *_Pointer,
            _Deleter _Del,
            _Alloc _Allocator)
        {
            _Take_with_deleter_alloc(_Pointer, static_cast<_Deleter &&>(_Del), _Allocator);
        }

        template <class _Deleter>
            requires(is_move_constructible_v<_Deleter> && requires(_Deleter &_Del) { _Del(nullptr); })
        shared_ptr(
            nullptr_t,
            _Deleter _Del)
        {
            _Take_with_deleter(nullptr, static_cast<_Deleter &&>(_Del));
        }

        template <class _Deleter, class _Alloc>
            requires(is_move_constructible_v<_Deleter> && requires(_Deleter &_Del) { _Del(nullptr); })
        shared_ptr(
            nullptr_t,
            _Deleter _Del,
            _Alloc _Allocator)
        {
            _Take_with_deleter_alloc(nullptr, static_cast<_Deleter &&>(_Del), _Allocator);
        }

        template <class _Other>
        shared_ptr(
            const shared_ptr<_Other> &_Source,
            element_type *_Alias) noexcept
        {
            this->_Alias_shared_from(_Source, _Alias);
        }

        template <class _Other>
        shared_ptr(
            shared_ptr<_Other> &&_Source,
            element_type *_Alias) noexcept
        {
            this->_Alias_move_from(static_cast<_Rt_ptr_base<_Other> &&>(_Source), _Alias);
        }

        shared_ptr(
            const shared_ptr &_Source) noexcept
        {
            this->_Copy_shared_from(_Source);
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        shared_ptr(
            const shared_ptr<_Other> &_Source) noexcept
        {
            this->_Copy_shared_from(_Source);
        }

        shared_ptr(
            shared_ptr &&_Source) noexcept
        {
            this->_Move_from(static_cast<_Base &&>(_Source));
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        shared_ptr(
            shared_ptr<_Other> &&_Source) noexcept
        {
            this->_Move_from(static_cast<_Rt_ptr_base<_Other> &&>(_Source));
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        explicit shared_ptr(
            const weak_ptr<_Other> &_Source)
        {
            if (!this->_Lock_from(_Source))
                _Rt_throw_bad_weak_ptr();
        }

        template <class _Other, class _Deleter>
            requires _Rt_sp_compatible<_Other, _Ty> &&
                     is_convertible_v<typename unique_ptr<_Other, _Deleter>::pointer, element_type *>
        shared_ptr(
            unique_ptr<_Other, _Deleter> &&_Source)
        {
            using _Pointer = typename unique_ptr<_Other, _Deleter>::pointer;

            if (!_Source.get())
                return;

            _Pointer _Raw = _Source.get();
            if constexpr (is_reference_v<_Deleter>)
                _Take_with_deleter(_Raw, _Rt_deleter_reference<remove_reference_t<_Deleter>>{ std::addressof(_Source.get_deleter()) });
            else
                _Take_with_deleter(_Raw, static_cast<_Deleter &&>(_Source.get_deleter()));
            _Source.release();
        }

        ~shared_ptr()
        {
            this->_Release_shared();
        }

        shared_ptr &
        operator=(
            const shared_ptr &_Source) noexcept
        {
            shared_ptr(_Source).swap(*this);
            return *this;
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        shared_ptr &
        operator=(
            const shared_ptr<_Other> &_Source) noexcept
        {
            shared_ptr(_Source).swap(*this);
            return *this;
        }

        shared_ptr &
        operator=(
            shared_ptr &&_Source) noexcept
        {
            shared_ptr(static_cast<shared_ptr &&>(_Source)).swap(*this);
            return *this;
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        shared_ptr &
        operator=(
            shared_ptr<_Other> &&_Source) noexcept
        {
            shared_ptr(static_cast<shared_ptr<_Other> &&>(_Source)).swap(*this);
            return *this;
        }

        template <class _Other, class _Deleter>
            requires _Rt_sp_compatible<_Other, _Ty> &&
                     is_convertible_v<typename unique_ptr<_Other, _Deleter>::pointer, element_type *>
        shared_ptr &
        operator=(
            unique_ptr<_Other, _Deleter> &&_Source)
        {
            shared_ptr(static_cast<unique_ptr<_Other, _Deleter> &&>(_Source)).swap(*this);
            return *this;
        }

        void
        swap(
            shared_ptr &_Other) noexcept
        {
            this->_Swap(_Other);
        }

        void
        reset() noexcept
        {
            shared_ptr().swap(*this);
        }

        template <class _Other>
        void
        reset(
            _Other *_Pointer)
        {
            shared_ptr(_Pointer).swap(*this);
        }

        template <class _Other, class _Deleter>
        void
        reset(
            _Other *_Pointer,
            _Deleter _Del)
        {
            shared_ptr(_Pointer, static_cast<_Deleter &&>(_Del)).swap(*this);
        }

        template <class _Other, class _Deleter, class _Alloc>
        void
        reset(
            _Other *_Pointer,
            _Deleter _Del,
            _Alloc _Allocator)
        {
            shared_ptr(_Pointer, static_cast<_Deleter &&>(_Del), _Allocator).swap(*this);
        }

        _RTCPP_NODISCARD element_type *get() const noexcept { return this->_Get(); }

        template <class _Self = _Ty>
            requires(!is_array_v<_Self> && !is_void_v<_Self>)
        _RTCPP_NODISCARD _Self &
        operator*() const noexcept
        {
            return *this->_Get();
        }

        template <class _Self = _Ty>
            requires(!is_array_v<_Self>)
        _RTCPP_NODISCARD _Self *
        operator->() const noexcept
        {
            return this->_Get();
        }

        template <class _Self = _Ty>
            requires is_array_v<_Self>
        _RTCPP_NODISCARD element_type &
        operator[](
            ptrdiff_t _Index) const
        {
            return this->_Get()[_Index];
        }

        explicit operator bool() const noexcept { return this->_Get() != nullptr; }

        /* Used by make_shared, allocate_shared and the casts */
        template <class _Other>
        void
        _Adopt(
            element_type *_Object,
            _Rt_ref_count_base *_Block) noexcept
        {
            this->_Set(_Object, _Block);
            _Enable_shared_from_this(_Object);
        }

    private:
        template <class _Other>
        void
        _Enable_shared_from_this(
            _Other *_Object) noexcept
        {
            if constexpr (!is_array_v<_Ty> && !is_volatile_v<_Other> && _Rt_has_shared_from_this<remove_cv_t<_Other>>)
            {
                using _Esft_value = typename remove_cv_t<_Other>::_Rt_esft_type;
                if (_Object && _Object->_Rt_weak_this.expired())
                    _Object->_Rt_weak_this = shared_ptr<_Esft_value>(*this, const_cast<remove_cv_t<_Other> *>(_Object));
            }
        }

        template <class _Other>
        void
        _Take_pointer(
            _Other *_Pointer)
        {
            unique_ptr<_Other> _Guard(_Pointer);
            auto *_Block = new _Rt_ref_count_pointer<_Other>(_Pointer);

            _Guard.release();
            this->_Set(_Pointer, _Block);
            _Enable_shared_from_this(_Pointer);
        }

        template <class _Pointer, class _Deleter>
        void
        _Take_with_deleter(
            _Pointer _Object,
            _Deleter &&_Del)
        {
            _Rt_ref_count_base *_Block;

            _RTCPP_TRY
            {
                _Block = new _Rt_ref_count_deleter<_Pointer, decay_t<_Deleter>>(_Object, static_cast<_Deleter &&>(_Del));
            }
            _RTCPP_CATCH_ALL
            {
                _Del(_Object);
                _RTCPP_RETHROW;
            }
            this->_Set(_Object, _Block);
            if constexpr (is_pointer_v<_Pointer>)
                _Enable_shared_from_this(_Object);
        }

        template <class _Pointer, class _Deleter, class _Alloc>
        void
        _Take_with_deleter_alloc(
            _Pointer _Object,
            _Deleter &&_Del,
            const _Alloc &_Allocator)
        {
            using _Block_type = _Rt_ref_count_deleter_alloc<_Pointer, decay_t<_Deleter>, _Alloc>;
            using _Block_alloc = _Rt_rebind_alloc_t<_Alloc, _Block_type>;
            _Block_type *_Block = nullptr;

            _RTCPP_TRY
            {
                _Block_alloc _Bytes(_Allocator);
                _Block = allocator_traits<_Block_alloc>::allocate(_Bytes, 1);
                ::new (static_cast<void *>(_Block)) _Block_type(_Object, static_cast<_Deleter &&>(_Del), _Allocator);
            }
            _RTCPP_CATCH_ALL
            {
                _Del(_Object);
                _RTCPP_RETHROW;
            }
            this->_Set(_Object, _Block);
            if constexpr (is_pointer_v<_Pointer>)
                _Enable_shared_from_this(_Object);
        }

    };

    template <class _Ty>
    shared_ptr(weak_ptr<_Ty>) -> shared_ptr<_Ty>;

    template <class _Ty, class _Deleter>
    shared_ptr(unique_ptr<_Ty, _Deleter>) -> shared_ptr<_Ty>;

    template <class _Ty>
    class weak_ptr : public _Rt_ptr_base<_Ty>
    {
        using _Base = _Rt_ptr_base<_Ty>;

    public:
        using typename _Base::element_type;

        constexpr weak_ptr() noexcept = default;

        weak_ptr(
            const weak_ptr &_Source) noexcept
        {
            this->_Copy_weak_from(_Source);
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        weak_ptr(
            const shared_ptr<_Other> &_Source) noexcept
        {
            this->_Copy_weak_from(_Source);
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        weak_ptr(
            const weak_ptr<_Other> &_Source) noexcept
        {
            this->_Copy_weak_converted_from(_Source);
        }

        weak_ptr(
            weak_ptr &&_Source) noexcept
        {
            this->_Move_from(static_cast<_Base &&>(_Source));
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        weak_ptr(
            weak_ptr<_Other> &&_Source) noexcept
        {
            this->_Copy_weak_converted_from(_Source);
            _Source.reset();
        }

        ~weak_ptr()
        {
            this->_Release_weak();
        }

        weak_ptr &
        operator=(
            const weak_ptr &_Source) noexcept
        {
            weak_ptr(_Source).swap(*this);
            return *this;
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        weak_ptr &
        operator=(
            const weak_ptr<_Other> &_Source) noexcept
        {
            weak_ptr(_Source).swap(*this);
            return *this;
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        weak_ptr &
        operator=(
            const shared_ptr<_Other> &_Source) noexcept
        {
            weak_ptr(_Source).swap(*this);
            return *this;
        }

        weak_ptr &
        operator=(
            weak_ptr &&_Source) noexcept
        {
            weak_ptr(static_cast<weak_ptr &&>(_Source)).swap(*this);
            return *this;
        }

        template <class _Other>
            requires _Rt_sp_compatible<_Other, _Ty>
        weak_ptr &
        operator=(
            weak_ptr<_Other> &&_Source) noexcept
        {
            weak_ptr(static_cast<weak_ptr<_Other> &&>(_Source)).swap(*this);
            return *this;
        }

        void
        swap(
            weak_ptr &_Other) noexcept
        {
            this->_Swap(_Other);
        }

        void
        reset() noexcept
        {
            weak_ptr().swap(*this);
        }

        _RTCPP_NODISCARD bool expired() const noexcept { return this->use_count() == 0; }

        _RTCPP_NODISCARD shared_ptr<_Ty>
        lock() const noexcept
        {
            shared_ptr<_Ty> _Result;
            _Result._Lock_from(*this);
            return _Result;
        }
    };

    template <class _Ty>
    weak_ptr(shared_ptr<_Ty>) -> weak_ptr<_Ty>;

    template <class _Ty>
    class enable_shared_from_this
    {
    public:
        using _Rt_esft_type = _Ty;

        _RTCPP_NODISCARD shared_ptr<_Ty> shared_from_this() { return shared_ptr<_Ty>(_Rt_weak_this); }
        _RTCPP_NODISCARD shared_ptr<const _Ty> shared_from_this() const { return shared_ptr<const _Ty>(_Rt_weak_this); }
        _RTCPP_NODISCARD weak_ptr<_Ty> weak_from_this() noexcept { return _Rt_weak_this; }
        _RTCPP_NODISCARD weak_ptr<const _Ty> weak_from_this() const noexcept { return _Rt_weak_this; }

        /* Set by the first shared_ptr that takes ownership; public only so shared_ptr can reach it */
        mutable weak_ptr<_Ty> _Rt_weak_this;

    protected:
        constexpr enable_shared_from_this() noexcept = default;

        enable_shared_from_this(
            const enable_shared_from_this &) noexcept
        {
        }

        enable_shared_from_this &
        operator=(
            const enable_shared_from_this &) noexcept
        {
            return *this;
        }

        ~enable_shared_from_this() = default;
    };

    /* make_shared and allocate_shared */

    template <class _Ty, class... _Args>
        requires(!is_array_v<_Ty>)
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared(
        _Args &&..._Arguments)
    {
        auto *_Block = new _Rt_ref_count_object<remove_cv_t<_Ty>>(static_cast<_Args &&>(_Arguments)...);
        shared_ptr<_Ty> _Result;

        _Result.template _Adopt<_Ty>(_Block->_Get(), _Block);
        return _Result;
    }

    template <class _Ty, class _Alloc, class... _Args>
        requires(!is_array_v<_Ty>)
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared(
        const _Alloc &_Allocator,
        _Args &&..._Arguments)
    {
        using _Block_type = _Rt_ref_count_object_alloc<remove_cv_t<_Ty>, _Alloc>;
        using _Block_alloc = _Rt_rebind_alloc_t<_Alloc, _Block_type>;
        _Block_alloc _Bytes(_Allocator);
        _Block_type *_Raw = allocator_traits<_Block_alloc>::allocate(_Bytes, 1);
        _Rt_allocation_guard<_Block_alloc> _Guard{ _Bytes, _Raw, 1 };
        auto *_Block = ::new (static_cast<void *>(_Raw)) _Block_type(_Allocator, static_cast<_Args &&>(_Arguments)...);
        shared_ptr<_Ty> _Result;

        _Guard._Release();
        _Result.template _Adopt<_Ty>(_Block->_Get(), _Block);
        return _Result;
    }

    template <class _Ty>
        requires(!is_array_v<_Ty>)
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared_for_overwrite()
    {
        using _Block_type = _Rt_ref_count_object<remove_cv_t<_Ty>>;
        auto *_Block = new _Block_type(typename _Block_type::_For_overwrite{});
        shared_ptr<_Ty> _Result;

        _Result.template _Adopt<_Ty>(_Block->_Get(), _Block);
        return _Result;
    }

    template <class _Ty, class _Alloc>
        requires(!is_array_v<_Ty>)
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared_for_overwrite(
        const _Alloc &_Allocator)
    {
        using _Block_type = _Rt_ref_count_object_alloc<remove_cv_t<_Ty>, _Alloc>;
        using _Block_alloc = _Rt_rebind_alloc_t<_Alloc, _Block_type>;
        _Block_alloc _Bytes(_Allocator);
        _Block_type *_Raw = allocator_traits<_Block_alloc>::allocate(_Bytes, 1);
        _Rt_allocation_guard<_Block_alloc> _Guard{ _Bytes, _Raw, 1 };
        auto *_Block = ::new (static_cast<void *>(_Raw)) _Block_type(_Allocator, typename _Block_type::_For_overwrite{});
        shared_ptr<_Ty> _Result;

        _Guard._Release();
        _Result.template _Adopt<_Ty>(_Block->_Get(), _Block);
        return _Result;
    }

    /* Arrays: one block holding the header and every element */
    template <class _Ty, class _Alloc, class _Init>
    shared_ptr<_Ty>
    _Rt_make_shared_array(
        const _Alloc &_Allocator,
        size_t _Count,
        _Init &&_Initialize)
    {
        using _Element = remove_extent_t<_Ty>;
        using _Block_type = _Rt_ref_count_array<_Element, _Rt_rebind_alloc_t<_Alloc, remove_cv_t<remove_all_extents_t<_Ty>>>>;
        auto *_Block = _Block_type::_Create(_Rt_rebind_alloc_t<_Alloc, remove_cv_t<remove_all_extents_t<_Ty>>>(_Allocator), _Count,
                                            static_cast<_Init &&>(_Initialize));
        shared_ptr<_Ty> _Result;

        _Result.template _Adopt<_Ty>(_Block->_Get(), _Block);
        return _Result;
    }

    template <class _Ty>
    struct _Rt_value_init
    {
        template <class _Builder>
        void
        operator()(
            _Builder &_Build,
            size_t _Scalars) const
        {
            _Build._Value_initialize(_Scalars);
        }
    };

    template <class _Ty>
    struct _Rt_default_init
    {
        template <class _Builder>
        void
        operator()(
            _Builder &_Build,
            size_t _Scalars) const
        {
            _Build._Default_initialize(_Scalars);
        }
    };

    /* Initial element of type U, possibly itself an array, repeated over the whole array */
    template <class _Element>
    struct _Rt_pattern_init
    {
        const _Element &_Initial;

        template <class _Builder>
        void
        operator()(
            _Builder &_Build,
            size_t _Scalars) const
        {
            using _Scalar = remove_cv_t<remove_all_extents_t<_Element>>;
            _Build._Fill(_Scalars, reinterpret_cast<const _Scalar *>(std::addressof(_Initial)), _Rt_flat_count<_Element>);
        }
    };

    template <class _Ty>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared(
        size_t _Count)
    {
        return _Rt_make_shared_array<_Ty>(allocator<remove_cv_t<remove_all_extents_t<_Ty>>>(), _Count, _Rt_value_init<_Ty>());
    }

    template <class _Ty>
        requires is_bounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared()
    {
        return _Rt_make_shared_array<_Ty>(allocator<remove_cv_t<remove_all_extents_t<_Ty>>>(), extent_v<_Ty>, _Rt_value_init<_Ty>());
    }

    template <class _Ty>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared(
        size_t _Count,
        const remove_extent_t<_Ty> &_Initial)
    {
        return _Rt_make_shared_array<_Ty>(allocator<remove_cv_t<remove_all_extents_t<_Ty>>>(), _Count,
                                          _Rt_pattern_init<remove_extent_t<_Ty>>{ _Initial });
    }

    template <class _Ty>
        requires is_bounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared(
        const remove_extent_t<_Ty> &_Initial)
    {
        return _Rt_make_shared_array<_Ty>(allocator<remove_cv_t<remove_all_extents_t<_Ty>>>(), extent_v<_Ty>,
                                          _Rt_pattern_init<remove_extent_t<_Ty>>{ _Initial });
    }

    template <class _Ty>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared_for_overwrite(
        size_t _Count)
    {
        return _Rt_make_shared_array<_Ty>(allocator<remove_cv_t<remove_all_extents_t<_Ty>>>(), _Count, _Rt_default_init<_Ty>());
    }

    template <class _Ty>
        requires is_bounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    make_shared_for_overwrite()
    {
        return _Rt_make_shared_array<_Ty>(allocator<remove_cv_t<remove_all_extents_t<_Ty>>>(), extent_v<_Ty>, _Rt_default_init<_Ty>());
    }

    template <class _Ty, class _Alloc>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared(
        const _Alloc &_Allocator,
        size_t _Count)
    {
        return _Rt_make_shared_array<_Ty>(_Allocator, _Count, _Rt_value_init<_Ty>());
    }

    template <class _Ty, class _Alloc>
        requires is_bounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared(
        const _Alloc &_Allocator)
    {
        return _Rt_make_shared_array<_Ty>(_Allocator, extent_v<_Ty>, _Rt_value_init<_Ty>());
    }

    template <class _Ty, class _Alloc>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared(
        const _Alloc &_Allocator,
        size_t _Count,
        const remove_extent_t<_Ty> &_Initial)
    {
        return _Rt_make_shared_array<_Ty>(_Allocator, _Count, _Rt_pattern_init<remove_extent_t<_Ty>>{ _Initial });
    }

    template <class _Ty, class _Alloc>
        requires is_bounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared(
        const _Alloc &_Allocator,
        const remove_extent_t<_Ty> &_Initial)
    {
        return _Rt_make_shared_array<_Ty>(_Allocator, extent_v<_Ty>, _Rt_pattern_init<remove_extent_t<_Ty>>{ _Initial });
    }

    template <class _Ty, class _Alloc>
        requires is_unbounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared_for_overwrite(
        const _Alloc &_Allocator,
        size_t _Count)
    {
        return _Rt_make_shared_array<_Ty>(_Allocator, _Count, _Rt_default_init<_Ty>());
    }

    template <class _Ty, class _Alloc>
        requires is_bounded_array_v<_Ty>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    allocate_shared_for_overwrite(
        const _Alloc &_Allocator)
    {
        return _Rt_make_shared_array<_Ty>(_Allocator, extent_v<_Ty>, _Rt_default_init<_Ty>());
    }

    /* Comparisons */

    template <class _Ty1, class _Ty2>
    _RTCPP_NODISCARD bool
    operator==(
        const shared_ptr<_Ty1> &_Left,
        const shared_ptr<_Ty2> &_Right) noexcept
    {
        return _Left.get() == _Right.get();
    }

    template <class _Ty1, class _Ty2>
    _RTCPP_NODISCARD strong_ordering
    operator<=>(
        const shared_ptr<_Ty1> &_Left,
        const shared_ptr<_Ty2> &_Right) noexcept
    {
        return compare_three_way()(_Left.get(), _Right.get());
    }

    template <class _Ty>
    _RTCPP_NODISCARD bool
    operator==(
        const shared_ptr<_Ty> &_Left,
        nullptr_t) noexcept
    {
        return !_Left;
    }

    template <class _Ty>
    _RTCPP_NODISCARD strong_ordering
    operator<=>(
        const shared_ptr<_Ty> &_Left,
        nullptr_t) noexcept
    {
        return compare_three_way()(_Left.get(), static_cast<typename shared_ptr<_Ty>::element_type *>(nullptr));
    }

    template <class _Ty>
    void
    swap(
        shared_ptr<_Ty> &_Left,
        shared_ptr<_Ty> &_Right) noexcept
    {
        _Left.swap(_Right);
    }

    template <class _Ty>
    void
    swap(
        weak_ptr<_Ty> &_Left,
        weak_ptr<_Ty> &_Right) noexcept
    {
        _Left.swap(_Right);
    }

    /* Casts */

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    static_pointer_cast(
        const shared_ptr<_Other> &_Source) noexcept
    {
        return shared_ptr<_Ty>(_Source, static_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get()));
    }

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    static_pointer_cast(
        shared_ptr<_Other> &&_Source) noexcept
    {
        auto *_Raw = static_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get());
        return shared_ptr<_Ty>(static_cast<shared_ptr<_Other> &&>(_Source), _Raw);
    }

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    const_pointer_cast(
        const shared_ptr<_Other> &_Source) noexcept
    {
        return shared_ptr<_Ty>(_Source, const_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get()));
    }

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    const_pointer_cast(
        shared_ptr<_Other> &&_Source) noexcept
    {
        auto *_Raw = const_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get());
        return shared_ptr<_Ty>(static_cast<shared_ptr<_Other> &&>(_Source), _Raw);
    }

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    reinterpret_pointer_cast(
        const shared_ptr<_Other> &_Source) noexcept
    {
        return shared_ptr<_Ty>(_Source, reinterpret_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get()));
    }

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    reinterpret_pointer_cast(
        shared_ptr<_Other> &&_Source) noexcept
    {
        auto *_Raw = reinterpret_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get());
        return shared_ptr<_Ty>(static_cast<shared_ptr<_Other> &&>(_Source), _Raw);
    }

#if _RTCPP_RTTI
    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    dynamic_pointer_cast(
        const shared_ptr<_Other> &_Source) noexcept
    {
        if (auto *_Raw = dynamic_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get()))
            return shared_ptr<_Ty>(_Source, _Raw);
        return shared_ptr<_Ty>();
    }

    template <class _Ty, class _Other>
    _RTCPP_NODISCARD shared_ptr<_Ty>
    dynamic_pointer_cast(
        shared_ptr<_Other> &&_Source) noexcept
    {
        if (auto *_Raw = dynamic_cast<typename shared_ptr<_Ty>::element_type *>(_Source.get()))
            return shared_ptr<_Ty>(static_cast<shared_ptr<_Other> &&>(_Source), _Raw);
        return shared_ptr<_Ty>();
    }
#endif

    template <class _Deleter, class _Ty>
    _RTCPP_NODISCARD _Deleter *
    get_deleter(
        const shared_ptr<_Ty> &_Pointer) noexcept
    {
        if (!_Pointer._Control)
            return nullptr;
        return static_cast<_Deleter *>(_Pointer._Control->_Get_deleter(_Rt_type_id<_Deleter>()));
    }

    /* Ownership order */

    template <class _Ty = void>
    struct owner_less;

    template <class _Ty>
    struct owner_less<shared_ptr<_Ty>>
    {
        _RTCPP_NODISCARD bool operator()(const shared_ptr<_Ty> &_Left, const shared_ptr<_Ty> &_Right) const noexcept { return _Left.owner_before(_Right); }
        _RTCPP_NODISCARD bool operator()(const shared_ptr<_Ty> &_Left, const weak_ptr<_Ty> &_Right) const noexcept { return _Left.owner_before(_Right); }
        _RTCPP_NODISCARD bool operator()(const weak_ptr<_Ty> &_Left, const shared_ptr<_Ty> &_Right) const noexcept { return _Left.owner_before(_Right); }
    };

    template <class _Ty>
    struct owner_less<weak_ptr<_Ty>>
    {
        _RTCPP_NODISCARD bool operator()(const weak_ptr<_Ty> &_Left, const weak_ptr<_Ty> &_Right) const noexcept { return _Left.owner_before(_Right); }
        _RTCPP_NODISCARD bool operator()(const shared_ptr<_Ty> &_Left, const weak_ptr<_Ty> &_Right) const noexcept { return _Left.owner_before(_Right); }
        _RTCPP_NODISCARD bool operator()(const weak_ptr<_Ty> &_Left, const shared_ptr<_Ty> &_Right) const noexcept { return _Left.owner_before(_Right); }
    };

    template <>
    struct owner_less<void>
    {
        template <class _Ty1, class _Ty2>
        _RTCPP_NODISCARD bool
        operator()(
            const _Ty1 &_Left,
            const _Ty2 &_Right) const noexcept
        {
            return _Left.owner_before(_Right);
        }

        using is_transparent = int;
    };

    template <class _Elem, class _Traits, class _Ty>
    basic_ostream<_Elem, _Traits> &
    operator<<(
        basic_ostream<_Elem, _Traits> &_Stream,
        const shared_ptr<_Ty> &_Pointer)
    {
        _Stream << _Pointer.get();
        return _Stream;
    }

    template <class _Ty>
    struct hash<shared_ptr<_Ty>>
    {
        _RTCPP_NODISCARD size_t
        operator()(
            const shared_ptr<_Ty> &_Pointer) const noexcept
        {
            return hash<typename shared_ptr<_Ty>::element_type *>()(_Pointer.get());
        }
    };
}
