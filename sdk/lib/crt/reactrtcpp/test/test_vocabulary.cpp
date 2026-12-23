/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for tuple, optional, variant, any and functional
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <any>
#include <functional>
#include <optional>
#include <tuple>
#include <variant>
#include <cstring>
#include "rtcpptest.h"

namespace
{
    struct VocabEmpty
    {
    };

    struct VocabMoveOnly
    {
        int Value = 0;

        VocabMoveOnly() = default;
        explicit VocabMoveOnly(int Init) : Value(Init) {}
        VocabMoveOnly(VocabMoveOnly &&) = default;
        VocabMoveOnly &operator=(VocabMoveOnly &&) = default;
    };

    /* Non-trivial in every special member, but usable in constant evaluation */
    struct VocabCounted
    {
        int Value;

        constexpr VocabCounted(int Init) : Value(Init) {}
        constexpr VocabCounted(const VocabCounted &Other) : Value(Other.Value) {}
        constexpr VocabCounted &operator=(const VocabCounted &Other)
        {
            Value = Other.Value;
            return *this;
        }
        constexpr ~VocabCounted() {}

        friend constexpr bool operator==(const VocabCounted &, const VocabCounted &) = default;
    };

    struct VocabThrowsOnInt
    {
        VocabThrowsOnInt() = default;
        VocabThrowsOnInt(int) { throw 42; }
    };

    int VocabLive;

    struct VocabTracked
    {
        long long Pad[6];

        VocabTracked() : Pad() { ++VocabLive; }
        VocabTracked(const VocabTracked &) : Pad() { ++VocabLive; }
        ~VocabTracked() { --VocabLive; }
    };

    struct VocabAlloc
    {
        int Id;
    };

    struct VocabAllocAware
    {
        using allocator_type = VocabAlloc;
        int Seen = 0;
        int Value = 0;

        VocabAllocAware() = default;
        VocabAllocAware(int Init) : Value(Init) {}
        VocabAllocAware(std::allocator_arg_t, const VocabAlloc &Al) : Seen(Al.Id) {}
        VocabAllocAware(std::allocator_arg_t, const VocabAlloc &Al, int Init) : Seen(Al.Id), Value(Init) {}
    };

    struct VocabTrailingAlloc
    {
        using allocator_type = VocabAlloc;
        int Seen = 0;

        VocabTrailingAlloc() = default;
        VocabTrailingAlloc(const VocabAlloc &Al) : Seen(Al.Id) {}
    };

    struct VocabPoint
    {
        int X;
        int Y;

        int Sum() const { return X + Y; }
    };

    int VocabTwice(int Value) { return Value * 2; }

    struct VocabBigCallable
    {
        long long Data[8];

        int operator()(int Value) const { return Value + static_cast<int>(Data[0]); }
    };

    struct VocabOverloads
    {
        constexpr int operator()(int Value) const { return Value; }
        constexpr int operator()(const VocabCounted &Value) const { return Value.Value * 10; }
        constexpr int operator()(double) const { return -1; }
    };

    /* Compile time checks, run by the static_asserts below */

    constexpr int VocabTupleConstexpr()
    {
        std::tuple<int, long, char> First(1, 2L, 'c');
        auto [A, B, C] = First;
        std::tuple<long, long, char> Second = First;
        std::get<0>(Second) = 5;
        First = Second;

        int X = 0;
        int Y = 0;
        std::tie(X, std::ignore, Y) = First;

        auto Joined = std::tuple_cat(First, std::make_pair(1, 2), std::tuple<>{}, std::make_tuple(9));
        std::pair<int, int> Piece(std::piecewise_construct, std::forward_as_tuple(3), std::forward_as_tuple());
        int Applied = std::apply([](int P, long Q, char R) { return P + static_cast<int>(Q) + R; }, First);

        return A + static_cast<int>(B) + C + X + Y + std::get<5>(Joined) + Piece.first + Piece.second + Applied +
               static_cast<int>(std::get<long>(std::tuple<int, long>(1, 4L)));
    }

