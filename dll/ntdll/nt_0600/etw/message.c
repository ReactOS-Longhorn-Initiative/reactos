/*
 * PROJECT:     ReactOS NT Layer/System API
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Messages between trace controllers and event providers
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/* INCLUDES *******************************************************************/

#include "provider.h"

#include <csr/csr.h>

#define NDEBUG
#include <debug.h>

/* GLOBALS ********************************************************************/

#define TRACE_FIRST_MESSAGE_SIZE 0x400

static LONG IsLibraryPinned;

/* Set if a callback answers a message on its own. Protected by TraceProviderLock */
static BOOLEAN IsReplySent;

/* FUNCTIONS ******************************************************************/

/**
 * @brief Keeps the library loaded, because the kernel can start the message thread at any time.
 */
BOOLEAN
NTAPI
TracePrepareMessageThread(VOID)
{
    PVOID BaseAddress;
    NTSTATUS Status;

    if (IsLibraryPinned)
        return TRUE;

    if (!RtlPcToFileHeader((PVOID)(ULONG_PTR)EtwpNotificationThread, &BaseAddress))
        return FALSE;

    Status = LdrAddRefDll(LDR_ADDREF_DLL_PIN, BaseAddress);
    if (!NT_SUCCESS(Status))
        return FALSE;

    InterlockedExchange(&IsLibraryPinned, TRUE);
    return TRUE;
}

/**
 * @brief Hands a message to a provider, if it is of the kind that the provider registered for.
 */
