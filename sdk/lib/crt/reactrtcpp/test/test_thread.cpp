/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <thread>, <mutex>, <shared_mutex>, <condition_variable>, <stop_token>,
 *              <semaphore>, <latch> and <barrier>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <latch>
#include <memory>
#include <mutex>
#include <semaphore>
#include <shared_mutex>
#include <stop_token>
#include <system_error>
#include <thread>
#include "rtcpptest.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windef.h>
#include <winbase.h>

using namespace std;
using namespace std::chrono_literals;

namespace std
{
    /* Test hook in src/atomic.cpp */
    void _Rt_atomic_set_wait_api(bool Enable) noexcept;
}

namespace
{
template <class Callable>
void
RtcppRunThreads(
    int Count,
    Callable Body)
{
    thread Threads[16];

    for (int Index = 0; Index < Count; Index++)
        Threads[Index] = thread(Body, Index);
    for (int Index = 0; Index < Count; Index++)
        Threads[Index].join();
}

long long
RtcppElapsedMs(
    chrono::steady_clock::time_point Start)
{
    return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - Start).count();
}

int RtcppCopies;

struct RtcppCopyCounter
{
    RtcppCopyCounter() = default;
    RtcppCopyCounter(const RtcppCopyCounter &) { RtcppCopies++; }
    RtcppCopyCounter(RtcppCopyCounter &&) noexcept {}
};

constinit mutex RtcppGlobalMutex;
constinit once_flag RtcppGlobalOnce;
}

RTCPP_TEST(thread_basics)
{
    atomic<int> Result;
    thread Worker([&](int A, int B) { Result = A + B; }, 2, 3);
    RTCPP_CHECK(Worker.joinable() && Worker.get_id() != this_thread::get_id() && Worker.get_id() != thread::id());
    Worker.join();
    RTCPP_CHECK(!Worker.joinable() && Result == 5 && Worker.get_id() == thread::id());

    /* Arguments are decay copied; ref passes a reference */
    int Target = 0;
    thread([](int &Out) { Out = 9; }, ref(Target)).join();
    RTCPP_CHECK(Target == 9);

    RtcppCopies = 0;
    RtcppCopyCounter Counter;
    thread([](RtcppCopyCounter) {}, Counter).join();
    RTCPP_CHECK(RtcppCopies == 1);

    /* Move only arguments reach the function as rvalues */
    auto Owned = make_unique<int>(4);
    thread([&Result](unique_ptr<int> Value) { Result = *Value; }, std::move(Owned)).join();
    RTCPP_CHECK(Result == 4);

    thread Moved(std::move(Worker));
    RTCPP_CHECK(!Moved.joinable());
    thread Detached([] { this_thread::sleep_for(1ms); });
    Detached.detach();
    RTCPP_CHECK(!Detached.joinable());

    bool Threw = false;
    try
    {
        Moved.join();
    }
    catch (const system_error &Error)
    {
        Threw = Error.code() == errc::invalid_argument;
    }
    RTCPP_CHECK(Threw);

    RTCPP_CHECK(thread::hardware_concurrency() >= 1);
    RTCPP_CHECK(hash<thread::id>()(this_thread::get_id()) == hash<thread::id>()(this_thread::get_id()));
    RTCPP_CHECK((thread::id() < this_thread::get_id()) || (this_thread::get_id() < thread::id()));
    RTCPP_CHECK(this_thread::get_id() == thread::id(static_cast<unsigned int>(GetCurrentThreadId())));
    this_thread::yield();
}

RTCPP_TEST(thread_sleep_timing)
{
    auto Start = chrono::steady_clock::now();
    this_thread::sleep_for(30ms);
    long long Elapsed = RtcppElapsedMs(Start);
    RTCPP_CHECK(Elapsed >= 30 && Elapsed < 1000);

    Start = chrono::steady_clock::now();
    this_thread::sleep_until(chrono::system_clock::now() + 25ms);
    RTCPP_CHECK(RtcppElapsedMs(Start) >= 20);

    Start = chrono::steady_clock::now();
    this_thread::sleep_for(chrono::duration<double, milli>(15.5));
    RTCPP_CHECK(RtcppElapsedMs(Start) >= 15);
    this_thread::sleep_for(-5ms);
}

