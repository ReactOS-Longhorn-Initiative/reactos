/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Registers the event providers of applications and passes messages to them
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ntoskrnl.h>
#include <wmistr.h>
#define _WMIKM_
#include <evntrace.h>
#include "wmip.h"
#include "trace.h"

#define NDEBUG
#include <debug.h>

#define WMIP_SECONDS (-10LL * 1000 * 1000)

/* How long a thread waits for messages, and a sender for each answer */
#define WMIP_MESSAGE_TIMEOUT (180 * WMIP_SECONDS)
#define WMIP_REPLY_TIMEOUT (60 * WMIP_SECONDS)

/* The callbacks of the providers run on this stack */
#define WMIP_USER_STACK_SIZE (1024 * 1024)

#define WMIP_REGISTRATION_ACCESS (TRACELOG_REGISTER_GUIDS | WMIGUID_NOTIFICATION)

typedef struct _WMIP_QUEUED_MESSAGE
{
    LIST_ENTRY ListEntry;
    PWMIP_TRACE_REGISTRATION Receiver;
    DECLSPEC_ALIGN(8) WMI_TRACE_MESSAGE_HEADER Header;
} WMIP_QUEUED_MESSAGE, *PWMIP_QUEUED_MESSAGE;

typedef struct _WMIP_MESSAGE_QUEUE
{
    FAST_MUTEX Lock;
    LIST_ENTRY Messages;

    /* Counts the messages, but can be ahead of the list after some were dropped */
    KSEMAPHORE Semaphore;
} WMIP_MESSAGE_QUEUE, *PWMIP_MESSAGE_QUEUE;

/* The messages for all providers of a process. One thread of the process takes care of them */
typedef struct _WMIP_PROCESS_QUEUE
{
    LIST_ENTRY ListEntry;
    PEPROCESS Process;
    LONG ReferenceCount;
    PVOID ThreadRoutine;
    BOOLEAN IsUsed;

    /* Protected by the lock of the queue */
    BOOLEAN HasThread;
    WMIP_MESSAGE_QUEUE Queue;
} WMIP_PROCESS_QUEUE, *PWMIP_PROCESS_QUEUE;

/* A provider of an application, or the place where the answers to a message arrive */
typedef struct _WMIP_TRACE_REGISTRATION
{
    LIST_ENTRY ListEntry;
    BOOLEAN IsReplyObject;
    volatile BOOLEAN IsClosed;

    /* Not used by reply objects */
    PWMIP_TRACE_PROVIDER Provider;
    PWMIP_PROCESS_QUEUE ProcessQueue;
    ULONG Type;
    ULONG Index;
    UCHAR SessionMask;
    struct _WMIP_TRACE_REGISTRATION * volatile Replies[WMI_TRACE_MAX_REPLIES];

    /* Only used by reply objects */
    WMIP_MESSAGE_QUEUE ReplyQueue;
} WMIP_TRACE_REGISTRATION;

PVOID WmipMessageThreadRoutine;

static POBJECT_TYPE WmipRegistrationType;
static LIST_ENTRY ProcessQueueList = { &ProcessQueueList, &ProcessQueueList };
static FAST_MUTEX ProcessQueueLock;

/* QUEUES *********************************************************************/

static
VOID
WmipInitializeQueue(
    _Out_ PWMIP_MESSAGE_QUEUE Queue)
{
    ExInitializeFastMutex(&Queue->Lock);
    InitializeListHead(&Queue->Messages);
    KeInitializeSemaphore(&Queue->Semaphore, 0, MAXLONG);
}

/**
 * @brief Adds a copy of a message to a queue. Returns NULL without enough memory.
 */
static
PWMIP_QUEUED_MESSAGE
WmipQueueMessage(
    _Inout_ PWMIP_MESSAGE_QUEUE Queue,
    _In_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_opt_ PWMIP_TRACE_REGISTRATION Receiver)
{
    PWMIP_QUEUED_MESSAGE Entry;

    Entry = ExAllocatePoolWithTag(PagedPool,
                                  FIELD_OFFSET(WMIP_QUEUED_MESSAGE, Header) + Message->Size,
                                  TAG_WMI_TRACE);
    if (!Entry)
        return NULL;

    Entry->Receiver = Receiver;
    RtlCopyMemory(&Entry->Header, Message, Message->Size);

    ExAcquireFastMutex(&Queue->Lock);
    InsertTailList(&Queue->Messages, &Entry->ListEntry);
    ExReleaseFastMutex(&Queue->Lock);

    KeReleaseSemaphore(&Queue->Semaphore, IO_NO_INCREMENT, 1, FALSE);
    return Entry;
}