static
BOOLEAN
TraceDispatchMessage(
    _Inout_ PTRACE_PROVIDER Provider,
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message,
    _Inout_ PULONG Result)
{
    BOOLEAN WritesEvents = ((Provider->Type == WMI_TRACE_PROVIDER_CLASSIC) ||
                            (Provider->Type == WMI_TRACE_PROVIDER_MANIFEST));

    if (Message->Type == WMI_TRACE_MESSAGE_ENABLE)
    {
        if (!WritesEvents)
            return FALSE;

        Message->Handle = HandleToUlong(Provider->KernelHandle);
        TraceApplySettings(Provider, (PWMI_TRACE_ENABLE_MESSAGE)Message, TRUE);
        return TRUE;
    }

    /* Sessions inside of the application don't exist yet, so nobody can start one */
    if (Message->Type == WMI_TRACE_MESSAGE_PRIVATE_SESSION)
    {
        if (!WritesEvents)
            return FALSE;

        *Result = ERROR_NOT_SUPPORTED;
        return TRUE;
    }

    if (Message->Type != Provider->Type)
        return FALSE;

    Message->Handle = HandleToUlong(Provider->KernelHandle);
    *Result = Provider->Callback(Message, Provider->Context);
    return TRUE;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwDeliverDataBlock(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message)
{
    ULONG Index = Message->ProviderIndex;
    ULONG ReplySlot = Message->ReplySlot;
    BOOLEAN WantsReply = (Message->WantsReply == TRUE);
    GUID Guid = Message->TargetGuid;
    BOOLEAN IsFound = FALSE;
    PTRACE_PROVIDER Provider;
    ULONG Error = ERROR_SUCCESS;
    HANDLE KernelHandle = NULL;
    ULONG i, Last;

    /* Without an index, everybody who registered for the GUID gets the message */
    i = (Index < TRACE_MAX_PROVIDERS) ? Index : 0;
    Last = (Index < TRACE_MAX_PROVIDERS) ? Index : (TRACE_MAX_PROVIDERS - 1);

    RtlEnterCriticalSection(&TraceProviderLock);
    IsReplySent = FALSE;

    for (; i <= Last; i++)
    {
        Provider = TraceProviders[i];
        if (!Provider || !Provider->Generation || !IsEqualGUID(&Provider->Guid, &Guid))
            continue;

        KernelHandle = Provider->KernelHandle;
        if (TraceDispatchMessage(Provider, Message, &Error))
            IsFound = TRUE;
    }

    if (IsReplySent)
        WantsReply = FALSE;
    RtlLeaveCriticalSection(&TraceProviderLock);

    if (!IsFound)
        return ERROR_WMI_INSTANCE_NOT_FOUND;

    if (!WantsReply)
        return Error;

    /* The message is sent back as the answer, unless the provider failed */
    if (Error != ERROR_SUCCESS)
    {
        Message->Type = WMI_TRACE_MESSAGE_NO_REPLY;
        Message->Size = sizeof(*Message);
    }
    Message->WantsReply = FALSE;
    Message->ReplySlot = ReplySlot;
    Message->Handle = HandleToUlong(KernelHandle);
    return EtwReplyNotification(Message);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwReplyNotification(
    _In_ PWMI_TRACE_MESSAGE_HEADER Message)
{
    ULONG ReturnLength;
    NTSTATUS Status;

    Status = NtTraceControl(WMI_TRACE_SEND_REPLY,
                            Message,
                            Message->Size,
                            NULL,
                            0,
                            &ReturnLength);
    IsReplySent = TRUE;
    return RtlNtStatusToDosError(Status);
}

/**
 * @brief Collects the answers to a message. Each one starts with the offset to the next.
 */
static
ULONG
TraceReceiveReplies(
    _In_ ULONG64 ReplyHandle,
    _In_ ULONG ReplyCount,
    _Out_writes_bytes_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG ReplyReceived,
    _Out_ PULONG ReplySizeNeeded)
{
    PWMI_TRACE_MESSAGE_HEADER Message, Last = NULL;
    ULONG Offset = 0, TotalSize = 0, Error = ERROR_SUCCESS;
    BOOLEAN IsTooSmall = FALSE;
    ULONG ReturnLength, i;
    NTSTATUS Status;

    for (i = 0; i < ReplyCount; i++)
    {
        Message = (PWMI_TRACE_MESSAGE_HEADER)((PUCHAR)Buffer + Offset);
        Status = NtTraceControl(WMI_TRACE_GET_REPLY,
                                &ReplyHandle,
                                sizeof(ReplyHandle),
                                Message,
                                BufferSize - Offset,
                                &ReturnLength);
        Error = RtlNtStatusToDosError(Status);
        ReturnLength = ALIGN_UP_BY(ReturnLength, sizeof(ULONG64));

        /* The size of the answers that don't fit is still needed */
        if (Error == ERROR_INSUFFICIENT_BUFFER)
        {
            IsTooSmall = TRUE;
            TotalSize += ReturnLength;
            continue;
        }
        if (Error != ERROR_SUCCESS)
            break;

        Message->Reserved = ReturnLength;
        Last = Message;
        Offset = min(Offset + ReturnLength, BufferSize);
        TotalSize += ReturnLength;
    }

    if (Last)
        Last->Reserved = 0;

    *ReplyReceived = i;
    *ReplySizeNeeded = TotalSize;
    if ((Error == ERROR_SUCCESS) && IsTooSmall)
        Error = ERROR_INSUFFICIENT_BUFFER;

    return Error;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwSendNotification(
    _Inout_ PWMI_TRACE_MESSAGE_HEADER Message,
    _In_ ULONG ReplySize,
    _Out_writes_bytes_opt_(ReplySize) PVOID ReplyBuffer,
    _Out_ PULONG ReplyReceived,
    _Out_ PULONG ReplySizeNeeded)
{
    UCHAR WantsReply = Message->WantsReply;
    ULONG ReturnLength, Error;
    NTSTATUS Status;

    if ((WantsReply == TRUE) && (!ReplySize || !ReplyBuffer))
        return ERROR_INVALID_PARAMETER;

    Status = NtTraceControl(WMI_TRACE_SEND_MESSAGE,
                            Message,
                            Message->Size,
                            Message,
                            sizeof(*Message),
                            &ReturnLength);
    if (!NT_SUCCESS(Status))
        return RtlNtStatusToDosError(Status);

    if (!WantsReply || !Message->ReceiverCount)
        return ERROR_SUCCESS;

    Error = TraceReceiveReplies(Message->Handle,
                                Message->ReceiverCount,
                                ReplyBuffer,
                                ReplySize,
                                ReplyReceived,
                                ReplySizeNeeded);
    if (Message->Handle)
        NtClose(UlongToHandle((ULONG)Message->Handle));

    return Error;
}

/**
 * @brief Delivers messages until there is an error. STATUS_BUFFER_TOO_SMALL returns the new size.
 */
static
NTSTATUS
TraceDeliverMessages(
    _Out_writes_bytes_(*BufferSize) PWMI_TRACE_MESSAGE_HEADER Message,
    _Inout_ PULONG BufferSize)
{
    ULONG ReturnLength;
    NTSTATUS Status;

    for (;;)
    {
        Status = NtTraceControl(WMI_TRACE_GET_MESSAGE,
                                NULL,
                                0,
                                Message,
                                *BufferSize,
                                &ReturnLength);
        if (Status == STATUS_SUCCESS)
        {
            EtwDeliverDataBlock(Message);
        }
        else if (Status != STATUS_USER_APC)
        {
            if (Status == STATUS_BUFFER_TOO_SMALL)
                *BufferSize = ReturnLength;
            return Status;
        }
    }
}

/**
 * @brief The kernel starts this thread when the first message for the application comes in.
 *
 * @implemented
 */
VOID
NTAPI
EtwpNotificationThread(
    _In_opt_ PVOID Parameter)
{
    ULONG BufferSize = TRACE_FIRST_MESSAGE_SIZE;
    PWMI_TRACE_MESSAGE_HEADER Message;
    NTSTATUS Status;

    UNREFERENCED_PARAMETER(Parameter);

    CsrNewThread();

    do
    {
        Message = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, BufferSize);
        if (!Message)
            break;

        Status = TraceDeliverMessages(Message, &BufferSize);
        RtlFreeHeap(RtlGetProcessHeap(), 0, Message);
    } while (Status == STATUS_BUFFER_TOO_SMALL);

    RtlExitUserThread(STATUS_SUCCESS);
}
