/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for the language support headers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <new>
#include <exception>
#include <typeinfo>
#include <coroutine>
#include <source_location>
#include <utility>
#include <cstring>
#include <ctime>
#include <cstdlib>
#include "rtcpptest.h"

RTCPP_TEST(OperatorNewThrows)
{
    bool Caught = false;

    try
    {
        void *Huge = ::operator new(static_cast<std::size_t>(-1) / 2);
        ::operator delete(Huge);
    }
    catch (const std::bad_alloc &Error)
    {
        Caught = Error.what() != nullptr;
    }
    RTCPP_CHECK(Caught);
    RTCPP_CHECK(::operator new(1, std::nothrow) != nullptr);
}

RTCPP_TEST(AlignedNew)
{
    struct alignas(64) Wide
    {
        char Data[64];
    };
    Wide *Object = new Wide();

    RTCPP_CHECK((reinterpret_cast<std::size_t>(Object) & 63) == 0);
    delete Object;
}

static int RtcppHandlerCalls;

RTCPP_TEST(NewHandler)
{
    std::new_handler Old = std::set_new_handler([] {
        RtcppHandlerCalls++;
        std::set_new_handler(nullptr);
    });

    RTCPP_CHECK(std::get_new_handler() != nullptr);
    try
    {
        (void)::operator new(static_cast<std::size_t>(-1) / 2);
    }
    catch (const std::bad_alloc &)
    {
    }
    RTCPP_CHECK(RtcppHandlerCalls == 1);
    std::set_new_handler(Old);
}

RTCPP_TEST(ExceptionCopy)
{
    std::exception Original("message");
    std::exception Copy(Original);

    RTCPP_CHECK(strcmp(Copy.what(), "message") == 0);
    RTCPP_CHECK(std::uncaught_exceptions() == 0);

    /* msvcrt's default terminate handler is null, which the standard allows */
    std::terminate_handler Previous = std::set_terminate(abort);
    RTCPP_CHECK(std::get_terminate() == abort);
    std::set_terminate(Previous);
}

namespace
{
struct RtcppBase
{
    virtual ~RtcppBase() = default;
};

struct RtcppDerived : RtcppBase
{
};
}

RTCPP_TEST(Rtti)
{
    RtcppDerived Object;
    RtcppBase &Base = Object;

    RTCPP_CHECK(typeid(Base) == typeid(RtcppDerived));
    RTCPP_CHECK(typeid(int).hash_code() != typeid(long).hash_code());
    RTCPP_CHECK(dynamic_cast<RtcppDerived *>(&Base) == &Object);

    bool Caught = false;
    try
    {
        RtcppBase Plain;
        (void)dynamic_cast<RtcppDerived &>(Plain);
    }
    catch (const std::bad_cast &)
    {
        Caught = true;
    }
    RTCPP_CHECK(Caught);
}

namespace
{
struct RtcppGenerator
{
    struct promise_type
    {
        int Value = 0;

        RtcppGenerator get_return_object() { return { std::coroutine_handle<promise_type>::from_promise(*this) }; }
        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        std::suspend_always yield_value(int Next) noexcept { Value = Next; return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept {}
    };

    std::coroutine_handle<promise_type> Handle;
};
}

static RtcppGenerator
RtcppCount(
    int Limit)
{
    for (int Index = 1; Index <= Limit; Index++)
        co_yield Index;
}

RTCPP_TEST(Coroutines)
{
    RtcppGenerator Generator = RtcppCount(3);
    int Sum = 0;

    for (;;)
    {
        Generator.Handle.resume();
        if (Generator.Handle.done())
            break;
        Sum += Generator.Handle.promise().Value;
    }
    Generator.Handle.destroy();
    RTCPP_CHECK(Sum == 6);
    RTCPP_CHECK(!std::noop_coroutine().done());
}

RTCPP_TEST(SourceLocationAndTime)
{
    std::source_location Location = std::source_location::current();
    std::timespec Now;

    RTCPP_CHECK(Location.line() != 0 && strstr(Location.file_name(), "test_language") != nullptr);
    RTCPP_CHECK(std::timespec_get(&Now, TIME_UTC) == TIME_UTC && Now.tv_sec > 1700000000);
}
