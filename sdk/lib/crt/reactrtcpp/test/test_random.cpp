/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <random>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <random>
#include <string>
#include <vector>
#include <math.h>
#include "rtcpptest.h"

using namespace std;

namespace
{
/* Traits type that lets this file supply its own minimal streams for the state round trip tests */
struct RtcppRandomTraits : char_traits<char>
{
};
}

namespace std
{
template <>
class basic_ios<char, RtcppRandomTraits>
{
public:
    using fmtflags = unsigned int;
    using iostate = unsigned int;

    static constexpr fmtflags dec = 1;
    static constexpr fmtflags left = 2;
    static constexpr fmtflags skipws = 4;
    static constexpr fmtflags hex = 8;
    static constexpr iostate failbit = 1;

    fmtflags flags() const { return Flags; }

    fmtflags
    flags(
        fmtflags NewFlags)
    {
        fmtflags Old = Flags;
        Flags = NewFlags;
        return Old;
    }

    char fill() const { return Fill; }

    char
    fill(
        char NewFill)
    {
        char Old = Fill;
        Fill = NewFill;
        return Old;
    }

    char
    widen(
        char Char) const
    {
        return Char;
    }

    char
    narrow(
        char Char,
        char) const
    {
        return Char;
    }

    bool fail() const { return (State & failbit) != 0; }

    void
    setstate(
        iostate Bits)
    {
        State |= Bits;
    }

    fmtflags Flags = hex;
    char Fill = '*';
    iostate State = 0;
};

template <>
class basic_ostream<char, RtcppRandomTraits> : public basic_ios<char, RtcppRandomTraits>
{
public:
    basic_ostream &
    operator<<(
        const char *Text)
    {
        Written += Text;
        return *this;
    }

    string Written;
};

template <>
class basic_istream<char, RtcppRandomTraits> : public basic_ios<char, RtcppRandomTraits>
{
public:
    string Source;
    size_t Position = 0;
};
}

namespace
{
using RtcppOut = basic_ostream<char, RtcppRandomTraits>;
using RtcppIn = basic_istream<char, RtcppRandomTraits>;
using RtcppToken = basic_string<char, RtcppRandomTraits>;

/* Found by argument dependent lookup through the traits type */
RtcppIn &
operator>>(
    RtcppIn &Stream,
    RtcppToken &Token)
{
    Token.clear();
    while (Stream.Position < Stream.Source.size() && Stream.Source[Stream.Position] == ' ')
        Stream.Position++;
    while (Stream.Position < Stream.Source.size() && Stream.Source[Stream.Position] != ' ')
        Token.push_back(Stream.Source[Stream.Position++]);
    if (Token.empty())
        Stream.setstate(RtcppIn::failbit);
    return Stream;
}

template <class Ty>
string
RtcppWrite(
    const Ty &Value)
{
    RtcppOut Stream;

    Stream << Value;
    return Stream.Written;
}

/* Reads Text into Value and reports whether the stream stayed good and every token was used */
template <class Ty>
bool
RtcppRead(
    const string &Text,
    Ty &Value)
{
    RtcppIn Stream;

    Stream.Source = Text;
    Stream >> Value;
    while (Stream.Position < Stream.Source.size() && Stream.Source[Stream.Position] == ' ')
        Stream.Position++;
    return !Stream.fail() && Stream.Position == Stream.Source.size() && Stream.Flags == RtcppIn::hex;
}

template <class Engine>
typename Engine::result_type
RtcppTenThousandth()
{
    Engine Generator;

    Generator.discard(9999);
    return Generator();
}

/* Engine round trip: write, read into a differently seeded engine, compare state and the next outputs */
template <class Engine>
bool
RtcppEngineRoundTrip()
{
    Engine Source;
    Engine Target(17u);

    Source.discard(1234);
    const string Text = RtcppWrite(Source);
    if (!RtcppRead(Text, Target) || !(Target == Source))
        return false;
    for (int Index = 0; Index < 100; Index++)
    {
        if (Source() != Target())
            return false;
    }
    return true;
}

/* Distribution round trip, including any cached value */
template <class Dist>
bool
RtcppDistRoundTrip(
    Dist Source,
    Dist Target)
{
    mt19937 First(99);

    (void)Source(First);
    const string Text = RtcppWrite(Source);
    if (!RtcppRead(Text, Target) || !(Target == Source))
        return false;

    mt19937 Second = First;
    for (int Index = 0; Index < 50; Index++)
    {
        if (Source(First) != Target(Second))
            return false;
    }
    return true;
}

struct RtcppMoments
{
    double Mean;
    double Variance;
};

template <class Dist>
RtcppMoments
RtcppSample(
    Dist &Distribution,
    int Count,
    unsigned int Seed)
{
    mt19937 Generator(Seed);
    double Sum = 0;
    double Squares = 0;

    for (int Index = 0; Index < Count; Index++)
    {
        const double Value = static_cast<double>(Distribution(Generator));
        Sum += Value;
        Squares += Value * Value;
    }

    const double Mean = Sum / Count;
    return { Mean, Squares / Count - Mean * Mean };
}

bool
RtcppNear(
    double Value,
    double Expected,
    double Tolerance)
{
    return fabs(Value - Expected) <= Tolerance;
}

double
RtcppLogChoose(
    double N,
    double K)
{
    return std::_Rt_random_log_gamma(N + 1) - std::_Rt_random_log_gamma(K + 1) - std::_Rt_random_log_gamma(N - K + 1);
}

/* Largest gap between observed frequencies and Pmf, in units of the binomial standard error */
template <class Dist, class Pmf>
double
RtcppWorstDeviation(
    Dist &Distribution,
    Pmf Probability,
    int Limit,
    int Count,
    unsigned int Seed)
{
    vector<int> Hits(static_cast<size_t>(Limit) + 1, 0);
    mt19937 Generator(Seed);
    double Worst = 0;

    for (int Index = 0; Index < Count; Index++)
    {
        const long long Value = static_cast<long long>(Distribution(Generator));
        if (Value >= 0 && Value <= Limit)
            Hits[static_cast<size_t>(Value)]++;
    }

    for (int Value = 0; Value <= Limit; Value++)
    {
        const double Expected = Probability(Value);
        const double Error = sqrt(Expected * (1 - Expected) / Count) + 1e-5;
        const double Gap = fabs(static_cast<double>(Hits[static_cast<size_t>(Value)]) / Count - Expected) / Error;

        if (Gap > Worst)
            Worst = Gap;
    }
    return Worst;
}
}

