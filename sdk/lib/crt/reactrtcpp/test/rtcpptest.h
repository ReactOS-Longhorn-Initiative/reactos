/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Minimal test registration and checks for rtcpptest
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

typedef void (*PRTCPP_TEST_ROUTINE)();

struct RTCPP_TEST_ENTRY
{
    const char *Name;
    PRTCPP_TEST_ROUTINE Routine;
    RTCPP_TEST_ENTRY *Next;
};

void
RtcppRegisterTest(
    RTCPP_TEST_ENTRY *Entry);

void
RtcppCheck(
    bool Passed,
    const char *Expression,
    const char *File,
    int Line);

/* Registers at startup, so each test file only needs RTCPP_TEST blocks */
#define RTCPP_TEST(Name)                                                          \
    static void RtcppTest_##Name();                                               \
    static RTCPP_TEST_ENTRY RtcppEntry_##Name = { #Name, RtcppTest_##Name, 0 };   \
    static int RtcppRegistered_##Name = (RtcppRegisterTest(&RtcppEntry_##Name), 0); \
    static void RtcppTest_##Name()

#define RTCPP_CHECK(Expression) RtcppCheck(static_cast<bool>(Expression), #Expression, __FILE__, __LINE__)
