/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <atomic>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <atomic>
#include <memory>
#include <thread>
#include <cstring>
#include "rtcpptest.h"

using namespace std;

namespace
{
struct RtcppPadded
{
    char Tag;
    int Value;
};

struct RtcppThree
{
    char Bytes[3];
};

struct RtcppBig
{
    int Values[5];
};

struct alignas(16) RtcppPair
{
    long long First;
    long long Second;
};

static_assert(sizeof(atomic<int>) == sizeof(int));
static_assert(sizeof(atomic<char>) == 1);
static_assert(sizeof(atomic<long long>) == 8 && alignof(atomic<long long>) == 8);
static_assert(atomic<int>::is_always_lock_free && atomic<void *>::is_always_lock_free && atomic<bool>::is_always_lock_free);
static_assert(!atomic<RtcppBig>::is_always_lock_free && !atomic<RtcppThree>::is_always_lock_free);
static_assert(alignof(atomic<RtcppPair>) == 16);
static_assert(atomic_ref<int>::required_alignment == 4);
static_assert(is_same_v<atomic<int>::difference_type, int> && is_same_v<atomic<int *>::difference_type, ptrdiff_t>);
static_assert(is_same_v<atomic<double>::difference_type, double>);
static_assert(!is_copy_constructible_v<atomic<int>> && !is_copy_assignable_v<atomic<int>>);
static_assert(is_copy_constructible_v<atomic_ref<int>> && !is_copy_assignable_v<atomic_ref<int>>);
static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_POINTER_LOCK_FREE == 2);
static_assert(is_same_v<atomic_signed_lock_free::value_type, long>);
static_assert(static_cast<int>(memory_order_seq_cst) == static_cast<int>(memory_order::seq_cst));

constinit atomic<int> RtcppConstantAtomic{17};
constinit atomic_flag RtcppConstantFlag;

/* Runs Body(Index) on Count threads and joins them */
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
}

RTCPP_TEST(atomic_integral_ops)
{
    atomic<int> Value;
    RTCPP_CHECK(Value.load() == 0);
    Value = 5;
    RTCPP_CHECK(Value.fetch_add(3) == 5 && Value.load() == 8);
    RTCPP_CHECK(Value.fetch_sub(2) == 8 && Value == 6);
    RTCPP_CHECK(++Value == 7 && Value++ == 7 && Value == 8);
    RTCPP_CHECK(--Value == 7 && Value-- == 7 && Value == 6);
    RTCPP_CHECK((Value += 10) == 16 && (Value -= 6) == 10);
    RTCPP_CHECK((Value &= 6) == 2 && (Value |= 5) == 7 && (Value ^= 3) == 4);
    RTCPP_CHECK(Value.fetch_and(0) == 4 && Value.fetch_or(9) == 0 && Value.fetch_xor(1) == 9 && Value == 8);
    RTCPP_CHECK(Value.exchange(42) == 8 && Value == 42);

    int Expected = 1;
    RTCPP_CHECK(!Value.compare_exchange_strong(Expected, 2) && Expected == 42);
    RTCPP_CHECK(Value.compare_exchange_strong(Expected, 2) && Value == 2);
    Expected = 2;
    RTCPP_CHECK(Value.compare_exchange_weak(Expected, 3, memory_order_acq_rel, memory_order_acquire) && Value == 3);

    atomic<unsigned char> Small(250);
    RTCPP_CHECK(Small.fetch_add(10) == 250 && Small == 4);
    atomic<short> Mid(-5);
    RTCPP_CHECK(Mid.fetch_sub(5) == -5 && Mid == -10);
    atomic<long long> Wide(0x100000000LL);
    RTCPP_CHECK(Wide.fetch_add(0x100000000LL) == 0x100000000LL && Wide == 0x200000000LL);
    RTCPP_CHECK(Wide.fetch_xor(-1) == 0x200000000LL && Wide == ~0x200000000LL);
    atomic<unsigned long long> Unsigned(0);
    RTCPP_CHECK(Unsigned.fetch_sub(1) == 0 && Unsigned == ~0ULL);

    volatile atomic<int> Volatile(1);
    Volatile.store(2);
    RTCPP_CHECK(Volatile.load() == 2 && Volatile.fetch_add(1) == 2 && ++Volatile == 4);
    RTCPP_CHECK(RtcppConstantAtomic.load() == 17);
    RTCPP_CHECK(Value.is_lock_free() && atomic_is_lock_free(&Value));
}