RTCPP_TEST(RandomEngineRequiredValues)
{
    RTCPP_CHECK(RtcppTenThousandth<minstd_rand0>() == 1043618065u);
    RTCPP_CHECK(RtcppTenThousandth<minstd_rand>() == 399268537u);
    RTCPP_CHECK(RtcppTenThousandth<mt19937>() == 4123659995u);
    RTCPP_CHECK(RtcppTenThousandth<mt19937_64>() == 9981545732273789042ULL);
    RTCPP_CHECK(RtcppTenThousandth<ranlux24_base>() == 7937952u);
    RTCPP_CHECK(RtcppTenThousandth<ranlux48_base>() == 61839128582725ULL);
    RTCPP_CHECK(RtcppTenThousandth<ranlux24>() == 9901578u);
    RTCPP_CHECK(RtcppTenThousandth<ranlux48>() == 249142670248501ULL);
    RTCPP_CHECK(RtcppTenThousandth<knuth_b>() == 1112339016u);
    RTCPP_CHECK(RtcppTenThousandth<default_random_engine>() == 4123659995u);

    /* Calling directly gives the same value as discard */
    mt19937 Direct;
    mt19937::result_type Last = 0;
    for (int Index = 0; Index < 10000; Index++)
        Last = Direct();
    RTCPP_CHECK(Last == 4123659995u);

    mt19937 Fresh;
    RTCPP_CHECK(Fresh() == 3499211612u);
    RTCPP_CHECK(Fresh() == 581869302u);

    static_assert(minstd_rand::min() == 1 && minstd_rand::max() == 2147483646);
    static_assert(mt19937::max() == 0xFFFFFFFFu && mt19937_64::max() == ~0ULL);
    static_assert(ranlux24::max() == 0xFFFFFF && ranlux48::max() == 0xFFFFFFFFFFFFULL);
    static_assert(knuth_b::min() == 1 && knuth_b::table_size == 256);
    static_assert(mt19937::word_size == 32 && mt19937::state_size == 624 && mt19937::default_seed == 5489u);
    static_assert(ranlux24_base::default_seed == 19780503u && ranlux24::block_size == 223 && ranlux24::used_block == 23);
    static_assert(uniform_random_bit_generator<mt19937> && uniform_random_bit_generator<random_device>);
    static_assert(uniform_random_bit_generator<independent_bits_engine<minstd_rand, 64, unsigned long long>>);
}

RTCPP_TEST(RandomSeedSeq)
{
    seed_seq Sequence{ 1, 2, 3, 4, 5 };
    vector<uint_least32_t> Output(10);
    const uint_least32_t Expected[] = { 4204997637u, 4246533866u, 1856049002u, 1129615051u, 690460811u,
                                        1075771511u, 46783058u,   3904109078u, 1534123438u, 1495905678u };

    Sequence.generate(Output.begin(), Output.end());
    for (size_t Index = 0; Index < 10; Index++)
        RTCPP_CHECK(Output[Index] == Expected[Index]);

    RTCPP_CHECK(Sequence.size() == 5);
    vector<unsigned> Params;
    Sequence.param(back_inserter(Params));
    RTCPP_CHECK(Params.size() == 5 && Params[0] == 1 && Params[4] == 5);

    seed_seq Empty;
    unsigned long long Wide[3];
    Empty.generate(Wide, Wide + 3);
    RTCPP_CHECK(Empty.size() == 0);
    RTCPP_CHECK(Wide[0] == 1814056426u && Wide[1] == 1167507725u && Wide[2] == 98234554u);

    /* Values are taken modulo 2^32 */
    seed_seq Big{ 0x12345678ULL, 0x1DEADBEEFULL, 7ULL };
    uint_least32_t One;
    Big.generate(&One, &One + 1);
    RTCPP_CHECK(One == 3142446698u);

    Empty.generate(Wide, Wide);
}

