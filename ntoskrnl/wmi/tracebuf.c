/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     The buffers of event trace sessions, and the thread that writes them to files
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <ntstrsafe.h>
#include <wmistr.h>
#define _WMIKM_
#include <evntrace.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

#include <mm/ARM3/miarm.h>

#define WMIP_ONE_SECOND (10 * 1000 * 1000)

/* The event that starts each log file, the session and file names follow it */
typedef struct _WMIP_FILE_HEADER
{
    WMI_TRACE_BUFFER Buffer;
    WMI_TRACE_SYSTEM_EVENT Event;
    TRACE_LOGFILE_HEADER Header;
    WCHAR Names[1];
} WMIP_FILE_HEADER, *PWMIP_FILE_HEADER;

/* Reading and writing the part before the names takes at least one sector */
#define WMIP_FILE_HEADER_SIZE FIELD_OFFSET(WMIP_FILE_HEADER, Names)

/* CLOCKS *********************************************************************/

LONGLONG
NTAPI
WmipReadTraceClock(
    _In_ ULONG ClockType)
{
    LARGE_INTEGER Time;

    if (ClockType == WMI_TRACE_CLOCK_SYSTEM)
        KeQuerySystemTime(&Time);
#if defined(_M_IX86) || defined(_M_AMD64)
    else if (ClockType == WMI_TRACE_CLOCK_CYCLES)
        Time.QuadPart = __rdtsc();
#endif
    else
        Time = KeQueryPerformanceCounter(NULL);

    return Time.QuadPart;
}

/**
 * @brief Sets the clock of a session, and the times that later relate it to the system time.
 */
VOID
NTAPI
WmipSelectTraceClock(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG ClockType)
{
    if ((ClockType != WMI_TRACE_CLOCK_SYSTEM) && (ClockType != WMI_TRACE_CLOCK_CYCLES))
        ClockType = WMI_TRACE_CLOCK_PERFORMANCE;

    Session->ClockType = ClockType;
    Session->StartClock.QuadPart = WmipReadTraceClock(ClockType);
    KeQuerySystemTime(&Session->StartTime);
}

/**
 * @brief Tells where a buffer comes from, consumers see this with each of its events.
 */
static
ULONG
WmipGetBufferContext(
    _In_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG Processor)
{
    ULONG SessionId = Session->Id ? Session->Id : WMI_KERNEL_SESSION_HANDLE;

    return (Processor & 0xFF) | (WMI_TRACE_ALIGNMENT << 8) | (SessionId << 16);
}

/* BUFFERS ********************************************************************/

static
KIRQL
WmipLockBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    KIRQL OldIrql;

    KeRaiseIrql(HIGH_LEVEL, &OldIrql);
    KxAcquireSpinLock(&Session->BufferLock);
    return OldIrql;
}

static
VOID
WmipUnlockBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ KIRQL OldIrql)
{
    KxReleaseSpinLock(&Session->BufferLock);
    KeLowerIrql(OldIrql);
}

static KDEFERRED_ROUTINE WmipWakeDpcRoutine;

static
VOID
NTAPI
WmipWakeDpcRoutine(
    _In_ PKDPC Dpc,
    _In_opt_ PVOID DeferredContext,
    _In_opt_ PVOID SystemArgument1,
    _In_opt_ PVOID SystemArgument2)
{
    PWMIP_TRACE_SESSION Session = DeferredContext;

    KeSetEvent(&Session->WakeEvent, IO_NO_INCREMENT, FALSE);
}

/**
 * @brief Has the session thread look at the buffers. Works at any IRQL.
 */
_IRQL_requires_max_(HIGH_LEVEL)
VOID
NTAPI
WmipWakeSession(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    /* At DISPATCH_LEVEL the caller may hold locks that the scheduler needs */
    if (KeGetCurrentIrql() >= DISPATCH_LEVEL)
        KeInsertQueueDpc(&Session->WakeDpc, NULL, NULL);
    else
        KeSetEvent(&Session->WakeEvent, IO_NO_INCREMENT, FALSE);
}

/**
 * @brief Allocates one more buffer, unless the session already has as many as it may.
 */
static
BOOLEAN
WmipAddTraceBuffer(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    PWMIP_TRACE_BUFFER Buffer;
    BOOLEAN IsAllowed;
    KIRQL OldIrql;

    OldIrql = WmipLockBuffers(Session);
    IsAllowed = (Session->BufferCount < Session->MaximumBuffers);
    if (IsAllowed)
        Session->BufferCount++;
    WmipUnlockBuffers(Session, OldIrql);

    if (!IsAllowed)
        return FALSE;

    Buffer = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Buffer), TAG_WMI_TRACE);
    if (Buffer)
    {
        RtlZeroMemory(Buffer, sizeof(*Buffer));
        Buffer->UsedSize = sizeof(WMI_TRACE_BUFFER);
        Buffer->Data = ExAllocatePoolWithTag(Session->PoolType,
                                             max(Session->BufferSize, PAGE_SIZE),
                                             TAG_WMI_TRACE);
        if (!Buffer->Data)
        {
            ExFreePoolWithTag(Buffer, TAG_WMI_TRACE);
            Buffer = NULL;
        }
    }

    OldIrql = WmipLockBuffers(Session);
    if (Buffer)
    {
        InsertTailList(&Session->FreeBuffers, &Buffer->ListEntry);
        Session->FreeCount++;
    }
    else
    {
        Session->BufferCount--;
    }
    WmipUnlockBuffers(Session, OldIrql);

    return Buffer != NULL;
}

/**
 * @brief Tells how many buffers a session may have, so it takes at most a tenth of the pool.
 */