/**
 * @brief Waits for a message. One that doesn't fit is only kept if the caller wants it.
 */
static
NTSTATUS
WmipReadMessage(
    _Inout_ PWMIP_MESSAGE_QUEUE Queue,
    _In_ LONGLONG Timeout,
    _In_ BOOLEAN KeepOnFailure,
    _Out_writes_bytes_to_(BufferSize, *ReturnSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize)
{
    PWMIP_QUEUED_MESSAGE Entry = NULL;
    LARGE_INTEGER Interval;
    BOOLEAN IsTooSmall;
    NTSTATUS Status;

    *ReturnSize = 0;
    while (!Entry)
    {
        Interval.QuadPart = Timeout;
        Status = KeWaitForSingleObject(&Queue->Semaphore, WrQueue, UserMode, FALSE, &Interval);
        if (Status != STATUS_SUCCESS)
            return Status;

        ExAcquireFastMutex(&Queue->Lock);
        if (!IsListEmpty(&Queue->Messages))
        {
            Entry = CONTAINING_RECORD(Queue->Messages.Flink, WMIP_QUEUED_MESSAGE, ListEntry);
            *ReturnSize = Entry->Header.Size;
            IsTooSmall = (*ReturnSize > BufferSize);
            if (!IsTooSmall || !KeepOnFailure)
                RemoveEntryList(&Entry->ListEntry);
        }
        ExReleaseFastMutex(&Queue->Lock);
    }

    if (IsTooSmall && KeepOnFailure)
    {
        KeReleaseSemaphore(&Queue->Semaphore, IO_NO_INCREMENT, 1, FALSE);
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (!IsTooSmall)
        RtlCopyMemory(Buffer, &Entry->Header, *ReturnSize);

    ExFreePoolWithTag(Entry, TAG_WMI_TRACE);
    return IsTooSmall ? STATUS_BUFFER_TOO_SMALL : STATUS_SUCCESS;
}

/**
 * @brief Drops the messages for one receiver, or all messages.
 */
static
VOID
WmipDropMessages(
    _Inout_ PWMIP_MESSAGE_QUEUE Queue,
    _In_opt_ PWMIP_TRACE_REGISTRATION Receiver)
{
    PWMIP_QUEUED_MESSAGE Message;
    PLIST_ENTRY Entry, Next;

    ExAcquireFastMutex(&Queue->Lock);
    for (Entry = Queue->Messages.Flink; Entry != &Queue->Messages; Entry = Next)
    {
        Next = Entry->Flink;
        Message = CONTAINING_RECORD(Entry, WMIP_QUEUED_MESSAGE, ListEntry);
        if (Receiver && (Message->Receiver != Receiver))
            continue;

        RemoveEntryList(Entry);
        ExFreePoolWithTag(Message, TAG_WMI_TRACE);
    }
    ExReleaseFastMutex(&Queue->Lock);
}

/**
 * @brief Finds the queue of the current process, or creates it if there is a thread routine.
 */
static
PWMIP_PROCESS_QUEUE
WmipReferenceProcessQueue(
    _In_opt_ PVOID ThreadRoutine)
{
    PEPROCESS Process = PsGetCurrentProcess();
    PWMIP_PROCESS_QUEUE ProcessQueue = NULL;
    PLIST_ENTRY Entry;

    ExAcquireFastMutex(&ProcessQueueLock);
    for (Entry = ProcessQueueList.Flink; Entry != &ProcessQueueList; Entry = Entry->Flink)
    {
        ProcessQueue = CONTAINING_RECORD(Entry, WMIP_PROCESS_QUEUE, ListEntry);
        if (ProcessQueue->Process == Process)
            break;

        ProcessQueue = NULL;
    }

    if (ProcessQueue)
    {
        ProcessQueue->ReferenceCount++;
    }
    else if (ThreadRoutine)
    {
        ProcessQueue = ExAllocatePoolWithTag(NonPagedPool, sizeof(*ProcessQueue), TAG_WMI_TRACE);
        if (ProcessQueue)
        {
            RtlZeroMemory(ProcessQueue, sizeof(*ProcessQueue));
            ObReferenceObject(Process);
            ProcessQueue->Process = Process;
            ProcessQueue->ReferenceCount = 1;
            ProcessQueue->ThreadRoutine = ThreadRoutine;
            WmipInitializeQueue(&ProcessQueue->Queue);
            InsertTailList(&ProcessQueueList, &ProcessQueue->ListEntry);
        }
    }
    ExReleaseFastMutex(&ProcessQueueLock);

    return ProcessQueue;
}

static
VOID
WmipDereferenceProcessQueue(
    _In_ PWMIP_PROCESS_QUEUE ProcessQueue)
{
    BOOLEAN IsLast;

    ExAcquireFastMutex(&ProcessQueueLock);
    IsLast = !--ProcessQueue->ReferenceCount;
    if (IsLast)
        RemoveEntryList(&ProcessQueue->ListEntry);
    ExReleaseFastMutex(&ProcessQueueLock);

    if (!IsLast)
        return;

    WmipDropMessages(&ProcessQueue->Queue, NULL);
    ObDereferenceObject(ProcessQueue->Process);
    ExFreePoolWithTag(ProcessQueue, TAG_WMI_TRACE);
}

/**
 * @brief Changes if the process has a thread for its messages. Returns the previous state.
 */
static
BOOLEAN
WmipSetHasThread(
    _Inout_ PWMIP_PROCESS_QUEUE ProcessQueue,
    _In_ BOOLEAN HasThread)
{
    BOOLEAN HadThread;

    ExAcquireFastMutex(&ProcessQueue->Queue.Lock);
    HadThread = ProcessQueue->HasThread;
    ProcessQueue->HasThread = HasThread;
    ExReleaseFastMutex(&ProcessQueue->Queue.Lock);

    return HadThread;
}

static
NTSTATUS
WmipStartMessageThread(
    _In_ PWMIP_PROCESS_QUEUE ProcessQueue)
{
    HANDLE ProcessHandle, ThreadHandle;
    NTSTATUS Status;

    Status = ObOpenObjectByPointer(ProcessQueue->Process,
                                   OBJ_KERNEL_HANDLE,
                                   NULL,
                                   PROCESS_ALL_ACCESS,
                                   PsProcessType,
                                   KernelMode,
                                   &ProcessHandle);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = RtlCreateUserThread(ProcessHandle,
                                 NULL,
                                 FALSE,
                                 0,
                                 WMIP_USER_STACK_SIZE,
                                 0,
                                 (PTHREAD_START_ROUTINE)ProcessQueue->ThreadRoutine,
                                 NULL,
                                 &ThreadHandle,
                                 NULL);
    if (NT_SUCCESS(Status))
        ZwClose(ThreadHandle);
    else
        DPRINT1("Can't start the thread for provider messages: 0x%lx\n", Status);

    ZwClose(ProcessHandle);
    return Status;
}

/* REGISTRATIONS **************************************************************/

/**
 * @brief Sends a message to one provider. The caller holds the event control lock.
 */
static
NTSTATUS
WmipDeliverMessage(
    _In_ PWMIP_TRACE_REGISTRATION Registration,
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_opt_ PWMIP_TRACE_REGISTRATION ReplyObject)
{
    PWMIP_PROCESS_QUEUE ProcessQueue = Registration->ProcessQueue;
    PWMIP_TRACE_REGISTRATION Unanswered;
    NTSTATUS Status = STATUS_SUCCESS;
    ULONG Slot = 0;

    if (ReplyObject)
    {
        while ((Slot < WMI_TRACE_MAX_REPLIES) &&
               InterlockedCompareExchangePointer((PVOID*)&Registration->Replies[Slot],
                                                 ReplyObject,
                                                 NULL))
        {
            Slot++;
        }

        if (Slot == WMI_TRACE_MAX_REPLIES)
            return STATUS_UNSUCCESSFUL;

        ObReferenceObject(ReplyObject);
        Message->ReplySlot = Slot;
    }

    Message->Handle = 0;
    Message->ProviderIndex = Registration->Index;

    ProcessQueue->IsUsed = TRUE;
    if (!WmipQueueMessage(&ProcessQueue->Queue, Message, Registration))
        Status = STATUS_NO_MEMORY;

    if (NT_SUCCESS(Status) && !WmipSetHasThread(ProcessQueue, TRUE))
    {
        Status = WmipStartMessageThread(ProcessQueue);
        if (!NT_SUCCESS(Status))
        {
            WmipSetHasThread(ProcessQueue, FALSE);
            WmipDropMessages(&ProcessQueue->Queue, Registration);
        }
    }

    if (!NT_SUCCESS(Status) && ReplyObject)
    {
        Unanswered = InterlockedExchangePointer((PVOID*)&Registration->Replies[Slot], NULL);
        if (Unanswered)
            ObDereferenceObject(Unanswered);
    }

    return Status;
}

/**
 * @brief Sends a message to all registrations of a provider, or only to the ones of a process.
 *
 * The caller holds the event control lock. Returns how many registrations got the message.
 */
static
NTSTATUS
WmipBroadcastMessage(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_opt_ PWMIP_TRACE_REGISTRATION ReplyObject,
    _In_ BOOLEAN SkipClosed,
    _Out_ PULONG ReceiverCount)
{
    ULONG ProcessId = Message->TargetProcessId;
    PWMIP_TRACE_REGISTRATION Registration;
    PWMI_TRACE_MESSAGE_HEADER Copy;
    NTSTATUS Status = STATUS_SUCCESS, DeliverStatus;
    PLIST_ENTRY Entry;

    *ReceiverCount = 0;
    Copy = ExAllocatePoolWithTag(PagedPool, Message->Size, TAG_WMI_TRACE);
    if (!Copy)
        return STATUS_NO_MEMORY;

    RtlCopyMemory(Copy, Message, Message->Size);
    for (Entry = Provider->Registrations.Flink;
         Entry != &Provider->Registrations;
         Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, WMIP_TRACE_REGISTRATION, ListEntry);
        if (SkipClosed && Registration->IsClosed)
            continue;
        if (ProcessId &&
            (HandleToUlong(Registration->ProcessQueue->Process->UniqueProcessId) != ProcessId))
        {
            continue;
        }

        Copy->ReceiverCount = *ReceiverCount + 1;
        DeliverStatus = WmipDeliverMessage(Registration, Copy, ReplyObject);
        if (NT_SUCCESS(DeliverStatus))
            (*ReceiverCount)++;
        else
            Status = DeliverStatus;
    }

    ExFreePoolWithTag(Copy, TAG_WMI_TRACE);
    return *ReceiverCount ? STATUS_SUCCESS : Status;
}

/**
 * @brief Tells the applications what a provider is set to. A session that is only allowed to
 * get the events of some applications is turned off for the others.
 */
ULONG
NTAPI
WmipSendProviderSettings(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_ PWMI_TRACE_ENABLE_MESSAGE Message,
    _In_ UCHAR SessionMask,
    _In_opt_ LPCGUID SecureSession)
{
    PWMIP_TRACE_REGISTRATION Registration;
    ULONG ReceiverCount;
    PLIST_ENTRY Entry;
    NTSTATUS Status;

    for (Entry = Provider->Registrations.Flink;
         Entry != &Provider->Registrations;
         Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, WMIP_TRACE_REGISTRATION, ListEntry);
        Status = STATUS_SUCCESS;
        if (SecureSession)
        {
            Status = WmipCheckProcessAccess(SecureSession,
                                            TRACELOG_LOG_EVENT,
                                            Registration->ProcessQueue->Process);
        }

        if (Status == STATUS_ACCESS_DENIED)
            Registration->SessionMask &= ~SessionMask;
        else
            Registration->SessionMask |= SessionMask;
    }

    WmipBroadcastMessage(Provider, &Message->Header, NULL, FALSE, &ReceiverCount);
    return ReceiverCount;
}