RTCPP_TEST(RandomSeeding)
{
    seed_seq Sequence{ 1, 2, 3 };

    mt19937 Twister(Sequence);
    RTCPP_CHECK(Twister() == 1710881851u);
    RTCPP_CHECK(Twister() == 703781052u);
    RTCPP_CHECK(Twister() == 629188492u);

    mt19937_64 Twister64(Sequence);
    RTCPP_CHECK(Twister64() == 1831209241179374162ULL);
    RTCPP_CHECK(Twister64() == 4398843623863442686ULL);

    minstd_rand Lcg(Sequence);
    RTCPP_CHECK(Lcg() == 504372291u);

    ranlux24_base Lux24(Sequence);
    RTCPP_CHECK(Lux24() == 8501084u);
    RTCPP_CHECK(Lux24() == 11119812u);

    ranlux48_base Lux48;
    Lux48.seed(Sequence);
    RTCPP_CHECK(Lux48() == 189958711261020ULL);
    RTCPP_CHECK(Lux48() == 251548599171380ULL);

    ranlux24_base Seeded(12345u);
    RTCPP_CHECK(Seeded() == 16448363u);
    RTCPP_CHECK(Seeded() == 11496357u);

    /* seed() goes back to the default state; seed(0) on a multiplicative LCG avoids the zero state */
    Twister.seed();
    RTCPP_CHECK(Twister == mt19937());
    minstd_rand Zero(0u);
    RTCPP_CHECK(Zero == minstd_rand(1u));
    minstd_rand Wrapped(2147483647u);
    RTCPP_CHECK(Wrapped == minstd_rand(1u));

    ranlux24 Block(Sequence);
    ranlux24_base BlockBase(Sequence);
    RTCPP_CHECK(Block.base() == BlockBase);
}

RTCPP_TEST(RandomEngineEquality)
{
    mt19937 First(42);
    mt19937 Second(42);

    RTCPP_CHECK(First == Second);
    First();
    RTCPP_CHECK(First != Second);
    Second.discard(1);
    RTCPP_CHECK(First == Second);

    /* Equal state sequences compare equal whatever the internal position */
    mt19937 Third(First);
    for (int Index = 0; Index < 700; Index++)
    {
        First();
        Third();
    }
    RTCPP_CHECK(First == Third && First() == Third());

    knuth_b Shuffle;
    knuth_b ShuffleCopy = Shuffle;
    RTCPP_CHECK(Shuffle == ShuffleCopy);
    Shuffle.discard(10);
    for (int Index = 0; Index < 10; Index++)
        ShuffleCopy();
    RTCPP_CHECK(Shuffle == ShuffleCopy);

    ranlux48 Lux;
    ranlux48 LuxCopy(ranlux48_base(19780503u));
    RTCPP_CHECK(Lux == LuxCopy);

    subtract_with_carry_engine<unsigned short, 16, 3, 7> Small(5u);
    subtract_with_carry_engine<unsigned short, 16, 3, 7> SmallCopy(5u);
    Small.discard(1000);
    for (int Index = 0; Index < 1000; Index++)
        SmallCopy();
    RTCPP_CHECK(Small == SmallCopy);
}

RTCPP_TEST(RandomAdaptors)
{
    /* Two 32 bit draws make one 64 bit value, high part first */
    independent_bits_engine<mt19937, 64, unsigned long long> Wide;
    RTCPP_CHECK(Wide() == (3499211612ULL << 32 | 581869302ULL));

    /* A base range that is not a power of two goes through rejection */
    independent_bits_engine<minstd_rand0, 32, unsigned int> Bits32;
    RTCPP_CHECK(Bits32() == 1101413104u);
    RTCPP_CHECK(Bits32() == 2899840041u);
    RTCPP_CHECK(Bits32() == 3078740679u);

    independent_bits_engine<minstd_rand0, 48, unsigned long long> Bits48;
    RTCPP_CHECK(Bits48() == 281971931888ULL);
    RTCPP_CHECK(Bits48() == 201952998001705ULL);
    RTCPP_CHECK(Bits48() == 54664213486279ULL);

    independent_bits_engine<mt19937_64, 64, unsigned long long> Pass;
    mt19937_64 Plain;
    RTCPP_CHECK(Pass() == Plain());

    independent_bits_engine<mt19937, 5, unsigned char> Narrow;
    unsigned Highest = 0;
    for (int Index = 0; Index < 1000; Index++)
    {
        const unsigned Value = Narrow();
        if (Value > Highest)
            Highest = Value;
    }
    RTCPP_CHECK(Highest == 31);
    static_assert(independent_bits_engine<mt19937, 5, unsigned char>::max() == 31);

    discard_block_engine<minstd_rand, 5, 2> Blocks;
    minstd_rand Reference;
    RTCPP_CHECK(Blocks() == Reference());
    RTCPP_CHECK(Blocks() == Reference());
    Reference.discard(3);
    RTCPP_CHECK(Blocks() == Reference());

    shuffle_order_engine<mt19937_64, 7> Shuffled(5u);
    Shuffled.discard(100);
    RTCPP_CHECK(Shuffled.base() != mt19937_64(5u));
}