    constexpr int VocabOptionalConstexpr()
    {
        std::optional<int> A;
        std::optional<int> B = 5;
        A = B;
        A.emplace(7);
        std::optional<VocabCounted> C(std::in_place, 3);
        std::optional<VocabCounted> D = C;
        D = VocabCounted(9);
        C.swap(D);
        std::optional<long> E = B;
        A.reset();
        return *B + C->Value + D->Value + static_cast<int>(*E) + A.value_or(100);
    }

    constexpr int VocabVariantConstexpr()
    {
        std::variant<int, VocabCounted> A;
        std::variant<int, VocabCounted> B(std::in_place_index<1>, 4);
        A = B;
        int Result = std::visit(VocabOverloads{}, A);
        A = 3;
        Result += std::visit(VocabOverloads{}, A);
        A.emplace<VocabCounted>(7);
        std::variant<int, VocabCounted> C = A;
        C.swap(B);
        Result += std::get<1>(C).Value + std::get<VocabCounted>(B).Value;
        Result += std::get_if<int>(&A) == nullptr;
        Result += std::get_if<1>(&A)->Value;
        return Result;
    }

    constexpr int VocabFunctionalConstexpr()
    {
        int Value = 3;
        auto Wrapper = std::ref(Value);
        Wrapper.get() = 4;
        auto Negated = std::not_fn([](int A) { return A > 2; });
        auto Front = std::bind_front([](int A, int B, int C) { return A * 100 + B * 10 + C; }, 1, 2);
        return Value + Negated(1) + Front(3) + std::plus<>{}(1, 2) + std::invoke([](int A) { return A; }, 5);
    }
}

/* Tuple */

static_assert(VocabTupleConstexpr() == 1 + 2 + 'c' + 5 + 'c' + 9 + 3 + 0 + (5 + 2 + 'c') + 4);
static_assert(sizeof(std::tuple<VocabEmpty, int>) == sizeof(int));
static_assert(std::is_trivially_copy_constructible_v<std::tuple<int, double>>);
static_assert(std::is_trivially_destructible_v<std::tuple<int, double>>);
static_assert(std::is_trivially_copyable_v<std::tuple<>>);
static_assert(!std::is_copy_constructible_v<std::tuple<VocabMoveOnly>>);
static_assert(std::is_move_constructible_v<std::tuple<VocabMoveOnly>>);
static_assert(std::is_convertible_v<int, std::tuple<long>>);
static_assert(!std::is_convertible_v<int, std::tuple<VocabMoveOnly>>);
static_assert(std::is_constructible_v<std::tuple<VocabMoveOnly>, int>);
static_assert(std::tuple_size_v<const std::tuple<int, char>> == 2);
static_assert(std::is_same_v<std::tuple_element_t<1, const std::tuple<int, char>>, const char>);
static_assert(std::is_same_v<decltype(std::tuple(1, 2.0)), std::tuple<int, double>>);
static_assert(std::is_same_v<decltype(std::tuple(std::pair(1, 'a'))), std::tuple<int, char>>);
static_assert(std::is_same_v<decltype(std::make_tuple(1, std::ref(std::declval<int &>()))), std::tuple<int, int &>>);
static_assert((std::tuple(1, 2.0) <=> std::tuple(1, 3.0)) < 0);
static_assert(std::tuple(1, 2) == std::tuple(1L, 2L));
static_assert(std::tuple(1, 2) < std::tuple(1, 3));
static_assert(std::uses_allocator_v<std::tuple<int>, VocabAlloc>);
static_assert(std::is_nothrow_swappable_v<std::tuple<int, double>>);

