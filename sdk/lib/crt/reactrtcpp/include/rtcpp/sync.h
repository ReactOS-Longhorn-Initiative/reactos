/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Slim lock, condition variable, thread exit and wait helpers shared by the thread headers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <rtcpp/config.h>
#include <chrono>

namespace std
{
    /* Same size as SRWLOCK and CONDITION_VARIABLE; all bits zero is the initial state of both */
    struct _Rt_srw_storage
    {
        void *_Ptr = nullptr;
    };

    struct _Rt_cv_storage
    {
        void *_Ptr = nullptr;
    };

    /* No timeout for _Rt_cv_wait */
    inline constexpr unsigned long _Rt_infinite_wait = 0xFFFFFFFFUL;

    void _Rt_srw_lock(_Rt_srw_storage *_Lock) noexcept;
    bool _Rt_srw_try_lock(_Rt_srw_storage *_Lock) noexcept;
    void _Rt_srw_unlock(_Rt_srw_storage *_Lock) noexcept;
    void _Rt_srw_lock_shared(_Rt_srw_storage *_Lock) noexcept;
    bool _Rt_srw_try_lock_shared(_Rt_srw_storage *_Lock) noexcept;
    void _Rt_srw_unlock_shared(_Rt_srw_storage *_Lock) noexcept;

    /* Returns false when the wait timed out; true also covers spurious wakes */
    bool _Rt_cv_wait(_Rt_cv_storage *_Cv, _Rt_srw_storage *_Lock, unsigned long _Milliseconds, bool _Shared) noexcept;
    void _Rt_cv_notify_one(_Rt_cv_storage *_Cv) noexcept;
    void _Rt_cv_notify_all(_Rt_cv_storage *_Cv) noexcept;

    unsigned long _Rt_current_thread_id() noexcept;

    /* Runs _Routine(_Context) when the calling thread exits; throws bad_alloc */
    void _Rt_at_thread_exit(void (*_Routine)(void *), void *_Context);

    /* Runs the calling thread's exit callbacks now; std::thread does this when its function returns */
    void _Rt_run_thread_exit_callbacks() noexcept;

    /* Holds an exclusive slim lock for a scope */
    class _Rt_srw_guard
    {
    public:
        explicit _Rt_srw_guard(
            _Rt_srw_storage &_Lock) noexcept : _Held(_Lock)
        {
            _Rt_srw_lock(&_Held);
        }

        ~_Rt_srw_guard()
        {
            _Rt_srw_unlock(&_Held);
        }

        _Rt_srw_guard(const _Rt_srw_guard &) = delete;
        _Rt_srw_guard &operator=(const _Rt_srw_guard &) = delete;

    private:
        _Rt_srw_storage &_Held;
    };

    /* Milliseconds to wait for _Rel, rounded up and kept below INFINITE */
    template <class _Rep, class _Period>
    _RTCPP_NODISCARD unsigned long
    _Rt_wait_milliseconds(
        const chrono::duration<_Rep, _Period> &_Rel) noexcept
    {
        if (_Rel <= _Rel.zero())
            return 0;

        const double _Count = chrono::duration<double, milli>(_Rel).count();
        if (!(_Count < 4294967294.0))
            return 0xFFFFFFFEUL;

        unsigned long _Whole = static_cast<unsigned long>(_Count);
        if (static_cast<double>(_Whole) < _Count)
            _Whole++;
        return _Whole;
    }

    /* steady_clock::now() + _Rel, saturating instead of overflowing */
    template <class _Rep, class _Period>
    _RTCPP_NODISCARD chrono::steady_clock::time_point
    _Rt_steady_deadline(
        const chrono::duration<_Rep, _Period> &_Rel)
    {
        using _Point = chrono::steady_clock::time_point;
        const _Point _Now = chrono::steady_clock::now();

        if (_Rel <= _Rel.zero())
            return _Now;

        const double _Room = chrono::duration<double>((_Point::max)() - _Now).count();
        if (!(chrono::duration<double>(_Rel).count() < _Room))
            return (_Point::max)();

        return _Now + chrono::ceil<chrono::steady_clock::duration>(_Rel);
    }

    /* Sleeps on _Cv with _Lock held until _Done() or _Clock reaches _Deadline; returns _Done() */
    template <class _Clock, class _Duration, class _Pred>
    bool
    _Rt_cv_wait_until(
        _Rt_cv_storage *_Cv,
        _Rt_srw_storage *_Lock,
        const chrono::time_point<_Clock, _Duration> &_Deadline,
        _Pred _Done,
        bool _Shared = false)
    {
        while (!_Done())
        {
            const auto _Now = _Clock::now();
            if (_Now >= _Deadline)
                return _Done();
            (void)_Rt_cv_wait(_Cv, _Lock, _Rt_wait_milliseconds(_Deadline - _Now), _Shared);
        }
        return true;
    }
}