RTCPP_TEST(RandomOtherEngines)
{
    /* A 64 bit modulus that is not a power of two uses the wide product */
    linear_congruential_engine<unsigned long long, 6364136223846793005ULL, 1442695040888963407ULL, 0> Wrap;
    unsigned long long Expected = 1;
    for (int Index = 0; Index < 5; Index++)
    {
        Expected = Expected * 6364136223846793005ULL + 1442695040888963407ULL;
        RTCPP_CHECK(Wrap() == Expected);
    }

    linear_congruential_engine<unsigned long long, 3ULL, 5ULL, 18446744073709551557ULL> Prime(18446744073709551556ULL);
    RTCPP_CHECK(Prime() == 2u);
    RTCPP_CHECK(Prime() == 11u);

    linear_congruential_engine<unsigned int, 1103515245u, 12345u, 0u> Glibc(1u);
    RTCPP_CHECK(Glibc() == 1103527590u);

    mersenne_twister_engine<unsigned long long, 32, 624, 397, 31, 0x9908B0DF, 11, 0xFFFFFFFF, 7, 0x9D2C5680, 15, 0xEFC60000, 18, 1812433253> Wide32;
    mt19937 Narrow32;
    bool Same = true;
    for (int Index = 0; Index < 2000; Index++)
        Same = Same && Wide32() == Narrow32();
    RTCPP_CHECK(Same);
}

RTCPP_TEST(RandomGenerateCanonical)
{
    mt19937 Generator;
    const double Value = generate_canonical<double, 64>(Generator);

    /* Two draws, first one lowest */
    RTCPP_CHECK(Value == (3499211612.0 + 581869302.0 * 4294967296.0) / 18446744073709551616.0);

    mt19937 Again;
    const float Single = generate_canonical<float, 24>(Again);
    RTCPP_CHECK(Single == static_cast<float>(3499211612.0 / 4294967296.0) || Single < 1.0f);

    minstd_rand Lcg;
    for (int Index = 0; Index < 100000; Index++)
    {
        const double Draw = generate_canonical<double, 53>(Lcg);
        if (!(Draw >= 0.0 && Draw < 1.0))
        {
            RTCPP_CHECK(false);
            break;
        }
    }

    /* A generator of all ones on 32 bits rounds to 1 in float and must be pulled back below it */
    struct Ones
    {
        using result_type = unsigned int;
        static constexpr unsigned int min() { return 0; }
        static constexpr unsigned int max() { return 0xFFFFFFFFu; }
        unsigned int operator()() { return 0xFFFFFFFFu; }
    } Top;
    RTCPP_CHECK((generate_canonical<float, 32>(Top) < 1.0f));
}

RTCPP_TEST(RandomDevice)
{
    random_device Device;
    random_device Named("default");
    unsigned int Values[8];
    bool AllSame = true;

    for (int Index = 0; Index < 8; Index++)
        Values[Index] = Device();
    for (int Index = 1; Index < 8; Index++)
        AllSame = AllSame && Values[Index] == Values[0];
    RTCPP_CHECK(!AllSame);
    RTCPP_CHECK(Device.entropy() > 0.0);
    RTCPP_CHECK(random_device::min() == 0 && random_device::max() == 0xFFFFFFFFu);
    (void)Named();

    mt19937 Seeded(Device());
    (void)Seeded();
}

RTCPP_TEST(RandomUniformInt)
{
    mt19937 Generator(7);
    uniform_int_distribution<int> Dice(1, 6);
    int Counts[7] = {};

    for (int Index = 0; Index < 60000; Index++)
    {
        const int Value = Dice(Generator);
        if (Value < 1 || Value > 6)
        {
            RTCPP_CHECK(false);
            break;
        }
        Counts[Value]++;
    }
    for (int Face = 1; Face <= 6; Face++)
        RTCPP_CHECK(Counts[Face] > 9500 && Counts[Face] < 10500);

    uniform_int_distribution<long long> Negative(-5, -3);
    for (int Index = 0; Index < 1000; Index++)
    {
        const long long Value = Negative(Generator);
        if (Value < -5 || Value > -3)
        {
            RTCPP_CHECK(false);
            break;
        }
    }

    uniform_int_distribution<unsigned long long> Full(0, ~0ULL);
    bool HighBit = false;
    for (int Index = 0; Index < 64; Index++)
        HighBit = HighBit || (Full(Generator) >> 63) != 0;
    RTCPP_CHECK(HighBit);

    uniform_int_distribution<short> Shorts(-32768, 32767);
    for (int Index = 0; Index < 1000; Index++)
        (void)Shorts(Generator);

    uniform_int_distribution<int> Default;
    RTCPP_CHECK(Default.a() == 0 && Default.b() == numeric_limits<int>::max());
    RTCPP_CHECK(Dice.min() == 1 && Dice.max() == 6);

    uniform_int_distribution<int> Single(4, 4);
    RTCPP_CHECK(Single(Generator) == 4);

    /* A different range through the parameter overload */
    using IntParam = uniform_int_distribution<int>::param_type;
    RTCPP_CHECK(Dice(Generator, IntParam(10, 10)) == 10);
    RTCPP_CHECK(Dice.param() == IntParam(1, 6));
    Dice.param(IntParam(2, 3));
    RTCPP_CHECK(Dice.a() == 2 && Dice.b() == 3);

    uniform_real_distribution<double> Real(-2.0, 3.0);
    const RtcppMoments RealMoments = RtcppSample(Real, 100000, 1);
    RTCPP_CHECK(RtcppNear(RealMoments.Mean, 0.5, 0.03));
    RTCPP_CHECK(RtcppNear(RealMoments.Variance, 25.0 / 12.0, 0.05));
    for (int Index = 0; Index < 10000; Index++)
    {
        const double Value = Real(Generator);
        if (Value < -2.0 || Value >= 3.0)
        {
            RTCPP_CHECK(false);
            break;
        }
    }

    uniform_real_distribution<float> Single32;
    RTCPP_CHECK(Single32.a() == 0.0f && Single32.b() == 1.0f);
    const float Drawn = Single32(Generator);
    RTCPP_CHECK(Drawn >= 0.0f && Drawn < 1.0f);
}