RTCPP_TEST(VocabTupleRuntime)
{
    std::tuple<int, VocabMoveOnly> Moved(1, VocabMoveOnly(2));
    std::tuple<int, VocabMoveOnly> Target;
    Target = std::move(Moved);
    RTCPP_CHECK(std::get<1>(Target).Value == 2);

    int First = 1;
    int Second = 2;
    std::tuple<int &, int &> Refs(First, Second);
    std::tuple<int, int> Values(10, 20);
    Refs = Values;
    RTCPP_CHECK(First == 10 && Second == 20);

    std::tuple<int, char> Left(1, 'a');
    std::tuple<int, char> Right(2, 'b');
    swap(Left, Right);
    RTCPP_CHECK(std::get<0>(Left) == 2 && std::get<char>(Right) == 'a');

    std::tuple<std::tuple<int>> Nested(std::tuple<int>(5));
    RTCPP_CHECK(std::get<0>(std::get<0>(Nested)) == 5);

    VocabAlloc Al{7};
    std::tuple<VocabAllocAware, VocabTrailingAlloc, int> WithAlloc(std::allocator_arg, Al);
    RTCPP_CHECK(std::get<0>(WithAlloc).Seen == 7 && std::get<1>(WithAlloc).Seen == 7 && std::get<2>(WithAlloc) == 0);

    std::tuple<VocabAllocAware, int> WithArgs(std::allocator_arg, Al, 3, 4);
    RTCPP_CHECK(std::get<0>(WithArgs).Seen == 7 && std::get<0>(WithArgs).Value == 3 && std::get<1>(WithArgs) == 4);

    auto Made = std::make_from_tuple<VocabPoint>(std::make_tuple(3, 4));
    RTCPP_CHECK(Made.Sum() == 7);

    auto Joined = std::tuple_cat(std::tuple<int>(1), std::tuple<VocabMoveOnly>(VocabMoveOnly(9)));
    RTCPP_CHECK(std::get<1>(Joined).Value == 9);
}

/* Optional */

static_assert(VocabOptionalConstexpr() == 5 + 9 + 3 + 5 + 100);
static_assert(std::is_trivially_copyable_v<std::optional<int>>);
static_assert(std::is_trivially_destructible_v<std::optional<int>>);
static_assert(!std::is_trivially_copyable_v<std::optional<VocabCounted>>);
static_assert(!std::is_trivially_destructible_v<std::optional<VocabCounted>>);
static_assert(!std::is_copy_constructible_v<std::optional<VocabMoveOnly>>);
static_assert(std::is_move_constructible_v<std::optional<VocabMoveOnly>>);
static_assert(!std::is_copy_assignable_v<std::optional<VocabMoveOnly>>);
static_assert(std::is_nothrow_move_constructible_v<std::optional<int>>);
static_assert(std::is_same_v<decltype(std::optional(3)), std::optional<int>>);
static_assert(std::optional<int>(3) == 3 && 3 == std::optional<int>(3));
static_assert(std::optional<int>() == std::nullopt && std::optional<int>() < 1);
static_assert((std::optional<int>(2) <=> std::optional<int>(3)) < 0);
static_assert((std::optional<int>() <=> std::nullopt) == 0);
static_assert((std::optional<int>(4) <=> 3) > 0);
static_assert(std::optional<int>(1) != std::optional<long>(2));
static_assert(std::make_optional<VocabPoint>(VocabPoint{1, 2})->Y == 2);
static_assert(!std::is_constructible_v<std::nullopt_t>);
static_assert(std::_Rt_is_hash_enabled<std::optional<int>>);
static_assert(std::_Rt_is_hash_enabled<std::optional<const int>>);
static_assert(!std::_Rt_is_hash_enabled<std::optional<VocabMoveOnly>>);

