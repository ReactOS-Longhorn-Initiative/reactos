/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <deque>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <deque>
#include <vector>
#include <string>
#include "rtcpptest.h"

using namespace std;

namespace
{
int RtcppLiveCount;

struct RtcppCounted
{
    int Value;

    RtcppCounted(int Initial = 0) : Value(Initial) { RtcppLiveCount++; }
    RtcppCounted(const RtcppCounted &Other) : Value(Other.Value) { RtcppLiveCount++; }
    RtcppCounted(RtcppCounted &&Other) noexcept : Value(Other.Value) { RtcppLiveCount++; }
    RtcppCounted &operator=(const RtcppCounted &) = default;
    RtcppCounted &operator=(RtcppCounted &&) = default;
    ~RtcppCounted() { RtcppLiveCount--; }
    bool operator==(const RtcppCounted &Other) const { return Value == Other.Value; }
};

static_assert(random_access_iterator<deque<int>::iterator> && !contiguous_iterator<deque<int>::iterator>);
}

RTCPP_TEST(DequeDifferential)
{
    RtcppLiveCount = 0;
    {
        deque<RtcppCounted> Subject;
        vector<int> Model;
        unsigned Seed = 2026;

        for (int Step = 0; Step < 20000; Step++)
        {
            Seed = Seed * 1664525 + 1013904223;
            const unsigned Action = (Seed >> 24) % 9;
            const size_t Where = Model.empty() ? 0 : (Seed >> 4) % (Model.size() + 1);
            const size_t Count = 1 + (Seed >> 12) % 40;

            switch (Action)
            {
                case 0:
                case 1:
                    Subject.push_back(Step);
                    Model.push_back(Step);
                    break;
                case 2:
                case 3:
                    Subject.push_front(-Step);
                    Model.insert(Model.begin(), -Step);
                    break;
                case 4:
                    Subject.insert(Subject.begin() + static_cast<ptrdiff_t>(Where), Count, RtcppCounted(Step));
                    Model.insert(Model.begin() + static_cast<ptrdiff_t>(Where), Count, Step);
                    break;
                case 5:
                    if (!Model.empty())
                    {
                        const size_t Last = Where + Count < Model.size() ? Where + Count : Model.size();
                        Subject.erase(Subject.begin() + static_cast<ptrdiff_t>(Where), Subject.begin() + static_cast<ptrdiff_t>(Last));
                        Model.erase(Model.begin() + static_cast<ptrdiff_t>(Where), Model.begin() + static_cast<ptrdiff_t>(Last));
                    }
                    break;
                case 6:
                    if (!Model.empty())
                    {
                        Subject.pop_front();
                        Model.erase(Model.begin());
                    }
                    break;
                case 7:
                    if (!Model.empty())
                    {
                        Subject.pop_back();
                        Model.pop_back();
                    }
                    break;
                default:
                    Subject.emplace(Subject.begin() + static_cast<ptrdiff_t>(Where), Step * 3);
                    Model.insert(Model.begin() + static_cast<ptrdiff_t>(Where), Step * 3);
                    break;
            }

            if (Model.size() > 3000)
            {
                Subject.erase(Subject.begin(), Subject.begin() + 1500);
                Model.erase(Model.begin(), Model.begin() + 1500);
            }
        }

        bool Same = Subject.size() == Model.size() && RtcppLiveCount == static_cast<int>(Model.size());
        for (size_t Index = 0; Same && Index < Model.size(); Index++)
            Same = Subject[Index].Value == Model[Index];
        RTCPP_CHECK(Same);

        Subject.shrink_to_fit();
        bool StillSame = Subject.size() == Model.size();
        for (size_t Index = 0; StillSame && Index < Model.size(); Index++)
            StillSame = Subject[Index].Value == Model[Index];
        RTCPP_CHECK(StillSame);
    }
    RTCPP_CHECK(RtcppLiveCount == 0);
}

RTCPP_TEST(DequeStability)
{
    deque<string> Words = { "middle" };
    string &Kept = Words.front();

    for (int Index = 0; Index < 5000; Index++)
    {
        Words.push_back("back");
        Words.push_front("front");
    }
    RTCPP_CHECK(Kept == "middle" && &Words[5000] == &Kept && Words.size() == 10001);

    deque<int> First = { 1, 2, 3 }, Second = { 9 };
    auto Where = First.begin() + 1;
    First.swap(Second);
    RTCPP_CHECK(*Where == 2 && Second.size() == 3 && First.size() == 1 && First[0] == 9);

    deque<int> Copy = Second;
    RTCPP_CHECK(Copy == Second && (Copy <=> deque<int>{ 1, 2, 4 }) < 0);
    RTCPP_CHECK(std::erase(Copy, 2) == 1 && Copy.size() == 2 && Copy.back() == 3);

    deque<int> Sized(100, 4);
    Sized.resize(10);
    Sized.insert(Sized.end(), { 5, 6 });
    RTCPP_CHECK(Sized.size() == 12 && Sized.back() == 6 && Sized.at(0) == 4);
}