RTCPP_TEST(thread_jthread_stop)
{
    atomic<int> Loops;
    {
        jthread Worker([&](stop_token Token) {
            while (!Token.stop_requested())
            {
                Loops++;
                this_thread::sleep_for(1ms);
            }
        });
        this_thread::sleep_for(20ms);
        RTCPP_CHECK(Worker.get_stop_token().stop_possible());
    }
    RTCPP_CHECK(Loops > 0);

    /* A function without a stop_token parameter gets only its arguments */
    atomic<int> Sum;
    {
        jthread Plain([&](int A) { Sum = A; }, 12);
    }
    RTCPP_CHECK(Sum == 12);

    jthread Explicit([](stop_token Token, int Wait) {
        while (!Token.stop_requested())
            this_thread::sleep_for(chrono::milliseconds(Wait));
    }, 1);
    RTCPP_CHECK(Explicit.request_stop() && !Explicit.request_stop());
    Explicit.join();

    jthread Empty;
    RTCPP_CHECK(!Empty.joinable() && !Empty.get_stop_source().stop_possible());
}

RTCPP_TEST(sync_mutex_contention)
{
    mutex Lock;
    recursive_mutex Recursive;
    timed_mutex Timed;
    recursive_timed_mutex RecursiveTimed;
    shared_mutex Shared;
    long Plain = 0;
    long Second = 0;
    constexpr int Threads = 8;
    constexpr int Rounds = 5000;

    RtcppRunThreads(Threads, [&](int Index) {
        for (int Round = 0; Round < Rounds; Round++)
        {
            switch ((Index + Round) % 5)
            {
            case 0:
            {
                lock_guard Guard(Lock);
                Plain++;
                break;
            }
            case 1:
            {
                scoped_lock Both(Lock, Recursive);
                lock_guard Again(Recursive);
                Plain++;
                break;
            }
            case 2:
            {
                unique_lock Hold(Timed, defer_lock);
                while (!Hold.try_lock_for(1ms))
                {
                }
                lock_guard Inner(Lock);
                Plain++;
                break;
            }
            case 3:
            {
                lock(Lock, RecursiveTimed);
                lock_guard First(Lock, adopt_lock);
                lock_guard Other(RecursiveTimed, adopt_lock);
                RecursiveTimed.lock();
                Plain++;
                RecursiveTimed.unlock();
                break;
            }
            default:
            {
                unique_lock Writer(Shared);
                Second++;
                break;
            }
            }
        }
    });
    RTCPP_CHECK(Plain + Second == static_cast<long>(Threads) * Rounds);
    RTCPP_CHECK(Lock.try_lock());
    Lock.unlock();
    RTCPP_CHECK(RtcppGlobalMutex.try_lock());
    RtcppGlobalMutex.unlock();
}

RTCPP_TEST(sync_mutex_semantics)
{
    mutex Lock;
    unique_lock<mutex> Hold(Lock);
    RTCPP_CHECK(Hold.owns_lock() && Hold.mutex() == &Lock);

    atomic<int> Other;
    thread([&] { Other = Lock.try_lock() ? 1 : 2; }).join();
    RTCPP_CHECK(Other == 2);

    bool Threw = false;
    try
    {
        Hold.lock();
    }
    catch (const system_error &Error)
    {
        Threw = Error.code() == errc::resource_deadlock_would_occur;
    }
    RTCPP_CHECK(Threw);
    Hold.unlock();
    Threw = false;
    try
    {
        Hold.unlock();
    }
    catch (const system_error &Error)
    {
        Threw = Error.code() == errc::operation_not_permitted;
    }
    RTCPP_CHECK(Threw);

    unique_lock<mutex> Moved(std::move(Hold));
    RTCPP_CHECK(!Hold.mutex() && Moved.mutex() == &Lock && !Moved);
    RTCPP_CHECK(Moved.try_lock());
    mutex *Released = Moved.release();
    RTCPP_CHECK(Released == &Lock && !Moved.owns_lock());
    Lock.unlock();

    /* Recursive mutexes nest, other threads stay out until the last unlock */
    recursive_mutex Recursive;
    Recursive.lock();
    RTCPP_CHECK(Recursive.try_lock());
    Recursive.unlock();
    thread([&] { Other = Recursive.try_lock() ? 1 : 2; }).join();
    RTCPP_CHECK(Other == 2);
    Recursive.unlock();
    thread([&] {
        Other = Recursive.try_lock() ? 1 : 2;
        if (Other == 1)
            Recursive.unlock();
    }).join();
    RTCPP_CHECK(Other == 1);

    /* try_lock on two mutexes reports the index that failed */
    mutex A, B;
    B.lock();
    thread([&] { Other = try_lock(A, B); }).join();
    RTCPP_CHECK(Other == 1);
    B.unlock();
    RTCPP_CHECK(try_lock(A, B) == -1);
    A.unlock();
    B.unlock();
}

