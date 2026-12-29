/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Starts, stops and controls event trace sessions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#include <wmiguid.h>
#define _WMIKM_
#include <evntrace.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

/* The mode bits that a session keeps, all others are ignored */
#define WMIP_VALID_MODES \
    (EVENT_TRACE_FILE_MODE_SEQUENTIAL | EVENT_TRACE_FILE_MODE_CIRCULAR | \
     EVENT_TRACE_FILE_MODE_APPEND | EVENT_TRACE_FILE_MODE_NEWFILE | \
     EVENT_TRACE_FILE_MODE_PREALLOCATE | EVENT_TRACE_SECURE_MODE | \
     EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_DELAY_OPEN_FILE_MODE | \
     EVENT_TRACE_BUFFERING_MODE | EVENT_TRACE_USE_KBYTES_FOR_SIZE | \
     EVENT_TRACE_USE_GLOBAL_SEQUENCE | EVENT_TRACE_USE_LOCAL_SEQUENCE | \
     EVENT_TRACE_USE_PAGED_MEMORY)

#define WMIP_FILE_MODES \
    (EVENT_TRACE_FILE_MODE_SEQUENTIAL | EVENT_TRACE_FILE_MODE_CIRCULAR | \
     EVENT_TRACE_FILE_MODE_APPEND | EVENT_TRACE_FILE_MODE_NEWFILE)

#define WMIP_MAX_TRACE_BUFFER_KB 1024

typedef struct _WMIP_SESSION_SLOT
{
    PWMIP_TRACE_SESSION Session;

    /* The session can only be freed after this went down to zero */
    volatile LONG ReferenceCount;
} WMIP_SESSION_SLOT, *PWMIP_SESSION_SLOT;

static WMIP_SESSION_SLOT SessionSlots[WMIP_MAX_TRACE_SESSIONS];
static volatile LONG GlobalSequence;
static KMUTEX SessionStartMutex;

/**
 * @brief Gets a session by its number. Works at any IRQL, the caller has to dereference it.
 */
_IRQL_requires_max_(HIGH_LEVEL)
PWMIP_TRACE_SESSION
NTAPI
WmipReferenceSession(
    _In_ ULONG SessionId)
{
    PWMIP_TRACE_SESSION Session;
    PWMIP_SESSION_SLOT Slot;

    if (SessionId >= WMIP_MAX_TRACE_SESSIONS)
        return NULL;

    Slot = &SessionSlots[SessionId];
    InterlockedIncrement(&Slot->ReferenceCount);
    Session = *(PWMIP_TRACE_SESSION volatile *)&Slot->Session;
    if (Session && Session->IsCollecting)
        return Session;

    InterlockedDecrement(&Slot->ReferenceCount);
    return NULL;
}

_IRQL_requires_max_(HIGH_LEVEL)
VOID
NTAPI
WmipDereferenceSession(
    _In_ PWMIP_TRACE_SESSION Session)
{
    InterlockedDecrement(&SessionSlots[Session->Id].ReferenceCount);
}

PWMIP_TRACE_SESSION
NTAPI
WmipFindSessionByName(
    _In_ PCUNICODE_STRING Name)
{
    PWMIP_TRACE_SESSION Session;
    ULONG i;

    for (i = 0; i < WMIP_MAX_TRACE_SESSIONS; i++)
    {
        Session = WmipReferenceSession(i);
        if (!Session)
            continue;

        if (RtlEqualUnicodeString(&Session->Name, Name, TRUE))
            return Session;

        WmipDereferenceSession(Session);
    }

    return NULL;
}

static
PWMIP_TRACE_SESSION
WmipFindSessionByGuid(
    _In_ LPCGUID Guid)
{
    PWMIP_TRACE_SESSION Session;
    ULONG i;

    for (i = 0; i < WMIP_MAX_TRACE_SESSIONS; i++)
    {
        Session = WmipReferenceSession(i);
        if (!Session)
            continue;

        if (IsEqualGUID(&Session->InstanceGuid, Guid))
            return Session;

        WmipDereferenceSession(Session);
    }

    return NULL;
}

BOOLEAN
NTAPI
WmipIsSessionGuid(
    _In_ LPCGUID Guid)
{
    PWMIP_TRACE_SESSION Session = WmipFindSessionByGuid(Guid);

    if (!Session)
        return FALSE;

    WmipDereferenceSession(Session);
    return TRUE;
}

/**
 * @brief Copies a string of the caller to paged pool and terminates it.
 */