static
NTSTATUS
WmipCreateRegistration(
    _In_ BOOLEAN IsReplyObject,
    _Outptr_ PWMIP_TRACE_REGISTRATION *Registration)
{
    OBJECT_ATTRIBUTES ObjectAttributes;
    NTSTATUS Status;

    InitializeObjectAttributes(&ObjectAttributes, NULL, 0, NULL, NULL);
    Status = ObCreateObject(KernelMode,
                            WmipRegistrationType,
                            &ObjectAttributes,
                            KernelMode,
                            NULL,
                            sizeof(**Registration),
                            0,
                            0,
                            (PVOID*)Registration);
    if (!NT_SUCCESS(Status))
        return Status;

    RtlZeroMemory(*Registration, sizeof(**Registration));
    (*Registration)->IsReplyObject = IsReplyObject;
    WmipInitializeQueue(&(*Registration)->ReplyQueue);
    return STATUS_SUCCESS;
}

/**
 * @brief Finds the running sessions that may not have the events of the current process.
 */
static
UCHAR
WmipGetAllowedSessions(
    _In_ PWMIP_TRACE_PROVIDER Provider)
{
    PWMIP_TRACE_SESSION Session;
    UCHAR SessionMask = 0xFF;
    ULONG i;

    for (i = 0; i < WMIP_MAX_PROVIDER_SESSIONS; i++)
    {
        if (!Provider->Sessions[i].IsEnabled)
            continue;

        Session = WmipReferenceSession(Provider->Sessions[i].LoggerId);
        if (!Session)
            continue;

        if ((Session->Mode & EVENT_TRACE_SECURE_MODE) &&
            (WmipCheckTraceAccess(&Session->InstanceGuid,
                                  TRACELOG_LOG_EVENT) == STATUS_ACCESS_DENIED))
        {
            SessionMask &= ~(1 << i);
        }
        WmipDereferenceSession(Session);
    }

    return SessionMask;
}