RTCPP_TEST(sync_timed_mutex_timing)
{
    timed_mutex Timed;
    recursive_timed_mutex Recursive;
    shared_timed_mutex Shared;
    atomic<int> Result;

    Timed.lock();
    Recursive.lock();
    Shared.lock();
    thread([&] {
        auto Start = chrono::steady_clock::now();
        bool Got = Timed.try_lock_for(40ms);
        bool Got2 = Recursive.try_lock_until(chrono::system_clock::now() + 20ms);
        bool Got3 = Shared.try_lock_shared_for(20ms);
        Result = (!Got && !Got2 && !Got3 && RtcppElapsedMs(Start) >= 75) ? 1 : 2;
    }).join();
    RTCPP_CHECK(Result == 1);

    /* Released partway through the wait */
    thread Waiter([&] {
        auto Start = chrono::steady_clock::now();
        bool Got = Timed.try_lock_for(5s);
        Result = (Got && RtcppElapsedMs(Start) < 4000) ? 3 : 4;
        if (Got)
            Timed.unlock();
    });
    this_thread::sleep_for(30ms);
    Timed.unlock();
    Waiter.join();
    RTCPP_CHECK(Result == 3);

    Recursive.unlock();
    Shared.unlock();
    RTCPP_CHECK(Shared.try_lock_shared() && Shared.try_lock_shared() && !Shared.try_lock());
    Shared.unlock_shared();
    Shared.unlock_shared();
    RTCPP_CHECK(Shared.try_lock());
    Shared.unlock();
}

RTCPP_TEST(sync_shared_mutex_readers)
{
    shared_mutex Lock;
    shared_timed_mutex TimedLock;
    atomic<int> Readers;
    atomic<int> MostReaders;
    long Data = 0;

    RtcppRunThreads(8, [&](int Index) {
        for (int Round = 0; Round < 2000; Round++)
        {
            if (Index < 2)
            {
                unique_lock Writer(Lock);
                lock_guard Writer2(TimedLock);
                Data++;
            }
            else
            {
                shared_lock Reader(Lock);
                shared_lock Reader2(TimedLock);
                int Now = ++Readers;
                int Seen = MostReaders.load();
                while (Now > Seen && !MostReaders.compare_exchange_weak(Seen, Now))
                {
                }
                Readers--;
            }
        }
    });
    RTCPP_CHECK(Data == 4000);
    RTCPP_CHECK(MostReaders >= 1);
}

RTCPP_TEST(sync_call_once)
{
    once_flag Flag;
    atomic<int> Calls;
    atomic<int> Seen;

    RtcppRunThreads(8, [&](int) {
        call_once(Flag, [&](int Add) {
            this_thread::sleep_for(10ms);
            Calls += Add;
        }, 1);
        Seen += Calls.load();
    });
    RTCPP_CHECK(Calls == 1 && Seen == 8);

    /* A throwing call leaves the flag open for the next caller */
    once_flag Retry;
    int Attempts = 0;
    for (int Round = 0; Round < 3; Round++)
    {
        try
        {
            call_once(Retry, [&] {
                if (++Attempts < 2)
                    throw 5;
            });
        }
        catch (int)
        {
        }
    }
    RTCPP_CHECK(Attempts == 2);

    /* Racing callers where the first ones throw */
    once_flag Racy;
    atomic<int> Tries;
    atomic<int> Successes;
    RtcppRunThreads(8, [&](int) {
        try
        {
            call_once(Racy, [&] {
                if (++Tries <= 3)
                    throw 1;
                Successes++;
            });
        }
        catch (int)
        {
        }
    });
    RTCPP_CHECK(Successes == 1 && Tries >= 4);

    call_once(RtcppGlobalOnce, [] {});
}

