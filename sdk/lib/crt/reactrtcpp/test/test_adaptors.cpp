/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <stack> and <queue>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <stack>
#include <queue>
#include <deque>
#include <list>
#include <vector>
#include <functional>
#include <utility>
#include "rtcpptest.h"
#include "containertest.h"

using namespace std;

namespace
{
static_assert(is_same_v<stack<int>::container_type, deque<int>>);
static_assert(is_same_v<queue<int>::container_type, deque<int>>);
static_assert(is_same_v<priority_queue<int>::container_type, vector<int>>);
static_assert(is_same_v<priority_queue<int>::value_compare, less<int>>);
static_assert(uses_allocator_v<stack<int>, allocator<int>> && uses_allocator_v<priority_queue<int>, allocator<int>>);
static_assert(!uses_allocator_v<queue<int>, int>);

/* Exposes the protected container, as the standard intends derived classes to */
struct RtcppPeekStack : stack<int>
{
    const deque<int> &
    Peek() const
    {
        return c;
    }
};
}

RTCPP_TEST(AdaptorStack)
{
    stack<int> Values;
    RTCPP_CHECK(Values.empty() && Values.size() == 0);
    Values.push(1);
    int Two = 2;
    Values.push(Two);
    int &Top = Values.emplace(3);
    RTCPP_CHECK(Top == 3 && Values.top() == 3 && Values.size() == 3);
    Values.top() = 30;
    Values.pop();
    RTCPP_CHECK(Values.top() == 2);

    stack<int, vector<int>> OnVector(vector<int>{1, 2, 3});
    RTCPP_CHECK(OnVector.top() == 3 && OnVector.size() == 3);
    stack<int, list<int>> OnList;
    OnList.push(4);
    RTCPP_CHECK(OnList.top() == 4);

    stack<int> Left;
    Left.push(1);
    Left.push(2);
    stack<int> Right = Left;
    RTCPP_CHECK(Left == Right && !(Left != Right) && Left <= Right && Left >= Right && (Left <=> Right) == 0);
    Right.push(0);
    RTCPP_CHECK(Left != Right && Left < Right && Right > Left && (Left <=> Right) < 0);
    Left.swap(Right);
    RTCPP_CHECK(Left.size() == 3 && Right.size() == 2);
    swap(Left, Right);
    RTCPP_CHECK(Left.size() == 2);

    RtcppPeekStack Peek;
    Peek.push(5);
    RTCPP_CHECK(Peek.Peek().back() == 5);

    deque<int> Source{7, 8};
    stack Deduced(Source);
    static_assert(is_same_v<decltype(Deduced), stack<int, deque<int>>>);
    stack DeducedAlloc(vector<int>{1}, allocator<int>());
    static_assert(is_same_v<decltype(DeducedAlloc), stack<int, vector<int>>>);
    RTCPP_CHECK(Deduced.top() == 8 && DeducedAlloc.top() == 1);
}

RTCPP_TEST(AdaptorQueue)
{
    queue<int> Values;
    Values.push(1);
    Values.push(2);
    int &Back = Values.emplace(3);
    RTCPP_CHECK(Back == 3 && Values.front() == 1 && Values.back() == 3 && Values.size() == 3);
    Values.pop();
    RTCPP_CHECK(Values.front() == 2 && !Values.empty());
    Values.front() = 20;
    const queue<int> &Constant = Values;
    RTCPP_CHECK(Constant.front() == 20 && Constant.back() == 3);

    queue<int, list<int>> OnList(list<int>{4, 5});
    OnList.pop();
    RTCPP_CHECK(OnList.front() == 5 && OnList.size() == 1);

    queue<int> Copy = Values;
    RTCPP_CHECK(Copy == Values && (Copy <=> Values) == 0);
    Copy.push(9);
    RTCPP_CHECK(Copy > Values && Values < Copy && Copy != Values && Values <= Copy && Copy >= Values);
    swap(Copy, Values);
    RTCPP_CHECK(Values.size() == 3 && Copy.size() == 2);

    queue Deduced(list<int>{1, 2});
    static_assert(is_same_v<decltype(Deduced), queue<int, list<int>>>);
    RTCPP_CHECK(Deduced.back() == 2);
}