RTCPP_TEST(RandomContinuousMoments)
{
    {
        normal_distribution<double> Normal(3.0, 2.0);
        const RtcppMoments Moments = RtcppSample(Normal, 200000, 2);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 3.0, 0.03));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 4.0, 0.08));
    }
    {
        exponential_distribution<double> Exponential(2.0);
        const RtcppMoments Moments = RtcppSample(Exponential, 200000, 3);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 0.5, 0.01));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 0.25, 0.01));
    }
    {
        gamma_distribution<double> Gamma(3.5, 2.0);
        const RtcppMoments Moments = RtcppSample(Gamma, 200000, 4);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 7.0, 0.07));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 14.0, 0.4));
    }
    {
        gamma_distribution<double> Small(0.4, 1.0);
        const RtcppMoments Moments = RtcppSample(Small, 200000, 5);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 0.4, 0.01));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 0.4, 0.02));
    }
    {
        weibull_distribution<double> Weibull(2.0, 3.0);
        const RtcppMoments Moments = RtcppSample(Weibull, 200000, 6);
        /* Mean b * Gamma(1 + 1/a), variance b^2 (Gamma(1 + 2/a) - Gamma(1 + 1/a)^2) */
        RTCPP_CHECK(RtcppNear(Moments.Mean, 3.0 * 0.886226925452758, 0.02));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 9.0 * (1.0 - 0.785398163397448), 0.05));
    }
    {
        extreme_value_distribution<double> Gumbel(1.0, 2.0);
        const RtcppMoments Moments = RtcppSample(Gumbel, 200000, 7);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 1.0 + 2.0 * 0.5772156649015329, 0.03));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 4.0 * 1.6449340668482264, 0.12));
    }
    {
        lognormal_distribution<double> LogNormal(0.5, 0.4);
        const RtcppMoments Moments = RtcppSample(LogNormal, 200000, 8);
        RTCPP_CHECK(RtcppNear(Moments.Mean, exp(0.5 + 0.08), 0.01));
        RTCPP_CHECK(RtcppNear(Moments.Variance, (exp(0.16) - 1.0) * exp(1.0 + 0.16), 0.02));
    }
    {
        chi_squared_distribution<double> Chi(5.0);
        const RtcppMoments Moments = RtcppSample(Chi, 200000, 9);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 5.0, 0.05));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 10.0, 0.3));
    }
    {
        fisher_f_distribution<double> Fisher(6.0, 12.0);
        const RtcppMoments Moments = RtcppSample(Fisher, 200000, 10);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 12.0 / 10.0, 0.02));
    }
    {
        student_t_distribution<double> Student(8.0);
        const RtcppMoments Moments = RtcppSample(Student, 200000, 11);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 0.0, 0.02));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 8.0 / 6.0, 0.05));
    }
    {
        /* Cauchy has no mean; check the quartiles instead */
        cauchy_distribution<double> Cauchy(1.0, 2.0);
        mt19937 Generator(12);
        int Below = 0;
        int Inner = 0;
        for (int Index = 0; Index < 100000; Index++)
        {
            const double Value = Cauchy(Generator);
            Below += Value < 1.0;
            Inner += Value > -1.0 && Value < 3.0;
        }
        RTCPP_CHECK(Below > 49000 && Below < 51000);
        RTCPP_CHECK(Inner > 49000 && Inner < 51000);
    }
    {
        normal_distribution<float> Single(0.0f, 1.0f);
        const RtcppMoments Moments = RtcppSample(Single, 100000, 13);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 0.0, 0.02));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 1.0, 0.03));
    }
}