ULONG
NTAPI
WmipGetBufferLimit(
    _In_ PWMIP_TRACE_SESSION Session)
{
    SIZE_T PoolSize = MmMaximumNonPagedPoolInBytes;

    if (Session->PoolType == PagedPool)
        PoolSize = MmSizeOfPagedPoolInBytes;

    return (ULONG)min(PoolSize / 10 / Session->BufferSize, MAXLONG);
}

/**
 * @brief Works out how many buffers the session gets, and allocates the first ones.
 */
NTSTATUS
NTAPI
WmipCreateTraceBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    ULONG Limit = WmipGetBufferLimit(Session);
    ULONG i;

    KeInitializeDpc(&Session->WakeDpc, WmipWakeDpcRoutine, Session);

    Session->MinimumBuffers = max(Session->MinimumBuffers, (ULONG)KeNumberProcessors + 2);
    Session->MinimumBuffers = min(Session->MinimumBuffers, Limit);
    Session->MaximumBuffers = max(Session->MaximumBuffers, (ULONG)KeNumberProcessors + 2);
    Session->MaximumBuffers = min(Session->MaximumBuffers, Limit);
    Session->MaximumBuffers = max(Session->MaximumBuffers, Session->MinimumBuffers);

    /* These sessions never write their buffers, they reuse the oldest one */
    if (Session->Mode & EVENT_TRACE_BUFFERING_MODE)
        Session->MaximumBuffers = Session->MinimumBuffers;

    for (i = 0; i < Session->MinimumBuffers; i++)
    {
        if (!WmipAddTraceBuffer(Session))
            return STATUS_NO_MEMORY;
    }

    return STATUS_SUCCESS;
}

VOID
NTAPI
WmipDeleteTraceBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    PWMIP_TRACE_BUFFER Buffer;
    PLIST_ENTRY Entry;
    ULONG i;

    for (i = 0; i < RTL_NUMBER_OF(Session->CurrentBuffers); i++)
    {
        if (Session->CurrentBuffers[i])
            InsertTailList(&Session->FreeBuffers, &Session->CurrentBuffers[i]->ListEntry);
        Session->CurrentBuffers[i] = NULL;
    }

    /* The DPC may still be on its way to wake the thread */
    KeRemoveQueueDpc(&Session->WakeDpc);
    KeFlushQueuedDpcs();

    while (!IsListEmpty(&Session->FreeBuffers) || !IsListEmpty(&Session->FullBuffers))
    {
        Entry = IsListEmpty(&Session->FreeBuffers) ? RemoveHeadList(&Session->FullBuffers) :
                                                     RemoveHeadList(&Session->FreeBuffers);
        Buffer = CONTAINING_RECORD(Entry, WMIP_TRACE_BUFFER, ListEntry);
        ExFreePoolWithTag(Buffer->Data, TAG_WMI_TRACE);
        ExFreePoolWithTag(Buffer, TAG_WMI_TRACE);
    }
}

/**
 * @brief Takes a buffer for new events. A session that only buffers gives up its oldest events.
 */
_Requires_lock_held_(Session->BufferLock)
static
PWMIP_TRACE_BUFFER
WmipTakeFreeBuffer(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    PWMIP_TRACE_BUFFER Buffer;
    PLIST_ENTRY Entry;

    if (!IsListEmpty(&Session->FreeBuffers))
    {
        Entry = RemoveHeadList(&Session->FreeBuffers);
        Session->FreeCount--;
        Buffer = CONTAINING_RECORD(Entry, WMIP_TRACE_BUFFER, ListEntry);
        Buffer->UsedSize = sizeof(WMI_TRACE_BUFFER);
        return Buffer;
    }

    if (!(Session->Mode & EVENT_TRACE_BUFFERING_MODE))
        return NULL;

    for (Entry = Session->FullBuffers.Flink;
         Entry != &Session->FullBuffers;
         Entry = Entry->Flink)
    {
        Buffer = CONTAINING_RECORD(Entry, WMIP_TRACE_BUFFER, ListEntry);
        if (!Buffer->WriterCount)
        {
            RemoveEntryList(Entry);
            Buffer->UsedSize = sizeof(WMI_TRACE_BUFFER);
            return Buffer;
        }
    }

    return NULL;
}

/**
 * @brief Finds room for an event in the buffer of this processor.
 *
 * The caller fills in the event and calls WmipFinishEvent. Events that don't fit count as lost.
 */
_IRQL_requires_max_(HIGH_LEVEL)
_Success_(return != NULL)
PVOID
NTAPI
WmipReserveEvent(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG Size,
    _Outptr_ PWMIP_TRACE_BUFFER *Buffer,
    _Out_ PLARGE_INTEGER TimeStamp)
{
    PWMIP_TRACE_BUFFER Current;
    BOOLEAN IsFull = FALSE;
    PVOID Event = NULL;
    ULONG Processor;
    KIRQL OldIrql;

    if (Size > MAXUSHORT)
        goto Lost;

    Size = ALIGN_UP_BY(Size, WMI_TRACE_ALIGNMENT);
    if (Size > min(Session->BufferSize - sizeof(WMI_TRACE_BUFFER), MAXUSHORT))
        goto Lost;

    do
    {
        OldIrql = WmipLockBuffers(Session);

        Processor = KeGetCurrentProcessorNumber();
        Current = Session->CurrentBuffers[Processor];
        if (Current && (Size > Session->BufferSize - Current->UsedSize))
        {
            InsertTailList(&Session->FullBuffers, &Current->ListEntry);
            Session->CurrentBuffers[Processor] = NULL;
            Current = NULL;
            IsFull = TRUE;
        }

        if (!Current)
        {
            Current = WmipTakeFreeBuffer(Session);
            if (Current)
                Current->Processor = Processor;
            Session->CurrentBuffers[Processor] = Current;
        }

        if (Current)
        {
            Event = (PUCHAR)Current->Data + Current->UsedSize;
            Current->UsedSize += Size;
            InterlockedIncrement(&Current->WriterCount);

            /* Taken with the lock held, so the events of a buffer are in order */
            TimeStamp->QuadPart = WmipReadTraceClock(Session->ClockType);
        }

        WmipUnlockBuffers(Session, OldIrql);
    } while (!Event &&
             (OldIrql <= ((Session->PoolType == PagedPool) ? APC_LEVEL : DISPATCH_LEVEL)) &&
             WmipAddTraceBuffer(Session));

    if (IsFull && !(Session->Mode & EVENT_TRACE_BUFFERING_MODE))
        WmipWakeSession(Session);

    if (Event)
    {
        *Buffer = Current;
        return Event;
    }

Lost:
    InterlockedIncrement(&Session->EventsLost);
    return NULL;
}