/**
 * @brief Registers a provider of the current process, and returns what it is set to.
 */
NTSTATUS
NTAPI
WmipAddTraceProvider(
    _Inout_ PWMI_TRACE_ADD_PROVIDER_REQUEST Request)
{
    BOOLEAN IsForMessages = ((Request->Type != WMI_TRACE_PROVIDER_CLASSIC) &&
                             (Request->Type != WMI_TRACE_PROVIDER_MANIFEST));
    PWMIP_TRACE_REGISTRATION Registration;
    PWMIP_TRACE_PROVIDER Provider;
    PVOID ThreadRoutine;
    HANDLE Handle;
    NTSTATUS Status;

    /* Its events come from a single process that doesn't need to register */
    if (WmipIsSecurityProvider(&Request->Guid))
        return STATUS_ACCESS_DENIED;

    Status = WmipCheckTraceAccess(&Request->Guid, TRACELOG_REGISTER_GUIDS);
    if (!NT_SUCCESS(Status))
        return Status;

    /* The library brings its own routine if it has to work without the one in ntdll */
    ThreadRoutine = WmipMessageThreadRoutine;
    if (!ThreadRoutine)
        ThreadRoutine = (PVOID)(ULONG_PTR)Request->ThreadRoutine;
    if (!ThreadRoutine || (ThreadRoutine > MmHighestUserAddress))
        return STATUS_NOT_SUPPORTED;

    Status = WmipCreateRegistration(FALSE, &Registration);
    if (!NT_SUCCESS(Status))
        return Status;

    Registration->Type = Request->Type;
    Registration->Index = Request->ProviderIndex;
    Registration->ProcessQueue = WmipReferenceProcessQueue(ThreadRoutine);
    if (!Registration->ProcessQueue)
    {
        ObDereferenceObject(Registration);
        return STATUS_NO_MEMORY;
    }

    WmipLockEventControl();

    Provider = WmipGetProvider(&Request->Guid, IsForMessages, TRUE);
    if (!Provider)
    {
        WmipUnlockEventControl();
        ObDereferenceObject(Registration);
        return STATUS_NO_MEMORY;
    }

    Registration->Provider = Provider;
    Registration->SessionMask = WmipGetAllowedSessions(Provider);
    InsertHeadList(&Provider->Registrations, &Registration->ListEntry);

    WmipFillProviderSettings(Provider, &Request->Current);

    /* This drops the registration if it fails */
    Status = ObInsertObject(Registration, NULL, WMIP_REGISTRATION_ACCESS, 0, NULL, &Handle);
    if (NT_SUCCESS(Status))
        Request->Handle = HandleToUlong(Handle);

    WmipUnlockEventControl();
    return Status;
}