RTCPP_TEST(AdaptorPriorityQueue)
{
    priority_queue<int> Heap;
    RtcppRng Rng{5};
    int Counts[100] = {};
    for (int Item = 0; Item < 500; ++Item)
    {
        const int Value = static_cast<int>(Rng.Below(100));
        ++Counts[Value];
        if (Item % 2)
            Heap.push(Value);
        else
            Heap.emplace(Value);
    }
    RTCPP_CHECK(Heap.size() == 500);

    bool Ordered = true;
    int Previous = 100;
    while (!Heap.empty())
    {
        const int Top = Heap.top();
        Ordered = Ordered && Top <= Previous && Counts[Top] > 0;
        --Counts[Top];
        Previous = Top;
        Heap.pop();
    }
    RTCPP_CHECK(Ordered);

    int Raw[] = {5, 1, 4, 2, 3};
    priority_queue<int, vector<int>, greater<int>> MinHeap(begin(Raw), end(Raw));
    RTCPP_CHECK(MinHeap.top() == 1 && MinHeap.size() == 5);
    MinHeap.pop();
    RTCPP_CHECK(MinHeap.top() == 2);

    priority_queue<int> FromContainer(less<int>(), vector<int>{3, 9, 1});
    RTCPP_CHECK(FromContainer.top() == 9);
    priority_queue<int> Combined(begin(Raw), end(Raw), less<int>(), vector<int>{7, 0});
    RTCPP_CHECK(Combined.top() == 7 && Combined.size() == 7);
    vector<int> Spare{6};
    priority_queue<int> CombinedCopy(begin(Raw), end(Raw), less<int>(), Spare);
    RTCPP_CHECK(CombinedCopy.top() == 6 && CombinedCopy.size() == 6 && Spare.size() == 1);

    priority_queue<int, deque<int>> OnDeque;
    OnDeque.push(3);
    OnDeque.push(8);
    RTCPP_CHECK(OnDeque.top() == 8);

    priority_queue<int> Left(begin(Raw), end(Raw));
    priority_queue<int> Right;
    Left.swap(Right);
    RTCPP_CHECK(Left.empty() && Right.top() == 5);
    swap(Left, Right);
    RTCPP_CHECK(Left.top() == 5);

    priority_queue Deduced(greater<int>(), vector<int>{4, 2});
    static_assert(is_same_v<decltype(Deduced), priority_queue<int, vector<int>, greater<int>>>);
    priority_queue DeducedRange(begin(Raw), end(Raw));
    static_assert(is_same_v<decltype(DeducedRange), priority_queue<int>>);
    priority_queue DeducedAlloc(less<int>(), vector<int>{1}, allocator<int>());
    static_assert(is_same_v<decltype(DeducedAlloc), priority_queue<int>>);
    RTCPP_CHECK(Deduced.top() == 2 && DeducedRange.top() == 5 && DeducedAlloc.top() == 1);
}

RTCPP_TEST(AdaptorAllocators)
{
    RtcppAllocStats Stats;
    {
        using Alloc = RtcppAlloc<int>;
        using Vector = vector<int, Alloc>;
        using Deque = deque<int, Alloc>;

        stack<int, Vector> Stack(Alloc(1, &Stats));
        Stack.push(1);
        Stack.push(2);
        stack<int, Vector> StackCopy(Stack, Alloc(2, &Stats));
        stack<int, Vector> StackMoved(std::move(StackCopy), Alloc(2, &Stats));
        Vector Base({5}, Alloc(3, &Stats));
        stack<int, Vector> FromBase(Base, Alloc(4, &Stats));
        stack<int, Vector> FromMoved(std::move(Base), Alloc(3, &Stats));
        RTCPP_CHECK(StackMoved.top() == 2 && FromBase.top() == 5 && FromMoved.top() == 5 && StackMoved.size() == 2);

        queue<int, Deque> Queue(Alloc(5, &Stats));
        Queue.push(1);
        queue<int, Deque> QueueCopy(Queue, Alloc(6, &Stats));
        queue<int, Deque> QueueMoved(std::move(QueueCopy), Alloc(6, &Stats));
        queue<int, Deque> QueueFrom(Deque({3}, Alloc(7, &Stats)), Alloc(7, &Stats));
        RTCPP_CHECK(QueueMoved.front() == 1 && QueueFrom.front() == 3);

        priority_queue<int, Vector> Heap(Alloc(8, &Stats));
        priority_queue<int, Vector> HeapCompared(less<int>(), Alloc(8, &Stats));
        Heap.push(4);
        Heap.push(9);
        priority_queue<int, Vector> HeapCopy(Heap, Alloc(9, &Stats));
        priority_queue<int, Vector> HeapMoved(std::move(HeapCopy), Alloc(9, &Stats));
        Vector Items({2, 6, 1}, Alloc(10, &Stats));
        priority_queue<int, Vector> HeapFrom(less<int>(), Items, Alloc(10, &Stats));
        priority_queue<int, Vector> HeapTaken(less<int>(), std::move(Items), Alloc(10, &Stats));
        RTCPP_CHECK(HeapMoved.top() == 9 && HeapFrom.top() == 6 && HeapTaken.top() == 6 && HeapCompared.empty());
    }
    RTCPP_CHECK(Stats.Live == 0);
}
