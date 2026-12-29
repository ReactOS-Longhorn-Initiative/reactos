/*
 * PROJECT:     ReactOS SDK
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     What NtTraceControl and the event providers of Vista exchange with the kernel
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <wmitrace.h>
#include <evntcons.h>

/* The functions of NtTraceControl */
#define WMI_TRACE_START_SESSION 1
#define WMI_TRACE_STOP_SESSION 2
#define WMI_TRACE_QUERY_SESSION 3
#define WMI_TRACE_UPDATE_SESSION 4
#define WMI_TRACE_FLUSH_SESSION 5
#define WMI_TRACE_CONNECT_CONSUMER 11
#define WMI_TRACE_CREATE_ACTIVITY 12
#define WMI_TRACE_SWITCH_SCENARIO 13
#define WMI_TRACE_DISCONNECT_CONSUMER 14
#define WMI_TRACE_ADD_PROVIDER 15
#define WMI_TRACE_GET_MESSAGE 16
#define WMI_TRACE_SEND_MESSAGE 17
#define WMI_TRACE_SEND_REPLY 18
#define WMI_TRACE_GET_REPLY 19
#define WMI_TRACE_UPDATE_SCENARIOS 20
#define WMI_TRACE_LIST_GUIDS 21
#define WMI_TRACE_DESCRIBE_GUID 22
#define WMI_TRACE_LIST_GUID_SETTINGS 23
#define WMI_TRACE_SET_SECURITY_PROCESS 24

/* The kinds of messages, a provider only gets the ones that it registered for */
#define WMI_TRACE_MESSAGE_NO_REPLY 1
#define WMI_TRACE_MESSAGE_ENABLE 3
#define WMI_TRACE_MESSAGE_PRIVATE_SESSION 4

/* The kinds of providers that write events, all others only get messages */
#define WMI_TRACE_PROVIDER_CLASSIC 2
#define WMI_TRACE_PROVIDER_MANIFEST 3

#define WMI_TRACE_MAX_MESSAGE_SIZE 0x10000

/* The number of answers to a message that a provider can owe at a time */
#define WMI_TRACE_MAX_REPLIES 4

/* The session of an application instead of the kernel */
#define WMI_TRACE_PRIVATE_SESSION 0x8000

/* Starts everything that is sent to a provider, and the answers */
typedef struct _WMI_TRACE_MESSAGE_HEADER
{
    ULONG Type;
    ULONG Size;
    ULONG Reserved;
    UCHAR WantsReply;
    UCHAR Reserved2[3];
    union
    {
        /* The answer belongs to this slot of the provider */
        ULONG ReplySlot;
        ULONG Timeout;
    };

    /* How many providers got the message. For a provider, its place among them */
    ULONG ReceiverCount;
    union
    {
        /* From the kernel to a provider, its place in the list of the application */
        ULONG ProviderIndex;

        /* From a provider to the kernel, the provider that answers. For a sender, the answers */
        ULONG64 Handle;
    };

    /* 0 for all processes */
    ULONG TargetProcessId;
    ULONG SourceProcessId;
    GUID TargetGuid;
    GUID SourceGuid;
} WMI_TRACE_MESSAGE_HEADER, *PWMI_TRACE_MESSAGE_HEADER;

C_ASSERT(sizeof(WMI_TRACE_MESSAGE_HEADER) == 72);

/* Tells a provider what to write, the data of a filter can follow */
typedef struct _WMI_TRACE_ENABLE_MESSAGE
{
    WMI_TRACE_MESSAGE_HEADER Header;

    /* From one session for the kernel, from all of them together for a provider */
    TRACE_ENABLE_INFO Settings;

    /* The last session that turned the provider on or off, the only one for classic providers */
    struct
    {
        USHORT SessionId;
        UCHAR Level;
        UCHAR IsPrivate;
        ULONG Flags;
        ULONG IsEnabled;
    } Classic;
    ULONG FilterType;
} WMI_TRACE_ENABLE_MESSAGE, *PWMI_TRACE_ENABLE_MESSAGE;

C_ASSERT(sizeof(WMI_TRACE_ENABLE_MESSAGE) == 120);

typedef struct _WMI_TRACE_ADD_PROVIDER_REQUEST
{
    GUID Guid;
    ULONG Type;
    ULONG ProviderIndex;

    /* The result, along with what the provider is set to */
    ULONG64 Handle;

    /* Waits for the messages of the process. Only used if ntdll doesn't export its own */
    ULONG64 ThreadRoutine;
    WMI_TRACE_ENABLE_MESSAGE Current;
} WMI_TRACE_ADD_PROVIDER_REQUEST, *PWMI_TRACE_ADD_PROVIDER_REQUEST;

C_ASSERT(sizeof(WMI_TRACE_ADD_PROVIDER_REQUEST) == 160);

/* An event that starts or ends a scenario of the diagnostic infrastructure */
typedef struct _WMI_TRACE_SCENARIO_REQUEST
{
    ULONG64 Handle;
    EVENT_DESCRIPTOR Event;
    GUID ActivityId;
    ULONG Type;
    ULONG Reserved;
} WMI_TRACE_SCENARIO_REQUEST, *PWMI_TRACE_SCENARIO_REQUEST;

C_ASSERT(sizeof(WMI_TRACE_SCENARIO_REQUEST) == 48);

#define WMI_TRACE_SCENARIO_START 10
#define WMI_TRACE_SCENARIO_END 11

/* What NtTraceEvent writes besides the classic events and messages */
#define WMI_TRACE_WRITE_PROVIDER_EVENT 3
#define WMI_TRACE_WRITE_SECURITY_EVENT 5
#define WMI_TRACE_WRITE_MARK 6

/* The kernel fills in the size, the times, the thread and the provider */
typedef struct _WMI_TRACE_EVENT_REQUEST
{
    EVENT_HEADER Header;
    ULONG HasRelatedActivityId;
    ULONG DataCount;
    ULONG64 Data;
    GUID RelatedActivityId;
} WMI_TRACE_EVENT_REQUEST, *PWMI_TRACE_EVENT_REQUEST;

C_ASSERT(sizeof(WMI_TRACE_EVENT_REQUEST) == 112);

/* Extra data between the header and the data of an event. The data is aligned to 8 bytes */
typedef struct _WMI_TRACE_EVENT_EXTENSION
{
    USHORT Size;
    USHORT Type;
    USHORT HasNext;
    USHORT DataSize;
} WMI_TRACE_EVENT_EXTENSION, *PWMI_TRACE_EVENT_EXTENSION;

C_ASSERT(sizeof(WMI_TRACE_EVENT_EXTENSION) == 8);

/* The start of a mark, the text follows */
typedef struct _WMI_TRACE_MARK
{
    ULONG Flags;
    UCHAR Text[1];
} WMI_TRACE_MARK, *PWMI_TRACE_MARK;