/**
 * @brief Lists the applications with a registered provider and the sessions that get its events.
 */
VOID
NTAPI
WmipDescribeRegistrations(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _Inout_ PWMIP_PROVIDER_REPORT Report)
{
    PWMIP_TRACE_REGISTRATION Registration;
    PLIST_ENTRY Entry;
    ULONG ProcessId;

    for (Entry = Provider->Registrations.Flink;
         Entry != &Provider->Registrations;
         Entry = Entry->Flink)
    {
        Registration = CONTAINING_RECORD(Entry, WMIP_TRACE_REGISTRATION, ListEntry);
        ProcessId = HandleToUlong(Registration->ProcessQueue->Process->UniqueProcessId);
        if (Registration->Type == WMI_TRACE_PROVIDER_CLASSIC)
            WmipReportClassicInstance(Report, Provider, TRACE_PROVIDER_FLAG_LEGACY, ProcessId);
        else
            WmipReportInstance(Report, Provider, 0, ProcessId, Registration->SessionMask);
    }
}

/**
 * @brief Gets the provider that a handle belongs to. The caller has to dereference the object.
 */
NTSTATUS
NTAPI
WmipReferenceRegistration(
    _In_ HANDLE Handle,
    _In_ KPROCESSOR_MODE AccessMode,
    _Outptr_ PVOID *Object,
    _Outptr_ PWMIP_TRACE_PROVIDER *Provider,
    _Out_ PUCHAR SessionMask)
{
    PWMIP_TRACE_REGISTRATION Registration;
    NTSTATUS Status;

    Status = ObReferenceObjectByHandle(Handle,
                                       TRACELOG_REGISTER_GUIDS,
                                       WmipRegistrationType,
                                       AccessMode,
                                       (PVOID*)&Registration,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Registration->IsReplyObject)
    {
        ObDereferenceObject(Registration);
        return STATUS_INVALID_HANDLE;
    }

    *Object = Registration;
    *Provider = Registration->Provider;
    *SessionMask = Registration->SessionMask;
    return STATUS_SUCCESS;
}

