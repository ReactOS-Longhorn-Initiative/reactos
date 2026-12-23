/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests for <ratio> and <chrono>
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ratio>
#include <chrono>
#include <ctime>
#include "rtcpptest.h"

using namespace std::chrono;
using namespace std::literals::chrono_literals;

/* ratio is checked at compile time */
static_assert(std::ratio<6, -4>::num == -3 && std::ratio<6, -4>::den == 2);
static_assert(std::ratio<0, 7>::num == 0 && std::ratio<0, 7>::den == 1);
static_assert(std::is_same_v<std::ratio<4, 8>::type, std::ratio<1, 2>>);
static_assert(std::is_same_v<std::ratio_add<std::ratio<1, 3>, std::ratio<1, 6>>, std::ratio<1, 2>>);
static_assert(std::is_same_v<std::ratio_subtract<std::ratio<1, 3>, std::ratio<1, 2>>, std::ratio<-1, 6>>);
static_assert(std::is_same_v<std::ratio_multiply<std::ratio<2, 3>, std::ratio<9, 4>>, std::ratio<3, 2>>);
static_assert(std::is_same_v<std::ratio_divide<std::ratio<1, 2>, std::ratio<-1, 4>>, std::ratio<-2, 1>>);
static_assert(std::is_same_v<std::ratio_multiply<std::exa, std::atto>, std::ratio<1>>);
static_assert(std::is_same_v<std::ratio_add<std::ratio<1, 0x7FFFFFFFFFFFFFFFLL>, std::ratio<-1, 0x7FFFFFFFFFFFFFFFLL>>, std::ratio<0>>);
static_assert(std::is_same_v<std::ratio_add<std::ratio<1, 4611686018427387904LL>, std::ratio<1, 4611686018427387904LL>>,
                             std::ratio<1, 2305843009213693952LL>>);
static_assert(std::ratio_less_v<std::ratio<1, 3>, std::ratio<1, 2>>);
static_assert(!std::ratio_less_v<std::ratio<1, 2>, std::ratio<1, 2>>);
static_assert(std::ratio_less_v<std::ratio<-1, 2>, std::ratio<1, 3>>);
static_assert(std::ratio_less_v<std::ratio<-1, 2>, std::ratio<-1, 3>>);
static_assert(std::ratio_less_v<std::ratio<0x7FFFFFFFFFFFFFFELL, 0x7FFFFFFFFFFFFFFDLL>, std::ratio<0x7FFFFFFFFFFFFFFDLL, 0x7FFFFFFFFFFFFFFCLL>>);
static_assert(std::ratio_less_v<std::ratio<3, 7>, std::ratio<4, 9>>);
static_assert(std::ratio_greater_v<std::ratio<4, 9>, std::ratio<3, 7>>);
static_assert(std::ratio_less_equal_v<std::ratio<2, 4>, std::ratio<1, 2>> && std::ratio_greater_equal_v<std::ratio<1, 2>, std::ratio<2, 4>>);
static_assert(std::ratio_equal_v<std::ratio<2, 4>, std::ratio<1, 2>> && std::ratio_not_equal_v<std::ratio<1, 3>, std::ratio<1, 2>>);
static_assert(std::kilo::num == 1000 && std::nano::den == 1000000000 && std::exa::num == 1000000000000000000LL);

RTCPP_TEST(RatioArithmetic)
{
    RTCPP_CHECK((std::ratio_add<std::milli, std::micro>::num == 1001));
    RTCPP_CHECK((std::ratio_add<std::milli, std::micro>::den == 1000000));
    RTCPP_CHECK((std::ratio_less<std::ratio<5, 11>, std::ratio<6, 13>>::value));
    RTCPP_CHECK((std::ratio_divide<std::deca, std::hecto>::den == 10));
}

/* Durations */
static_assert(duration_cast<seconds>(milliseconds(2500)) == seconds(2));
static_assert(duration_cast<seconds>(milliseconds(-2500)) == seconds(-2));
static_assert(floor<seconds>(milliseconds(-2500)) == seconds(-3));
static_assert(ceil<seconds>(milliseconds(2100)) == seconds(3));
static_assert(round<seconds>(milliseconds(2500)) == seconds(2));
static_assert(round<seconds>(milliseconds(3500)) == seconds(4));
static_assert(round<seconds>(milliseconds(-2500)) == seconds(-2));
static_assert(round<seconds>(milliseconds(2501)) == seconds(3));
static_assert(abs(minutes(-5)) == minutes(5));
static_assert(hours(1) == minutes(60) && minutes(61) > hours(1));
static_assert((seconds(1) <=> milliseconds(999)) > 0);
static_assert(std::is_same_v<std::common_type_t<seconds, milliseconds>, milliseconds>);
static_assert(std::is_same_v<std::common_type_t<duration<int, std::ratio<1, 3>>, duration<int, std::ratio<1, 2>>>,
                             duration<int, std::ratio<1, 6>>>);