RTCPP_TEST(RandomDiscreteShapes)
{
    {
        /* Inversion path */
        binomial_distribution<int> Binomial(20, 0.1);
        auto Pmf = [](int K) { return exp(RtcppLogChoose(20, K) + K * log(0.1) + (20 - K) * log(0.9)); };
        RTCPP_CHECK(RtcppWorstDeviation(Binomial, Pmf, 20, 200000, 21) < 5.0);
    }
    {
        /* BTRD path */
        binomial_distribution<int> Binomial(100, 0.3);
        auto Pmf = [](int K) { return exp(RtcppLogChoose(100, K) + K * log(0.3) + (100 - K) * log(0.7)); };
        RTCPP_CHECK(RtcppWorstDeviation(Binomial, Pmf, 100, 400000, 22) < 5.0);
    }
    {
        /* BTRD with p folded above one half */
        binomial_distribution<long> Binomial(1000, 0.7);
        auto Pmf = [](int K) { return exp(RtcppLogChoose(1000, K) + K * log(0.7) + (1000 - K) * log(0.3)); };
        RTCPP_CHECK(RtcppWorstDeviation(Binomial, Pmf, 1000, 400000, 23) < 5.0);
        const RtcppMoments Moments = RtcppSample(Binomial, 200000, 24);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 700.0, 0.2));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 210.0, 4.0));
    }
    {
        binomial_distribution<int> Edge(10, 1.0);
        binomial_distribution<int> None(10, 0.0);
        mt19937 Generator;
        RTCPP_CHECK(Edge(Generator) == 10 && None(Generator) == 0);
        RTCPP_CHECK(Edge.max() == 10 && Edge.min() == 0);
    }
    {
        poisson_distribution<int> Poisson(4.0);
        auto Pmf = [](int K) { return exp(-4.0 + K * log(4.0) - std::_Rt_random_log_gamma(K + 1.0)); };
        RTCPP_CHECK(RtcppWorstDeviation(Poisson, Pmf, 40, 200000, 25) < 5.0);
    }
    {
        poisson_distribution<int> Poisson(50.0);
        auto Pmf = [](int K) { return exp(-50.0 + K * log(50.0) - std::_Rt_random_log_gamma(K + 1.0)); };
        RTCPP_CHECK(RtcppWorstDeviation(Poisson, Pmf, 150, 400000, 26) < 5.0);
    }
    {
        poisson_distribution<long long> Large(1e6);
        const RtcppMoments Moments = RtcppSample(Large, 100000, 27);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 1e6, 10.0));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 1e6, 3e4));
    }
    {
        geometric_distribution<int> Geometric(0.25);
        auto Pmf = [](int K) { return 0.25 * pow(0.75, K); };
        RTCPP_CHECK(RtcppWorstDeviation(Geometric, Pmf, 40, 200000, 28) < 5.0);
    }
    {
        negative_binomial_distribution<int> Negative(3, 0.4);
        auto Pmf = [](int K) { return exp(RtcppLogChoose(K + 2, K) + 3 * log(0.4) + K * log(0.6)); };
        RTCPP_CHECK(RtcppWorstDeviation(Negative, Pmf, 60, 200000, 29) < 5.0);
    }
    {
        bernoulli_distribution Coin(0.3);
        mt19937 Generator(30);
        int Heads = 0;
        for (int Index = 0; Index < 100000; Index++)
            Heads += Coin(Generator);
        RTCPP_CHECK(Heads > 29300 && Heads < 30700);
        RTCPP_CHECK(Coin.min() == false && Coin.max() == true);
        bernoulli_distribution Always(1.0);
        bernoulli_distribution Never(0.0);
        RTCPP_CHECK(Always(Generator) && !Never(Generator));
    }
}

