/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <future> and exception_ptr
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <atomic>
#include <chrono>
#include <cstring>
#include <exception>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include "rtcpptest.h"

using namespace std;
using namespace std::chrono_literals;

namespace std
{
    /* True when msvcrt's own exception_ptr exports do the copying */
    bool _Rt_exception_ptr_uses_runtime() noexcept;
}

namespace
{
int RtcppLive;
int RtcppCopies;

struct RtcppCounted
{
    int Value;

    explicit RtcppCounted(int Initial) : Value(Initial) { RtcppLive++; }
    RtcppCounted(const RtcppCounted &Other) : Value(Other.Value) { RtcppLive++; RtcppCopies++; }
    ~RtcppCounted() { RtcppLive--; }
};

struct RtcppCustomError : runtime_error
{
    int Detail;
    string Text;

    RtcppCustomError(int Value) : runtime_error("custom"), Detail(Value), Text(40, 'x') { RtcppLive++; }
    RtcppCustomError(const RtcppCustomError &Other) : runtime_error(Other), Detail(Other.Detail), Text(Other.Text) { RtcppLive++; }
    ~RtcppCustomError() override { RtcppLive--; }
};

struct RtcppBase
{
    int Base = 7;
};

struct RtcppVirtualDerived : virtual RtcppBase
{
    int Own = 3;

    RtcppVirtualDerived() { RtcppLive++; }
    RtcppVirtualDerived(const RtcppVirtualDerived &Other) : RtcppBase(Other), Own(Other.Own) { RtcppLive++; }
    ~RtcppVirtualDerived() { RtcppLive--; }
};

struct RtcppThrowingCopy
{
    RtcppThrowingCopy() = default;
    RtcppThrowingCopy(const RtcppThrowingCopy &) { throw 99; }
};

/* Thrown from many threads at once, so it keeps no shared counters */
struct RtcppThreadError : runtime_error
{
    int Detail;
    string Text;

    RtcppThreadError(int Value) : runtime_error("thread"), Detail(Value), Text(40, 'y') {}
};

struct alignas(16) RtcppAligned
{
    double Values[4];
};

/* Rethrows Pointer and reports what came out */
template <class Expected>
bool
RtcppRethrowsAs(
    const exception_ptr &Pointer)
{
    try
    {
        rethrow_exception(Pointer);
    }
    catch (const Expected &)
    {
        return true;
    }
    catch (...)
    {
        return false;
    }
}

int
RtcppSquare(
    int Value)
{
    return Value * Value;
}
}

RTCPP_TEST(exception_ptr_basic)
{
    RTCPP_CHECK(!current_exception());
    exception_ptr Empty;
    RTCPP_CHECK(!Empty && Empty == nullptr && Empty == exception_ptr());

    exception_ptr Pointer;
    try
    {
        throw 42;
    }
    catch (...)
    {
        Pointer = current_exception();
    }
    RTCPP_CHECK(Pointer && Pointer != nullptr);
    exception_ptr Copy = Pointer;
    RTCPP_CHECK(Copy == Pointer);
    try
    {
        rethrow_exception(Copy);
    }
    catch (int Value)
    {
        RTCPP_CHECK(Value == 42);
    }
    RTCPP_CHECK(!current_exception());

    try
    {
        throw runtime_error("boom");
    }
    catch (...)
    {
        Pointer = current_exception();
    }
    try
    {
        rethrow_exception(Pointer);
    }
    catch (const exception &Error)
    {
        RTCPP_CHECK(strcmp(Error.what(), "boom") == 0);
    }
    RTCPP_CHECK(RtcppRethrowsAs<runtime_error>(Pointer) && !RtcppRethrowsAs<logic_error>(Pointer));

    /* Pointers and doubles */
    static int Target;
    try
    {
        throw &Target;
    }
    catch (...)
    {
        Pointer = current_exception();
    }
    try
    {
        rethrow_exception(Pointer);
    }
    catch (int *Seen)
    {
        RTCPP_CHECK(Seen == &Target);
    }
}