static_assert((1h + 30min).count() == 90);
static_assert(seconds(10) / seconds(3) == 3 && seconds(10) % seconds(3) == seconds(1));
static_assert((seconds(10) * 3).count() == 30 && (3 * seconds(10)).count() == 30 && (seconds(10) / 2).count() == 5);
static_assert((milliseconds(10) % 3).count() == 1);
static_assert(days(1) == 24h && weeks(1) == days(7) && years(1) == days(365) + hours(5) + minutes(49) + seconds(12));
static_assert(months(12) == years(1));
static_assert(!std::is_convertible_v<milliseconds, seconds> && std::is_convertible_v<seconds, milliseconds>);
static_assert(std::is_convertible_v<milliseconds, duration<double>>);
static_assert(!std::is_constructible_v<seconds, double> && std::is_constructible_v<duration<double>, int>);
static_assert(treat_as_floating_point_v<double> && !treat_as_floating_point_v<int>);
static_assert(duration_values<int>::max() == 0x7FFFFFFF && seconds::zero().count() == 0);
static_assert(is_clock_v<system_clock> && is_clock_v<steady_clock> && is_clock_v<utc_clock> && !is_clock_v<int>);
static_assert(is_clock_v<file_clock> && is_clock_v<tai_clock> && is_clock_v<gps_clock> && is_clock<high_resolution_clock>::value);
static_assert(steady_clock::is_steady && !system_clock::is_steady);

RTCPP_TEST(ChronoDuration)
{
    seconds Value(5);

    Value += seconds(3);
    Value -= seconds(1);
    Value *= 2;
    Value /= 7;
    RTCPP_CHECK(Value == seconds(2));
    Value %= seconds(2);
    RTCPP_CHECK(Value == seconds::zero());
    ++Value;
    Value++;
    --Value;
    RTCPP_CHECK(Value.count() == 1);
    RTCPP_CHECK((-Value).count() == -1 && (+Value).count() == 1);

    duration<double> Fraction = 1500ms;
    RTCPP_CHECK(Fraction.count() == 1.5);
    RTCPP_CHECK((2.5s).count() == 2.5L);
    RTCPP_CHECK(duration_cast<milliseconds>(Fraction) == 1500ms);
    RTCPP_CHECK(floor<seconds>(duration<double>(-0.5)) == seconds(-1));
    RTCPP_CHECK(ceil<seconds>(duration<double>(0.25)) == seconds(1));
    RTCPP_CHECK(1ns + 1us + 1ms == nanoseconds(1001001));
    RTCPP_CHECK(seconds::max().count() == 0x7FFFFFFFFFFFFFFFLL);
    RTCPP_CHECK(duration_cast<hours>(1.5h).count() == 1 && (0.5min).count() == 0.5L);
}

RTCPP_TEST(ChronoTimePoint)
{
    sys_seconds Start(seconds(100));
    sys_time<milliseconds> Later = Start + 1500ms;

    RTCPP_CHECK(Later.time_since_epoch() == 101500ms);
    RTCPP_CHECK(Later - Start == 1500ms);
    RTCPP_CHECK(Later > Start && Start < Later && Start <= Start && (Later <=> Start) > 0);
    RTCPP_CHECK(time_point_cast<seconds>(Later) == sys_seconds(seconds(101)));
    RTCPP_CHECK(floor<seconds>(sys_time<milliseconds>(-1500ms)).time_since_epoch() == seconds(-2));
    RTCPP_CHECK(ceil<seconds>(Later).time_since_epoch() == seconds(102));
    RTCPP_CHECK(round<seconds>(Later).time_since_epoch() == seconds(102));
    Later -= 500ms;
    ++Later;
    RTCPP_CHECK(Later.time_since_epoch() == 101001ms);
    RTCPP_CHECK(sys_days::max().time_since_epoch() == days::max());
    RTCPP_CHECK((2s + Start).time_since_epoch() == 102s && (Start - 2s).time_since_epoch() == 98s);
}