RTCPP_TEST(RandomSampling)
{
    {
        discrete_distribution<int> Discrete{ 1.0, 0.0, 3.0, 4.0 };
        const vector<double> Probabilities = Discrete.probabilities();
        RTCPP_CHECK(Probabilities.size() == 4 && Probabilities[0] == 0.125 && Probabilities[1] == 0.0 && Probabilities[3] == 0.5);
        RTCPP_CHECK(Discrete.min() == 0 && Discrete.max() == 3);
        auto Pmf = [&Probabilities](int K) { return Probabilities[static_cast<size_t>(K)]; };
        RTCPP_CHECK(RtcppWorstDeviation(Discrete, Pmf, 3, 200000, 31) < 5.0);

        discrete_distribution<int> Empty;
        RTCPP_CHECK(Empty.probabilities().size() == 1 && Empty.probabilities()[0] == 1.0);

        discrete_distribution<int> Generated(4, 0.0, 4.0, [](double X) { return X; });
        const vector<double> Ramp = Generated.probabilities();
        RTCPP_CHECK(Ramp.size() == 4 && Ramp[0] == 0.5 / 8 && Ramp[3] == 3.5 / 8);

        vector<int> Weights{ 2, 2 };
        discrete_distribution<int> FromRange(Weights.begin(), Weights.end());
        RTCPP_CHECK(FromRange.probabilities()[1] == 0.5);
        RTCPP_CHECK(FromRange.param() == discrete_distribution<int>::param_type({ 1.0, 1.0 }));

        /* A zero weight at the end is never chosen */
        discrete_distribution<int> Trailing{ 1.0, 1.0, 0.0 };
        mt19937 Generator(32);
        bool SawLast = false;
        for (int Index = 0; Index < 100000; Index++)
            SawLast = SawLast || Trailing(Generator) == 2;
        RTCPP_CHECK(!SawLast);
    }
    {
        const double Bounds[] = { 0.0, 1.0, 3.0 };
        const double Weights[] = { 1.0, 1.0 };
        piecewise_constant_distribution<double> Constant(Bounds, Bounds + 3, Weights);
        const vector<double> Densities = Constant.densities();
        RTCPP_CHECK(Densities.size() == 2 && Densities[0] == 0.5 && Densities[1] == 0.25);
        RTCPP_CHECK(Constant.intervals().size() == 3 && Constant.min() == 0.0 && Constant.max() == 3.0);
        const RtcppMoments Moments = RtcppSample(Constant, 200000, 33);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 0.5 * 0.5 + 0.5 * 2.0, 0.01));

        piecewise_constant_distribution<double> Default;
        RTCPP_CHECK(Default.intervals().size() == 2 && Default.densities()[0] == 1.0);

        piecewise_constant_distribution<double> Listed({ 0.0, 2.0, 4.0 }, [](double X) { return X; });
        RTCPP_CHECK(Listed.densities()[0] == 1.0 / 8 && Listed.densities()[1] == 3.0 / 8);

        piecewise_constant_distribution<float> Counted(2, 0.0f, 2.0f, [](float) { return 1.0f; });
        RTCPP_CHECK(Counted.intervals()[1] == 1.0f && Counted.densities()[1] == 0.5f);
    }
    {
        /* Density rising from 0 to 1 on [0, 1]: mean 2/3, variance 1/18 */
        const double Bounds[] = { 0.0, 1.0 };
        const double Weights[] = { 0.0, 1.0 };
        piecewise_linear_distribution<double> Linear(Bounds, Bounds + 2, Weights);
        RTCPP_CHECK(Linear.densities().size() == 2 && Linear.densities()[1] == 2.0);
        const RtcppMoments Moments = RtcppSample(Linear, 200000, 34);
        RTCPP_CHECK(RtcppNear(Moments.Mean, 2.0 / 3.0, 0.005));
        RTCPP_CHECK(RtcppNear(Moments.Variance, 1.0 / 18.0, 0.002));

        piecewise_linear_distribution<double> Default;
        RTCPP_CHECK(Default.densities().size() == 2 && Default.densities()[0] == 1.0 && Default.densities()[1] == 1.0);

        piecewise_linear_distribution<double> Tent(2, -1.0, 1.0, [](double X) { return 1.0 - fabs(X); });
        RTCPP_CHECK(Tent.densities()[1] == 1.0 && Tent.densities()[0] == 0.0);
        const RtcppMoments TentMoments = RtcppSample(Tent, 200000, 35);
        RTCPP_CHECK(RtcppNear(TentMoments.Mean, 0.0, 0.005));
        RTCPP_CHECK(RtcppNear(TentMoments.Variance, 1.0 / 6.0, 0.003));
    }
}

RTCPP_TEST(RandomParamsAndEquality)
{
    normal_distribution<double> First(1.0, 2.0);
    normal_distribution<double> Second(1.0, 2.0);
    mt19937 Generator;

    RTCPP_CHECK(First == Second);
    (void)First(Generator);
    /* First holds the spare value of its pair now */
    RTCPP_CHECK(First != Second);
    First.reset();
    RTCPP_CHECK(First == Second);
    RTCPP_CHECK(First.mean() == 1.0 && First.stddev() == 2.0);
    RTCPP_CHECK(First.param() == normal_distribution<double>::param_type(1.0, 2.0));

    normal_distribution<double>::param_type Other(5.0, 0.5);
    First.param(Other);
    RTCPP_CHECK(First.mean() == 5.0 && First.param() == Other && First != Second);

    gamma_distribution<double> Gamma;
    RTCPP_CHECK(Gamma.alpha() == 1.0 && Gamma.beta() == 1.0 && Gamma.min() == 0.0);
    RTCPP_CHECK(gamma_distribution<double>(2.0) != gamma_distribution<double>(2.0, 3.0));

    binomial_distribution<int>::param_type BinomialParam(7, 0.25);
    binomial_distribution<int> Binomial(BinomialParam);
    RTCPP_CHECK(Binomial.t() == 7 && Binomial.p() == 0.25 && Binomial.param() == BinomialParam);
    static_assert(is_same_v<binomial_distribution<int>::param_type::distribution_type, binomial_distribution<int>>);

    RTCPP_CHECK(poisson_distribution<int>().mean() == 1.0);
    RTCPP_CHECK(geometric_distribution<int>().p() == 0.5);
    RTCPP_CHECK(negative_binomial_distribution<int>().k() == 1);
    RTCPP_CHECK(exponential_distribution<double>().lambda() == 1.0);
    RTCPP_CHECK(weibull_distribution<double>().a() == 1.0);
    RTCPP_CHECK(extreme_value_distribution<double>().a() == 0.0);
    RTCPP_CHECK(lognormal_distribution<double>().s() == 1.0);
    RTCPP_CHECK(chi_squared_distribution<double>().n() == 1.0);
    RTCPP_CHECK(cauchy_distribution<double>().b() == 1.0);
    RTCPP_CHECK(fisher_f_distribution<double>().m() == 1.0);
    RTCPP_CHECK(student_t_distribution<double>().n() == 1.0);
    RTCPP_CHECK(student_t_distribution<double>().min() == numeric_limits<double>::lowest());

    /* The parameter overload does not touch the stored parameters */
    exponential_distribution<double> Exponential(1.0);
    (void)Exponential(Generator, exponential_distribution<double>::param_type(10.0));
    RTCPP_CHECK(Exponential.lambda() == 1.0);
}

