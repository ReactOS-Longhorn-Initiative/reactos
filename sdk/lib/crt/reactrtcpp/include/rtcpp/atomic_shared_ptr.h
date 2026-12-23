/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     atomic<shared_ptr<T>> and atomic<weak_ptr<T>>, included by <atomic> after <memory>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <rtcpp/sync.h>

namespace std
{
    template <class _Ty>
    class shared_ptr;

    template <class _Ty>
    class weak_ptr;

    /* Reads the pointer a weak_ptr stores, which has no public accessor */
    template <class _Ty>
    struct _Rt_weak_peek : weak_ptr<_Ty>
    {
        _RTCPP_NODISCARD static auto
        _Stored(
            const weak_ptr<_Ty> &_Pointer) noexcept
        {
            return (_Pointer.*(&_Rt_weak_peek::_Get))();
        }
    };

    template <class _Ty>
    _RTCPP_NODISCARD bool
    _Rt_smart_equivalent(
        const shared_ptr<_Ty> &_Left,
        const shared_ptr<_Ty> &_Right) noexcept
    {
        return _Left.get() == _Right.get() && !_Left.owner_before(_Right) && !_Right.owner_before(_Left);
    }

    template <class _Ty>
    _RTCPP_NODISCARD bool
    _Rt_smart_equivalent(
        const weak_ptr<_Ty> &_Left,
        const weak_ptr<_Ty> &_Right) noexcept
    {
        return _Rt_weak_peek<_Ty>::_Stored(_Left) == _Rt_weak_peek<_Ty>::_Stored(_Right) && !_Left.owner_before(_Right) &&
               !_Right.owner_before(_Left);
    }

    /*
     * A slim lock guards the pointer; readers share it. Every change bumps _Version under the lock, and
     * wait/notify watch that counter, so a waiter cannot miss a store made between its check and its sleep.
     */
    template <class _Smart>
    class _Rt_atomic_smart
    {
    public:
        using value_type = _Smart;

        static constexpr bool is_always_lock_free = false;

        constexpr _Rt_atomic_smart() noexcept = default;

        _Rt_atomic_smart(
            _Smart _Desired) noexcept : _Value(static_cast<_Smart &&>(_Desired))
        {
        }

        _Rt_atomic_smart(const _Rt_atomic_smart &) = delete;
        _Rt_atomic_smart &operator=(const _Rt_atomic_smart &) = delete;

        _RTCPP_NODISCARD bool is_lock_free() const noexcept { return false; }

        _RTCPP_NODISCARD _Smart
        load(
            memory_order = memory_order::seq_cst) const noexcept
        {
            _Rt_srw_lock_shared(&_Lock);
            _Smart _Result = _Value;
            _Rt_srw_unlock_shared(&_Lock);
            return _Result;
        }

        operator _Smart() const noexcept { return load(); }

        /* The old value dies after the lock is dropped, so its destructor never runs under it */
        void
        store(
            _Smart _Desired,
            memory_order = memory_order::seq_cst) noexcept
        {
            _Rt_srw_lock(&_Lock);
            _Value.swap(_Desired);
            _Version.fetch_add(1);
            _Rt_srw_unlock(&_Lock);
        }

        _Smart
        exchange(
            _Smart _Desired,
            memory_order = memory_order::seq_cst) noexcept
        {
            _Rt_srw_lock(&_Lock);
            _Value.swap(_Desired);
            _Version.fetch_add(1);
            _Rt_srw_unlock(&_Lock);
            return _Desired;
        }

        bool
        compare_exchange_strong(
            _Smart &_Expected,
            _Smart _Desired,
            memory_order,
            memory_order) noexcept
        {
            return _Compare_exchange(_Expected, _Desired);
        }

        bool
        compare_exchange_strong(
            _Smart &_Expected,
            _Smart _Desired,
            memory_order = memory_order::seq_cst) noexcept
        {
            return _Compare_exchange(_Expected, _Desired);
        }

        bool
        compare_exchange_weak(
            _Smart &_Expected,
            _Smart _Desired,
            memory_order,
            memory_order) noexcept
        {
            return _Compare_exchange(_Expected, _Desired);
        }

        bool
        compare_exchange_weak(
            _Smart &_Expected,
            _Smart _Desired,
            memory_order = memory_order::seq_cst) noexcept
        {
            return _Compare_exchange(_Expected, _Desired);
        }

        void
        wait(
            _Smart _Old,
            memory_order = memory_order::seq_cst) const noexcept
        {
            for (;;)
            {
                _Rt_srw_lock_shared(&_Lock);
                const bool _Same = _Rt_smart_equivalent(_Value, _Old);
                const unsigned long _Seen = _Version.load();
                _Rt_srw_unlock_shared(&_Lock);

                if (!_Same)
                    return;
                _Version.wait(_Seen);
            }
        }

        void notify_one() noexcept { _Version.notify_one(); }
        void notify_all() noexcept { _Version.notify_all(); }

    private:
        bool
        _Compare_exchange(
            _Smart &_Expected,
            _Smart &_Desired) noexcept
        {
            _Smart _Released;
            bool _Swapped;

            _Rt_srw_lock(&_Lock);
            _Swapped = _Rt_smart_equivalent(_Value, _Expected);
            if (_Swapped)
            {
                _Released = static_cast<_Smart &&>(_Value);
                _Value = static_cast<_Smart &&>(_Desired);
                _Version.fetch_add(1);
            }
            else
            {
                _Released = static_cast<_Smart &&>(_Expected);
                _Expected = _Value;
            }
            _Rt_srw_unlock(&_Lock);
            return _Swapped;
        }

        _Smart _Value;
        mutable _Rt_srw_storage _Lock;
        mutable atomic<unsigned long> _Version;
    };

    template <class _Ty>
    struct atomic<shared_ptr<_Ty>> : _Rt_atomic_smart<shared_ptr<_Ty>>
    {
        using _Base = _Rt_atomic_smart<shared_ptr<_Ty>>;

        constexpr atomic() noexcept = default;

        constexpr atomic(
            nullptr_t) noexcept : atomic()
        {
        }

        atomic(
            shared_ptr<_Ty> _Desired) noexcept : _Base(static_cast<shared_ptr<_Ty> &&>(_Desired))
        {
        }

        atomic(const atomic &) = delete;
        atomic &operator=(const atomic &) = delete;

        void
        operator=(
            shared_ptr<_Ty> _Desired) noexcept
        {
            this->store(static_cast<shared_ptr<_Ty> &&>(_Desired));
        }

        void
        operator=(
            nullptr_t) noexcept
        {
            this->store(nullptr);
        }
    };

    template <class _Ty>
    struct atomic<weak_ptr<_Ty>> : _Rt_atomic_smart<weak_ptr<_Ty>>
    {
        using _Base = _Rt_atomic_smart<weak_ptr<_Ty>>;

        constexpr atomic() noexcept = default;

        atomic(
            weak_ptr<_Ty> _Desired) noexcept : _Base(static_cast<weak_ptr<_Ty> &&>(_Desired))
        {
        }

        atomic(const atomic &) = delete;
        atomic &operator=(const atomic &) = delete;

        void
        operator=(
            weak_ptr<_Ty> _Desired) noexcept
        {
            this->store(static_cast<weak_ptr<_Ty> &&>(_Desired));
        }
    };
}