RTCPP_TEST(ChronoClocks)
{
    system_clock::time_point Now = system_clock::now();
    std::time_t Converted = system_clock::to_time_t(Now);
    std::time_t Crt = std::time(nullptr);

    RTCPP_CHECK(Converted >= Crt - 2 && Converted <= Crt + 2);
    RTCPP_CHECK(system_clock::from_time_t(Converted) <= Now);
    RTCPP_CHECK(Now.time_since_epoch() > seconds(1700000000));

    steady_clock::time_point First = steady_clock::now();
    steady_clock::time_point Second = steady_clock::now();
    RTCPP_CHECK(Second >= First && First.time_since_epoch() > nanoseconds::zero());
    RTCPP_CHECK(high_resolution_clock::now() >= Second);

    /* The file clock and the system clock read the same source */
    file_clock::time_point File = file_clock::now();
    auto Back = file_clock::to_sys(File);
    RTCPP_CHECK(Back >= Now && Back - Now < seconds(5));
    RTCPP_CHECK(file_clock::from_sys(sys_days(days(0))).time_since_epoch() == seconds(11644473600LL));
    RTCPP_CHECK(clock_cast<system_clock>(file_time<seconds>(seconds(11644473600LL))) == sys_seconds(seconds(0)));

    auto Utc = utc_clock::now();
    RTCPP_CHECK(Utc.time_since_epoch() - Now.time_since_epoch() >= seconds(27));
    RTCPP_CHECK(tai_clock::now() > tai_seconds(seconds(0)) && gps_clock::now() > gps_seconds(seconds(0)));
}

RTCPP_TEST(ChronoLeapSeconds)
{
    sys_seconds NewYear2017 = sys_days(2017y / January / 1);
    utc_seconds Utc = utc_clock::from_sys(NewYear2017);

    /* 27 leap seconds through 2016-12-31 */
    RTCPP_CHECK(Utc.time_since_epoch() - NewYear2017.time_since_epoch() == seconds(27));
    RTCPP_CHECK(utc_clock::from_sys(NewYear2017 - seconds(1)).time_since_epoch() - (NewYear2017 - seconds(1)).time_since_epoch() == seconds(26));
    RTCPP_CHECK(utc_clock::from_sys(sys_days(1972y / June / 30)).time_since_epoch() == sys_days(1972y / June / 30).time_since_epoch());

    /* The inserted second itself */
    utc_seconds Leap = Utc - seconds(1);
    leap_second_info Info = get_leap_second_info(Leap);
    RTCPP_CHECK(Info.is_leap_second && Info.elapsed == seconds(27));
    Info = get_leap_second_info(Utc);
    RTCPP_CHECK(!Info.is_leap_second && Info.elapsed == seconds(27));
    Info = get_leap_second_info(Leap - seconds(1));
    RTCPP_CHECK(!Info.is_leap_second && Info.elapsed == seconds(26));

    RTCPP_CHECK(utc_clock::to_sys(Utc) == NewYear2017);
    RTCPP_CHECK(utc_clock::to_sys(Leap) == NewYear2017 - seconds(1));
    utc_time<milliseconds> Inside = Leap + 500ms;
    RTCPP_CHECK(utc_clock::to_sys(Inside) == NewYear2017 - milliseconds(1));
    RTCPP_CHECK(utc_clock::to_sys(Leap - seconds(1)) == NewYear2017 - seconds(1));

    /* Round trips around every insertion */
    bool RoundTrip = true;
    for (int Index = 0; Index < 27; Index++)
    {
        sys_seconds Date = std::chrono::_Rt_leap_second_at(Index).date();
        for (int Offset = -2; Offset <= 2; Offset++)
        {
            sys_seconds Moment = Date + seconds(Offset);
            if (utc_clock::to_sys(utc_clock::from_sys(Moment)) != Moment)
                RoundTrip = false;
        }
    }
    RTCPP_CHECK(RoundTrip);

    leap_second First = std::chrono::_Rt_leap_second_at(0);
    RTCPP_CHECK(First.date() == sys_days(1972y / July / 1) && First.value() == seconds(1));
    RTCPP_CHECK(First < std::chrono::_Rt_leap_second_at(1) && First == sys_days(1972y / July / 1));
    RTCPP_CHECK(First < sys_days(1972y / July / 2) && sys_days(1972y / June / 2) < First);
    RTCPP_CHECK(std::chrono::_Rt_leap_second_at(26).date() == sys_days(2017y / January / 1));

    /* TAI is 37 seconds ahead of UTC since 2017, GPS 18 */
    auto Tai = clock_cast<tai_clock>(NewYear2017);
    RTCPP_CHECK(Tai.time_since_epoch() == NewYear2017.time_since_epoch() + seconds(378691200) + seconds(37));
    auto Gps = clock_cast<gps_clock>(NewYear2017);
    RTCPP_CHECK(Gps.time_since_epoch() == NewYear2017.time_since_epoch() - sys_days(1980y / January / 6).time_since_epoch() + seconds(18));
    RTCPP_CHECK(clock_cast<system_clock>(Tai) == NewYear2017 && clock_cast<system_clock>(Gps) == NewYear2017);
    RTCPP_CHECK(clock_cast<gps_clock>(Tai) == Gps && clock_cast<utc_clock>(Gps) == Utc);
    RTCPP_CHECK(clock_cast<gps_clock>(sys_days(1980y / January / 6)).time_since_epoch() == seconds(0));
    RTCPP_CHECK(clock_cast<utc_clock>(Utc) == Utc && clock_cast<system_clock>(NewYear2017) == NewYear2017);
    RTCPP_CHECK(clock_cast<file_clock>(Tai) == file_clock::from_sys(NewYear2017));
    RTCPP_CHECK(clock_cast<tai_clock>(Tai) == Tai);
}