RTCPP_TEST(atomic_bool_pointer_float)
{
    atomic<bool> Flag;
    RTCPP_CHECK(!Flag.load());
    Flag = true;
    bool Expected = false;
    RTCPP_CHECK(!Flag.compare_exchange_strong(Expected, false) && Expected);
    RTCPP_CHECK(Flag.exchange(false) && !Flag);

    int Array[8] = {};
    atomic<int *> Pointer(Array);
    RTCPP_CHECK(Pointer.fetch_add(2) == Array && Pointer == Array + 2);
    RTCPP_CHECK(++Pointer == Array + 3 && Pointer-- == Array + 3 && (Pointer += 4) == Array + 6 && (Pointer -= 6) == Array);

    atomic<double> Real(1.5);
    RTCPP_CHECK(Real.fetch_add(2.0) == 1.5 && Real == 3.5);
    RTCPP_CHECK((Real -= 0.5) == 3.0);
    atomic<float> Single;
    RTCPP_CHECK(Single.load() == 0.0f && (Single += 1.25f) == 1.25f);

    atomic<void (*)()> Function(nullptr);
    RTCPP_CHECK(Function.load() == nullptr);
}

RTCPP_TEST(atomic_struct_kinds)
{
    /* Padding never takes part in the compare */
    atomic<RtcppPadded> Padded(RtcppPadded{1, 2});
    RtcppPadded Want;
    memset(&Want, 0xCC, sizeof(Want));
    Want.Tag = 1;
    Want.Value = 2;
    RTCPP_CHECK(Padded.compare_exchange_strong(Want, RtcppPadded{3, 4}));
    RTCPP_CHECK(Padded.load().Tag == 3 && Padded.load().Value == 4);
    Want = RtcppPadded{9, 9};
    RTCPP_CHECK(!Padded.compare_exchange_strong(Want, RtcppPadded{5, 5}) && Want.Tag == 3 && Want.Value == 4);

    atomic<RtcppThree> Three;
    RTCPP_CHECK(!Three.is_lock_free());
    RtcppThree Old = Three.exchange(RtcppThree{{1, 2, 3}});
    RTCPP_CHECK(Old.Bytes[0] == 0 && Three.load().Bytes[2] == 3);
    RtcppThree Guess = {{1, 2, 3}};
    RTCPP_CHECK(Three.compare_exchange_strong(Guess, RtcppThree{{4, 5, 6}}) && Three.load().Bytes[0] == 4);

    atomic<RtcppBig> Big;
    RtcppBig Fill = {{1, 2, 3, 4, 5}};
    Big.store(Fill);
    RTCPP_CHECK(Big.load().Values[4] == 5);
    RtcppBig Wrong = {};
    RTCPP_CHECK(!Big.compare_exchange_strong(Wrong, RtcppBig{}) && Wrong.Values[3] == 4);

    atomic<RtcppPair> Pair;
    RTCPP_CHECK(Pair.load().First == 0);
    Pair.store(RtcppPair{1, 2});
    RtcppPair Seen = {1, 2};
    RTCPP_CHECK(Pair.compare_exchange_strong(Seen, RtcppPair{3, 4}) && Pair.load().Second == 4);
    RTCPP_CHECK(Pair.exchange(RtcppPair{5, 6}).First == 3);
}

RTCPP_TEST(atomic_ref_ops)
{
    int Plain = 10;
    const atomic_ref<int> Ref(Plain);
    Ref.store(11);
    RTCPP_CHECK(Plain == 11 && Ref.fetch_add(4) == 11 && Plain == 15);
    RTCPP_CHECK((Ref = 3) == 3 && ++Ref == 4 && Ref.exchange(1) == 4);
    atomic_ref<int> Copy(Ref);
    RTCPP_CHECK(Copy.load() == 1);

    double Real = 1.0;
    atomic_ref<double> RealRef(Real);
    RTCPP_CHECK((RealRef += 1.5) == 2.5 && Real == 2.5);

    int Array[4];
    int *Cursor = Array;
    atomic_ref<int *> PointerRef(Cursor);
    RTCPP_CHECK(PointerRef.fetch_add(3) == Array && Cursor == Array + 3);

    /* An object with stray padding still matches by value */
    RtcppPadded Stray;
    memset(&Stray, 0xAB, sizeof(Stray));
    Stray.Tag = 7;
    Stray.Value = 8;
    atomic_ref<RtcppPadded> StrayRef(Stray);
    RtcppPadded Want = {7, 8};
    RTCPP_CHECK(StrayRef.compare_exchange_strong(Want, RtcppPadded{1, 1}) && Stray.Value == 1);
}

