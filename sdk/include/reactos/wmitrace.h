/*
 * PROJECT:     ReactOS SDK
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Event trace structures shared by the kernel, ntdll and advapi32
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <wmistr.h>

/* The low word of a trace handle selects the session, this one means the kernel session */
#define WMI_KERNEL_SESSION_HANDLE 0xFFFF

/* Clock types of a session, 0 selects the performance counter */
#define WMI_TRACE_CLOCK_PERFORMANCE 1
#define WMI_TRACE_CLOCK_SYSTEM 2
#define WMI_TRACE_CLOCK_CYCLES 3

/* Events in a buffer start at multiples of this */
#define WMI_TRACE_ALIGNMENT 8

/* What a buffer in a log file holds */
#define WMI_TRACE_BUFFER_EVENTS 0
#define WMI_TRACE_BUFFER_FILE_HEADER 4

/* Set in the last buffer that was written by a flush */
#define WMI_TRACE_BUFFER_FLUSHED 1

/* Starts each buffer, in log files as well as in real time */
typedef struct _WMI_TRACE_BUFFER
{
    /* ProviderId and HistoricalContext are the used size, ClientContext tells the processor */
    WNODE_HEADER Wnode;
    ULONG UsedSize;
    USHORT Flags;
    USHORT Type;
    LARGE_INTEGER StartTime;
    LARGE_INTEGER StartClock;
} WMI_TRACE_BUFFER, *PWMI_TRACE_BUFFER;

C_ASSERT(sizeof(WMI_TRACE_BUFFER) == 72);

/* The upper half of the first field of an event tells which header it has */
#define WMI_TRACE_IS_EVENT 0xC000
#define WMI_TRACE_IS_MESSAGE 0x9000

#define WMI_TRACE_HEADER_SYSTEM32 1
#define WMI_TRACE_HEADER_SYSTEM64 2
#define WMI_TRACE_HEADER_COMPACT32 3
#define WMI_TRACE_HEADER_COMPACT64 4
#define WMI_TRACE_HEADER_FULL32 10
#define WMI_TRACE_HEADER_INSTANCE32 11
#define WMI_TRACE_HEADER_FAILED 13
#define WMI_TRACE_HEADER_PROVIDER32 18
#define WMI_TRACE_HEADER_PROVIDER64 19
#define WMI_TRACE_HEADER_FULL64 20
#define WMI_TRACE_HEADER_INSTANCE64 21

#ifdef _WIN64
#define WMI_TRACE_HEADER_SYSTEM WMI_TRACE_HEADER_SYSTEM64
#define WMI_TRACE_HEADER_FULL WMI_TRACE_HEADER_FULL64
#define WMI_TRACE_HEADER_INSTANCE WMI_TRACE_HEADER_INSTANCE64
#define WMI_TRACE_HEADER_PROVIDER WMI_TRACE_HEADER_PROVIDER64
#else
#define WMI_TRACE_HEADER_SYSTEM WMI_TRACE_HEADER_SYSTEM32
#define WMI_TRACE_HEADER_FULL WMI_TRACE_HEADER_FULL32
#define WMI_TRACE_HEADER_INSTANCE WMI_TRACE_HEADER_INSTANCE32
#define WMI_TRACE_HEADER_PROVIDER WMI_TRACE_HEADER_PROVIDER32
#endif

#define WMI_TRACE_SYSTEM_VERSION 2

/* Groups of the system events */
#define WMI_TRACE_GROUP_FILE_HEADER 0
#define WMI_TRACE_GROUP_PROCESS 3
#define WMI_TRACE_GROUP_THREAD 5
#define WMI_TRACE_GROUP_MARK 0xF
#define WMI_TRACE_GROUP_IMAGE 0x14