RTCPP_TEST(VocabOptionalRuntime)
{
    std::optional<int> Empty;
    bool Caught = false;

    try
    {
        (void)Empty.value();
    }
    catch (const std::bad_optional_access &Error)
    {
        Caught = strcmp(Error.what(), "bad optional access") == 0;
    }
    RTCPP_CHECK(Caught);

    std::optional<VocabMoveOnly> Moved(std::in_place, 4);
    std::optional<VocabMoveOnly> Target = std::move(Moved);
    RTCPP_CHECK(Target->Value == 4);

    std::optional<long> Converted = std::optional<int>(8);
    RTCPP_CHECK(Converted.has_value() && *Converted == 8);

    std::optional<int> A = 3;
    std::optional<int> B;
    A.swap(B);
    RTCPP_CHECK(!A && B == 3);

    std::hash<std::optional<int>> Hasher;
    RTCPP_CHECK(Hasher(std::optional<int>(5)) == std::hash<int>{}(5));

    VocabLive = 0;
    {
        std::optional<VocabTracked> Tracked;
        Tracked.emplace();
        std::optional<VocabTracked> Copy = Tracked;
        RTCPP_CHECK(VocabLive == 2);
        Copy = std::nullopt;
        RTCPP_CHECK(VocabLive == 1);
    }
    RTCPP_CHECK(VocabLive == 0);
}

/* Variant */

static_assert(VocabVariantConstexpr() == 40 + 3 + 4 + 7 + 1 + 7);
static_assert(std::is_trivially_copyable_v<std::variant<int, double>>);
static_assert(std::is_trivially_destructible_v<std::variant<int, double>>);
static_assert(!std::is_trivially_copyable_v<std::variant<int, VocabCounted>>);
static_assert(!std::is_copy_constructible_v<std::variant<int, VocabMoveOnly>>);
static_assert(std::is_move_constructible_v<std::variant<int, VocabMoveOnly>>);
static_assert(std::is_move_assignable_v<std::variant<int, VocabMoveOnly>>);
static_assert(!std::is_default_constructible_v<std::variant<VocabCounted, int>>);
static_assert(std::variant_size_v<const std::variant<int, char>> == 2);
static_assert(std::is_same_v<std::variant_alternative_t<1, const std::variant<int, char>>, const char>);
static_assert(std::variant<int, double>(2.0).index() == 1);
static_assert(std::variant<float, long long>(1).index() == 1);
static_assert(std::variant<bool, int>(true).index() == 0);
static_assert(!std::is_constructible_v<std::variant<float, char>, int>);
static_assert(!std::is_constructible_v<std::variant<bool>, int *>);
static_assert(!std::is_constructible_v<std::variant<int, int>, int>);
static_assert(std::variant<int, double>(1) < std::variant<int, double>(0.5));
static_assert(std::variant<int, double>(2.0) == std::variant<int, double>(2.0));
static_assert((std::variant<int>(1) <=> std::variant<int>(2)) < 0);
static_assert(std::holds_alternative<double>(std::variant<int, double>(1.5)));
static_assert(std::visit([](auto A, auto B) { return sizeof(A) + sizeof(B); }, std::variant<char, int>('a'), std::variant<char, int>(1)) == 5);
static_assert(std::visit<long>([](auto A) { return A; }, std::variant<char, int>(3)) == 3);
static_assert(std::monostate{} == std::monostate{});
static_assert(std::_Rt_is_hash_enabled<std::variant<int, std::monostate>>);
static_assert(!std::_Rt_is_hash_enabled<std::variant<int, VocabMoveOnly>>);

RTCPP_TEST(VocabVariantRuntime)
{
    std::variant<int, VocabThrowsOnInt> Value;

    try
    {
        Value.emplace<1>(1);
    }
    catch (int)
    {
    }
    RTCPP_CHECK(Value.valueless_by_exception());
    RTCPP_CHECK(Value.index() == std::variant_npos);

    bool Caught = false;
    try
    {
        (void)std::get<0>(Value);
    }
    catch (const std::bad_variant_access &)
    {
        Caught = true;
    }
    RTCPP_CHECK(Caught);

    Caught = false;
    try
    {
        std::visit([](auto) {}, Value);
    }
    catch (const std::bad_variant_access &)
    {
        Caught = true;
    }
    RTCPP_CHECK(Caught);

    Value = 5;
    RTCPP_CHECK(Value.index() == 0 && std::get<0>(Value) == 5);

    VocabLive = 0;
    {
        std::variant<int, VocabTracked> Tracked(std::in_place_type<VocabTracked>);
        std::variant<int, VocabTracked> Copy = Tracked;
        RTCPP_CHECK(VocabLive == 2);
        Copy = 1;
        RTCPP_CHECK(VocabLive == 1);
        Copy.swap(Tracked);
        RTCPP_CHECK(Copy.index() == 1 && Tracked.index() == 0 && VocabLive == 1);
    }
    RTCPP_CHECK(VocabLive == 0);

    std::variant<int, VocabMoveOnly> Moved(std::in_place_index<1>, 6);
    std::variant<int, VocabMoveOnly> Target = std::move(Moved);
    RTCPP_CHECK(std::get<VocabMoveOnly>(Target).Value == 6);

    std::hash<std::variant<int, std::monostate>> Hasher;
    RTCPP_CHECK(Hasher(std::variant<int, std::monostate>(1)) != Hasher(std::variant<int, std::monostate>()));
}