/* Calendar */
static_assert(2024y.is_leap() && !2023y.is_leap() && 2000y.is_leap() && !1900y.is_leap());
static_assert(sys_days(1970y / January / 1).time_since_epoch() == days(0));
static_assert(sys_days(2000y / March / 1).time_since_epoch() == days(11017));
static_assert(year_month_day(sys_days(days(-1))) == 1969y / December / 31);
static_assert(year_month_day(sys_days(days(19723))) == 2024y / January / 1);
static_assert(weekday(sys_days(1970y / January / 1)) == Thursday);
static_assert(weekday(sys_days(days(-1))) == Wednesday);
static_assert(weekday(7) == Sunday && Sunday.iso_encoding() == 7 && Monday.c_encoding() == 1);
static_assert(Saturday + days(1) == Sunday && Sunday - days(1) == Saturday && Sunday - Monday == days(6));
static_assert(January - months(1) == December && December + months(1) == January && January - February == months(11));
static_assert(day(31) - day(1) == days(30) && day(5) + days(3) == day(8));
static_assert(year(2020) - year(2000) == years(20));
static_assert((2024y / February / last).day() == day(29) && (2023y / February / last).day() == day(28));
static_assert((2024y / April / last).day() == day(30));
static_assert(!(2023y / February / 29).ok() && (2024y / February / 29).ok() && (February / 29).ok() && !(April / 31).ok());
static_assert(year_month_day(2024y / February / last) == 2024y / February / 29);
static_assert(2024y / January / 31 + months(1) == 2024y / February / 31);
static_assert(2024y / November / 3 + months(3) == 2025y / February / 3);
static_assert(2024y / March / 3 - months(15) == 2022y / December / 3);
static_assert(2024y / February / 29 + years(1) == 2025y / February / 29);
static_assert((2024y / March) - (2023y / May) == months(10));
static_assert(2024y / March < 2024y / April && 2023y / December / 31 < 2024y / January / 1);
static_assert(sys_days(2024y / November / Thursday[4]) == sys_days(2024y / November / 28));
static_assert(sys_days(2024y / May / Monday[last]) == sys_days(2024y / May / 27));
static_assert(year_month_weekday(sys_days(2024y / November / 28)) == 2024y / November / Thursday[4]);
static_assert((2024y / February / Thursday[5]).ok() && !(2023y / February / Thursday[5]).ok());
static_assert(!(2024y / February / Thursday[0]).ok() && !(2024y / February / Thursday[6]).ok());
static_assert(month_day_last(February) == February / last && last / 2 == February / last);
static_assert(Monday[2] == weekday_indexed(Monday, 2) && Monday[last] == weekday_last(Monday));
static_assert((March / Monday[2]).ok() && !(month(13) / Monday[2]).ok());
static_assert(2024 / (May / 4) == 2024y / May / 4 && (May / 4) / 2024 == 2024y / May / 4 && 4d / May / 2024 == 2024y / May / 4);
static_assert(May / 4d == month_day(May, 4d) && 5 / 4d == May / 4d && 4d / 5 == May / 4d);
static_assert(year_month_day_last(2024y, month_day_last(February)) == 2024y / February / last);
static_assert(2024 / (February / last) == (February / last) / 2024 && last / February == February / last);
static_assert((2024y / February / last + months(1)).day() == day(31));
static_assert(sys_days(2024y / February / last) == sys_days(2024y / February / 29));
static_assert(2024y / February / Monday[last] + years(1) == 2025y / February / Monday[last]);
static_assert(2024 / (February / Monday[last]) == 2024y / February / Monday[last]);
static_assert((February / Monday[2]) / 2024 == 2024y / February / Monday[2]);
static_assert(sys_days(2024y / May / 0) == sys_days(2024y / April / 30));
static_assert(year::min() == year(-32767) && !year(-32768).ok() && year(-32767).ok());
static_assert(sys_days(year(-4713) / November / 24).time_since_epoch() == days(-2440588));