NTSTATUS
NTAPI
WmipCaptureTraceString(
    _In_ PCUNICODE_STRING Source,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PUNICODE_STRING String)
{
    USHORT Length = Source->Length & ~1;
    NTSTATUS Status = STATUS_SUCCESS;

    RtlInitEmptyUnicodeString(String, NULL, 0);
    if (Length > MAXUSHORT - sizeof(UNICODE_NULL) - 1)
        return STATUS_INVALID_PARAMETER;

    String->Buffer = ExAllocatePoolWithTag(PagedPool,
                                           Length + sizeof(UNICODE_NULL),
                                           TAG_WMI_TRACE);
    if (!String->Buffer)
        return STATUS_INSUFFICIENT_RESOURCES;

    _SEH2_TRY
    {
        if (AccessMode != KernelMode)
            ProbeForRead(Source->Buffer, Length, sizeof(WCHAR));

        RtlCopyMemory(String->Buffer, Source->Buffer, Length);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    if (!NT_SUCCESS(Status))
    {
        ExFreePoolWithTag(String->Buffer, TAG_WMI_TRACE);
        String->Buffer = NULL;
        return Status;
    }

    String->Buffer[Length / sizeof(WCHAR)] = UNICODE_NULL;
    String->Length = (USHORT)(wcslen(String->Buffer) * sizeof(WCHAR));
    String->MaximumLength = Length + sizeof(UNICODE_NULL);
    return STATUS_SUCCESS;
}

/**
 * @brief Checks the access of the caller to a trace GUID. The kernel may do everything.
 */
NTSTATUS
NTAPI
WmipCheckTraceAccess(
    _In_ LPCGUID Guid,
    _In_ ACCESS_MASK DesiredAccess)
{
    KPROCESSOR_MODE PreviousMode = ExGetPreviousMode();
    PVOID GuidObject;
    HANDLE Handle;
    NTSTATUS Status;

    if (PreviousMode == KernelMode)
        return STATUS_SUCCESS;

    Status = WmipOpenGuid(Guid, DesiredAccess, PreviousMode, &Handle, &GuidObject);
    if (!NT_SUCCESS(Status))
        return Status;

    ObDereferenceObject(GuidObject);
    ObCloseHandle(Handle, PreviousMode);
    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipReturnTraceString(
    _In_ PCUNICODE_STRING Source,
    _In_ KPROCESSOR_MODE AccessMode,
    _Inout_ PUNICODE_STRING String)
{
    NTSTATUS Status = STATUS_SUCCESS;

    if (!Source->Length || !String->MaximumLength)
    {
        String->Length = 0;
        return STATUS_SUCCESS;
    }

    _SEH2_TRY
    {
        if (AccessMode != KernelMode)
            ProbeForWrite(String->Buffer, String->MaximumLength, sizeof(WCHAR));

        RtlCopyUnicodeString(String, Source);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    return Status;
}

/**
 * @brief Tells the caller how a session is set up and what it has done so far.
 */
static
NTSTATUS
WmipFillSessionInfo(
    _In_ PWMIP_TRACE_SESSION Session,
    _Inout_ PWMI_TRACE_SESSION_INFO Info)
{
    KPROCESSOR_MODE PreviousMode = ExGetPreviousMode();
    NTSTATUS Status;

    Info->Wnode.HistoricalContext = Session->Id ? Session->Id : WMI_KERNEL_SESSION_HANDLE;
    Info->Wnode.Guid = Session->InstanceGuid;
    Info->Wnode.ClientContext = Session->ClockType;
    Info->BufferSize = Session->BufferSize / 1024;
    Info->MinimumBuffers = Session->MinimumBuffers;
    Info->MaximumBuffers = Session->MaximumBuffers;
    Info->MaximumFileSize = Session->MaximumFileSize;
    Info->LogFileMode = Session->Mode;
    Info->FlushTimer = Session->FlushTimer;
    Info->EnableFlags = Session->EnableFlags;
    Info->AgeLimit = Session->AgeLimit;
    Info->NumberOfBuffers = Session->BufferCount;
    Info->FreeBuffers = Session->FreeCount;
    Info->EventsLost = Session->EventsLost;
    Info->BuffersWritten = max(Session->BuffersWritten, Session->RealTimeBuffersSent);
    Info->LogBuffersLost = Session->LogBuffersLost;
    Info->RealTimeBuffersLost = Session->RealTimeBuffersLost;
    Info->ThreadId64 = 0;
    if (Session->Thread)
        Info->ThreadId = PsGetThreadId(Session->Thread);

    Status = WmipReturnTraceString(&Session->FileName, PreviousMode, &Info->LogFileName);
    if (!NT_SUCCESS(Status))
        return Status;

    return WmipReturnTraceString(&Session->Name, PreviousMode, &Info->SessionName);
}

/**
 * @brief Checks if a new session can have this mode, and drops the bits that mean nothing.
 */
static
NTSTATUS
WmipValidateMode(
    _In_ PWMI_TRACE_SESSION_INFO Info,
    _Out_ PULONG ValidMode)
{
    ULONG Mode = Info->LogFileMode & WMIP_VALID_MODES;
    BOOLEAN HasFile = (Info->LogFileName.Buffer != NULL);

    /* Only the system may start sessions that nobody can stop */
    if (Info->LogFileMode & EVENT_TRACE_NONSTOPPABLE_MODE)
        return STATUS_INVALID_PARAMETER;

    if ((Mode & (EVENT_TRACE_FILE_MODE_APPEND | EVENT_TRACE_FILE_MODE_NEWFILE)) &&
        !(Mode & (EVENT_TRACE_FILE_MODE_SEQUENTIAL | EVENT_TRACE_FILE_MODE_CIRCULAR)))
    {
        Mode |= EVENT_TRACE_FILE_MODE_SEQUENTIAL;
    }

    if (Mode & EVENT_TRACE_BUFFERING_MODE)
    {
        /* The buffers are only written when somebody asks for it */
        if (HasFile || (Mode & WMIP_FILE_MODES))
            return STATUS_INVALID_PARAMETER;
    }
    else if (!HasFile &&
             !(Mode & (EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_DELAY_OPEN_FILE_MODE)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    if ((Mode & EVENT_TRACE_USE_GLOBAL_SEQUENCE) && (Mode & EVENT_TRACE_USE_LOCAL_SEQUENCE))
        return STATUS_INVALID_PARAMETER;

    if ((Mode & EVENT_TRACE_FILE_MODE_CIRCULAR) &&
        (Mode & (EVENT_TRACE_FILE_MODE_SEQUENTIAL | EVENT_TRACE_FILE_MODE_APPEND)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    if ((Mode & EVENT_TRACE_FILE_MODE_PREALLOCATE) &&
        (!Info->MaximumFileSize ||
         (Mode & (EVENT_TRACE_FILE_MODE_APPEND | EVENT_TRACE_FILE_MODE_NEWFILE))))
    {
        return STATUS_INVALID_PARAMETER;
    }

    if ((Mode & EVENT_TRACE_FILE_MODE_NEWFILE) &&
        (!HasFile ||
         !Info->MaximumFileSize ||
         (Mode & EVENT_TRACE_FILE_MODE_CIRCULAR) ||
         IsEqualGUID(&Info->Wnode.Guid, &SystemTraceControlGuid)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    *ValidMode = Mode;
    return STATUS_SUCCESS;
}

/**
 * @brief Frees a session that has no thread, or whose thread is about to exit.
 */
static
VOID
WmipFreeSession(
    _In_ PWMIP_TRACE_SESSION Session)
{
    if (Session->FileHandle)
        ZwClose(Session->FileHandle);

    WmipDeleteTraceBuffers(Session);

    if (Session->HasClient)
        SeDeleteClientSecurity(&Session->Client);

    if (Session->Name.Buffer)
        ExFreePoolWithTag(Session->Name.Buffer, TAG_WMI_TRACE);
    if (Session->FileName.Buffer)
        ExFreePoolWithTag(Session->FileName.Buffer, TAG_WMI_TRACE);
    if (Session->FilePattern.Buffer)
        ExFreePoolWithTag(Session->FilePattern.Buffer, TAG_WMI_TRACE);
    if (Session->NewFileName.Buffer)
        ExFreePoolWithTag(Session->NewFileName.Buffer, TAG_WMI_TRACE);
    if (Session->Thread)
        ObDereferenceObject(Session->Thread);

    ExFreePoolWithTag(Session, TAG_WMI_TRACE);
}

/**
 * @brief The last thing a session thread does. Waits for all users of the session.
 */
VOID
NTAPI
WmipEndSession(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    PWMIP_SESSION_SLOT Slot = &SessionSlots[Session->Id];
    LARGE_INTEGER Delay;

    InterlockedExchange(&Session->IsCollecting, FALSE);
    WmipDisableSessionProviders(Session);
    if (Session->Id == WMIP_KERNEL_SESSION_ID)
        WmipClearSystemFlags();

    Session->HasEnded = TRUE;
    KeMemoryBarrier();
    KeSetEvent(&Session->DoneEvent, IO_NO_INCREMENT, FALSE);

    Delay.QuadPart = -10 * 1000 * 10;
    while (Slot->ReferenceCount)
        KeDelayExecutionThread(KernelMode, FALSE, &Delay);

    /* A late reference finds the slot empty, or the session that isn't collecting anymore */
    InterlockedExchangePointer((PVOID*)&Slot->Session, NULL);
    while (Slot->ReferenceCount)
        KeDelayExecutionThread(KernelMode, FALSE, &Delay);

    WmipFreeSession(Session);
}

/**
 * @brief Remembers the caller, because the session thread opens files on its behalf.
 */
static
NTSTATUS
WmipCaptureClient(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    SECURITY_QUALITY_OF_SERVICE Quality;
    NTSTATUS Status;

    if (Session->HasClient)
        SeDeleteClientSecurity(&Session->Client);
    Session->HasClient = FALSE;

    Quality.Length = sizeof(Quality);
    Quality.ImpersonationLevel = SecurityImpersonation;
    Quality.ContextTrackingMode = SECURITY_DYNAMIC_TRACKING;
    Quality.EffectiveOnly = TRUE;
    Status = SeCreateClientSecurity(PsGetCurrentThread(), &Quality, FALSE, &Session->Client);
    if (NT_SUCCESS(Status))
        Session->HasClient = TRUE;

    return Status;
}

static
BOOLEAN
WmipIsSlotFree(
    _In_ ULONG SessionId)
{
    return !*(PWMIP_TRACE_SESSION volatile *)&SessionSlots[SessionId].Session;
}

/**
 * @brief Picks the number of a new session. The kernel and the GlobalLogger have fixed ones.
 */
_Requires_lock_held_(SessionStartMutex)
static
NTSTATUS
WmipChooseSessionId(
    _In_ LPCGUID Guid,
    _In_ PCUNICODE_STRING Name,
    _Out_ PULONG SessionId)
{
    PWMIP_TRACE_SESSION Other;
    ULONG Id;

    Other = WmipFindSessionByName(Name);
    if (!Other)
        Other = WmipFindSessionByGuid(Guid);
    if (Other)
    {
        WmipDereferenceSession(Other);
        return STATUS_OBJECT_NAME_COLLISION;
    }

    if (IsEqualGUID(Guid, &SystemTraceControlGuid) || IsEqualGUID(Guid, &GlobalLoggerGuid))
    {
        Id = IsEqualGUID(Guid, &SystemTraceControlGuid) ? WMIP_KERNEL_SESSION_ID :
                                                          WMIP_GLOBAL_SESSION_ID;
        *SessionId = Id;
        return WmipIsSlotFree(Id) ? STATUS_SUCCESS : STATUS_OBJECT_NAME_COLLISION;
    }

    for (Id = WMIP_FIRST_SESSION_ID; Id < WMIP_MAX_TRACE_SESSIONS; Id++)
    {
        if (WmipIsSlotFree(Id))
        {
            *SessionId = Id;
            return STATUS_SUCCESS;
        }
    }

    return STATUS_INSUFFICIENT_RESOURCES;
}

/**
 * @brief Allocates a session with the defaults for this computer.
 */
static
PWMIP_TRACE_SESSION
WmipAllocateSession(
    _In_ ULONG SessionId,
    _In_ LPCGUID Guid,
    _In_ ULONG Mode)
{
    PWMIP_TRACE_SESSION Session;
    ULONG Megabytes;

    Session = ExAllocatePoolWithTag(NonPagedPool, sizeof(*Session), TAG_WMI_TRACE);
    if (!Session)
        return NULL;

    RtlZeroMemory(Session, sizeof(*Session));
    Session->Id = SessionId;
    Session->InstanceGuid = *Guid;
    Session->Mode = Mode;
    Session->PoolType = (Mode & EVENT_TRACE_USE_PAGED_MEMORY) ? PagedPool : NonPagedPool;

    Megabytes = (ULONG)(MmNumberOfPhysicalPages >> (20 - PAGE_SHIFT));
    if (Megabytes > 1024)
        Session->BufferSize = 64 * 1024;
    else
        Session->BufferSize = (Megabytes > 512) ? 16 * 1024 : 8 * 1024;

    Session->MinimumBuffers = KeNumberProcessors + 2;
    Session->MaximumBuffers = Session->MinimumBuffers + 22;

    if (Mode & EVENT_TRACE_USE_LOCAL_SEQUENCE)
        Session->Sequence = &Session->LocalSequence;
    else if (Mode & EVENT_TRACE_USE_GLOBAL_SEQUENCE)
        Session->Sequence = &GlobalSequence;

    KeInitializeSpinLock(&Session->BufferLock);
    InitializeListHead(&Session->FreeBuffers);
    InitializeListHead(&Session->FullBuffers);
    KeInitializeMutex(&Session->ControlMutex, 0);
    KeInitializeEvent(&Session->WakeEvent, SynchronizationEvent, FALSE);
    KeInitializeEvent(&Session->DoneEvent, NotificationEvent, FALSE);
    return Session;
}

/**
 * @brief Sets up the name of the log file. With one file after another it is a pattern.
 */
static
NTSTATUS
WmipSetSessionFile(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ PCUNICODE_STRING FileName)
{
    NTSTATUS Status;

    if (!FileName->Length || !FileName->Buffer)
        return STATUS_SUCCESS;

    if (!(Session->Mode & EVENT_TRACE_FILE_MODE_NEWFILE))
        return WmipCaptureTraceString(FileName, ExGetPreviousMode(), &Session->FileName);

    Status = WmipCaptureTraceString(FileName, ExGetPreviousMode(), &Session->FilePattern);
    if (!NT_SUCCESS(Status))
        return Status;

    return WmipMakeTraceFileName(Session, &Session->FileName);
}

static
NTSTATUS
WmipRunSession(
    _Inout_ PWMIP_TRACE_SESSION Session)
{
    OBJECT_ATTRIBUTES ObjectAttributes;
    HANDLE ThreadHandle;
    NTSTATUS Status;

    /* The thread waits for this, so nobody sees a session that isn't complete */
    InitializeObjectAttributes(&ObjectAttributes, NULL, OBJ_KERNEL_HANDLE, NULL, NULL);
    Status = PsCreateSystemThread(&ThreadHandle,
                                  THREAD_ALL_ACCESS,
                                  &ObjectAttributes,
                                  NULL,
                                  NULL,
                                  WmipSessionThread,
                                  Session);
    if (!NT_SUCCESS(Status))
        return Status;

    ObReferenceObjectByHandle(ThreadHandle,
                              SYNCHRONIZE,
                              PsThreadType,
                              KernelMode,
                              (PVOID*)&Session->Thread,
                              NULL);
    ZwClose(ThreadHandle);
    return STATUS_SUCCESS;
}

_Requires_lock_held_(SessionStartMutex)
static
NTSTATUS
WmipStartSession(
    _Inout_ PWMI_TRACE_SESSION_INFO Info)
{
    UNICODE_STRING KernelName = RTL_CONSTANT_STRING(KERNEL_LOGGER_NAMEW);
    ACCESS_MASK DesiredAccess = TRACELOG_GUID_ENABLE;
    PWMIP_TRACE_SESSION Session = NULL;
    BOOLEAN IsKernelSession;
    UNICODE_STRING Name;
    ULONG Mode, SessionId;
    NTSTATUS Status;
    GUID Guid, NullGuid = { 0 };

    Status = WmipValidateMode(Info, &Mode);
    if (!NT_SUCCESS(Status))
        return Status;

    if (!Info->SessionName.Length || !Info->SessionName.Buffer)
        return STATUS_INVALID_PARAMETER;

    IsKernelSession = IsEqualGUID(&Info->Wnode.Guid, &SystemTraceControlGuid);
    if (IsKernelSession)
    {
        /* Its events come at any IRQL, and only the kernel may write them */
        if (Mode & EVENT_TRACE_USE_PAGED_MEMORY)
            return STATUS_INVALID_PARAMETER;
        Mode |= EVENT_TRACE_SECURE_MODE;
    }

    Status = WmipCaptureTraceString(IsKernelSession ? &KernelName : &Info->SessionName,
                                    IsKernelSession ? KernelMode : ExGetPreviousMode(),
                                    &Name);
    if (!NT_SUCCESS(Status))
        return Status;

    Guid = Info->Wnode.Guid;
    if (IsEqualGUID(&Guid, &NullGuid))
        Status = ExUuidCreate(&Guid);
    if (NT_SUCCESS(Status))
        Status = WmipChooseSessionId(&Guid, &Name, &SessionId);
    if (!NT_SUCCESS(Status))
        goto Failed;

    if (Mode & EVENT_TRACE_REAL_TIME_MODE)
        DesiredAccess |= TRACELOG_CREATE_REALTIME;
    if (Info->LogFileName.Length)
        DesiredAccess |= TRACELOG_CREATE_ONDISK;
    Status = WmipCheckTraceAccess(&Guid, DesiredAccess);
    if (!NT_SUCCESS(Status))
        goto Failed;

    Session = WmipAllocateSession(SessionId, &Guid, Mode);
    if (!Session)
    {
        Status = STATUS_INSUFFICIENT_RESOURCES;
        goto Failed;
    }

    Session->Name = Name;
    Name.Buffer = NULL;
    Session->MaximumFileSize = Info->MaximumFileSize;
    Session->AgeLimit = Info->AgeLimit;
    Session->FlushTimer = Info->FlushTimer;
    if (IsKernelSession)
        Session->EnableFlags = Info->EnableFlags;
    if (!Session->FlushTimer && (Mode & EVENT_TRACE_REAL_TIME_MODE))
        Session->FlushTimer = 1;
    if (Info->MinimumBuffers)
        Session->MinimumBuffers = Info->MinimumBuffers;
    if (Info->MaximumBuffers)
        Session->MaximumBuffers = Info->MaximumBuffers;
    if (Info->BufferSize)
        Session->BufferSize = min(Info->BufferSize, WMIP_MAX_TRACE_BUFFER_KB) * 1024;
    WmipSelectTraceClock(Session, Info->Wnode.ClientContext);

    Status = WmipSetSessionFile(Session, &Info->LogFileName);
    if (NT_SUCCESS(Status))
        Status = WmipCaptureClient(Session);
    if (NT_SUCCESS(Status) && Session->FileName.Length)
        Status = WmipOpenTraceFile(Session, FALSE);

    /* Appending takes over the buffer size of the file, so the buffers come last */
    if (NT_SUCCESS(Status))
        Status = WmipCreateTraceBuffers(Session);
    if (NT_SUCCESS(Status))
        Status = WmipRunSession(Session);
    if (!NT_SUCCESS(Status))
        goto Failed;

    /* The session goes on even if the caller can't get the names back */
    WmipFillSessionInfo(Session, Info);
    InterlockedExchangePointer((PVOID*)&SessionSlots[SessionId].Session, Session);
    InterlockedExchange(&Session->IsCollecting, TRUE);
    KeSetEvent(&Session->WakeEvent, IO_NO_INCREMENT, FALSE);

    /* The session may already end again, so it needs a reference */
    if (IsKernelSession && (Session = WmipReferenceSession(SessionId)))
    {
        KeWaitForSingleObject(&Session->ControlMutex, Executive, KernelMode, FALSE, NULL);
        if (Session->IsCollecting)
            WmipSetSystemFlags(Session, Session->EnableFlags);
        KeReleaseMutex(&Session->ControlMutex, FALSE);
        WmipDereferenceSession(Session);
    }

    return STATUS_SUCCESS;

Failed:
    if (Session)
        WmipFreeSession(Session);
    if (Name.Buffer)
        ExFreePoolWithTag(Name.Buffer, TAG_WMI_TRACE);
    return Status;
}

/**
 * @brief Finds the session that a request is for, by its name or by its handle.
 */
static
NTSTATUS
WmipReferenceRequestedSession(
    _In_ PWMI_TRACE_SESSION_INFO Info,
    _Outptr_ PWMIP_TRACE_SESSION *Session)
{
    UNICODE_STRING Name;
    NTSTATUS Status;
    ULONG SessionId;

    if (IsEqualGUID(&Info->Wnode.Guid, &SystemTraceControlGuid))
    {
        *Session = WmipReferenceSession(WMIP_KERNEL_SESSION_ID);
    }
    else if (Info->SessionName.Length)
    {
        Status = WmipCaptureTraceString(&Info->SessionName, ExGetPreviousMode(), &Name);
        if (!NT_SUCCESS(Status))
            return Status;

        *Session = WmipFindSessionByName(&Name);
        ExFreePoolWithTag(Name.Buffer, TAG_WMI_TRACE);
    }
    else
    {
        SessionId = WMIP_SESSION_ID_FROM_HANDLE(Info->Wnode.HistoricalContext);
        if (SessionId >= WMIP_MAX_TRACE_SESSIONS)
            return STATUS_INVALID_HANDLE;

        *Session = WmipReferenceSession(SessionId);
    }

    return *Session ? STATUS_SUCCESS : STATUS_WMI_INSTANCE_NOT_FOUND;
}

/**
 * @brief Has the session thread do something and waits for it.
 */
_Requires_lock_held_(Session->ControlMutex)
static
NTSTATUS
WmipAskSession(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG Request)
{
    KeClearEvent(&Session->DoneEvent);
    InterlockedOr(&Session->Requests, Request);

    if (!Session->HasEnded)
    {
        KeSetEvent(&Session->WakeEvent, IO_NO_INCREMENT, FALSE);
        KeWaitForSingleObject(&Session->DoneEvent, Executive, KernelMode, FALSE, NULL);
    }

    return Session->HasEnded ? STATUS_WMI_INSTANCE_NOT_FOUND : Session->Status;
}

/**
 * @brief Stops a session and waits until its log file is complete. Drops the reference.
 */
_Requires_lock_held_(Session->ControlMutex)
static
NTSTATUS
WmipStopSession(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _Inout_opt_ PWMI_TRACE_SESSION_INFO Info)
{
    PETHREAD Thread = Session->Thread;
    NTSTATUS Status = STATUS_SUCCESS;

    ObReferenceObject(Thread);

    /* While the session still takes the last events of its providers */
    WmipDisableSessionProviders(Session);
    if ((Session->Id == WMIP_KERNEL_SESSION_ID) && Session->IsCollecting)
        WmipSetSystemFlags(Session, 0);

    /* Somebody else, or the session itself, may have been faster */
    if (!InterlockedExchange(&Session->IsCollecting, FALSE))
        Status = STATUS_WMI_INSTANCE_NOT_FOUND;

    KeClearEvent(&Session->DoneEvent);
    KeSetEvent(&Session->WakeEvent, IO_NO_INCREMENT, FALSE);

    while (!Session->HasEnded)
    {
        KeWaitForSingleObject(&Session->DoneEvent, Executive, KernelMode, FALSE, NULL);
        if (!Session->HasEnded)
            KeClearEvent(&Session->DoneEvent);
    }

    if (NT_SUCCESS(Status) && Info)
        Status = WmipFillSessionInfo(Session, Info);
    if (NT_SUCCESS(Status))
        Status = Session->Status;

    KeReleaseMutex(&Session->ControlMutex, FALSE);
    WmipDereferenceSession(Session);

    KeWaitForSingleObject(Thread, Executive, KernelMode, FALSE, NULL);
    ObDereferenceObject(Thread);
    return Status;
}

static
NTSTATUS
WmipFlushSession(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ PWMI_TRACE_SESSION_INFO Info)
{
    ACCESS_MASK DesiredAccess = TRACELOG_GUID_ENABLE;
    BOOLEAN IsBuffering = !!(Session->Mode & EVENT_TRACE_BUFFERING_MODE);
    NTSTATUS Status;

    /* These sessions keep everything in memory, the flush tells where to put it */
    if (IsBuffering && (!Info->LogFileName.Buffer || !Info->LogFileName.Length))
        return STATUS_NO_SUCH_FILE;

    if (Session->Mode & EVENT_TRACE_REAL_TIME_MODE)
        DesiredAccess |= TRACELOG_CREATE_REALTIME;
    if (Session->FileHandle || IsBuffering)
        DesiredAccess |= TRACELOG_CREATE_ONDISK;
    Status = WmipCheckTraceAccess(&Session->InstanceGuid, DesiredAccess);
    if (!NT_SUCCESS(Status))
        return Status;

    if (IsBuffering)
    {
        Status = WmipCaptureClient(Session);
        if (!NT_SUCCESS(Status))
            return Status;

        Status = WmipCaptureTraceString(&Info->LogFileName,
                                        ExGetPreviousMode(),
                                        &Session->NewFileName);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    return WmipAskSession(Session, WMIP_TRACE_REQUEST_FLUSH);
}

/**
 * @brief Has a session go on in another log file.
 */
static
NTSTATUS
WmipChangeSessionFile(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ PWMI_TRACE_SESSION_INFO Info)
{
    UNICODE_STRING FileName;
    NTSTATUS Status;

    if ((Session->Mode | Info->LogFileMode) & EVENT_TRACE_FILE_MODE_NEWFILE)
        return STATUS_INVALID_PARAMETER;

    Status = WmipCaptureTraceString(&Info->LogFileName, ExGetPreviousMode(), &FileName);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = WmipCaptureClient(Session);
    if (!NT_SUCCESS(Status))
    {
        ExFreePoolWithTag(FileName.Buffer, TAG_WMI_TRACE);
        return Status;
    }

    /* The events so far belong to the old file */
    WmipAskSession(Session, WMIP_TRACE_REQUEST_FLUSH);

    Session->NewFileName = FileName;
    return WmipAskSession(Session, WMIP_TRACE_REQUEST_NEW_FILE);
}

static
NTSTATUS
WmipUpdateSession(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ PWMI_TRACE_SESSION_INFO Info)
{
    BOOLEAN HasNewFile = (Info->LogFileName.Buffer && Info->LogFileName.Length);
    ACCESS_MASK DesiredAccess = TRACELOG_GUID_ENABLE;
    ULONG NewMode = Info->LogFileMode;
    NTSTATUS Status;

    if (((NewMode & EVENT_TRACE_FILE_MODE_SEQUENTIAL) &&
         (NewMode & EVENT_TRACE_FILE_MODE_CIRCULAR)) ||
        ((NewMode & EVENT_TRACE_USE_GLOBAL_SEQUENCE) &&
         (NewMode & EVENT_TRACE_USE_LOCAL_SEQUENCE)) ||
        ((NewMode & EVENT_TRACE_FILE_MODE_CIRCULAR) &&
         (!(Session->Mode & EVENT_TRACE_FILE_MODE_CIRCULAR) ||
          (NewMode & EVENT_TRACE_FILE_MODE_APPEND))))
    {
        return STATUS_INVALID_PARAMETER;
    }

    if ((NewMode | Session->Mode) & EVENT_TRACE_REAL_TIME_MODE)
        DesiredAccess |= TRACELOG_CREATE_REALTIME;
    if (HasNewFile)
        DesiredAccess |= TRACELOG_CREATE_ONDISK;
    Status = WmipCheckTraceAccess(&Session->InstanceGuid, DesiredAccess);
    if (!NT_SUCCESS(Status))
        return Status;

    if (HasNewFile)
    {
        Status = WmipChangeSessionFile(Session, Info);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    if (!(Session->Mode & EVENT_TRACE_BUFFERING_MODE))
    {
        if (NewMode & EVENT_TRACE_REAL_TIME_MODE)
        {
            if (!Session->FlushTimer)
                Session->FlushTimer = 1;
            Session->Mode |= EVENT_TRACE_REAL_TIME_MODE;
        }
        else if (Session->Mode & EVENT_TRACE_REAL_TIME_MODE)
        {
            /* Without a file the events would have nowhere to go */
            if (!Session->FileHandle)
                return STATUS_INVALID_PARAMETER;

            Session->Mode &= ~EVENT_TRACE_REAL_TIME_MODE;
        }
    }

    if (Session->Id == WMIP_KERNEL_SESSION_ID)
    {
        Session->EnableFlags = Info->EnableFlags;
        WmipSetSystemFlags(Session, Info->EnableFlags);
    }

    if (Info->MaximumBuffers)
    {
        Info->MaximumBuffers = min(Info->MaximumBuffers, WmipGetBufferLimit(Session));
        Session->MaximumBuffers = max(Session->MaximumBuffers, Info->MaximumBuffers);
    }

    /* The thread waits with the old timer, so wake it */
    if (Info->FlushTimer)
        Session->FlushTimer = Info->FlushTimer;
    KeSetEvent(&Session->WakeEvent, IO_NO_INCREMENT, FALSE);
    return STATUS_SUCCESS;
}

/**
 * @brief Starts a session, or does something with one that runs.
 */
NTSTATUS
NTAPI
WmipControlSession(
    _In_ ULONG IoControlCode,
    _Inout_ PWMI_TRACE_SESSION_INFO Info)
{
    PWMIP_TRACE_SESSION Session;
    NTSTATUS Status;

    PAGED_CODE();

    if (!Info)
        return STATUS_INVALID_PARAMETER;
    if (Info->Wnode.BufferSize < sizeof(*Info))
        return STATUS_INVALID_BUFFER_SIZE;
    if (!(Info->Wnode.Flags & WNODE_FLAG_TRACED_GUID))
        return STATUS_INVALID_PARAMETER;

    if (IoControlCode == IOCTL_WMI_START_TRACE)
    {
        KeWaitForSingleObject(&SessionStartMutex, Executive, KernelMode, FALSE, NULL);
        Status = WmipStartSession(Info);
        KeReleaseMutex(&SessionStartMutex, FALSE);
        return Status;
    }

    Status = WmipReferenceRequestedSession(Info, &Session);
    if (!NT_SUCCESS(Status))
        return Status;

    KeWaitForSingleObject(&Session->ControlMutex, Executive, KernelMode, FALSE, NULL);

    if (IoControlCode == IOCTL_WMI_STOP_TRACE)
    {
        Status = WmipCheckTraceAccess(&Session->InstanceGuid, TRACELOG_GUID_ENABLE);
        if (NT_SUCCESS(Status))
            return WmipStopSession(Session, Info);
    }
    else if (IoControlCode == IOCTL_WMI_QUERY_TRACE)
    {
        Status = WmipCheckTraceAccess(&Session->InstanceGuid, WMIGUID_QUERY);
    }
    else if (IoControlCode == IOCTL_WMI_UPDATE_TRACE)
    {
        Status = WmipUpdateSession(Session, Info);
    }
    else
    {
        Status = WmipFlushSession(Session, Info);
    }

    if (NT_SUCCESS(Status))
        Status = WmipFillSessionInfo(Session, Info);

    KeReleaseMutex(&Session->ControlMutex, FALSE);
    WmipDereferenceSession(Session);
    return Status;
}

NTSTATUS
NTAPI
WmipHandleSessionRequest(
    _In_ ULONG IoControlCode,
    _Inout_ PVOID Buffer,
    _In_ ULONG InputLength,
    _Inout_ PULONG OutputLength)
{
    PWMI_TRACE_SESSION_INFO Info = Buffer;

    if ((InputLength < sizeof(*Info)) || (*OutputLength < sizeof(*Info)))
        return STATUS_UNSUCCESSFUL;

    *OutputLength = sizeof(*Info);
    return WmipControlSession(IoControlCode, Info);
}

/**
 * @brief Completes all log files while the file systems still work.
 */
VOID
NTAPI
WmipStopAllSessions(VOID)
{
    PWMIP_TRACE_SESSION Session;
    ULONG i;

    for (i = 0; i < WMIP_MAX_TRACE_SESSIONS; i++)
    {
        Session = WmipReferenceSession(i);
        if (!Session)
            continue;

        KeWaitForSingleObject(&Session->ControlMutex, Executive, KernelMode, FALSE, NULL);
        WmipStopSession(Session, NULL);
    }
}

VOID
NTAPI
WmipInitializeTracing(VOID)
{
    KeInitializeMutex(&SessionStartMutex, 0);
    WmipInitializeTraceProviders();
    WmipInitializeRegistrations();
    WmipInitializeSystemEvents();
}
