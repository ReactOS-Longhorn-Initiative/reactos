/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Runs every registered ReactRTCPP test and reports failures
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <cstdio>
#include <cstring>
#include "rtcpptest.h"

static RTCPP_TEST_ENTRY *RtcppFirstTest;
static int RtcppFailures;
static int RtcppChecks;
static const char *RtcppCurrentTest;

void
RtcppRegisterTest(
    RTCPP_TEST_ENTRY *Entry)
{
    Entry->Next = RtcppFirstTest;
    RtcppFirstTest = Entry;
}

void
RtcppCheck(
    bool Passed,
    const char *Expression,
    const char *File,
    int Line)
{
    RtcppChecks++;
    if (Passed)
        return;

    RtcppFailures++;
    printf("FAIL %s: %s (%s:%d)\n", RtcppCurrentTest, Expression, File, Line);
}

/* Optional argument: run only tests whose name contains it */
int
main(
    int argc,
    char **argv)
{
    const char *Filter = argc > 1 ? argv[1] : nullptr;
    int Tests = 0;

    for (RTCPP_TEST_ENTRY *Entry = RtcppFirstTest; Entry; Entry = Entry->Next)
    {
        if (Filter && !strstr(Entry->Name, Filter))
            continue;

        RtcppCurrentTest = Entry->Name;
        Entry->Routine();
        Tests++;
    }

    printf("%d tests, %d checks, %d failures\n", Tests, RtcppChecks, RtcppFailures);
    return RtcppFailures ? 1 : 0;
}