_IRQL_requires_max_(HIGH_LEVEL)
VOID
NTAPI
WmipFinishEvent(
    _Inout_ PWMIP_TRACE_BUFFER Buffer)
{
    InterlockedDecrement(&Buffer->WriterCount);
}

/**
 * @brief Moves the buffers that are in use to the full ones, except for the empty ones.
 */
static
VOID
WmipRetireCurrentBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    PWMIP_TRACE_BUFFER Buffer;
    KIRQL OldIrql;
    ULONG i;

    OldIrql = WmipLockBuffers(Session);
    for (i = 0; i < RTL_NUMBER_OF(Session->CurrentBuffers); i++)
    {
        Buffer = Session->CurrentBuffers[i];
        if (!Buffer || (Buffer->UsedSize == sizeof(WMI_TRACE_BUFFER)))
            continue;

        InsertTailList(&Session->FullBuffers, &Buffer->ListEntry);
        Session->CurrentBuffers[i] = NULL;
    }
    WmipUnlockBuffers(Session, OldIrql);
}

/**
 * @brief Takes the oldest full buffer and waits until all its events are complete.
 */
static
PWMIP_TRACE_BUFFER
WmipTakeFullBuffer(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _Out_ PBOOLEAN IsLast)
{
    PWMIP_TRACE_BUFFER Buffer = NULL;
    LARGE_INTEGER Delay;
    KIRQL OldIrql;

    OldIrql = WmipLockBuffers(Session);
    if (!IsListEmpty(&Session->FullBuffers))
    {
        Buffer = CONTAINING_RECORD(RemoveHeadList(&Session->FullBuffers),
                                   WMIP_TRACE_BUFFER,
                                   ListEntry);
    }
    *IsLast = IsListEmpty(&Session->FullBuffers);
    WmipUnlockBuffers(Session, OldIrql);

    Delay.QuadPart = -WMIP_ONE_SECOND / 100;
    while (Buffer && Buffer->WriterCount)
        KeDelayExecutionThread(KernelMode, FALSE, &Delay);

    return Buffer;
}

static
VOID
WmipReturnBuffer(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _Inout_ PWMIP_TRACE_BUFFER Buffer)
{
    KIRQL OldIrql;

    OldIrql = WmipLockBuffers(Session);
    InsertTailList(&Session->FreeBuffers, &Buffer->ListEntry);
    Session->FreeCount++;
    WmipUnlockBuffers(Session, OldIrql);
}

/* FILES **********************************************************************/

/**
 * @brief Makes the next file name of a pattern, which has to contain one %d and nothing else.
 */
NTSTATUS
NTAPI
WmipMakeTraceFileName(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _Out_ PUNICODE_STRING FileName)
{
    PCWSTR Pattern = Session->FilePattern.Buffer;
    SIZE_T Size, PrefixLength;
    PCWSTR Number;
    PWSTR Name;
    NTSTATUS Status;

    Number = wcschr(Pattern, L'%');
    if (!Number || (Number[1] != L'd') || wcschr(Number + 1, L'%'))
        return STATUS_OBJECT_NAME_INVALID;

    Size = Session->FilePattern.Length + 16 * sizeof(WCHAR);
    if (Size > UNICODE_STRING_MAX_BYTES)
        return STATUS_OBJECT_NAME_INVALID;

    Name = ExAllocatePoolWithTag(PagedPool, Size, TAG_WMI_TRACE);
    if (!Name)
        return STATUS_INSUFFICIENT_RESOURCES;

    PrefixLength = Number - Pattern;
    Status = RtlStringCbPrintfW(Name,
                                Size,
                                L"%.*ls%lu%ls",
                                (INT)PrefixLength,
                                Pattern,
                                ++Session->FileCounter,
                                Number + 2);
    if (!NT_SUCCESS(Status))
    {
        ExFreePoolWithTag(Name, TAG_WMI_TRACE);
        return Status;
    }

    RtlInitUnicodeString(FileName, Name);
    return STATUS_SUCCESS;
}

/**
 * @brief Turns a file name of an application into one for the kernel.
 */
