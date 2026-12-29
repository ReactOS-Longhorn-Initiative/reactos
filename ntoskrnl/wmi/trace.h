/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Event trace sessions, private definitions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <wmitrace.h>
#include <wmitracectl.h>

#define TAG_WMI_TRACE 'TimW'

#define WMIP_MAX_TRACE_SESSIONS 64

/* The first two sessions have fixed users, the kernel and the GlobalLogger */
#define WMIP_KERNEL_SESSION_ID 0
#define WMIP_GLOBAL_SESSION_ID 1
#define WMIP_FIRST_SESSION_ID 2

#define WMIP_SESSION_ID_FROM_HANDLE(Handle) \
    (((USHORT)(Handle) == WMI_KERNEL_SESSION_HANDLE) ? WMIP_KERNEL_SESSION_ID : (USHORT)(Handle))

typedef enum _WMI_CLOCK_TYPE
{
    WMICT_DEFAULT,
    WMICT_SYSTEMTIME,
    WMICT_PERFCOUNTER,
    WMICT_PROCESS,
    WMICT_THREAD,
    WMICT_CPUCYCLE
} WMI_CLOCK_TYPE;

/* What the control functions ask of the thread of a session */
#define WMIP_TRACE_REQUEST_FLUSH 1
#define WMIP_TRACE_REQUEST_NEW_FILE 2

/* Tracks a buffer, the buffer itself can be paged */
typedef struct _WMIP_TRACE_BUFFER
{
    LIST_ENTRY ListEntry;
    PWMI_TRACE_BUFFER Data;
    ULONG UsedSize;
    ULONG Processor;

    /* The events that still are copied to this buffer */
    volatile LONG WriterCount;
} WMIP_TRACE_BUFFER, *PWMIP_TRACE_BUFFER;

typedef struct _WMIP_TRACE_SESSION
{
    ULONG Id;
    GUID InstanceGuid;
    UNICODE_STRING Name;
    ULONG Mode;
    ULONG EnableFlags;

    /* Zero as soon as the session stops */
    volatile LONG IsCollecting;
    BOOLEAN HasEnded;

    ULONG ClockType;
    LARGE_INTEGER StartTime;
    LARGE_INTEGER StartClock;

    /* Taken at HIGH_LEVEL, events can come from anywhere */
    KSPIN_LOCK BufferLock;
    LIST_ENTRY FreeBuffers;
    LIST_ENTRY FullBuffers;
    PWMIP_TRACE_BUFFER CurrentBuffers[MAXIMUM_PROCESSORS];
    POOL_TYPE PoolType;
    ULONG BufferSize;
    ULONG MinimumBuffers;
    ULONG MaximumBuffers;
    ULONG BufferCount;
    ULONG FreeCount;

    volatile LONG EventsLost;
    ULONG BuffersWritten;
    ULONG LogBuffersLost;
    ULONG RealTimeBuffersLost;
    ULONG RealTimeBuffersSent;

    volatile LONG LocalSequence;
    volatile LONG *Sequence;

    /* Only the session thread uses the file once it runs */
    HANDLE FileHandle;
    UNICODE_STRING FileName;
    UNICODE_STRING FilePattern;
    UNICODE_STRING NewFileName;
    ULONG FileCounter;
    ULONG BuffersInFile;
    LARGE_INTEGER FileOffset;
    ULONG MaximumFileSize;
    SECURITY_CLIENT_CONTEXT Client;
    BOOLEAN HasClient;

    PETHREAD Thread;
    ULONG FlushTimer;
    ULONG AgeLimit;

    /* Held by whoever controls the session, the thread answers with DoneEvent and Status */
    KMUTEX ControlMutex;
    volatile LONG Requests;
    KEVENT WakeEvent;
    KEVENT DoneEvent;
    KDPC WakeDpc;
    NTSTATUS Status;
} WMIP_TRACE_SESSION, *PWMIP_TRACE_SESSION;

/* The number of sessions that can get the events of a provider at the same time */
#define WMIP_MAX_PROVIDER_SESSIONS 8

typedef struct _WMIP_TRACE_REGISTRATION *PWMIP_TRACE_REGISTRATION;