/* A months overload must not steal arguments that also convert to years */
using Decades = duration<int, std::ratio_multiply<std::ratio<10>, years::period>>;
static_assert(2020y / January / 1 + Decades(1) == 2030y / January / 1);
static_assert(2020y / January + Decades(1) == 2030y / January);

RTCPP_TEST(ChronoCalendar)
{
    /* Every day across several eras round trips through year_month_day */
    bool RoundTrip = true;
    int Expected = -800000;
    weekday Week = weekday(sys_days(days(Expected)));
    for (sys_days Day = sys_days(days(-800000)); Day < sys_days(days(800000)); Day += days(1))
    {
        year_month_day Date(Day);
        if (!Date.ok() || sys_days(Date) != Day || Day.time_since_epoch().count() != Expected || weekday(Day) != Week)
            RoundTrip = false;
        Expected++;
        Week++;
    }
    RTCPP_CHECK(RoundTrip);

    year_month_day Date = 2024y / January / 31;
    Date += months(1);
    RTCPP_CHECK(!Date.ok() && Date.month() == February);
    Date -= years(1);
    RTCPP_CHECK(Date.year() == 2023y);

    year_month Month = 2024y / December;
    Month += months(1);
    RTCPP_CHECK(Month == 2025y / January);
    Month -= years(5);
    RTCPP_CHECK(Month.year() == 2020y);

    day Day(30);
    Day += days(1);
    Day++;
    RTCPP_CHECK(Day == 32d && !Day.ok());
    month Mon = December;
    Mon++;
    RTCPP_CHECK(Mon == January);
    --Mon;
    RTCPP_CHECK(Mon == December);
    weekday Week2 = Saturday;
    Week2 += days(9);
    RTCPP_CHECK(Week2 == Monday);

    year_month_weekday_last Last = 2024y / February / Friday[last];
    Last += months(1);
    RTCPP_CHECK(sys_days(Last) == sys_days(2024y / March / 29));
    RTCPP_CHECK(local_days(2024y / March / 29).time_since_epoch() == sys_days(2024y / March / 29).time_since_epoch());
    RTCPP_CHECK(year_month_day(local_days(days(0))) == 1970y / January / 1);
}

RTCPP_TEST(ChronoHhMmSs)
{
    hh_mm_ss<milliseconds> Time(-(1h + 2min + 3s + 45ms));

    RTCPP_CHECK(Time.is_negative() && Time.hours() == 1h && Time.minutes() == 2min && Time.seconds() == 3s);
    RTCPP_CHECK(Time.subseconds() == 45ms && Time.to_duration() == -(1h + 2min + 3s + 45ms));
    static_assert(hh_mm_ss<milliseconds>::fractional_width == 3);
    static_assert(hh_mm_ss<seconds>::fractional_width == 0);
    static_assert(hh_mm_ss<duration<int, std::ratio<1, 4>>>::fractional_width == 2);
    static_assert(hh_mm_ss<duration<int, std::ratio<1, 3>>>::fractional_width == 6);
    static_assert(hh_mm_ss<nanoseconds>::fractional_width == 9);
    static_assert(std::is_same_v<hh_mm_ss<minutes>::precision, seconds>);
    static_assert(hh_mm_ss<minutes>(minutes(125)).hours() == hours(2));

    hh_mm_ss<duration<int, std::ratio<1, 3>>> Third(duration<int, std::ratio<1, 3>>(4));
    RTCPP_CHECK(Third.seconds() == 1s && Third.subseconds() == microseconds(333333));

    hh_mm_ss<duration<double>> Floating(duration<double>(3661.25));
    RTCPP_CHECK(Floating.hours() == 1h && Floating.minutes() == 1min && Floating.seconds() == 1s);
    RTCPP_CHECK(Floating.subseconds().count() == 0.25);

    RTCPP_CHECK(is_am(0h) && is_am(11h) && !is_am(12h) && is_pm(12h) && is_pm(23h) && !is_pm(24h));
    RTCPP_CHECK(make12(0h) == 12h && make12(13h) == 1h && make12(12h) == 12h && make12(5h) == 5h);
    RTCPP_CHECK(make24(12h, false) == 0h && make24(12h, true) == 12h && make24(1h, true) == 13h && make24(7h, false) == 7h);
}