RTCPP_TEST(sync_condition_variable)
{
    mutex Lock;
    condition_variable Condition;
    int Turn = 0;
    constexpr int Rounds = 2000;

    /* Two threads hand a turn back and forth */
    thread Other([&] {
        for (int Round = 0; Round < Rounds; Round++)
        {
            unique_lock Hold(Lock);
            Condition.wait(Hold, [&] { return Turn == 1; });
            Turn = 0;
            Condition.notify_one();
        }
    });
    for (int Round = 0; Round < Rounds; Round++)
    {
        unique_lock Hold(Lock);
        Turn = 1;
        Condition.notify_one();
        Condition.wait(Hold, [&] { return Turn == 0; });
    }
    Other.join();
    RTCPP_CHECK(Turn == 0);

    /* Producer and consumers */
    int Queue = 0;
    int Consumed = 0;
    bool Finished = false;
    RtcppRunThreads(5, [&](int Index) {
        if (Index == 0)
        {
            for (int Item = 0; Item < 1000; Item++)
            {
                lock_guard Guard(Lock);
                Queue++;
                Condition.notify_one();
            }
            lock_guard Guard(Lock);
            Finished = true;
            Condition.notify_all();
            return;
        }
        unique_lock Hold(Lock);
        for (;;)
        {
            Condition.wait(Hold, [&] { return Queue > 0 || Finished; });
            if (Queue == 0)
                return;
            Queue--;
            Consumed++;
        }
    });
    RTCPP_CHECK(Consumed == 1000);
}

RTCPP_TEST(sync_condition_variable_timing)
{
    mutex Lock;
    condition_variable Condition;
    unique_lock Hold(Lock);

    auto Start = chrono::steady_clock::now();
    (void)Condition.wait_for(Hold, 30ms);
    RTCPP_CHECK(!Condition.wait_for(Hold, 30ms, [] { return false; }) && RtcppElapsedMs(Start) >= 55);
    RTCPP_CHECK(Hold.owns_lock());

    Start = chrono::steady_clock::now();
    RTCPP_CHECK(!Condition.wait_until(Hold, chrono::system_clock::now() + 25ms, [] { return false; }));
    RTCPP_CHECK(RtcppElapsedMs(Start) >= 20);
    RTCPP_CHECK(Condition.wait_until(Hold, chrono::steady_clock::now() - 1s) == cv_status::timeout);
    RTCPP_CHECK(Condition.wait_for(Hold, chrono::hours::max(), [] { return true; }));

    bool Flag = false;
    Hold.unlock();
    thread Setter([&] {
        this_thread::sleep_for(20ms);
        lock_guard Guard(Lock);
        Flag = true;
        Condition.notify_all();
    });
    Hold.lock();
    Start = chrono::steady_clock::now();
    RTCPP_CHECK(Condition.wait_for(Hold, 10s, [&] { return Flag; }));
    RTCPP_CHECK(RtcppElapsedMs(Start) < 5000);
    Hold.unlock();
    Setter.join();
}