RTCPP_TEST(exception_ptr_lifetimes)
{
    RtcppLive = 0;
    {
        exception_ptr Pointer;
        try
        {
            throw RtcppCounted(5);
        }
        catch (...)
        {
            Pointer = current_exception();
            RTCPP_CHECK(RtcppLive == 2);
        }
        RTCPP_CHECK(RtcppLive == 1);

        for (int Round = 0; Round < 3; Round++)
        {
            try
            {
                rethrow_exception(Pointer);
            }
            catch (RtcppCounted &Caught)
            {
                RTCPP_CHECK(Caught.Value == 5 && RtcppLive >= 2);
                Caught.Value = 6;
            }
            RTCPP_CHECK(RtcppLive == 1);
        }

        exception_ptr Second = Pointer;
        Pointer = nullptr;
        RTCPP_CHECK(RtcppLive == 1);
        Second = nullptr;
        RTCPP_CHECK(RtcppLive == 0);
    }

    /* Nontrivial exception classes with owned memory */
    {
        exception_ptr Pointer = make_exception_ptr(RtcppCustomError(3));
        RTCPP_CHECK(RtcppLive == 1);
        try
        {
            rethrow_exception(Pointer);
        }
        catch (const RtcppCustomError &Error)
        {
            RTCPP_CHECK(Error.Detail == 3 && Error.Text.size() == 40 && strcmp(Error.what(), "custom") == 0);
        }
        catch (...)
        {
            RTCPP_CHECK(false);
        }
    }
    RTCPP_CHECK(RtcppLive == 0);

    /* A class with a virtual base copies through the most derived constructor */
    {
        exception_ptr Pointer;
        try
        {
            throw RtcppVirtualDerived();
        }
        catch (...)
        {
            Pointer = current_exception();
        }
        try
        {
            rethrow_exception(Pointer);
        }
        catch (const RtcppBase &Base)
        {
            RTCPP_CHECK(Base.Base == 7);
        }
        try
        {
            rethrow_exception(Pointer);
        }
        catch (const RtcppVirtualDerived &Derived)
        {
            RTCPP_CHECK(Derived.Own == 3 && Derived.Base == 7);
        }
    }
    RTCPP_CHECK(RtcppLive == 0);

    /* Over aligned objects stay aligned in their copies */
    exception_ptr Aligned = make_exception_ptr(RtcppAligned{{1, 2, 3, 4}});
    try
    {
        rethrow_exception(Aligned);
    }
    catch (const RtcppAligned &Value)
    {
        RTCPP_CHECK(reinterpret_cast<uintptr_t>(&Value) % 16 == 0 && Value.Values[3] == 4);
    }
}

RTCPP_TEST(exception_ptr_nested)
{
    /* The innermost handled exception is current */
    try
    {
        throw 1;
    }
    catch (int)
    {
        exception_ptr Inner;
        try
        {
            throw 2.5;
        }
        catch (...)
        {
            Inner = current_exception();
        }
        RTCPP_CHECK(RtcppRethrowsAs<double>(Inner));
        RTCPP_CHECK(RtcppRethrowsAs<int>(current_exception()));
    }

    /* throw_with_nested and rethrow_if_nested */
    bool Outer = false;
    bool Nested = false;
    try
    {
        try
        {
            throw RtcppCounted(8);
        }
        catch (...)
        {
            throw_with_nested(logic_error("outer"));
        }
    }
    catch (const logic_error &Error)
    {
        Outer = strcmp(Error.what(), "outer") == 0;
        try
        {
            rethrow_if_nested(Error);
        }
        catch (const RtcppCounted &Inner)
        {
            Nested = Inner.Value == 8;
        }
    }
    RTCPP_CHECK(Outer && Nested && RtcppLive == 0);

    nested_exception Bare;
    RTCPP_CHECK(!Bare.nested_ptr());

    /* Rethrown from a catch block of the same exception */
    try
    {
        try
        {
            throw string("again");
        }
        catch (...)
        {
            rethrow_exception(current_exception());
        }
    }
    catch (const string &Text)
    {
        RTCPP_CHECK(Text == "again");
    }

    /* Windows' msvcrt terminates when the copy throws, so only the copying path is checked */
    if (_Rt_exception_ptr_uses_runtime())
        return;

    /* A failing copy constructor yields some exception rather than a crash */
    exception_ptr Broken;
    try
    {
        throw RtcppThrowingCopy();
    }
    catch (...)
    {
        Broken = current_exception();
    }
    RTCPP_CHECK(Broken);
    bool Threw = false;
    try
    {
        rethrow_exception(Broken);
    }
    catch (...)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);
}