RTCPP_TEST(atomic_flag_ops)
{
    atomic_flag Flag;
    RTCPP_CHECK(!Flag.test());
    RTCPP_CHECK(!Flag.test_and_set() && Flag.test() && Flag.test_and_set());
    Flag.clear();
    RTCPP_CHECK(!atomic_flag_test(&Flag) && !atomic_flag_test_and_set_explicit(&Flag, memory_order_acquire));
    atomic_flag_clear(&Flag);
    RTCPP_CHECK(!RtcppConstantFlag.test());
}

RTCPP_TEST(atomic_free_functions)
{
    atomic<int> Value;
    atomic_init(&Value, 4);
    atomic_store(&Value, 5);
    RTCPP_CHECK(atomic_load(&Value) == 5 && atomic_load_explicit(&Value, memory_order_relaxed) == 5);
    RTCPP_CHECK(atomic_exchange(&Value, 6) == 5 && atomic_fetch_add(&Value, 2) == 6 && atomic_fetch_sub_explicit(&Value, 1, memory_order_release) == 8);
    RTCPP_CHECK(atomic_fetch_or(&Value, 8) == 7 && atomic_fetch_and(&Value, 3) == 15 && atomic_fetch_xor(&Value, 1) == 3);
    int Expected = 2;
    RTCPP_CHECK(atomic_compare_exchange_strong(&Value, &Expected, 9) && Value == 9);
    RTCPP_CHECK(!atomic_compare_exchange_weak_explicit(&Value, &Expected, 1, memory_order_seq_cst, memory_order_relaxed) && Expected == 9);
    int Array[3];
    atomic<int *> Pointer(Array);
    RTCPP_CHECK(atomic_fetch_add(&Pointer, 2) == Array && Pointer == Array + 2);
    atomic_thread_fence(memory_order_seq_cst);
    atomic_thread_fence(memory_order_acquire);
    atomic_signal_fence(memory_order_release);
    RTCPP_CHECK(kill_dependency(3) == 3);
}

RTCPP_TEST(atomic_contended_counters)
{
    atomic<long> Counter;
    atomic<long long> Wide;
    atomic<unsigned short> Small;
    atomic<double> Real;
    atomic<RtcppThree> Locked;
    atomic<RtcppPair> Pair;
    constexpr int Threads = 8;
    constexpr int Rounds = 20000;

    RtcppRunThreads(Threads, [&](int) {
        for (int Round = 0; Round < Rounds; Round++)
        {
            Counter.fetch_add(1);
            Wide += 3;
            Small++;
            Real.fetch_add(1.0);

            RtcppThree Seen = Locked.load();
            RtcppThree Next;
            do
            {
                Next = Seen;
                if (++Next.Bytes[0] == 0)
                    if (++Next.Bytes[1] == 0)
                        ++Next.Bytes[2];
            } while (!Locked.compare_exchange_weak(Seen, Next));

            RtcppPair Old = Pair.load();
            while (!Pair.compare_exchange_weak(Old, RtcppPair{Old.First + 1, Old.Second - 1}))
            {
            }
        }
    });

    const long Total = Threads * Rounds;
    const RtcppThree Final = Locked.load();
    const long Packed = static_cast<unsigned char>(Final.Bytes[0]) | static_cast<unsigned char>(Final.Bytes[1]) << 8 |
                        static_cast<unsigned char>(Final.Bytes[2]) << 16;

    RTCPP_CHECK(Counter == Total);
    RTCPP_CHECK(Wide == 3LL * Total);
    RTCPP_CHECK(Small == static_cast<unsigned short>(Total));
    RTCPP_CHECK(Real == static_cast<double>(Total));
    RTCPP_CHECK(Packed == Total);
    RTCPP_CHECK(Pair.load().First == Total && Pair.load().Second == -Total);
}