static
NTSTATUS
WmipGetNtFileName(
    _In_ PCUNICODE_STRING FileName,
    _Out_ PUNICODE_STRING NtFileName)
{
    static const UNICODE_STRING LocalPrefix = RTL_CONSTANT_STRING(L"\\\\?\\");
    static const UNICODE_STRING SharePrefix = RTL_CONSTANT_STRING(L"\\\\");
    UNICODE_STRING Rest = *FileName;
    PCWSTR Prefix = L"\\DosDevices\\";
    ULONG Length;
    NTSTATUS Status;

    if (!FileName->Length)
        return STATUS_OBJECT_NAME_INVALID;

    if (RtlPrefixUnicodeString(&LocalPrefix, FileName, FALSE))
    {
        Rest.Buffer += LocalPrefix.Length / sizeof(WCHAR);
        Rest.Length -= LocalPrefix.Length;
    }
    else if (RtlPrefixUnicodeString(&SharePrefix, FileName, FALSE))
    {
        Prefix = L"\\DosDevices\\UNC\\";
        Rest.Buffer += SharePrefix.Length / sizeof(WCHAR);
        Rest.Length -= SharePrefix.Length;
    }

    Length = (ULONG)(wcslen(Prefix) * sizeof(WCHAR)) + Rest.Length;
    if (Length > UNICODE_STRING_MAX_BYTES)
        return STATUS_NAME_TOO_LONG;

    NtFileName->Buffer = ExAllocatePoolWithTag(PagedPool, Length, TAG_WMI_TRACE);
    if (!NtFileName->Buffer)
        return STATUS_INSUFFICIENT_RESOURCES;

    NtFileName->Length = 0;
    NtFileName->MaximumLength = (USHORT)Length;
    Status = RtlAppendUnicodeToString(NtFileName, Prefix);
    if (NT_SUCCESS(Status))
        Status = RtlAppendUnicodeStringToString(NtFileName, &Rest);

    return Status;
}

static
NTSTATUS
WmipCreateTraceFile(
    _In_ PWMIP_TRACE_SESSION Session,
    _In_ PCUNICODE_STRING FileName,
    _Out_ PHANDLE FileHandle,
    _Out_ PBOOLEAN IsNew)
{
    BOOLEAN IsAppending = !!(Session->Mode & EVENT_TRACE_FILE_MODE_APPEND);
    OBJECT_ATTRIBUTES ObjectAttributes;
    FILE_BASIC_INFORMATION BasicInfo;
    IO_STATUS_BLOCK IoStatus;
    UNICODE_STRING NtName;
    NTSTATUS Status;

    Status = WmipGetNtFileName(FileName, &NtName);
    if (!NT_SUCCESS(Status))
        return Status;

    InitializeObjectAttributes(&ObjectAttributes,
                               &NtName,
                               OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE | OBJ_FORCE_ACCESS_CHECK,
                               NULL,
                               NULL);
    Status = ZwCreateFile(FileHandle,
                          FILE_GENERIC_READ | FILE_WRITE_DATA,
                          &ObjectAttributes,
                          &IoStatus,
                          NULL,
                          FILE_ATTRIBUTE_NORMAL,
                          FILE_SHARE_READ | FILE_SHARE_DELETE,
                          IsAppending ? FILE_OPEN_IF : FILE_OVERWRITE_IF,
                          FILE_SYNCHRONOUS_IO_NONALERT | FILE_NO_INTERMEDIATE_BUFFERING,
                          NULL,
                          0);
    ExFreePoolWithTag(NtName.Buffer, TAG_WMI_TRACE);
    if (!NT_SUCCESS(Status))
        return Status;

    *IsNew = !IsAppending || (IoStatus.Information == FILE_CREATED);

    /* Nobody needs the indexing service to look at logs */
    RtlZeroMemory(&BasicInfo, sizeof(BasicInfo));
    BasicInfo.FileAttributes = FILE_ATTRIBUTE_NOT_CONTENT_INDEXED;
    ZwSetInformationFile(*FileHandle,
                         &IoStatus,
                         &BasicInfo,
                         sizeof(BasicInfo),
                         FileBasicInformation);
    return STATUS_SUCCESS;
}

static
ULONGLONG
WmipGetFileLimit(
    _In_ PWMIP_TRACE_SESSION Session)
{
    ULONG Unit = (Session->Mode & EVENT_TRACE_USE_KBYTES_FOR_SIZE) ? 1024 : 1024 * 1024;

    return (ULONGLONG)Session->MaximumFileSize * Unit;
}

/**
 * @brief Fills in the time zone the way applications know it, with SYSTEMTIME structures.
 */
static
VOID
WmipConvertZoneDate(
    _Inout_ PTIME_FIELDS Date)
{
    PUSHORT Fields = (PUSHORT)Date;
    TIME_FIELDS Old = *Date;

    Fields[0] = Old.Year;
    Fields[1] = Old.Month;
    Fields[2] = Old.Weekday;
    Fields[3] = Old.Day;
    Fields[4] = Old.Hour;
    Fields[5] = Old.Minute;
    Fields[6] = Old.Second;
    Fields[7] = Old.Milliseconds;
}

/**
 * @brief Writes the first buffer of a file, which describes the session and the computer.
 */