RTCPP_TEST(exception_ptr_threads)
{
    /* Many threads capture and rethrow at once */
    atomic<int> Good;
    thread Workers[8];

    for (int Index = 0; Index < 8; Index++)
    {
        Workers[Index] = thread([&Good](int Seed) {
            for (int Round = 0; Round < 200; Round++)
            {
                exception_ptr Pointer;
                try
                {
                    throw RtcppThreadError(Seed * 1000 + Round);
                }
                catch (...)
                {
                    Pointer = current_exception();
                }
                try
                {
                    rethrow_exception(Pointer);
                }
                catch (const RtcppThreadError &Error)
                {
                    if (Error.Detail == Seed * 1000 + Round && Error.Text.size() == 40)
                        Good++;
                }
            }
        }, Index);
    }
    for (thread &Worker : Workers)
        Worker.join();
    RTCPP_CHECK(Good == 1600);
}

RTCPP_TEST(future_promise_basic)
{
    promise<int> Promise;
    future<int> Future = Promise.get_future();
    RTCPP_CHECK(Future.valid());
    RTCPP_CHECK(Future.wait_for(0ms) == future_status::timeout);
    Promise.set_value(9);
    RTCPP_CHECK(Future.wait_for(0ms) == future_status::ready);
    RTCPP_CHECK(Future.get() == 9 && !Future.valid());

    bool Threw = false;
    try
    {
        (void)Promise.get_future();
    }
    catch (const future_error &Error)
    {
        Threw = Error.code() == future_errc::future_already_retrieved && Error.code().category() == future_category();
    }
    RTCPP_CHECK(Threw);

    Threw = false;
    try
    {
        Promise.set_value(1);
    }
    catch (const future_error &Error)
    {
        Threw = Error.code() == future_errc::promise_already_satisfied;
    }
    RTCPP_CHECK(Threw);

    /* A dropped promise breaks its future */
    future<string> Orphan;
    {
        promise<string> Short;
        Orphan = Short.get_future();
    }
    Threw = false;
    try
    {
        (void)Orphan.get();
    }
    catch (const future_error &Error)
    {
        Threw = Error.code() == future_errc::broken_promise;
    }
    RTCPP_CHECK(Threw);

    /* Exceptions travel through the state */
    promise<void> Failing;
    future<void> FailingFuture = Failing.get_future();
    Failing.set_exception(make_exception_ptr(out_of_range("range")));
    Threw = false;
    try
    {
        FailingFuture.get();
    }
    catch (const out_of_range &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);

    /* References and move only values */
    int Target = 1;
    promise<int &> Reference;
    Reference.set_value(Target);
    int &Bound = Reference.get_future().get();
    RTCPP_CHECK(&Bound == &Target);

    promise<unique_ptr<int>> MoveOnly;
    MoveOnly.set_value(make_unique<int>(5));
    RTCPP_CHECK(*MoveOnly.get_future().get() == 5);

    /* The exact overloads take braced initializers and lvalues */
    promise<pair<int, string>> Braced;
    Braced.set_value({3, "three"});
    pair<int, string> Got = Braced.get_future().get();
    RTCPP_CHECK(Got.first == 3 && Got.second == "three");
    promise<string> FromLvalue;
    const string Source = "copied";
    FromLvalue.set_value(Source);
    RTCPP_CHECK(FromLvalue.get_future().get() == "copied" && Source == "copied");

    promise<int> Allocated(allocator_arg, allocator<int>());
    Allocated.set_value(2);
    RTCPP_CHECK(Allocated.get_future().get() == 2);

    future<int> Invalid;
    Threw = false;
    try
    {
        (void)Invalid.get();
    }
    catch (const future_error &Error)
    {
        Threw = Error.code() == future_errc::no_state;
    }
    RTCPP_CHECK(Threw && !Invalid.valid());

    error_code Code = make_error_code(future_errc::no_state);
    RTCPP_CHECK(Code.category() == future_category() && strcmp(future_category().name(), "future") == 0);
    RTCPP_CHECK(Code.message() == "no associated state");
}