/* Any */

static_assert(!std::is_convertible_v<std::in_place_type_t<int>, std::any>);
static_assert(!std::is_constructible_v<std::any, VocabMoveOnly>);
static_assert(std::is_nothrow_move_constructible_v<std::any>);

RTCPP_TEST(VocabAnyRuntime)
{
    std::any Small = 5;
    std::any Large = VocabBigCallable{{3}};

    RTCPP_CHECK(Small.has_value() && Small.type() == typeid(int));
    RTCPP_CHECK(std::any_cast<int>(Small) == 5);
    RTCPP_CHECK(std::any_cast<VocabBigCallable &>(Large).Data[0] == 3);
    RTCPP_CHECK(std::any_cast<long>(&Small) == nullptr);

    Small.swap(Large);
    RTCPP_CHECK(std::any_cast<int>(Large) == 5 && std::any_cast<const VocabBigCallable &>(Small).Data[0] == 3);

    bool Caught = false;
    try
    {
        (void)std::any_cast<double>(Large);
    }
    catch (const std::bad_any_cast &Error)
    {
        Caught = Error.what() != nullptr;
    }
    RTCPP_CHECK(Caught);

    Caught = false;
    try
    {
        (void)std::any_cast<int>(std::any());
    }
    catch (const std::bad_cast &)
    {
        Caught = true;
    }
    RTCPP_CHECK(Caught);

    VocabLive = 0;
    {
        std::any Tracked = std::make_any<VocabTracked>();
        std::any Copy = Tracked;
        RTCPP_CHECK(VocabLive == 2);
        Copy.reset();
        RTCPP_CHECK(VocabLive == 1 && !Copy.has_value());
        Copy = std::move(Tracked);
        RTCPP_CHECK(VocabLive == 1);
    }
    RTCPP_CHECK(VocabLive == 0);

    std::any Emplaced;
    Emplaced.emplace<VocabPoint>(VocabPoint{1, 2});
    RTCPP_CHECK(std::any_cast<VocabPoint>(&Emplaced)->Sum() == 3);
    RTCPP_CHECK(std::any().type() == typeid(void));
}

/* Functional */

static_assert(VocabFunctionalConstexpr() == 4 + 1 + 123 + 3 + 5);
static_assert(std::is_trivially_copyable_v<std::reference_wrapper<int>>);
static_assert(!std::is_constructible_v<std::reference_wrapper<int>, int>);
static_assert(std::is_same_v<decltype(std::reference_wrapper(std::declval<int &>())), std::reference_wrapper<int>>);
static_assert(std::is_placeholder_v<decltype(std::placeholders::_2)> == 2);
static_assert(std::is_placeholder_v<const decltype(std::placeholders::_20)> == 20);
static_assert(std::minus<int>{}(5, 3) == 2 && std::multiplies<>{}(2, 3.5) == 7.0);
static_assert(std::divides<>{}(7, 2) == 3 && std::modulus<int>{}(7, 2) == 1 && std::negate<>{}(4) == -4);
static_assert(std::logical_and<>{}(true, false) == false && std::logical_or<bool>{}(true, false) && std::logical_not<>{}(false));
static_assert(std::bit_and<>{}(6, 3) == 2 && std::bit_or<int>{}(4, 1) == 5 && std::bit_xor<>{}(6, 3) == 5 && std::bit_not<unsigned char>{}(0) == 255);
static_assert(std::equal_to<>{}(1, 1L) && std::less<int>{}(1, 2));
static_assert(std::identity{}(5) == 5 && std::ranges::less{}(1, 2));
static_assert(std::is_bind_expression_v<decltype(std::bind(VocabTwice, std::placeholders::_1))>);
static_assert(std::is_same_v<decltype(std::function(VocabTwice)), std::function<int(int)>>);
static_assert(std::is_same_v<decltype(std::function([](double) noexcept { return 'a'; })), std::function<char(double)>>);
static_assert(!std::is_constructible_v<std::function<int(int)>, VocabPoint>);
static_assert(std::is_invocable_v<decltype(std::not_fn(VocabTwice)), int>);
static_assert(!std::is_invocable_v<decltype(std::bind_front(VocabTwice, 1)), int>);