static
NTSTATUS
WmipWriteFileHeader(
    _In_ PWMIP_TRACE_SESSION Session,
    _In_ HANDLE FileHandle,
    _In_ PCUNICODE_STRING FileName)
{
    FILE_END_OF_FILE_INFORMATION EndOfFile;
    PTRACE_LOGFILE_HEADER Header;
    PETHREAD Thread = PsGetCurrentThread();
    PWMIP_FILE_HEADER File;
    IO_STATUS_BLOCK IoStatus;
    LARGE_INTEGER Offset;
    ULONG EventSize, UsedSize;
    PWCHAR Name;
    NTSTATUS Status;

    EventSize = WMIP_FILE_HEADER_SIZE - FIELD_OFFSET(WMIP_FILE_HEADER, Event) +
                Session->Name.Length + FileName->Length + 2 * sizeof(UNICODE_NULL);
    UsedSize = FIELD_OFFSET(WMIP_FILE_HEADER, Event) +
               ALIGN_UP_BY(EventSize, WMI_TRACE_ALIGNMENT);
    if ((UsedSize > Session->BufferSize) || (EventSize > MAXUSHORT))
        return STATUS_NO_MEMORY;

    File = ExAllocatePoolWithTag(PagedPool, Session->BufferSize, TAG_WMI_TRACE);
    if (!File)
        return STATUS_NO_MEMORY;

    RtlZeroMemory(File, UsedSize);
    RtlFillMemory((PUCHAR)File + UsedSize, Session->BufferSize - UsedSize, 0xFF);

    File->Buffer.Wnode.BufferSize = Session->BufferSize;
    File->Buffer.Wnode.HistoricalContext = UsedSize;
    File->Buffer.Wnode.TimeStamp.QuadPart = WmipReadTraceClock(Session->ClockType);
    File->Buffer.Wnode.ClientContext = WmipGetBufferContext(Session, 0);
    File->Buffer.Wnode.Flags = 3;
    File->Buffer.UsedSize = UsedSize;
    File->Buffer.Flags = WMI_TRACE_BUFFER_FLUSHED;
    File->Buffer.Type = WMI_TRACE_BUFFER_FILE_HEADER;

    File->Event.Version = WMI_TRACE_SYSTEM_VERSION;
    File->Event.HeaderType = WMI_TRACE_HEADER_SYSTEM;
    File->Event.Marker = WMI_TRACE_IS_EVENT >> 8;
    File->Event.Size = (USHORT)EventSize;
    File->Event.Type = EVENT_TRACE_TYPE_INFO;
    File->Event.Group = WMI_TRACE_GROUP_FILE_HEADER;
    File->Event.ThreadId = HandleToUlong(Thread->Cid.UniqueThread);
    File->Event.ProcessId = HandleToUlong(Thread->Cid.UniqueProcess);
    File->Event.TimeStamp = Session->StartClock;
    File->Event.KernelTime = Thread->Tcb.KernelTime;
    File->Event.UserTime = Thread->Tcb.UserTime;

    Header = &File->Header;
    Header->BufferSize = Session->BufferSize;
    Header->VersionDetail.MajorVersion = (UCHAR)NtMajorVersion;
    Header->VersionDetail.MinorVersion = (UCHAR)NtMinorVersion;
    Header->VersionDetail.SubVersion = 1;
    Header->VersionDetail.SubMinorVersion = 4;
    Header->ProviderVersion = NtBuildNumber & 0xFFFF;
    Header->NumberOfProcessors = KeNumberProcessors;
    Header->TimerResolution = KeMaximumIncrement;
    Header->MaximumFileSize = Session->MaximumFileSize;
    Header->LogFileMode = Session->Mode & ~EVENT_TRACE_REAL_TIME_MODE;
    Header->BuffersWritten = 1;
    Header->StartBuffers = 1;
    Header->PointerSize = sizeof(PVOID);
    Header->CpuSpeedInMHz = KeGetCurrentPrcb()->MHz;
    Header->BootTime = KeBootTime;
    KeQueryPerformanceCounter(&Header->PerfFreq);
    Header->StartTime = Session->StartTime;
    Header->ReservedFlags = Session->ClockType;

    RtlQueryTimeZoneInformation(&Header->TimeZone);
    WmipConvertZoneDate(&Header->TimeZone.StandardDate);
    WmipConvertZoneDate(&Header->TimeZone.DaylightDate);

    Name = File->Names;
    Header->LoggerName = Name;
    RtlCopyMemory(Name, Session->Name.Buffer, Session->Name.Length);
    Name += Session->Name.Length / sizeof(WCHAR) + 1;
    Header->LogFileName = Name;
    RtlCopyMemory(Name, FileName->Buffer, FileName->Length);

    Offset.QuadPart = 0;
    Status = ZwWriteFile(FileHandle,
                         NULL,
                         NULL,
                         NULL,
                         &IoStatus,
                         File,
                         Session->BufferSize,
                         &Offset,
                         NULL);
    ExFreePoolWithTag(File, TAG_WMI_TRACE);
    if (!NT_SUCCESS(Status))
        return Status;

    Session->FileOffset.QuadPart = Session->BufferSize;
    Session->BuffersInFile = 1;
    Session->BuffersWritten = 1;

    if (Session->Mode & EVENT_TRACE_FILE_MODE_PREALLOCATE)
    {
        EndOfFile.EndOfFile.QuadPart = WmipGetFileLimit(Session);
        Status = ZwSetInformationFile(FileHandle,
                                      &IoStatus,
                                      &EndOfFile,
                                      sizeof(EndOfFile),
                                      FileEndOfFileInformation);
    }

    return Status;
}

/**
 * @brief Reads the start of a log file into a new buffer that WmipFreeFileStart writes back.
 */