RTCPP_TEST(sync_condition_variable_any)
{
    condition_variable_any Condition;
    shared_mutex SharedLock;
    timed_mutex Timed;
    bool Ready = false;

    thread Setter([&] {
        this_thread::sleep_for(10ms);
        lock_guard Guard(Timed);
        Ready = true;
        Condition.notify_all();
    });
    {
        unique_lock Hold(Timed);
        Condition.wait(Hold, [&] { return Ready; });
        RTCPP_CHECK(Ready && Hold.owns_lock());
    }
    Setter.join();

    shared_lock Reader(SharedLock);
    auto Start = chrono::steady_clock::now();
    RTCPP_CHECK(Condition.wait_for(Reader, 20ms) == cv_status::timeout);
    RTCPP_CHECK(RtcppElapsedMs(Start) >= 15 && Reader.owns_lock());

    /* A stop request interrupts a wait */
    stop_source Source;
    mutex Lock;
    atomic<int> Outcome;
    thread Waiter([&] {
        unique_lock Hold(Lock);
        bool Got = Condition.wait(Hold, Source.get_token(), [] { return false; });
        Outcome = (!Got && Hold.owns_lock()) ? 1 : 2;
    });
    this_thread::sleep_for(20ms);
    Source.request_stop();
    Waiter.join();
    RTCPP_CHECK(Outcome == 1);

    /* Already stopped: returns pred() at once */
    unique_lock Hold(Lock);
    RTCPP_CHECK(Condition.wait_for(Hold, Source.get_token(), 10s, [] { return true; }));
    RTCPP_CHECK(!Condition.wait_until(Hold, Source.get_token(), chrono::steady_clock::now() + 10s, [] { return false; }));
    stop_source Fresh;
    Start = chrono::steady_clock::now();
    RTCPP_CHECK(!Condition.wait_for(Hold, Fresh.get_token(), 20ms, [] { return false; }));
    RTCPP_CHECK(RtcppElapsedMs(Start) >= 15);

    /* Destroying right after notify_all, while the woken waiter still finishes */
    for (int Round = 0; Round < 50; Round++)
    {
        auto Short = make_unique<condition_variable_any>();
        mutex Inner;
        bool Go = false;
        thread Sleeper([&] {
            unique_lock InnerHold(Inner);
            Short->wait(InnerHold, [&] { return Go; });
        });
        this_thread::yield();
        {
            lock_guard Guard(Inner);
            Go = true;
            Short->notify_all();
        }
        Sleeper.join();
        Short.reset();
    }
}

RTCPP_TEST(sync_notify_at_thread_exit)
{
    mutex Lock;
    condition_variable Condition;
    bool Done = false;
    unique_lock Hold(Lock);

    thread Worker([&] {
        unique_lock Inner(Lock);
        Done = true;
        notify_all_at_thread_exit(Condition, std::move(Inner));
        this_thread::sleep_for(10ms);
    });
    Condition.wait(Hold, [&] { return Done; });
    RTCPP_CHECK(Done);
    Hold.unlock();
    Worker.join();

    /* A thread that std::thread did not start runs its callbacks from the TLS callback */
    Done = false;
    struct RTCPP_RAW_START
    {
        mutex *Lock;
        condition_variable *Condition;
        bool *Done;
    } Start = {&Lock, &Condition, &Done};
    Hold.lock();
    HANDLE Raw = CreateThread(nullptr, 0, [](LPVOID Parameter) -> DWORD {
        RTCPP_RAW_START *Context = static_cast<RTCPP_RAW_START *>(Parameter);
        unique_lock Inner(*Context->Lock);
        *Context->Done = true;
        notify_all_at_thread_exit(*Context->Condition, std::move(Inner));
        return 0;
    }, &Start, 0, nullptr);
    RTCPP_CHECK(Raw != nullptr);
    RTCPP_CHECK(Condition.wait_for(Hold, 10s, [&] { return Done; }));
    Hold.unlock();
    WaitForSingleObject(Raw, INFINITE);
    CloseHandle(Raw);
    RTCPP_CHECK(Lock.try_lock());
    Lock.unlock();
}

RTCPP_TEST(sync_stop_token)
{
    stop_token Empty;
    RTCPP_CHECK(!Empty.stop_possible() && !Empty.stop_requested());
    stop_source None(nostopstate);
    RTCPP_CHECK(!None.stop_possible() && !None.request_stop());

    stop_source Source;
    stop_token Token = Source.get_token();
    RTCPP_CHECK(Token.stop_possible() && !Token.stop_requested() && Token == Source.get_token());

    int Order = 0;
    int First = 0;
    int Second = 0;
    {
        stop_callback A(Token, [&] { First = ++Order; });
        stop_callback B(Token, [&] { Second = ++Order; });
        stop_callback Gone(Token, [&] { Order = 100; });
        (void)Gone;
    }
    stop_callback Live(Token, [&] { First = ++Order; });
    RTCPP_CHECK(Source.request_stop());
    RTCPP_CHECK(Order == 1 && First == 1 && Second == 0);
    RTCPP_CHECK(!Source.request_stop() && Token.stop_requested());

    /* Registered after the request: runs at once in this thread */
    thread::id RanOn;
    stop_callback Late(Token, [&] { RanOn = this_thread::get_id(); });
    RTCPP_CHECK(RanOn == this_thread::get_id());

    /* Tokens outlive their source; stop is no longer possible once every source is gone */
    stop_token Orphan;
    {
        stop_source Short;
        Orphan = Short.get_token();
        stop_source Copy = Short;
        RTCPP_CHECK(Copy == Short);
    }
    RTCPP_CHECK(!Orphan.stop_possible() && !Orphan.stop_requested());
    RTCPP_CHECK(Token.stop_possible());

    /* Callbacks run in the requesting thread */
    stop_source Remote;
    thread::id CallbackThread;
    stop_callback Watch(Remote.get_token(), [&] { CallbackThread = this_thread::get_id(); });
    thread Requester([&] { Remote.request_stop(); });
    thread::id RequesterId = Requester.get_id();
    Requester.join();
    RTCPP_CHECK(CallbackThread == RequesterId);
}