RTCPP_TEST(VocabFunctionalRuntime)
{
    using namespace std::placeholders;

    VocabPoint Point{3, 4};
    RTCPP_CHECK(std::mem_fn(&VocabPoint::Sum)(Point) == 7);
    RTCPP_CHECK(std::mem_fn(&VocabPoint::X)(&Point) == 3);
    RTCPP_CHECK(std::invoke(&VocabPoint::Y, std::ref(Point)) == 4);

    auto Bound = std::bind(VocabTwice, _1);
    auto Nested = std::bind(std::minus<>{}, _2, std::bind(VocabTwice, _1));
    RTCPP_CHECK(Bound(5) == 10);
    RTCPP_CHECK(Nested(1, 10) == 8);
    RTCPP_CHECK(std::bind<long>(VocabTwice, 3)() == 6L);

    int Counter = 0;
    auto Increment = std::bind([](int &Target, int Amount) { Target += Amount; }, std::ref(Counter), _1);
    Increment(2);
    Increment(3);
    RTCPP_CHECK(Counter == 5);

    std::function<int(int)> Plain = VocabTwice;
    std::function<int(int)> Heap = VocabBigCallable{{1}};
    std::function Deduced = [](int A) { return A + 100; };
    RTCPP_CHECK(Plain(2) == 4 && Heap(2) == 3 && Deduced(1) == 101);
    RTCPP_CHECK(Plain != nullptr && static_cast<bool>(Heap));

    Plain.swap(Heap);
    RTCPP_CHECK(Plain(0) == 1 && Heap(5) == 10);
    RTCPP_CHECK(Heap.target<int (*)(int)>() != nullptr && *Heap.target<int (*)(int)>() == &VocabTwice);
    RTCPP_CHECK(Heap.target_type() == typeid(int (*)(int)));
    RTCPP_CHECK(Plain.target<int (*)(int)>() == nullptr);

    std::function<int(int)> Copy = Plain;
    Plain = nullptr;
    RTCPP_CHECK(!Plain && Copy(1) == 2);

    std::function<int(int)> FromNull = static_cast<int (*)(int)>(nullptr);
    RTCPP_CHECK(FromNull == nullptr);

    bool Caught = false;
    try
    {
        FromNull(1);
    }
    catch (const std::bad_function_call &)
    {
        Caught = true;
    }
    RTCPP_CHECK(Caught);

    std::function<int(VocabPoint &)> Member = &VocabPoint::Sum;
    RTCPP_CHECK(Member(Point) == 7);

    std::function<void(int)> Discard = VocabTwice;
    Discard(1);

    VocabLive = 0;
    {
        VocabTracked Tracked;
        std::function<int()> Holder = [Tracked]() { return static_cast<int>(Tracked.Pad[0]); };
        std::function<int()> Second = Holder;
        RTCPP_CHECK(VocabLive == 3);
        Holder = std::move(Second);
        RTCPP_CHECK(VocabLive == 2);
    }
    RTCPP_CHECK(VocabLive == 0);
}