static
NTSTATUS
WmipReadFileStart(
    _In_ HANDLE FileHandle,
    _Outptr_ PWMIP_FILE_HEADER *File,
    _Out_ PULONG Size)
{
    FILE_FS_SIZE_INFORMATION SizeInfo;
    IO_STATUS_BLOCK IoStatus;
    LARGE_INTEGER Offset;
    NTSTATUS Status;

    Status = ZwQueryVolumeInformationFile(FileHandle,
                                          &IoStatus,
                                          &SizeInfo,
                                          sizeof(SizeInfo),
                                          FileFsSizeInformation);
    if (!NT_SUCCESS(Status))
        return Status;

    *Size = ALIGN_UP_BY(WMIP_FILE_HEADER_SIZE, SizeInfo.BytesPerSector);
    *File = ExAllocatePoolWithTag(PagedPool, max(*Size, PAGE_SIZE), TAG_WMI_TRACE);
    if (!*File)
        return STATUS_NO_MEMORY;

    Offset.QuadPart = 0;
    Status = ZwReadFile(FileHandle, NULL, NULL, NULL, &IoStatus, *File, *Size, &Offset, NULL);
    if (NT_SUCCESS(Status) && (IoStatus.Information < WMIP_FILE_HEADER_SIZE))
        Status = STATUS_INVALID_PARAMETER;
    if (!NT_SUCCESS(Status))
        ExFreePoolWithTag(*File, TAG_WMI_TRACE);

    return Status;
}

static
NTSTATUS
WmipWriteFileStart(
    _In_ HANDLE FileHandle,
    _In_ _Post_invalid_ PWMIP_FILE_HEADER File,
    _In_ ULONG Size)
{
    IO_STATUS_BLOCK IoStatus;
    LARGE_INTEGER Offset;
    NTSTATUS Status;

    Offset.QuadPart = 0;
    Status = ZwWriteFile(FileHandle, NULL, NULL, NULL, &IoStatus, File, Size, &Offset, NULL);
    ExFreePoolWithTag(File, TAG_WMI_TRACE);
    return Status;
}

/**
 * @brief Goes on at the end of a file that an earlier session on this computer wrote.
 */
static
NTSTATUS
WmipContinueFile(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ HANDLE FileHandle)
{
    PTRACE_LOGFILE_HEADER Header;
    PWMIP_FILE_HEADER File;
    ULONG Size;
    NTSTATUS Status;

    Status = WmipReadFileStart(FileHandle, &File, &Size);
    if (!NT_SUCCESS(Status))
        return Status;

    Header = &File->Header;
    if ((Header->LogFileMode & EVENT_TRACE_FILE_MODE_CIRCULAR) ||
        (Header->VersionDetail.MajorVersion != NtMajorVersion) ||
        (Header->VersionDetail.MinorVersion != NtMinorVersion) ||
        (Header->PointerSize != sizeof(PVOID)) ||
        (Header->NumberOfProcessors != (ULONG)KeNumberProcessors) ||
        (Header->BufferSize < 1024) ||
        (Header->BufferSize > 1024 * 1024) ||
        !Header->BuffersWritten ||
        !Header->EndTime.QuadPart)
    {
        ExFreePoolWithTag(File, TAG_WMI_TRACE);
        return STATUS_INVALID_PARAMETER;
    }

    /* The buffers exist by the time another file is appended to, so the size has to match */
    if (Session->BufferCount && (Header->BufferSize != Session->BufferSize))
    {
        ExFreePoolWithTag(File, TAG_WMI_TRACE);
        return STATUS_INVALID_PARAMETER;
    }

    Session->BufferSize = Header->BufferSize;
    Session->BuffersWritten = Header->BuffersWritten;
    Session->BuffersInFile = Header->BuffersWritten;
    Session->FileOffset.QuadPart = (ULONGLONG)Header->BufferSize * Header->BuffersWritten;

    /* Shows that the file isn't complete until this session ends, too */
    Header->EndTime.QuadPart = 0;
    return WmipWriteFileStart(FileHandle, File, Size);
}

/**
 * @brief Completes the header of a log file with everything that is known only at the end.
 */
static
NTSTATUS
WmipCompleteFile(
    _In_ PWMIP_TRACE_SESSION Session)
{
    FILE_END_OF_FILE_INFORMATION EndOfFile;
    PWMIP_FILE_HEADER File;
    IO_STATUS_BLOCK IoStatus;
    ULONG Size;
    NTSTATUS Status;

    Status = WmipReadFileStart(Session->FileHandle, &File, &Size);
    if (!NT_SUCCESS(Status))
        return Status;

    File->Header.BuffersWritten = Session->BuffersWritten;
    File->Header.NumberOfProcessors = KeNumberProcessors;
    File->Header.EventsLost += Session->EventsLost;
    File->Header.BuffersLost += Session->LogBuffersLost;
    KeQuerySystemTime(&File->Header.EndTime);
    Status = WmipWriteFileStart(Session->FileHandle, File, Size);
    if (!NT_SUCCESS(Status) || !(Session->Mode & EVENT_TRACE_FILE_MODE_PREALLOCATE))
        return Status;

    EndOfFile.EndOfFile.QuadPart = (ULONGLONG)Session->BuffersWritten * Session->BufferSize;
    if ((ULONGLONG)EndOfFile.EndOfFile.QuadPart >= WmipGetFileLimit(Session))
        return Status;

    return ZwSetInformationFile(Session->FileHandle,
                                &IoStatus,
                                &EndOfFile,
                                sizeof(EndOfFile),
                                FileEndOfFileInformation);
}

static
VOID
WmipCloseTraceFile(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    NTSTATUS Status;

    if (!Session->FileHandle)
        return;

    Status = WmipCompleteFile(Session);
    if (!NT_SUCCESS(Status))
        DPRINT1("Failed to complete trace file %wZ: 0x%lx\n", &Session->FileName, Status);

    ZwClose(Session->FileHandle);
    Session->FileHandle = NULL;
}

/**
 * @brief Opens the log file of a session, or the next one, and completes the old one.
 */