/* The kernel writes its own events with this header instead of an EVENT_TRACE_HEADER */
typedef struct _WMI_TRACE_SYSTEM_EVENT
{
    USHORT Version;
    UCHAR HeaderType;
    UCHAR Marker;
    USHORT Size;
    UCHAR Type;
    UCHAR Group;
    ULONG ThreadId;
    ULONG ProcessId;
    LARGE_INTEGER TimeStamp;
    ULONG KernelTime;
    ULONG UserTime;
} WMI_TRACE_SYSTEM_EVENT, *PWMI_TRACE_SYSTEM_EVENT;

C_ASSERT(sizeof(WMI_TRACE_SYSTEM_EVENT) == 32);

/* An event of an instance starts like an EVENT_TRACE_HEADER. The GUIDs replace the RegHandles */
typedef struct _WMI_TRACE_INSTANCE_EVENT
{
    WNODE_HEADER Header;
    ULONG InstanceId;
    ULONG ParentInstanceId;
    GUID ParentGuid;
} WMI_TRACE_INSTANCE_EVENT, *PWMI_TRACE_INSTANCE_EVENT;

C_ASSERT(sizeof(WMI_TRACE_INSTANCE_EVENT) == 72);

/* Followed by the fields that Flags asks for, and the arguments */
typedef struct _WMI_TRACE_MESSAGE
{
    USHORT Size;
    USHORT Marker;
    USHORT Number;
    USHORT Flags;
} WMI_TRACE_MESSAGE, *PWMI_TRACE_MESSAGE;

/* What NtTraceEvent writes */
#define WMI_TRACE_WRITE_EVENT 1
#define WMI_TRACE_WRITE_MESSAGE 2

/* Arguments points to pairs of a pointer and a size, the last pointer is NULL */
typedef struct _WMI_TRACE_MESSAGE_REQUEST
{
    ULONG Reserved[3];
    ULONG Number;
    GUID Guid;
    ULONG Flags;
    ULONG ArgumentsSize;
    union
    {
        PVOID Arguments;
        ULONG64 Arguments64;
    };
} WMI_TRACE_MESSAGE_REQUEST, *PWMI_TRACE_MESSAGE_REQUEST;

C_ASSERT(sizeof(WMI_TRACE_MESSAGE_REQUEST) == 48);

/* An application that registered a provider gets this when a session turns it on or off */
typedef struct _WMI_TRACE_CONTROL_EVENT
{
    WNODE_HEADER Wnode;

    /* From the registration of the provider */
    ULONG64 Cookie;
    ULONG64 TraceHandle;
    ULONG Enable;
} WMI_TRACE_CONTROL_EVENT, *PWMI_TRACE_CONTROL_EVENT;

/* Used to start, stop, query, update and flush sessions */
typedef struct _WMI_TRACE_SESSION_INFO
{
    /* HistoricalContext is the trace handle, ClientContext the clock type */
    WNODE_HEADER Wnode;
    ULONG BufferSize;
    ULONG MinimumBuffers;
    ULONG MaximumBuffers;
    ULONG MaximumFileSize;
    ULONG LogFileMode;
    ULONG FlushTimer;
    ULONG EnableFlags;
    ULONG AgeLimit;
    ULONG Reserved;
    ULONG64 LogFileHandle;
    ULONG NumberOfBuffers;
    ULONG FreeBuffers;
    ULONG EventsLost;
    ULONG BuffersWritten;
    ULONG LogBuffersLost;
    ULONG RealTimeBuffersLost;
    union
    {
        HANDLE ThreadId;
        ULONG64 ThreadId64;
    };
    union
    {
        UNICODE_STRING LogFileName;
        ULONG64 LogFileName64[2];
    };
    union
    {
        UNICODE_STRING SessionName;
        ULONG64 SessionName64[2];
    };
    ULONG ConsumerCount;
    ULONG Reserved2;
    ULONG64 Extension;
} WMI_TRACE_SESSION_INFO, *PWMI_TRACE_SESSION_INFO;

C_ASSERT(sizeof(WMI_TRACE_SESSION_INFO) == 176);