/* Exists while the provider is on or registered. Protected by the event control lock */
typedef struct _WMIP_TRACE_PROVIDER
{
    LIST_ENTRY ListEntry;
    GUID Guid;

    /* The same GUID can stand for a provider of events and for a receiver of messages */
    BOOLEAN IsForMessages;
    BOOLEAN IsPermanent;
    LIST_ENTRY Registrations;

    /* Whoever writes an event reads these without the lock */
    TRACE_ENABLE_INFO Sessions[WMIP_MAX_PROVIDER_SESSIONS];
    TRACE_ENABLE_INFO Combined;

    /* What the last session asked for, the only thing that classic providers know */
    TRACE_ENABLE_INFO Last;
} WMIP_TRACE_PROVIDER, *PWMIP_TRACE_PROVIDER;

/* Collects the instances of a provider. Used counts on even if the buffer is full */
typedef struct _WMIP_PROVIDER_REPORT
{
    PUCHAR Buffer;
    ULONG Size;
    ULONG Used;
    ULONG InstanceCount;
    PTRACE_PROVIDER_INSTANCE_INFO LastInstance;
} WMIP_PROVIDER_REPORT, *PWMIP_PROVIDER_REPORT;

/* trace.c */

VOID
NTAPI
WmipInitializeTracing(VOID);

VOID
NTAPI
WmipStopAllSessions(VOID);

_IRQL_requires_max_(HIGH_LEVEL)
PWMIP_TRACE_SESSION
NTAPI
WmipReferenceSession(
    _In_ ULONG SessionId);

_IRQL_requires_max_(HIGH_LEVEL)
VOID
NTAPI
WmipDereferenceSession(
    _In_ PWMIP_TRACE_SESSION Session);

PWMIP_TRACE_SESSION
NTAPI
WmipFindSessionByName(
    _In_ PCUNICODE_STRING Name);

BOOLEAN
NTAPI
WmipIsSessionGuid(
    _In_ LPCGUID Guid);

NTSTATUS
NTAPI
WmipCaptureTraceString(
    _In_ PCUNICODE_STRING Source,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PUNICODE_STRING String);

NTSTATUS
NTAPI
WmipCheckTraceAccess(
    _In_ LPCGUID Guid,
    _In_ ACCESS_MASK DesiredAccess);

VOID
NTAPI
WmipEndSession(
    _Inout_ PWMIP_TRACE_SESSION Session);

NTSTATUS
NTAPI
WmipControlSession(
    _In_ ULONG IoControlCode,
    _Inout_ PWMI_TRACE_SESSION_INFO Info);

NTSTATUS
NTAPI
WmipHandleSessionRequest(
    _In_ ULONG IoControlCode,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength);

/* tracebuf.c */

ULONG
NTAPI
WmipGetBufferLimit(
    _In_ PWMIP_TRACE_SESSION Session);

NTSTATUS
NTAPI
WmipCreateTraceBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session);

VOID
NTAPI
WmipDeleteTraceBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session);

_IRQL_requires_max_(HIGH_LEVEL)
VOID
NTAPI
WmipWakeSession(
    _Inout_ PWMIP_TRACE_SESSION Session);

VOID
NTAPI
WmipSelectTraceClock(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG ClockType);

LONGLONG
NTAPI
WmipReadTraceClock(
    _In_ ULONG ClockType);

_IRQL_requires_max_(HIGH_LEVEL)
_Success_(return != NULL)
PVOID
NTAPI
WmipReserveEvent(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG Size,
    _Outptr_ PWMIP_TRACE_BUFFER *Buffer,
    _Out_ PLARGE_INTEGER TimeStamp);

_IRQL_requires_max_(HIGH_LEVEL)
VOID
NTAPI
WmipFinishEvent(
    _Inout_ PWMIP_TRACE_BUFFER Buffer);

NTSTATUS
NTAPI
WmipOpenTraceFile(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ BOOLEAN Impersonate);

NTSTATUS
NTAPI
WmipMakeTraceFileName(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _Out_ PUNICODE_STRING FileName);

KSTART_ROUTINE WmipSessionThread;

/* traceev.c */

NTSTATUS
NTAPI
WmipWriteEvent(
    _In_ TRACEHANDLE TraceHandle,
    _In_ PWNODE_HEADER Wnode,
    _In_ KPROCESSOR_MODE AccessMode);

VOID
NTAPI
WmipDescribeClassicProviders(
    _In_ LPCGUID Guid,
    _In_opt_ PWMIP_TRACE_PROVIDER Provider,
    _Inout_ PWMIP_PROVIDER_REPORT Report);