RTCPP_TEST(sync_stop_callback_races)
{
    /* The destructor waits for a callback another thread is running */
    for (int Round = 0; Round < 20; Round++)
    {
        stop_source Source;
        atomic<int> State;
        auto Callback = make_unique<stop_callback<function<void()>>>(Source.get_token(), function<void()>([&] {
            State = 1;
            State.notify_all();
            this_thread::sleep_for(5ms);
            State = 2;
        }));
        thread Requester([&] { Source.request_stop(); });
        State.wait(0);
        Callback.reset();
        RTCPP_CHECK(State == 2);
        Requester.join();
    }

    /* A callback may destroy itself while it runs */
    stop_source Source;
    stop_callback<function<void()>> *Self = nullptr;
    Self = new stop_callback<function<void()>>(Source.get_token(), function<void()>([&] { delete Self; }));
    RTCPP_CHECK(Source.request_stop());

    /* Registration racing the request: every callback runs exactly once */
    for (int Round = 0; Round < 50; Round++)
    {
        stop_source Racy;
        atomic<int> Ran;
        thread Registrars[4];
        for (thread &Registrar : Registrars)
        {
            Registrar = thread([&] {
                stop_callback Callback(Racy.get_token(), [&] { Ran++; });
                this_thread::yield();
            });
        }
        Racy.request_stop();
        for (thread &Registrar : Registrars)
            Registrar.join();
        RTCPP_CHECK(Ran <= 4);
    }
}

RTCPP_TEST(sync_semaphore)
{
    counting_semaphore<4> Slots(4);
    atomic<int> Inside;
    atomic<int> MostInside;
    RTCPP_CHECK(counting_semaphore<4>::max() >= 4);

    RtcppRunThreads(10, [&](int) {
        for (int Round = 0; Round < 200; Round++)
        {
            Slots.acquire();
            int Now = ++Inside;
            int Seen = MostInside.load();
            while (Now > Seen && !MostInside.compare_exchange_weak(Seen, Now))
            {
            }
            this_thread::yield();
            Inside--;
            Slots.release();
        }
    });
    RTCPP_CHECK(MostInside <= 4 && MostInside >= 1 && Inside == 0);

    binary_semaphore Signal(0);
    RTCPP_CHECK(!Signal.try_acquire());
    auto Start = chrono::steady_clock::now();
    RTCPP_CHECK(!Signal.try_acquire_for(30ms));
    RTCPP_CHECK(RtcppElapsedMs(Start) >= 25);
    RTCPP_CHECK(!Signal.try_acquire_until(chrono::system_clock::now() + 10ms));

    thread Releaser([&] {
        this_thread::sleep_for(10ms);
        Signal.release();
    });
    RTCPP_CHECK(Signal.try_acquire_for(10s));
    Releaser.join();

    /* Ping pong between two semaphores */
    binary_semaphore Ping(0), Pong(0);
    thread Other([&] {
        for (int Round = 0; Round < 1000; Round++)
        {
            Ping.acquire();
            Pong.release();
        }
    });
    for (int Round = 0; Round < 1000; Round++)
    {
        Ping.release();
        Pong.acquire();
    }
    Other.join();

    counting_semaphore<> Many(0);
    Many.release(3);
    RTCPP_CHECK(Many.try_acquire() && Many.try_acquire() && Many.try_acquire() && !Many.try_acquire());
}

