/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Thread start, join and sleep, and notify_all_at_thread_exit
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <thread>
#include <condition_variable>
#include <system_error>
#include <process.h>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

namespace
{
    /* _beginthreadex sets up the CRT's per thread data before this runs */
    unsigned int
    __stdcall
    RtcppThreadEntry(
        void *Parameter)
    {
        std::_Rt_thread_launch *Launch = static_cast<std::_Rt_thread_launch *>(Parameter);

        Launch->_Run(Launch);
        std::_Rt_run_thread_exit_callbacks();
        return 0;
    }

    struct RTCPP_NOTIFY_AT_EXIT
    {
        std::condition_variable *Condition;
        std::mutex *Mutex;
    };

    void
    RtcppNotifyAtExit(
        void *Context)
    {
        RTCPP_NOTIFY_AT_EXIT *Notify = static_cast<RTCPP_NOTIFY_AT_EXIT *>(Context);

        Notify->Mutex->unlock();
        Notify->Condition->notify_all();
        delete Notify;
    }
}

void
std::_Rt_thread_start(
    _Rt_thread_launch *Launch,
    void **Handle,
    unsigned int *Id)
{
    unsigned int ThreadId = 0;
    uintptr_t Thread = _beginthreadex(nullptr, 0, RtcppThreadEntry, Launch, 0, &ThreadId);

    if (Thread == 0)
        _Rt_throw_system_error(static_cast<int>(errc::resource_unavailable_try_again), "thread could not be started");

    *Handle = reinterpret_cast<void *>(Thread);
    *Id = ThreadId;
}

int
std::_Rt_thread_join(
    void *Handle) noexcept
{
    if (WaitForSingleObject(static_cast<HANDLE>(Handle), INFINITE) != WAIT_OBJECT_0)
        return static_cast<int>(errc::no_such_process);

    CloseHandle(static_cast<HANDLE>(Handle));
    return 0;
}

void
std::_Rt_thread_detach(
    void *Handle) noexcept
{
    CloseHandle(static_cast<HANDLE>(Handle));
}

unsigned int
std::_Rt_thread_hardware_concurrency() noexcept
{
    SYSTEM_INFO Info;

    GetSystemInfo(&Info);
    return Info.dwNumberOfProcessors;
}

void
std::_Rt_thread_yield() noexcept
{
    SwitchToThread();
}

void
std::_Rt_thread_sleep_ms(
    unsigned long Milliseconds) noexcept
{
    Sleep(Milliseconds);
}

void
std::notify_all_at_thread_exit(
    condition_variable &Condition,
    unique_lock<mutex> Lock)
{
    RTCPP_NOTIFY_AT_EXIT *Notify = new RTCPP_NOTIFY_AT_EXIT{&Condition, Lock.mutex()};

    _RTCPP_TRY
    {
        _Rt_at_thread_exit(RtcppNotifyAtExit, Notify);
    }
    _RTCPP_CATCH_ALL
    {
        delete Notify;
        _RTCPP_RETHROW;
    }

    /* The lock now belongs to the exit callback */
    (void)Lock.release();
}