/* MESSAGES *******************************************************************/

/**
 * @brief Creates the object that collects the answers to a message, and a handle for the sender.
 */
static
NTSTATUS
WmipCreateReplyObject(
    _Outptr_ PWMIP_TRACE_REGISTRATION *ReplyObject,
    _Out_ PHANDLE Handle)
{
    PWMIP_TRACE_REGISTRATION Registration;
    PVOID Object;
    NTSTATUS Status;

    Status = WmipCreateRegistration(TRUE, &Registration);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = ObInsertObject(Registration, NULL, WMIP_REGISTRATION_ACCESS, 1, &Object, Handle);
    if (NT_SUCCESS(Status))
        *ReplyObject = Registration;

    return Status;
}

/**
 * @brief Sends a message of an application to the ones that registered for it.
 */
NTSTATUS
NTAPI
WmipSendTraceMessage(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message)
{
    BOOLEAN IsForMessages = (Message->Type != WMI_TRACE_MESSAGE_PRIVATE_SESSION);
    PWMIP_TRACE_REGISTRATION ReplyObject = NULL;
    PWMIP_TRACE_PROVIDER Provider;
    ULONG ReceiverCount = 0;
    HANDLE Handle = NULL;
    NTSTATUS Status;

    if (Message->Size > WMI_TRACE_MAX_MESSAGE_SIZE)
        return STATUS_INVALID_BUFFER_SIZE;

    /* Private sessions belong to those who may control the kernel session */
    if (!IsForMessages)
    {
        Status = WmipCheckTraceAccess(&SystemTraceControlGuid, TRACELOG_GUID_ENABLE);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    Message->SourceProcessId = HandleToUlong(PsGetCurrentProcessId());

    WmipLockEventControl();

    Provider = WmipGetProvider(&Message->TargetGuid, IsForMessages, FALSE);
    if (!Provider)
    {
        Status = STATUS_WMI_GUID_NOT_FOUND;
        goto Exit;
    }

    Status = WmipCheckTraceAccess(&Message->TargetGuid,
                                  IsForMessages ? WMIGUID_NOTIFICATION : TRACELOG_GUID_ENABLE);
    if (!NT_SUCCESS(Status))
        goto Exit;

    if (IsListEmpty(&Provider->Registrations))
    {
        Status = STATUS_WMI_INSTANCE_NOT_FOUND;
        goto Exit;
    }

    if (Message->WantsReply == TRUE)
    {
        Status = WmipCreateReplyObject(&ReplyObject, &Handle);
        if (!NT_SUCCESS(Status))
            goto Exit;
    }

    Status = WmipBroadcastMessage(Provider, Message, ReplyObject, TRUE, &ReceiverCount);

Exit:
    WmipUnlockEventControl();

    if (ReplyObject)
    {
        ObDereferenceObject(ReplyObject);
        if (!NT_SUCCESS(Status))
            ObCloseHandle(Handle, ExGetPreviousMode());
    }

    Message->ReceiverCount = ReceiverCount;
    Message->Handle = HandleToUlong(Handle);
    return Status;
}

/**
 * @brief Waits for the next message to any provider of the current process.
 */
NTSTATUS
NTAPI
WmipGetTraceMessage(
    _Out_writes_bytes_to_(BufferSize, *ReturnSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize)
{
    PWMIP_PROCESS_QUEUE ProcessQueue;
    NTSTATUS Status = STATUS_INVALID_PARAMETER;

    *ReturnSize = 0;
    ProcessQueue = WmipReferenceProcessQueue(NULL);
    if (!ProcessQueue)
        return Status;

    /* Nobody waits before the first message, that one starts the thread */
    if (ProcessQueue->IsUsed)
    {
        Status = WmipReadMessage(&ProcessQueue->Queue,
                                 WMIP_MESSAGE_TIMEOUT,
                                 TRUE,
                                 Buffer,
                                 BufferSize,
                                 ReturnSize);

        /* The thread goes away now, unless a message just came in */
        if (Status == STATUS_TIMEOUT)
        {
            ExAcquireFastMutex(&ProcessQueue->Queue.Lock);
            if (IsListEmpty(&ProcessQueue->Queue.Messages))
                ProcessQueue->HasThread = FALSE;
            else
                Status = STATUS_USER_APC;
            ExReleaseFastMutex(&ProcessQueue->Queue.Lock);
        }
    }

    WmipDereferenceProcessQueue(ProcessQueue);
    return Status;
}

/**
 * @brief Answers a message that a provider got.
 */
NTSTATUS
NTAPI
WmipSendTraceReply(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message)
{
    PWMIP_TRACE_REGISTRATION Registration, ReplyObject = NULL;
    NTSTATUS Status;

    Message->SourceProcessId = HandleToUlong(PsGetCurrentProcessId());

    Status = ObReferenceObjectByHandle(UlongToHandle((ULONG)Message->Handle),
                                       WMIGUID_NOTIFICATION,
                                       WmipRegistrationType,
                                       ExGetPreviousMode(),
                                       (PVOID*)&Registration,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Registration->IsReplyObject)
    {
        ObDereferenceObject(Registration);
        return STATUS_INVALID_HANDLE;
    }

    if (Message->ReplySlot < WMI_TRACE_MAX_REPLIES)
    {
        ReplyObject = InterlockedExchangePointer(
            (PVOID*)&Registration->Replies[Message->ReplySlot],
            NULL);
    }
    ObDereferenceObject(Registration);

    if (!ReplyObject)
        return STATUS_INVALID_PARAMETER;

    if (ReplyObject->IsClosed)
        Status = STATUS_WMI_GUID_DISCONNECTED;
    else if (!WmipQueueMessage(&ReplyObject->ReplyQueue, Message, NULL))
        Status = STATUS_NO_MEMORY;

    ObDereferenceObject(ReplyObject);
    return Status;
}

/**
 * @brief Waits for the next answer to a message.
 */
NTSTATUS
NTAPI
WmipGetTraceReply(
    _In_ HANDLE Handle,
    _Out_writes_bytes_to_(BufferSize, *ReturnSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReturnSize)
{
    PWMIP_TRACE_REGISTRATION ReplyObject;
    NTSTATUS Status;

    *ReturnSize = 0;
    Status = ObReferenceObjectByHandle(Handle,
                                       WMIGUID_NOTIFICATION,
                                       WmipRegistrationType,
                                       ExGetPreviousMode(),
                                       (PVOID*)&ReplyObject,
                                       NULL);
    if (!NT_SUCCESS(Status))
        return Status;

    if (ReplyObject->IsReplyObject)
    {
        Status = WmipReadMessage(&ReplyObject->ReplyQueue,
                                 WMIP_REPLY_TIMEOUT,
                                 FALSE,
                                 Buffer,
                                 BufferSize,
                                 ReturnSize);
    }
    else
    {
        Status = STATUS_INVALID_HANDLE;
    }

    ObDereferenceObject(ReplyObject);
    return Status;
}

/* OBJECT TYPE ****************************************************************/

/**
 * @brief Only the process that registered a provider can have a handle to it.
 */
static
NTSTATUS
NTAPI
WmipOpenRegistration(
    _In_ OB_OPEN_REASON Reason,
    _In_ KPROCESSOR_MODE AccessMode,
    _In_opt_ PEPROCESS Process,
    _In_ PVOID Object,
    _Inout_ PACCESS_MASK GrantedAccess,
    _In_ ULONG HandleCount)
{
    UNREFERENCED_PARAMETER(AccessMode);
    UNREFERENCED_PARAMETER(Process);
    UNREFERENCED_PARAMETER(Object);
    UNREFERENCED_PARAMETER(GrantedAccess);
    UNREFERENCED_PARAMETER(HandleCount);

    return (Reason == ObCreateHandle) ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

static
VOID
NTAPI
WmipCloseRegistration(
    _In_opt_ PEPROCESS Process,
    _In_ PVOID Object,
    _In_ ACCESS_MASK GrantedAccess,
    _In_ ULONG_PTR ProcessHandleCount,
    _In_ ULONG_PTR SystemHandleCount)
{
    PWMIP_TRACE_REGISTRATION Registration = Object;

    UNREFERENCED_PARAMETER(Process);
    UNREFERENCED_PARAMETER(GrantedAccess);
    UNREFERENCED_PARAMETER(ProcessHandleCount);

    if (SystemHandleCount == 1)
        Registration->IsClosed = TRUE;
}

/**
 * @brief Tells everybody who still waits for an answer that there won't be one.
 */
static
VOID
WmipAbandonReplies(
    _Inout_ PWMIP_TRACE_REGISTRATION Registration)
{
    WMI_TRACE_MESSAGE_HEADER Message = { 0 };
    PWMIP_TRACE_REGISTRATION ReplyObject;
    ULONG i;

    Message.Type = WMI_TRACE_MESSAGE_NO_REPLY;
    Message.Size = sizeof(Message);
    Message.SourceGuid = Registration->Provider->Guid;

    for (i = 0; i < WMI_TRACE_MAX_REPLIES; i++)
    {
        ReplyObject = InterlockedExchangePointer((PVOID*)&Registration->Replies[i], NULL);
        if (!ReplyObject)
            continue;

        if (!ReplyObject->IsClosed)
            WmipQueueMessage(&ReplyObject->ReplyQueue, &Message, NULL);
        ObDereferenceObject(ReplyObject);
    }
}

static
VOID
NTAPI
WmipDeleteRegistration(
    _In_ PVOID Object)
{
    PWMIP_TRACE_REGISTRATION Registration = Object;

    if (Registration->IsReplyObject)
    {
        WmipDropMessages(&Registration->ReplyQueue, NULL);
        return;
    }

    if (Registration->Provider)
    {
        WmipLockEventControl();
        RemoveEntryList(&Registration->ListEntry);
        WmipAbandonReplies(Registration);
        WmipReleaseProvider(Registration->Provider);
        WmipUnlockEventControl();
    }

    if (Registration->ProcessQueue)
    {
        WmipDropMessages(&Registration->ProcessQueue->Queue, Registration);
        WmipDereferenceProcessQueue(Registration->ProcessQueue);
    }
}

NTSTATUS
NTAPI
WmipInitializeRegistrations(VOID)
{
    UNICODE_STRING TypeName = RTL_CONSTANT_STRING(L"EtwRegistration");
    OBJECT_TYPE_INITIALIZER Initializer = { 0 };
    NTSTATUS Status;

    ExInitializeFastMutex(&ProcessQueueLock);

    Initializer.Length = sizeof(Initializer);
    Initializer.InvalidAttributes = OBJ_OPENLINK;
    Initializer.GenericMapping.GenericRead = STANDARD_RIGHTS_READ;
    Initializer.GenericMapping.GenericWrite = STANDARD_RIGHTS_WRITE;
    Initializer.GenericMapping.GenericExecute = STANDARD_RIGHTS_EXECUTE;
    Initializer.GenericMapping.GenericAll = WMIP_REGISTRATION_ACCESS;
    Initializer.ValidAccessMask = WMIP_REGISTRATION_ACCESS;
    Initializer.PoolType = NonPagedPool;
    Initializer.DefaultNonPagedPoolCharge = sizeof(WMIP_TRACE_REGISTRATION);
    Initializer.OpenProcedure = WmipOpenRegistration;
    Initializer.CloseProcedure = WmipCloseRegistration;
    Initializer.DeleteProcedure = WmipDeleteRegistration;

    Status = ObCreateObjectType(&TypeName, &Initializer, NULL, &WmipRegistrationType);
    if (!NT_SUCCESS(Status))
        DPRINT1("Failed to create the type for event providers: 0x%lx\n", Status);

    return Status;
}