RTCPP_TEST(future_across_threads)
{
    /* One producer, many shared consumers */
    promise<int> Promise;
    shared_future<int> Shared = Promise.get_future().share();
    atomic<int> Sum;
    thread Readers[6];

    for (thread &Reader : Readers)
        Reader = thread([Shared, &Sum] { Sum += Shared.get(); });
    this_thread::sleep_for(10ms);
    Promise.set_value(7);
    for (thread &Reader : Readers)
        Reader.join();
    RTCPP_CHECK(Sum == 42);
    RTCPP_CHECK(Shared.valid() && Shared.get() == 7);

    /* Results handed back from worker threads */
    for (int Round = 0; Round < 50; Round++)
    {
        promise<string> Text;
        future<string> Result = Text.get_future();
        thread Worker([&Text, Round] { Text.set_value(to_string(Round)); });
        RTCPP_CHECK(Result.get() == to_string(Round));
        Worker.join();
    }

    /* wait_for and wait_until time out, then succeed */
    promise<void> Late;
    future<void> LateFuture = Late.get_future();
    auto Start = chrono::steady_clock::now();
    RTCPP_CHECK(LateFuture.wait_for(30ms) == future_status::timeout);
    RTCPP_CHECK(chrono::steady_clock::now() - Start >= 25ms);
    RTCPP_CHECK(LateFuture.wait_until(chrono::system_clock::now() + 10ms) == future_status::timeout);
    thread Setter([&] {
        this_thread::sleep_for(10ms);
        Late.set_value();
    });
    RTCPP_CHECK(LateFuture.wait_for(10s) == future_status::ready);
    Setter.join();
}

RTCPP_TEST(future_at_thread_exit)
{
    promise<int> Promise;
    future<int> Future = Promise.get_future();
    atomic<int> Phase;

    thread Worker([&] {
        Promise.set_value_at_thread_exit(11);
        Phase = 1;
        this_thread::sleep_for(30ms);
        Phase = 2;
    });
    RTCPP_CHECK(Future.get() == 11);
    RTCPP_CHECK(Phase == 2);
    Worker.join();

    promise<void> Failing;
    future<void> FailingFuture = Failing.get_future();
    thread Thrower([&] { Failing.set_exception_at_thread_exit(make_exception_ptr(5)); });
    bool Threw = false;
    try
    {
        FailingFuture.get();
    }
    catch (int Value)
    {
        Threw = Value == 5;
    }
    RTCPP_CHECK(Threw);
    Thrower.join();

    packaged_task<int(int)> Task(RtcppSquare);
    future<int> TaskFuture = Task.get_future();
    thread Runner([&] { Task.make_ready_at_thread_exit(6); });
    RTCPP_CHECK(TaskFuture.get() == 36);
    Runner.join();
}