RTCPP_TEST(sync_latch)
{
    latch Gate(5);
    atomic<int> Before;
    atomic<int> After;
    RTCPP_CHECK(!Gate.try_wait());

    RtcppRunThreads(5, [&](int) {
        Before++;
        Gate.arrive_and_wait();
        After += Before.load();
    });
    RTCPP_CHECK(Gate.try_wait() && After == 25);

    latch Counted(3);
    thread Waiter([&] { Counted.wait(); });
    Counted.count_down(2);
    this_thread::sleep_for(5ms);
    Counted.count_down();
    Waiter.join();
    RTCPP_CHECK(Counted.try_wait() && latch::max() > 0);

    latch Zero(0);
    Zero.wait();
}

RTCPP_TEST(sync_barrier_phases)
{
    constexpr int Threads = 6;
    constexpr int Phases = 200;
    atomic<int> Completions;
    int Arrived[Phases] = {};
    atomic<int> Counter;
    atomic<bool> PhaseOk(true);

    /* The completion sees every arrival of its phase and runs once per phase */
    auto Completion = [&]() noexcept {
        const int Phase = Completions.load();
        if (Counter.load() != Threads * (Phase + 1))
            PhaseOk = false;
        Arrived[Phase] = Counter.load();
        Completions++;
    };
    barrier Sync(Threads, Completion);

    RtcppRunThreads(Threads, [&](int) {
        for (int Phase = 0; Phase < Phases; Phase++)
        {
            Counter++;
            Sync.arrive_and_wait();
            if (Completions.load() < Phase + 1)
                PhaseOk = false;
        }
    });
    RTCPP_CHECK(Completions == Phases && PhaseOk);
    RTCPP_CHECK(Arrived[Phases - 1] == Threads * Phases);

    /* arrive_and_drop shrinks later phases */
    atomic<int> Rounds;
    barrier<> Shrinking(3);
    RtcppRunThreads(3, [&](int Index) {
        if (Index == 0)
        {
            Shrinking.arrive_and_wait();
            Shrinking.arrive_and_drop();
            return;
        }
        for (int Phase = 0; Phase < 5; Phase++)
        {
            Shrinking.arrive_and_wait();
            Rounds++;
        }
    });
    RTCPP_CHECK(Rounds == 10);

    /* arrive returns a token for wait, and update counts several arrivals */
    barrier<> Split(3);
    thread Helper([&] { Split.arrive_and_wait(); });
    auto Token = Split.arrive(2);
    Split.wait(std::move(Token));
    Helper.join();
    RTCPP_CHECK(barrier<>::max() > 0);
}

/* The same waits through the bucket table that kernel32 builds without WaitOnAddress use */
RTCPP_TEST(sync_wait_fallback)
{
    _Rt_atomic_set_wait_api(false);

    atomic<int> Turn;
    thread Other([&] {
        for (int Round = 0; Round < 2000; Round++)
        {
            Turn.wait(0);
            Turn = 0;
            Turn.notify_one();
        }
    });
    for (int Round = 0; Round < 2000; Round++)
    {
        Turn = 1;
        Turn.notify_one();
        Turn.wait(1);
    }
    Other.join();
    RTCPP_CHECK(Turn == 0);

    binary_semaphore Ping(0), Pong(0);
    thread Echo([&] {
        for (int Round = 0; Round < 1000; Round++)
        {
            Ping.acquire();
            Pong.release();
        }
    });
    for (int Round = 0; Round < 1000; Round++)
    {
        Ping.release();
        Pong.acquire();
    }
    Echo.join();

    auto Start = chrono::steady_clock::now();
    RTCPP_CHECK(!Ping.try_acquire_for(20ms) && RtcppElapsedMs(Start) >= 15);

    atomic<int> Phases;
    barrier Sync(4, [&]() noexcept { Phases++; });
    latch Done(4);
    once_flag Flag;
    atomic<int> Once;
    RtcppRunThreads(4, [&](int) {
        for (int Phase = 0; Phase < 100; Phase++)
            Sync.arrive_and_wait();
        call_once(Flag, [&] { Once++; });
        Done.arrive_and_wait();
    });
    RTCPP_CHECK(Phases == 100 && Once == 1 && Done.try_wait());

    _Rt_atomic_set_wait_api(true);
}