NTSTATUS
NTAPI
WmipOpenTraceFile(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ BOOLEAN Impersonate)
{
    PUNICODE_STRING FileName = &Session->FileName;
    HANDLE FileHandle = NULL;
    BOOLEAN IsNew = TRUE;
    NTSTATUS Status = STATUS_SUCCESS;

    if (Session->NewFileName.Buffer)
        FileName = &Session->NewFileName;

    if (Impersonate && Session->HasClient)
        Status = SeImpersonateClientEx(&Session->Client, NULL);
    if (NT_SUCCESS(Status))
    {
        Status = WmipCreateTraceFile(Session, FileName, &FileHandle, &IsNew);
        if (Impersonate && Session->HasClient)
            PsRevertToSelf();
    }

    if (NT_SUCCESS(Status))
    {
        WmipCloseTraceFile(Session);
        if (IsNew)
            Status = WmipWriteFileHeader(Session, FileHandle, FileName);
        else
            Status = WmipContinueFile(Session, FileHandle);

        if (NT_SUCCESS(Status))
            Session->FileHandle = FileHandle;
        else
            ZwClose(FileHandle);
    }

    if (Session->NewFileName.Buffer)
    {
        if (NT_SUCCESS(Status))
        {
            if (Session->FileName.Buffer)
                ExFreePoolWithTag(Session->FileName.Buffer, TAG_WMI_TRACE);
            Session->FileName = Session->NewFileName;
        }
        else
        {
            ExFreePoolWithTag(Session->NewFileName.Buffer, TAG_WMI_TRACE);
        }
        RtlInitEmptyUnicodeString(&Session->NewFileName, NULL, 0);
    }

    return Status;
}

/**
 * @brief Writes a buffer to the log file, after it did what the mode says about a full file.
 */
static
NTSTATUS
WmipWriteBuffer(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ PWMI_TRACE_BUFFER Data)
{
    IO_STATUS_BLOCK IoStatus;
    NTSTATUS Status = STATUS_SUCCESS;

    if (Session->MaximumFileSize &&
        ((ULONGLONG)Session->BuffersInFile * Session->BufferSize >= WmipGetFileLimit(Session)))
    {
        if (Session->Mode & EVENT_TRACE_FILE_MODE_CIRCULAR)
        {
            /* The header stays */
            Session->FileOffset.QuadPart = Session->BufferSize;
            Session->BuffersInFile = 1;
        }
        else if (Session->Mode & EVENT_TRACE_FILE_MODE_NEWFILE)
        {
            Status = WmipMakeTraceFileName(Session, &Session->NewFileName);
            if (NT_SUCCESS(Status))
                Status = WmipOpenTraceFile(Session, TRUE);
        }
        else
        {
            Status = STATUS_LOG_FILE_FULL;
        }
    }

    if (NT_SUCCESS(Status))
    {
        Status = ZwWriteFile(Session->FileHandle,
                             NULL,
                             NULL,
                             NULL,
                             &IoStatus,
                             Data,
                             Session->BufferSize,
                             &Session->FileOffset,
                             NULL);
    }

    if (!NT_SUCCESS(Status))
    {
        Session->LogBuffersLost++;

        /* The next buffer may work again if the memory was short */
        return (Status == STATUS_INSUFFICIENT_RESOURCES) ? STATUS_SUCCESS : Status;
    }

    Session->FileOffset.QuadPart += Session->BufferSize;
    Session->BuffersInFile++;
    Session->BuffersWritten++;
    return STATUS_SUCCESS;
}

/* SESSION THREAD *************************************************************/

/**
 * @brief Fills in the header of a full buffer, and marks the room behind the last event.
 */
static
VOID
WmipPrepareBuffer(
    _In_ PWMIP_TRACE_SESSION Session,
    _Inout_ PWMIP_TRACE_BUFFER Buffer,
    _In_ BOOLEAN IsFlushed)
{
    PWMI_TRACE_BUFFER Data = Buffer->Data;

    RtlZeroMemory(Data, sizeof(*Data));
    Data->Wnode.BufferSize = Session->BufferSize;
    Data->Wnode.ProviderId = Buffer->UsedSize;
    Data->Wnode.HistoricalContext = Buffer->UsedSize;
    Data->Wnode.TimeStamp.QuadPart = WmipReadTraceClock(Session->ClockType);
    Data->Wnode.Guid = Session->InstanceGuid;
    Data->Wnode.ClientContext = WmipGetBufferContext(Session, Buffer->Processor);
    Data->Wnode.Flags = 3;
    Data->UsedSize = Buffer->UsedSize;
    Data->Flags = IsFlushed ? WMI_TRACE_BUFFER_FLUSHED : 0;
    Data->Type = WMI_TRACE_BUFFER_EVENTS;
    Data->StartTime = Session->StartTime;
    Data->StartClock = Session->StartClock;

    RtlFillMemory((PUCHAR)Data + Buffer->UsedSize,
                  Session->BufferSize - Buffer->UsedSize,
                  0xFF);
}

/**
 * @brief Sends the used part of a buffer to everybody who watches the session.
 */
static
VOID
WmipSendBuffer(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _Inout_ PWMI_TRACE_BUFFER Data)
{
    Data->Wnode.BufferSize = Data->UsedSize;
    if (WmipSendTraceNode(&Data->Wnode, FALSE))
        Session->RealTimeBuffersSent++;
    else
        Session->RealTimeBuffersLost++;
}

/**
 * @brief Tells everybody who watches the session that it is over, with a buffer without events.
 */
static
VOID
WmipSendLastBuffer(
    _In_ PWMIP_TRACE_SESSION Session)
{
    WMI_TRACE_BUFFER Data = { { 0 } };

    Data.Wnode.BufferSize = sizeof(Data);
    Data.Wnode.TimeStamp.QuadPart = WmipReadTraceClock(Session->ClockType);
    Data.Wnode.Guid = Session->InstanceGuid;
    Data.Wnode.ClientContext = WmipGetBufferContext(Session, 0);
    Data.UsedSize = sizeof(Data);
    WmipSendTraceNode(&Data.Wnode, FALSE);
}