RTCPP_TEST(future_packaged_task)
{
    packaged_task<int(int)> Task(RtcppSquare);
    RTCPP_CHECK(Task.valid());
    future<int> Result = Task.get_future();
    Task(4);
    RTCPP_CHECK(Result.get() == 16);

    bool Threw = false;
    try
    {
        Task(5);
    }
    catch (const future_error &Error)
    {
        Threw = Error.code() == future_errc::promise_already_satisfied;
    }
    RTCPP_CHECK(Threw);

    Task.reset();
    Result = Task.get_future();
    Task(3);
    RTCPP_CHECK(Result.get() == 9);

    /* Exceptions from the task land in the future */
    packaged_task<void()> Failing([] { throw invalid_argument("bad"); });
    future<void> FailingResult = Failing.get_future();
    Failing();
    Threw = false;
    try
    {
        FailingResult.get();
    }
    catch (const invalid_argument &)
    {
        Threw = true;
    }
    RTCPP_CHECK(Threw);

    /* Deduction guides and running on another thread */
    packaged_task Deduced([](int A, int B) { return A + B; });
    future<int> Sum = Deduced.get_future();
    thread Worker(std::move(Deduced), 2, 3);
    RTCPP_CHECK(Sum.get() == 5);
    Worker.join();

    packaged_task FromPointer(&RtcppSquare);
    future<int> Squared = FromPointer.get_future();
    FromPointer(7);
    RTCPP_CHECK(Squared.get() == 49);

    future<int> Abandoned;
    {
        packaged_task<int()> Dropped([] { return 1; });
        Abandoned = Dropped.get_future();
    }
    Threw = false;
    try
    {
        (void)Abandoned.get();
    }
    catch (const future_error &Error)
    {
        Threw = Error.code() == future_errc::broken_promise;
    }
    RTCPP_CHECK(Threw);

    packaged_task<int()> Empty;
    RTCPP_CHECK(!Empty.valid());
}

RTCPP_TEST(future_async)
{
    /* launch::async runs elsewhere */
    future<thread::id> Elsewhere = async(launch::async, [] { return this_thread::get_id(); });
    RTCPP_CHECK(Elsewhere.get() != this_thread::get_id());

    /* launch::deferred runs lazily in the waiting thread */
    atomic<int> Runs;
    future<thread::id> Lazy = async(launch::deferred, [&Runs] {
        Runs++;
        return this_thread::get_id();
    });
    this_thread::sleep_for(5ms);
    RTCPP_CHECK(Runs == 0 && Lazy.wait_for(1s) == future_status::deferred);
    RTCPP_CHECK(Lazy.get() == this_thread::get_id() && Runs == 1);

    /* Exceptions and arguments */
    future<int> Failing = async(launch::async, [](int Value) -> int { throw Value; }, 13);
    bool Threw = false;
    try
    {
        (void)Failing.get();
    }
    catch (int Value)
    {
        Threw = Value == 13;
    }
    RTCPP_CHECK(Threw);

    future<int> Default = async(RtcppSquare, 12);
    RTCPP_CHECK(Default.get() == 144);

    /* The last future of an async state waits for the task */
    atomic<int> Finished;
    {
        auto Slow = async(launch::async, [&Finished] {
            this_thread::sleep_for(30ms);
            Finished = 1;
        });
    }
    RTCPP_CHECK(Finished == 1);

    /* Many tasks at once */
    future<long> Parts[16];
    for (int Index = 0; Index < 16; Index++)
    {
        Parts[Index] = async(launch::async, [](int Base) {
            long Total = 0;
            for (int Step = 0; Step < 1000; Step++)
                Total += Base;
            return Total;
        }, Index);
    }
    long Total = 0;
    for (future<long> &Part : Parts)
        Total += Part.get();
    RTCPP_CHECK(Total == 120000);

    shared_future<void> Shared = async([] {});
    Shared.get();
    Shared.wait();
    RTCPP_CHECK(Shared.valid());
}
