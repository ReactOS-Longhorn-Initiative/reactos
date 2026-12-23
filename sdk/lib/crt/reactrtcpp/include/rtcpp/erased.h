/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Type erased storage with a small buffer, shared by <any> and <functional>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <new>
#include <type_traits>
#include <typeinfo>

namespace std
{
    /* Small nothrow-movable values live in _Small, everything else on the heap */
    template <size_t _Size>
    union _Rt_erased_storage
    {
        void *_Heap;
        alignas(max_align_t) unsigned char _Small[_Size];
    };

    template <class _Storage>
    struct _Rt_erased_ops
    {
        void (*_Destroy)(_Storage &_Target) noexcept;
        void (*_Copy)(_Storage &_Target, const _Storage &_Source);
        void (*_Move)(_Storage &_Target, _Storage &_Source) noexcept;
#if _RTCPP_RTTI
        const type_info &(*_Type)() noexcept;
#endif
    };

    template <class _Ty, class _Storage>
    struct _Rt_erased_handler
    {
        static constexpr bool _Small =
            sizeof(_Ty) <= sizeof(_Storage) && alignof(_Ty) <= alignof(_Storage) && is_nothrow_move_constructible_v<_Ty>;

        static _Ty *
        _Get(
            const _Storage &_Source) noexcept
        {
            if constexpr (_Small)
                return const_cast<_Ty *>(reinterpret_cast<const _Ty *>(_Source._Small));
            else
                return static_cast<_Ty *>(_Source._Heap);
        }

        template <class... _Args>
        static _Ty &
        _Create(
            _Storage &_Target,
            _Args &&..._Arguments)
        {
            if constexpr (_Small)
            {
                return *::new (static_cast<void *>(_Target._Small)) _Ty(static_cast<_Args &&>(_Arguments)...);
            }
            else
            {
                _Ty *_Value = new _Ty(static_cast<_Args &&>(_Arguments)...);

                _Target._Heap = _Value;
                return *_Value;
            }
        }

        static void
        _Destroy(
            _Storage &_Target) noexcept
        {
            if constexpr (_Small)
                _Get(_Target)->~_Ty();
            else
                delete _Get(_Target);
        }

        static void
        _Copy(
            _Storage &_Target,
            const _Storage &_Source)
        {
            _Create(_Target, *_Get(_Source));
        }

        /* Leaves _Source with nothing to destroy */
        static void
        _Move(
            _Storage &_Target,
            _Storage &_Source) noexcept
        {
            if constexpr (_Small)
            {
                _Ty *_Value = _Get(_Source);

                ::new (static_cast<void *>(_Target._Small)) _Ty(static_cast<_Ty &&>(*_Value));
                _Value->~_Ty();
            }
            else
            {
                _Target._Heap = _Source._Heap;
            }
        }

#if _RTCPP_RTTI
        static const type_info &
        _Type() noexcept
        {
            return typeid(_Ty);
        }
#endif
    };

    template <class _Ty, class _Storage>
    inline constexpr _Rt_erased_ops<_Storage> _Rt_erased_ops_for = {
        &_Rt_erased_handler<_Ty, _Storage>::_Destroy,
        &_Rt_erased_handler<_Ty, _Storage>::_Copy,
        &_Rt_erased_handler<_Ty, _Storage>::_Move,
#if _RTCPP_RTTI
        &_Rt_erased_handler<_Ty, _Storage>::_Type,
#endif
    };

    /* The table pointer identifies a type inside one module; type_info also matches one from another module */
    template <class _Ty, class _Storage>
    _RTCPP_NODISCARD _Ty *
    _Rt_erased_target(
        const _Rt_erased_ops<_Storage> *_Ops,
        const _Storage &_Source) noexcept
    {
        if constexpr (!is_object_v<_Ty> || !is_copy_constructible_v<_Ty>)
        {
            return nullptr;
        }
        else
        {
            if (_Ops == nullptr)
                return nullptr;
#if _RTCPP_RTTI
            if (_Ops != &_Rt_erased_ops_for<_Ty, _Storage> && !(_Ops->_Type() == typeid(_Ty)))
                return nullptr;
#else
            if (_Ops != &_Rt_erased_ops_for<_Ty, _Storage>)
                return nullptr;
#endif
            return _Rt_erased_handler<_Ty, _Storage>::_Get(_Source);
        }
    }
}