/* tracekrnl.c */

VOID
NTAPI
WmipInitializeSystemEvents(VOID);

NTSTATUS
NTAPI
WmipWriteMark(
    _In_reads_bytes_(Size) PWMI_TRACE_MARK Mark,
    _In_ ULONG Size,
    _In_ KPROCESSOR_MODE AccessMode);

VOID
NTAPI
WmipClearSystemFlags(VOID);

_Requires_lock_held_(Session->ControlMutex)
VOID
NTAPI
WmipSetSystemFlags(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG NewFlags);

/* tracereg.c */

NTSTATUS
NTAPI
WmipInitializeRegistrations(VOID);

ULONG
NTAPI
WmipSendProviderSettings(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ UCHAR SessionMask,
    _In_opt_ LPCGUID SecureSession);

NTSTATUS
NTAPI
WmipAddTraceProvider(
    _Inout_ PWMI_TRACE_ADD_PROVIDER_REQUEST Request);

VOID
NTAPI
WmipDescribeRegistrations(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _Inout_ PWMIP_PROVIDER_REPORT Report);

NTSTATUS
NTAPI
WmipReferenceRegistration(
    _In_ HANDLE Handle,
    _In_ KPROCESSOR_MODE AccessMode,
    _Outptr_ PVOID *Object,
    _Outptr_ PWMIP_TRACE_PROVIDER *Provider,
    _Out_ PUCHAR SessionMask);

NTSTATUS
NTAPI
WmipSendTraceMessage(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message);

NTSTATUS
NTAPI
WmipGetTraceMessage(
    _Out_writes_bytes_to_(BufferSize, *ReturnSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize);

NTSTATUS
NTAPI
WmipSendTraceReply(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message);

NTSTATUS
NTAPI
WmipGetTraceReply(
    _In_ HANDLE Handle,
    _Out_writes_bytes_to_(BufferSize, *ReturnSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize);

/* tracectl.c */

BOOLEAN
NTAPI
WmipIsSecurityProcess(VOID);

/* traceprov.c */

VOID
NTAPI
WmipInitializeTraceProviders(VOID);

BOOLEAN
NTAPI
WmipIsSecurityProvider(
    _In_ LPCGUID Guid);

PWMIP_TRACE_PROVIDER
NTAPI
WmipGetSecurityProvider(VOID);

PWMIP_TRACE_PROVIDER
NTAPI
WmipGetProvider(
    _In_ LPCGUID Guid,
    _In_ BOOLEAN IsForMessages,
    _In_ BOOLEAN Create);

VOID
NTAPI
WmipReleaseProvider(
    _In_ PWMIP_TRACE_PROVIDER Provider);

VOID
NTAPI
WmipFillProviderSettings(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message);

NTSTATUS
NTAPI
WmipSwitchTraceProvider(
    _Inout_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ BOOLEAN IsClassic);

VOID
NTAPI
WmipReportInstance(
    _Inout_ PWMIP_PROVIDER_REPORT Report,
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_ ULONG Flags,
    _In_ ULONG ProcessId,
    _In_ UCHAR SessionMask);

VOID
NTAPI
WmipReportClassicInstance(
    _Inout_ PWMIP_PROVIDER_REPORT Report,
    _In_opt_ PWMIP_TRACE_PROVIDER Provider,
    _In_ ULONG Flags,
    _In_ ULONG ProcessId);

NTSTATUS
NTAPI
WmipDescribeTraceProvider(
    _In_ LPCGUID Guid,
    _Out_writes_bytes_(Size) PVOID Buffer,
    _In_ ULONG Size,
    _Out_ PULONG ReturnSize);

TRACEHANDLE
NTAPI
WmipGetProviderTraceHandle(
    _In_ LPCGUID Guid);

NTSTATUS
NTAPI
WmipEnableTraceProvider(
    _In_ PWMI_ENABLE_TRACE_PROVIDER Request,
    _In_ ULONG InputLength,
    _Out_ PULONG OutputLength);

VOID
NTAPI
WmipDisableSessionProviders(
    _In_ PWMIP_TRACE_SESSION Session);

VOID
NTAPI
WmipListTraceProviders(
    _Inout_ PWMI_GUID_LIST List,
    _In_ ULONG MaximumCount);
