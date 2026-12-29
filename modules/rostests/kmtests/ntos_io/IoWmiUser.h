/*
 * PROJECT:     ReactOS kernel-mode tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Definitions shared by both parts of the WMI user mode test
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

static const GUID TestDataGuid =
    { 0x6e1f40a7, 0x92cd, 0x4b0e, { 0x8d, 0x53, 0x17, 0xf6, 0xa9, 0x2b, 0xc0, 0x64 } };
static const GUID TestEventGuid =
    { 0x6e1f40a8, 0x92cd, 0x4b0e, { 0x8d, 0x53, 0x17, 0xf6, 0xa9, 0x2b, 0xc0, 0x64 } };

#define TEST_INSTANCES 3
#define TEST_BASE_NAME L"KmtWmiUser"
#define TEST_MOF_NAME L"IoWmiUserMof"
#define TEST_VERSION 2
#define TEST_ITEM_ID 1

/* Returns the sum of all bytes, and as many bytes with the value of the sum as there were */
#define TEST_METHOD_SUM 1
/* Always fails */
#define TEST_METHOD_FAIL 2

#define TEST_VALUE(Index) (0x100 * ((Index) + 1))

/* Messages for the driver */
#define IOCTL_WRITE_EVENTS 1
#define IOCTL_GET_COUNTS 2
#define IOCTL_WRITE_REFERENCE 3
#define IOCTL_WRITE_TRACE 4

/* The trace session that the driver writes to, with the class of its events */
#define TEST_SESSION_NAME L"IoWmiUser session"
#define TEST_TRACE_DATA 0x65637274
static const GUID TestTraceGuid =
    { 0x6e1f40a9, 0x92cd, 0x4b0e, { 0x8d, 0x53, 0x17, 0xf6, 0xa9, 0x2b, 0xc0, 0x64 } };
static const GUID TestMessageGuid =
    { 0x6e1f40aa, 0x92cd, 0x4b0e, { 0x8d, 0x53, 0x17, 0xf6, 0xa9, 0x2b, 0xc0, 0x64 } };

typedef struct _TEST_WRITE_EVENTS
{
    ULONG Count;
    ULONG InstanceIndex;
    ULONG FirstValue;
    ULONG DataSize;
} TEST_WRITE_EVENTS, *PTEST_WRITE_EVENTS;

typedef struct _TEST_COUNTS
{
    LONG EventsOn;
    LONG CollectionsOn;
    ULONG Queries;
    ULONG Changes;
} TEST_COUNTS, *PTEST_COUNTS;