/**
 * @brief Writes the full buffers. With FlushAll the ones that still have room count, too.
 */
static
NTSTATUS
WmipFlushBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ BOOLEAN FlushAll)
{
    BOOLEAN IsRealTime = !!(Session->Mode & EVENT_TRACE_REAL_TIME_MODE);
    NTSTATUS Status = STATUS_SUCCESS;
    PWMIP_TRACE_BUFFER Buffer;
    BOOLEAN IsLast;

    /* The file may come later, until then the events stay where they are */
    if (!Session->FileHandle && !IsRealTime)
        return STATUS_SUCCESS;

    if (FlushAll)
        WmipRetireCurrentBuffers(Session);

    while (NT_SUCCESS(Status) && (Buffer = WmipTakeFullBuffer(Session, &IsLast)))
    {
        WmipPrepareBuffer(Session, Buffer, FlushAll && IsLast);
        if (Session->FileHandle)
            Status = WmipWriteBuffer(Session, Buffer->Data);
        if (IsRealTime)
            WmipSendBuffer(Session, Buffer->Data);
        WmipReturnBuffer(Session, Buffer);
    }

    return Status;
}

/**
 * @brief Writes everything that a buffering session has in memory to a file of its own.
 */
static
NTSTATUS
WmipFlushToNewFile(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    NTSTATUS Status;

    Status = WmipOpenTraceFile(Session, TRUE);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = WmipFlushBuffers(Session, TRUE);
    WmipCloseTraceFile(Session);
    Session->BuffersWritten = 0;

    ExFreePoolWithTag(Session->FileName.Buffer, TAG_WMI_TRACE);
    RtlInitEmptyUnicodeString(&Session->FileName, NULL, 0);
    return Status;
}

/**
 * @brief Does what a control function asked for and answers it.
 */
static
NTSTATUS
WmipHandleTraceRequests(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    LONG Requests = InterlockedExchange(&Session->Requests, 0);
    NTSTATUS Status = STATUS_SUCCESS, FatalStatus = STATUS_SUCCESS;

    if (!Requests)
        return STATUS_SUCCESS;

    if (Requests & WMIP_TRACE_REQUEST_NEW_FILE)
    {
        /* If there is an old file, the session goes on with it */
        Status = WmipOpenTraceFile(Session, TRUE);
        if (!NT_SUCCESS(Status) && !Session->FileHandle)
            FatalStatus = Status;
    }

    if (Requests & WMIP_TRACE_REQUEST_FLUSH)
    {
        if (Session->Mode & EVENT_TRACE_BUFFERING_MODE)
        {
            Status = WmipFlushToNewFile(Session);
        }
        else
        {
            Status = WmipFlushBuffers(Session, TRUE);
            FatalStatus = Status;
        }
    }

    Session->Status = Status;
    KeSetEvent(&Session->DoneEvent, IO_NO_INCREMENT, FALSE);
    return FatalStatus;
}

/**
 * @brief Keeps some buffers ready for events that can't allocate one themselves.
 */
static
VOID
WmipRefillBuffers(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    while ((Session->FreeCount < Session->MinimumBuffers) && WmipAddTraceBuffer(Session))
        NOTHING;
}

/**
 * @brief Writes the buffers of one session until it stops.
 */
VOID
NTAPI
WmipSessionThread(
    _In_ PVOID StartContext)
{
    PWMIP_TRACE_SESSION Session = StartContext;
    BOOLEAN IsBuffering = !!(Session->Mode & EVENT_TRACE_BUFFERING_MODE);
    LARGE_INTEGER Timeout, Now, LastFlush = { { 0 } };
    NTSTATUS Status = STATUS_SUCCESS;
    BOOLEAN FlushAll;
    ULONG Timer;

    KeSetPriorityThread(KeGetCurrentThread(), LOW_REALTIME_PRIORITY - 1);

    /* The session starts to collect right before the first wake up */
    KeWaitForSingleObject(&Session->WakeEvent, Executive, KernelMode, FALSE, NULL);

    while (Session->IsCollecting && NT_SUCCESS(Status))
    {
        Timer = IsBuffering ? 0 : Session->FlushTimer;
        Timeout.QuadPart = -(LONGLONG)Timer * WMIP_ONE_SECOND;
        KeWaitForSingleObject(&Session->WakeEvent,
                              Executive,
                              KernelMode,
                              FALSE,
                              Timer ? &Timeout : NULL);

        if (!IsBuffering)
        {
            WmipRefillBuffers(Session);

            KeQuerySystemTime(&Now);
            FlushAll = Timer && (Now.QuadPart - LastFlush.QuadPart >=
                                 (LONGLONG)Timer * WMIP_ONE_SECOND);
            if (FlushAll)
                LastFlush = Now;

            Status = WmipFlushBuffers(Session, FlushAll);
        }

        if (NT_SUCCESS(Status))
            Status = WmipHandleTraceRequests(Session);
    }

    InterlockedExchange(&Session->IsCollecting, FALSE);

    if (NT_SUCCESS(Status) && !IsBuffering)
        Status = WmipFlushBuffers(Session, TRUE);

    WmipCloseTraceFile(Session);

    if (Session->Mode & EVENT_TRACE_REAL_TIME_MODE)
        WmipSendLastBuffer(Session);

    Session->Status = Status;
    WmipEndSession(Session);
    PsTerminateSystemThread(Status);
}