RTCPP_TEST(atomic_wait_notify)
{
    atomic<int> Value;
    atomic<int> Woken;

    /* Waiters block until the value changes, then report */
    thread Waiter([&] {
        Value.wait(0);
        Woken = Value.load();
        Woken.notify_one();
    });
    this_thread::sleep_for(chrono::milliseconds(20));
    RTCPP_CHECK(Woken.load() == 0);
    Value = 5;
    Value.notify_one();
    Woken.wait(0);
    Waiter.join();
    RTCPP_CHECK(Woken == 5);

    /* wait returns at once when the value already differs */
    Value.wait(1);

    /* A lock based type goes through the fallback table */
    atomic<RtcppBig> Big;
    atomic<int> Done;
    thread BigWaiter([&] {
        Big.wait(RtcppBig{});
        Done = 1;
    });
    this_thread::sleep_for(chrono::milliseconds(10));
    RTCPP_CHECK(Done == 0);
    Big.store(RtcppBig{{1}});
    Big.notify_all();
    BigWaiter.join();
    RTCPP_CHECK(Done == 1);

    /* notify_all releases every waiter on a flag */
    atomic_flag Gate;
    atomic<int> Passed;
    RtcppRunThreads(6, [&](int Index) {
        if (Index == 0)
        {
            this_thread::sleep_for(chrono::milliseconds(20));
            Gate.test_and_set();
            Gate.notify_all();
            return;
        }
        Gate.wait(false);
        Passed++;
    });
    RTCPP_CHECK(Passed == 5);
}

RTCPP_TEST(atomic_wait_ping_pong)
{
    atomic<int> Turn;
    constexpr int Rounds = 2000;

    thread Other([&] {
        for (int Round = 0; Round < Rounds; Round++)
        {
            Turn.wait(0);
            Turn = 0;
            Turn.notify_one();
        }
    });
    for (int Round = 0; Round < Rounds; Round++)
    {
        Turn = 1;
        Turn.notify_one();
        Turn.wait(1);
    }
    Other.join();
    RTCPP_CHECK(Turn == 0);
}

RTCPP_TEST(atomic_shared_ptr_basic)
{
    atomic<shared_ptr<int>> Shared;
    RTCPP_CHECK(!Shared.load() && !Shared.is_lock_free());
    Shared = make_shared<int>(4);
    shared_ptr<int> Seen = Shared.load();
    RTCPP_CHECK(*Seen == 4 && Seen.use_count() == 2);

    shared_ptr<int> Other = make_shared<int>(4);
    RTCPP_CHECK(!Shared.compare_exchange_strong(Other, make_shared<int>(5)) && Other == Seen);
    RTCPP_CHECK(Shared.compare_exchange_strong(Seen, make_shared<int>(6)) && *Shared.load() == 6);
    RTCPP_CHECK(Seen.use_count() == 2);
    shared_ptr<int> Old = Shared.exchange(nullptr);
    RTCPP_CHECK(*Old == 6 && Old.use_count() == 1 && !Shared.load());

    atomic<weak_ptr<int>> Weak;
    Weak = Old;
    RTCPP_CHECK(Weak.load().lock() == Old);
    weak_ptr<int> Expected = Old;
    RTCPP_CHECK(Weak.compare_exchange_strong(Expected, weak_ptr<int>()) && Weak.load().expired());
}

RTCPP_TEST(atomic_shared_ptr_contended)
{
    atomic<shared_ptr<long>> Shared(make_shared<long>(0));
    constexpr int Threads = 6;
    constexpr int Rounds = 3000;

    RtcppRunThreads(Threads, [&](int) {
        for (int Round = 0; Round < Rounds; Round++)
        {
            shared_ptr<long> Current = Shared.load();
            while (!Shared.compare_exchange_weak(Current, make_shared<long>(*Current + 1)))
            {
            }
        }
    });
    RTCPP_CHECK(*Shared.load() == Threads * Rounds);
    RTCPP_CHECK(Shared.load().use_count() == 2);

    /* wait wakes when another thread stores a different pointer */
    shared_ptr<long> First = Shared.load();
    thread Waiter([&] { Shared.wait(First); });
    this_thread::sleep_for(chrono::milliseconds(10));
    Shared.store(make_shared<long>(-1));
    Shared.notify_all();
    Waiter.join();
    RTCPP_CHECK(*Shared.load() == -1);
}