RTCPP_TEST(RandomStreams)
{
    /* Engines write decimal state and restore the stream's flags and fill */
    RtcppOut Stream;
    minstd_rand Lcg(12345u);
    Stream << Lcg;
    RTCPP_CHECK(Stream.Written == "12345" && Stream.Flags == RtcppOut::hex && Stream.Fill == '*');

    ranlux24_base Small;
    const string SmallText = RtcppWrite(Small);
    size_t Spaces = 0;
    for (char Char : SmallText)
        Spaces += Char == ' ';
    RTCPP_CHECK(Spaces == 24);

    RTCPP_CHECK(RtcppEngineRoundTrip<minstd_rand0>());
    RTCPP_CHECK(RtcppEngineRoundTrip<mt19937>());
    RTCPP_CHECK(RtcppEngineRoundTrip<mt19937_64>());
    RTCPP_CHECK(RtcppEngineRoundTrip<ranlux24_base>());
    RTCPP_CHECK(RtcppEngineRoundTrip<ranlux48_base>());
    RTCPP_CHECK(RtcppEngineRoundTrip<ranlux24>());
    RTCPP_CHECK(RtcppEngineRoundTrip<ranlux48>());
    RTCPP_CHECK(RtcppEngineRoundTrip<knuth_b>());
    RTCPP_CHECK((RtcppEngineRoundTrip<independent_bits_engine<mt19937, 48, unsigned long long>>()));

    /* A bad token leaves the engine alone and sets failbit */
    mt19937 Untouched(3);
    RTCPP_CHECK(!RtcppRead("1 2 x", Untouched) && Untouched == mt19937(3));
    minstd_rand Bad(5u);
    RTCPP_CHECK(!RtcppRead("-4", Bad) && Bad == minstd_rand(5u));

    RTCPP_CHECK(RtcppDistRoundTrip(uniform_int_distribution<int>(-3, 9), uniform_int_distribution<int>()));
    RTCPP_CHECK(RtcppDistRoundTrip(uniform_real_distribution<double>(0.1, 0.7), uniform_real_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(uniform_real_distribution<float>(0.1f, 0.3f), uniform_real_distribution<float>()));
    RTCPP_CHECK(RtcppDistRoundTrip(bernoulli_distribution(1.0 / 3.0), bernoulli_distribution()));
    RTCPP_CHECK(RtcppDistRoundTrip(binomial_distribution<int>(40, 0.3), binomial_distribution<int>()));
    RTCPP_CHECK(RtcppDistRoundTrip(geometric_distribution<int>(0.1), geometric_distribution<int>()));
    RTCPP_CHECK(RtcppDistRoundTrip(negative_binomial_distribution<int>(4, 0.2), negative_binomial_distribution<int>()));
    RTCPP_CHECK(RtcppDistRoundTrip(poisson_distribution<int>(17.25), poisson_distribution<int>()));
    RTCPP_CHECK(RtcppDistRoundTrip(exponential_distribution<double>(0.1), exponential_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(gamma_distribution<double>(0.3, 1.1), gamma_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(weibull_distribution<double>(1.5, 0.1), weibull_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(extreme_value_distribution<double>(-1.0, 0.1), extreme_value_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(normal_distribution<double>(0.1, 0.2), normal_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(lognormal_distribution<double>(0.1, 0.2), lognormal_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(chi_squared_distribution<double>(3.3), chi_squared_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(cauchy_distribution<double>(0.1, 0.3), cauchy_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(fisher_f_distribution<double>(2.5, 7.5), fisher_f_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(student_t_distribution<double>(2.7), student_t_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(discrete_distribution<int>{ 0.1, 0.7, 0.3 }, discrete_distribution<int>()));

    const double Bounds[] = { 0.0, 0.1, 1.0 / 3.0 };
    const double Weights[] = { 0.3, 0.2, 0.9 };
    RTCPP_CHECK(RtcppDistRoundTrip(piecewise_constant_distribution<double>(Bounds, Bounds + 3, Weights), piecewise_constant_distribution<double>()));
    RTCPP_CHECK(RtcppDistRoundTrip(piecewise_linear_distribution<double>(Bounds, Bounds + 3, Weights), piecewise_linear_distribution<double>()));

    /* The cached spare normal is part of the written state */
    normal_distribution<double> Normal;
    mt19937 Generator;
    (void)Normal(Generator);
    const string NormalText = RtcppWrite(Normal);
    RTCPP_CHECK(NormalText.size() > 8 && NormalText.substr(0, 6) == "0 1 1 ");
    normal_distribution<double> Restored;
    RTCPP_CHECK(RtcppRead(NormalText, Restored) && Restored == Normal);
    RTCPP_CHECK(RtcppWrite(uniform_int_distribution<int>(-3, 9)) == "-3 9");
    RTCPP_CHECK(RtcppWrite(bernoulli_distribution(0.1)) == "0.1");
}
