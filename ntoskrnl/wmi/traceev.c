/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Writes events and messages to event trace sessions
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

/* Set in the size of an event that starts with an EVENT_TRACE_HEADER */
#define WMIP_EVENT_HAS_HEADER 0x80000000

#define WMIP_MAX_MOF_FIELDS 16
#define WMIP_MAX_MESSAGE_DATA (TRACE_MESSAGE_MAXIMUM_SIZE - 48)

C_ASSERT(sizeof(EVENT_TRACE_HEADER) == sizeof(WNODE_HEADER));

/* The start of an event, the caller may use either header */
typedef union _WMIP_EVENT_HEADER
{
    WNODE_HEADER Wnode;
    EVENT_TRACE_HEADER Event;
    WMI_TRACE_INSTANCE_EVENT Instance;
} WMIP_EVENT_HEADER, *PWMIP_EVENT_HEADER;

/* Kernel callers pass a va_list, applications an array of pointers and sizes */
typedef struct _WMIP_MESSAGE_ARGUMENTS
{
    BOOLEAN IsArray;
    PULONG_PTR Next;
    PULONG_PTR End;
    va_list List;
} WMIP_MESSAGE_ARGUMENTS, *PWMIP_MESSAGE_ARGUMENTS;

/**
 * @brief Tells why there was no room for an event.
 */
static
NTSTATUS
WmipGetLostStatus(
    _In_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG Size)
{
    Size = ALIGN_UP_BY(Size, WMI_TRACE_ALIGNMENT);
    if (Size > MAXUSHORT)
        return STATUS_INTEGER_OVERFLOW;
    if (Size > Session->BufferSize - sizeof(WMI_TRACE_BUFFER))
        return STATUS_BUFFER_OVERFLOW;

    return STATUS_NO_MEMORY;
}

/**
 * @brief Checks if a session takes events from this caller.
 */
static
NTSTATUS
WmipCheckEventSource(
    _In_ PWMIP_TRACE_SESSION Session,
    _In_ KPROCESSOR_MODE AccessMode)
{
    if (Session->Mode & EVENT_TRACE_SECURE_MODE)
        return STATUS_ACCESS_DENIED;

    /* Kernel events can come at an IRQL that is too high for paged buffers */
    if ((AccessMode == KernelMode) && (Session->PoolType == PagedPool))
        return STATUS_NOT_SUPPORTED;

    return STATUS_SUCCESS;
}

/**
 * @brief Copies the header of an event, and the list of the data that follows it elsewhere.
 */
static
NTSTATUS
WmipCaptureEvent(
    _In_ PWNODE_HEADER Wnode,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PWMIP_EVENT_HEADER Header,
    _Out_ PULONG HeaderSize,
    _Out_writes_to_(WMIP_MAX_MOF_FIELDS, *FieldCount) PMOF_FIELD Fields,
    _Out_ PULONG FieldCount)
{
    NTSTATUS Status = STATUS_SUCCESS;
    ULONG Size, FieldsSize;
    UCHAR HeaderType;

    *HeaderSize = sizeof(Header->Event);
    *FieldCount = 0;

    _SEH2_TRY
    {
        if (AccessMode != KernelMode)
            ProbeForRead(Wnode, sizeof(*Wnode), sizeof(ULONG));

        Header->Wnode = *Wnode;
        Size = Header->Wnode.BufferSize;
        if (Size & WMIP_EVENT_HAS_HEADER)
        {
            HeaderType = Header->Event.HeaderType;
            if ((HeaderType == WMI_TRACE_HEADER_INSTANCE32) ||
                (HeaderType == WMI_TRACE_HEADER_INSTANCE64))
            {
                *HeaderSize = sizeof(Header->Instance);
            }
            Size = Header->Event.Size;
        }

        if (!(Header->Wnode.Flags & (WNODE_FLAG_TRACED_GUID | WNODE_FLAG_LOG_WNODE)) ||
            (Size < *HeaderSize))
        {
            Status = STATUS_INVALID_PARAMETER;
        }
        else if (AccessMode != KernelMode)
        {
            ProbeForRead(Wnode, Size, sizeof(ULONG));
        }

        if (NT_SUCCESS(Status) && (*HeaderSize > sizeof(*Wnode)))
            RtlCopyMemory(&Header->Wnode + 1, Wnode + 1, *HeaderSize - sizeof(*Wnode));

        if (NT_SUCCESS(Status) && (Header->Wnode.Flags & WNODE_FLAG_USE_MOF_PTR))
        {
            FieldsSize = Size - *HeaderSize;
            if (FieldsSize <= WMIP_MAX_MOF_FIELDS * sizeof(*Fields))
            {
                RtlCopyMemory(Fields, (PUCHAR)Wnode + *HeaderSize, FieldsSize);
                *FieldCount = FieldsSize / sizeof(*Fields);
            }
            else
            {
                Status = STATUS_ARRAY_BOUNDS_EXCEEDED;
            }
        }

        if (NT_SUCCESS(Status) && (Header->Wnode.Flags & WNODE_FLAG_USE_GUID_PTR))
        {
            LPCGUID Guid = (LPCGUID)(ULONG_PTR)Header->Event.GuidPtr;

            if (AccessMode != KernelMode)
                ProbeForRead(Guid, sizeof(*Guid), sizeof(ULONG));
            Header->Event.Guid = *Guid;
        }
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    return Status;
}

/**
 * @brief Copies the data of an event behind its header, which already is in the buffer.
 */
static
NTSTATUS
WmipCopyEventData(
    _Out_writes_bytes_(DataSize) PUCHAR Output,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _In_reads_(FieldCount) PMOF_FIELD Fields,
    _In_ ULONG FieldCount,
    _In_ KPROCESSOR_MODE AccessMode)
{
    NTSTATUS Status = STATUS_SUCCESS;
    PVOID Field;
    ULONG i;

    _SEH2_TRY
    {
        if (!FieldCount)
            RtlCopyMemory(Output, Data, DataSize);

        for (i = 0; i < FieldCount; i++)
        {
            Field = (PVOID)(ULONG_PTR)Fields[i].DataPtr;
            if (!Field || !Fields[i].Length)
                continue;

            if (AccessMode != KernelMode)
                ProbeForRead(Field, Fields[i].Length, sizeof(UCHAR));

            RtlCopyMemory(Output, Field, Fields[i].Length);
            Output += Fields[i].Length;
        }
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    return Status;
}

/**
 * @brief Writes an event. If the handle is 0, the event itself tells the session.
 */
NTSTATUS
NTAPI
WmipWriteEvent(
    _In_ TRACEHANDLE TraceHandle,
    _In_ PWNODE_HEADER Wnode,
    _In_ KPROCESSOR_MODE AccessMode)
{
    ULONG HeaderSize, DataSize, Size, FieldCount, i;
    MOF_FIELD Fields[WMIP_MAX_MOF_FIELDS];
    PWMIP_TRACE_SESSION Session;
    PWMIP_TRACE_BUFFER Buffer;
    PWMIP_EVENT_HEADER Event;
    WMIP_EVENT_HEADER Header;
    LARGE_INTEGER TimeStamp;
    BOOLEAN HasHeader;
    PETHREAD Thread;
    NTSTATUS Status;

    if (!Wnode)
        return STATUS_INVALID_PARAMETER;

    Status = WmipCaptureEvent(Wnode, AccessMode, &Header, &HeaderSize, Fields, &FieldCount);
    if (!NT_SUCCESS(Status))
        return Status;

    if (!TraceHandle)
        TraceHandle = Header.Wnode.HistoricalContext;
    Session = WmipReferenceSession((USHORT)TraceHandle);
    if (!Session)
        return STATUS_INVALID_HANDLE;

    Status = WmipCheckEventSource(Session, AccessMode);
    if (!NT_SUCCESS(Status))
        goto Exit;

    HasHeader = !!(Header.Wnode.BufferSize & WMIP_EVENT_HAS_HEADER);
    Size = HasHeader ? Header.Event.Size : Header.Wnode.BufferSize;
    DataSize = Size - HeaderSize;
    if (Header.Wnode.Flags & WNODE_FLAG_USE_MOF_PTR)
    {
        Size = HeaderSize;
        for (i = 0; i < FieldCount; i++)
        {
            if (Fields[i].Length > Session->BufferSize - sizeof(WMI_TRACE_BUFFER) - Size)
            {
                Status = STATUS_BUFFER_OVERFLOW;
                goto Exit;
            }
            if (Fields[i].DataPtr)
                Size += Fields[i].Length;
        }
        DataSize = 0;
    }

    Event = WmipReserveEvent(Session, Size, &Buffer, &TimeStamp);
    if (!Event)
    {
        Status = WmipGetLostStatus(Session, Size);
        goto Exit;
    }

    /* The header is there even if the data turns out to be bad, so the next event can be found */
    RtlCopyMemory(Event, &Header, HeaderSize);
    Event->Event.Size = (USHORT)Size;
    if (HasHeader)
    {
        Thread = PsGetCurrentThread();
        if (!(Header.Event.Flags & WNODE_FLAG_USE_TIMESTAMP))
            Event->Event.TimeStamp = TimeStamp;
        Event->Event.ThreadId = HandleToUlong(Thread->Cid.UniqueThread);
        Event->Event.ProcessId = HandleToUlong(Thread->Cid.UniqueProcess);
        Event->Event.KernelTime = Thread->Tcb.KernelTime;
        Event->Event.UserTime = Thread->Tcb.UserTime;
    }

    Status = WmipCopyEventData((PUCHAR)Event + HeaderSize,
                               (PUCHAR)Wnode + HeaderSize,
                               DataSize,
                               Fields,
                               FieldCount,
                               AccessMode);
    WmipFinishEvent(Buffer);

Exit:
    WmipDereferenceSession(Session);
    return Status;
}

/* MESSAGES *******************************************************************/

/**
 * @brief Gets the next argument of a message. Returns FALSE after the last one.
 */
static
BOOLEAN
WmipNextArgument(
    _Inout_ PWMIP_MESSAGE_ARGUMENTS Arguments,
    _Out_ PVOID *Argument,
    _Out_ PSIZE_T Size)
{
    *Size = 0;

    if (!Arguments->IsArray)
    {
        *Argument = va_arg(Arguments->List, PVOID);
        if (*Argument)
            *Size = va_arg(Arguments->List, SIZE_T);
        return *Argument != NULL;
    }

    if (Arguments->Next >= Arguments->End)
        ExRaiseStatus(STATUS_INVALID_BUFFER_SIZE);

    *Argument = (PVOID)*Arguments->Next++;
    if (!*Argument)
        return FALSE;

    if (Arguments->Next >= Arguments->End)
        ExRaiseStatus(STATUS_INVALID_BUFFER_SIZE);

    *Size = *Arguments->Next++;
    ProbeForRead(*Argument, *Size, sizeof(UCHAR));
    return TRUE;
}

static
ULONG
WmipGetArgumentsSize(
    _In_ WMIP_MESSAGE_ARGUMENTS *Arguments)
{
    SIZE_T TotalSize = 0, Size;
    PVOID Argument;

    while (WmipNextArgument(Arguments, &Argument, &Size))
    {
        if (Size > WMIP_MAX_MESSAGE_DATA - TotalSize)
            ExRaiseStatus(STATUS_INVALID_BUFFER_SIZE);
        TotalSize += Size;
    }

    return (ULONG)TotalSize;
}

/**
 * @brief Tells how much room the fields take that a message can have between header and data.
 */
static
ULONG
WmipGetMessageFieldsSize(
    _In_ ULONG Flags)
{
    ULONG Size = 0;

    if (Flags & TRACE_MESSAGE_SEQUENCE)
        Size += sizeof(ULONG);
    if (Flags & TRACE_MESSAGE_COMPONENTID)
        Size += sizeof(ULONG);
    else if (Flags & TRACE_MESSAGE_GUID)
        Size += sizeof(GUID);
    if (Flags & (TRACE_MESSAGE_TIMESTAMP | TRACE_MESSAGE_PERFORMANCE_TIMESTAMP))
        Size += sizeof(LARGE_INTEGER);
    if (Flags & TRACE_MESSAGE_SYSTEMINFO)
        Size += 2 * sizeof(ULONG);

    return Size;
}

static
PUCHAR
WmipWriteMessageFields(
    _Out_ PWMI_TRACE_MESSAGE Message,
    _In_ PWMIP_TRACE_SESSION Session,
    _In_ LPCGUID Guid,
    _In_ LARGE_INTEGER TimeStamp)
{
    PUCHAR Output = (PUCHAR)(Message + 1);
    ULONG Flags = Message->Flags;
    ULONG Ids[2], Sequence = 0;

    if (Session->Sequence)
        Sequence = InterlockedIncrement(Session->Sequence);

    /* None of the fields are aligned */
    if (Flags & TRACE_MESSAGE_SEQUENCE)
    {
        RtlCopyMemory(Output, &Sequence, sizeof(Sequence));
        Output += sizeof(Sequence);
    }

    if (Flags & TRACE_MESSAGE_COMPONENTID)
    {
        RtlCopyMemory(Output, &Guid->Data1, sizeof(Guid->Data1));
        Output += sizeof(Guid->Data1);
    }
    else if (Flags & TRACE_MESSAGE_GUID)
    {
        RtlCopyMemory(Output, Guid, sizeof(*Guid));
        Output += sizeof(*Guid);
    }

    if (Flags & (TRACE_MESSAGE_TIMESTAMP | TRACE_MESSAGE_PERFORMANCE_TIMESTAMP))
    {
        RtlCopyMemory(Output, &TimeStamp, sizeof(TimeStamp));
        Output += sizeof(TimeStamp);
    }

    if (Flags & TRACE_MESSAGE_SYSTEMINFO)
    {
        Ids[0] = HandleToUlong(PsGetCurrentThreadId());
        Ids[1] = HandleToUlong(PsGetCurrentProcessId());
        RtlCopyMemory(Output, Ids, sizeof(Ids));
        Output += sizeof(Ids);
    }

    return Output;
}

/**
 * @brief Writes a message, raises an exception if the arguments are bad.
 */
static
NTSTATUS
WmipWriteMessageArguments(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG Flags,
    _In_ LPCGUID Guid,
    _In_ USHORT Number,
    _In_ PWMIP_MESSAGE_ARGUMENTS SizeArguments,
    _In_ PWMIP_MESSAGE_ARGUMENTS Arguments,
    _Inout_ PWMIP_TRACE_BUFFER *Buffer)
{
    PWMI_TRACE_MESSAGE Message;
    LARGE_INTEGER TimeStamp;
    ULONG DataSize, MessageSize;
    SIZE_T Size;
    PVOID Argument;
    PUCHAR Output;

    DataSize = WmipGetArgumentsSize(SizeArguments);
    MessageSize = sizeof(*Message) + WmipGetMessageFieldsSize(Flags) + DataSize;

    Message = WmipReserveEvent(Session, MessageSize, Buffer, &TimeStamp);
    if (!Message)
        return WmipGetLostStatus(Session, MessageSize);

    Message->Size = (USHORT)MessageSize;
    Message->Marker = WMI_TRACE_IS_MESSAGE;
    Message->Number = Number;
    Message->Flags = (USHORT)(Flags & (TRACE_MESSAGE_POINTER32 - 1));
#ifdef _WIN64
    Message->Flags |= TRACE_MESSAGE_POINTER64;
#else
    Message->Flags |= TRACE_MESSAGE_POINTER32;
#endif

    Output = WmipWriteMessageFields(Message, Session, Guid, TimeStamp);
    while (WmipNextArgument(Arguments, &Argument, &Size))
    {
        /* The application may have changed the sizes in the meantime */
        if (Size > DataSize)
            return STATUS_INVALID_BUFFER_SIZE;

        RtlCopyMemory(Output, Argument, Size);
        Output += Size;
        DataSize -= (ULONG)Size;
    }

    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipWriteMessage(
    _In_ TRACEHANDLE TraceHandle,
    _In_ ULONG Flags,
    _In_ LPCGUID Guid,
    _In_ USHORT Number,
    _In_ PWMIP_MESSAGE_ARGUMENTS SizeArguments,
    _In_ PWMIP_MESSAGE_ARGUMENTS Arguments)
{
    PWMIP_TRACE_BUFFER Buffer = NULL;
    PWMIP_TRACE_SESSION Session;
    NTSTATUS Status;

    Session = WmipReferenceSession((USHORT)TraceHandle);
    if (!Session)
        return STATUS_INVALID_HANDLE;

    Status = WmipCheckEventSource(Session, Arguments->IsArray ? UserMode : KernelMode);
    if (NT_SUCCESS(Status))
    {
        _SEH2_TRY
        {
            Status = WmipWriteMessageArguments(Session,
                                               Flags,
                                               Guid,
                                               Number,
                                               SizeArguments,
                                               Arguments,
                                               &Buffer);
        }
        _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
        {
            Status = _SEH2_GetExceptionCode();
        }
        _SEH2_END;

        if (Buffer)
            WmipFinishEvent(Buffer);
    }

    WmipDereferenceSession(Session);
    return Status;
}

/**
 * @brief Writes a message of an application.
 */
static
NTSTATUS
WmipWriteUserMessage(
    _In_ TRACEHANDLE TraceHandle,
    _In_ PWMI_TRACE_MESSAGE_REQUEST UserRequest)
{
    WMIP_MESSAGE_ARGUMENTS SizeArguments, Arguments;
    WMI_TRACE_MESSAGE_REQUEST Request;

    _SEH2_TRY
    {
        ProbeForRead(UserRequest, sizeof(*UserRequest), sizeof(ULONG));
        Request = *UserRequest;
        if (Request.ArgumentsSize <= TRACE_MESSAGE_MAXIMUM_SIZE)
            ProbeForRead(Request.Arguments, Request.ArgumentsSize, sizeof(ULONG_PTR));
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        _SEH2_YIELD(return _SEH2_GetExceptionCode());
    }
    _SEH2_END;

    if (Request.ArgumentsSize > TRACE_MESSAGE_MAXIMUM_SIZE)
        return STATUS_INVALID_PARAMETER;

    RtlZeroMemory(&Arguments, sizeof(Arguments));
    Arguments.IsArray = TRUE;
    Arguments.Next = Request.Arguments;
    Arguments.End = Arguments.Next + Request.ArgumentsSize / sizeof(ULONG_PTR);
    SizeArguments = Arguments;
    return WmipWriteMessage(TraceHandle,
                            Request.Flags,
                            &Request.Guid,
                            (USHORT)Request.Number,
                            &SizeArguments,
                            &Arguments);
}

/* PROVIDERS ******************************************************************/

/* An event that has its place in a buffer, but isn't complete */
typedef struct _WMIP_OPEN_EVENT
{
    PWMIP_TRACE_SESSION Session;
    PWMIP_TRACE_BUFFER Buffer;
    PEVENT_HEADER Header;
} WMIP_OPEN_EVENT, *PWMIP_OPEN_EVENT;

/* What an application writes, all of it already is in the kernel except for the data itself */
typedef struct _WMIP_PROVIDER_EVENT
{
    PWMI_TRACE_EVENT_REQUEST Request;
    PEVENT_DATA_DESCRIPTOR Data;
    ULONG64 DataSize;
    PTOKEN_USER User;
} WMIP_PROVIDER_EVENT, *PWMIP_PROVIDER_EVENT;

/**
 * @brief Tells if a session wants an event with this level and these keywords.
 */
static
BOOLEAN
WmipIsEventWanted(
    _In_ PTRACE_ENABLE_INFO Settings,
    _In_ PCEVENT_DESCRIPTOR Event)
{
    if (!Settings->IsEnabled || (Settings->Level && (Event->Level > Settings->Level)))
        return FALSE;

    return !Event->Keyword ||
           ((Event->Keyword & Settings->MatchAnyKeyword) &&
            ((Event->Keyword & Settings->MatchAllKeyword) == Settings->MatchAllKeyword));
}

static
PTOKEN_USER
WmipQueryCurrentUser(VOID)
{
    SECURITY_SUBJECT_CONTEXT SubjectContext;
    PTOKEN_USER User = NULL;
    NTSTATUS Status;

    SeCaptureSubjectContext(&SubjectContext);
    Status = SeQueryInformationToken(SeQuerySubjectContextToken(&SubjectContext),
                                     TokenUser,
                                     (PVOID*)&User);
    SeReleaseSubjectContext(&SubjectContext);

    return NT_SUCCESS(Status) ? User : NULL;
}

/**
 * @brief Adds an extension to an event, and links it to the one before.
 */
static
PUCHAR
WmipAddExtension(
    _Inout_ PEVENT_HEADER Header,
    _Inout_ PWMI_TRACE_EVENT_EXTENSION *Previous,
    _Out_ PUCHAR Output,
    _In_ USHORT Type,
    _In_reads_bytes_(DataSize) const VOID *Data,
    _In_ ULONG DataSize)
{
    PWMI_TRACE_EVENT_EXTENSION Extension = (PWMI_TRACE_EVENT_EXTENSION)Output;
    ULONG AlignedSize = ALIGN_UP_BY(DataSize, WMI_TRACE_ALIGNMENT);

    Extension->Size = (USHORT)(sizeof(*Extension) + AlignedSize);
    Extension->Type = Type;
    Extension->HasNext = FALSE;
    Extension->DataSize = (USHORT)DataSize;
    RtlZeroMemory(Extension + 1, AlignedSize);
    RtlCopyMemory(Extension + 1, Data, DataSize);

    Header->Flags |= EVENT_HEADER_FLAG_EXTENDED_INFO;
    if (*Previous)
        (*Previous)->HasNext = TRUE;
    *Previous = Extension;

    return Output + Extension->Size;
}

/**
 * @brief Writes an event to one session, but leaves it open.
 */
static
NTSTATUS
WmipOpenProviderEvent(
    _In_ LPCGUID Guid,
    _In_ PTRACE_ENABLE_INFO Settings,
    _Inout_ PWMIP_PROVIDER_EVENT Event,
    _In_ KPROCESSOR_MODE AccessMode,
    _Out_ PWMIP_OPEN_EVENT OpenEvent)
{
    PWMI_TRACE_EVENT_EXTENSION Extension = NULL;
    BOOLEAN HasSid = FALSE, HasSessionId;
    PETHREAD Thread = PsGetCurrentThread();
    LARGE_INTEGER TimeStamp;
    ULONG64 Size = sizeof(EVENT_HEADER) + Event->DataSize;
    ULONG SessionId, SidLength = 0, i;
    NTSTATUS Status = STATUS_SUCCESS;
    PEVENT_HEADER Header;
    PUCHAR Output;
    PVOID Data;

    if (Event->Request->HasRelatedActivityId == TRUE)
        Size += sizeof(*Extension) + sizeof(GUID);

    if (Settings->EnableProperty & EVENT_ENABLE_PROPERTY_SID)
    {
        if (!Event->User)
            Event->User = WmipQueryCurrentUser();
        HasSid = (Event->User != NULL);
    }
    if (HasSid)
    {
        SidLength = RtlLengthSid(Event->User->User.Sid);
        Size += sizeof(*Extension) + ALIGN_UP_BY(SidLength, WMI_TRACE_ALIGNMENT);
    }

    HasSessionId = !!(Settings->EnableProperty & EVENT_ENABLE_PROPERTY_TS_ID);
    if (HasSessionId)
        Size += sizeof(*Extension) + ALIGN_UP_BY(sizeof(SessionId), WMI_TRACE_ALIGNMENT);

    /* No buffer has room for this, but the session should count it as lost */
    if (Size > MAXUSHORT)
        Size = MAXUSHORT + 1;

    OpenEvent->Session = WmipReferenceSession(Settings->LoggerId);
    if (!OpenEvent->Session)
        return STATUS_INVALID_HANDLE;

    Header = WmipReserveEvent(OpenEvent->Session, (ULONG)Size, &OpenEvent->Buffer, &TimeStamp);
    if (!Header)
    {
        Status = WmipGetLostStatus(OpenEvent->Session, (ULONG)Size);
        WmipDereferenceSession(OpenEvent->Session);
        OpenEvent->Session = NULL;
        return Status;
    }

    OpenEvent->Header = Header;
    *Header = Event->Request->Header;
    Header->Size = (USHORT)Size;
    Header->ThreadId = HandleToUlong(Thread->Cid.UniqueThread);
    Header->ProcessId = HandleToUlong(Thread->Cid.UniqueProcess);
    Header->TimeStamp = TimeStamp;
    Header->ProviderId = *Guid;
    Header->KernelTime = Thread->Tcb.KernelTime;
    Header->UserTime = Thread->Tcb.UserTime;

    Output = (PUCHAR)(Header + 1);
    if (Event->Request->HasRelatedActivityId == TRUE)
    {
        Output = WmipAddExtension(Header,
                                  &Extension,
                                  Output,
                                  EVENT_HEADER_EXT_TYPE_RELATED_ACTIVITYID,
                                  &Event->Request->RelatedActivityId,
                                  sizeof(GUID));
    }
    if (HasSid)
    {
        Output = WmipAddExtension(Header,
                                  &Extension,
                                  Output,
                                  EVENT_HEADER_EXT_TYPE_SID,
                                  Event->User->User.Sid,
                                  SidLength);
    }
    if (HasSessionId)
    {
        SessionId = MmGetSessionId(PsGetCurrentProcess());
        Output = WmipAddExtension(Header,
                                  &Extension,
                                  Output,
                                  EVENT_HEADER_EXT_TYPE_TS_ID,
                                  &SessionId,
                                  sizeof(SessionId));
    }

    _SEH2_TRY
    {
        for (i = 0; i < Event->Request->DataCount; i++)
        {
            Data = (PVOID)(ULONG_PTR)Event->Data[i].Ptr;
            if (AccessMode != KernelMode)
                ProbeForRead(Data, Event->Data[i].Size, sizeof(UCHAR));

            RtlCopyMemory(Output, Data, Event->Data[i].Size);
            Output += Event->Data[i].Size;
        }
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    return Status;
}

/**
 * @brief Writes an event to all sessions that want it, or to none if one of them fails.
 */
static
NTSTATUS
WmipWriteProviderEvent(
    _In_ PWMIP_TRACE_PROVIDER Provider,
    _In_ UCHAR SessionMask,
    _In_ PWMI_TRACE_EVENT_REQUEST Request,
    _In_ KPROCESSOR_MODE AccessMode)
{
    WMIP_OPEN_EVENT OpenEvents[WMIP_MAX_PROVIDER_SESSIONS];
    EVENT_DATA_DESCRIPTOR Data[MAX_EVENT_DATA_DESCRIPTORS];
    WMIP_PROVIDER_EVENT Event = { Request, Data };
    PVOID UserData = (PVOID)(ULONG_PTR)Request->Data;
    ULONG i, OpenCount = 0;
    TRACE_ENABLE_INFO Settings;
    NTSTATUS Status = STATUS_SUCCESS;

    if ((!UserData != !Request->DataCount) || (Request->DataCount > RTL_NUMBER_OF(Data)))
        return STATUS_INVALID_PARAMETER;

    _SEH2_TRY
    {
        if (AccessMode != KernelMode)
            ProbeForRead(UserData, Request->DataCount * sizeof(Data[0]), sizeof(ULONG));
        RtlCopyMemory(Data, UserData, Request->DataCount * sizeof(Data[0]));
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    for (i = 0; i < Request->DataCount; i++)
        Event.DataSize += Data[i].Size;

    for (i = 0; NT_SUCCESS(Status) && (i < WMIP_MAX_PROVIDER_SESSIONS); i++)
    {
        /* Somebody may turn off the session right now */
        Settings = Provider->Sessions[i];
        if (!(SessionMask & (1 << i)) ||
            !WmipIsEventWanted(&Settings, &Request->Header.EventDescriptor))
        {
            continue;
        }

        Status = WmipOpenProviderEvent(&Provider->Guid,
                                       &Settings,
                                       &Event,
                                       AccessMode,
                                       &OpenEvents[OpenCount]);
        if (OpenEvents[OpenCount].Session)
            OpenCount++;
    }

    while (OpenCount--)
    {
        /* Readers skip events with this header */
        if (!NT_SUCCESS(Status))
            OpenEvents[OpenCount].Header->HeaderType = WMI_TRACE_IS_EVENT | WMI_TRACE_HEADER_FAILED;

        WmipFinishEvent(OpenEvents[OpenCount].Buffer);
        WmipDereferenceSession(OpenEvents[OpenCount].Session);
    }

    if (Event.User)
        ExFreePool(Event.User);
    return Status;
}

/**
 * @brief Writes an event of a registered provider, or of the security log.
 */
static
NTSTATUS
WmipWriteRequestedEvent(
    _In_ HANDLE Handle,
    _In_ PVOID UserRequest,
    _In_ BOOLEAN IsSecurityEvent,
    _In_ KPROCESSOR_MODE AccessMode)
{
    PWMIP_TRACE_PROVIDER Provider;
    WMI_TRACE_EVENT_REQUEST Request;
    PVOID Object = NULL;
    UCHAR SessionMask;
    NTSTATUS Status;

    if (IsSecurityEvent && !WmipIsSecurityProcess())
        return STATUS_ACCESS_DENIED;

    _SEH2_TRY
    {
        if (AccessMode != KernelMode)
            ProbeForRead(UserRequest, sizeof(Request), sizeof(ULONG));
        RtlCopyMemory(&Request, UserRequest, sizeof(Request));
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        _SEH2_YIELD(return _SEH2_GetExceptionCode());
    }
    _SEH2_END;

    if (Request.Header.Size != sizeof(Request))
        return STATUS_INVALID_PARAMETER;

    if (IsSecurityEvent)
    {
        Request.HasRelatedActivityId = FALSE;
        Provider = WmipGetSecurityProvider();
        return WmipWriteProviderEvent(Provider, MAXUCHAR, &Request, AccessMode);
    }

    if ((Request.Header.HeaderType != (WMI_TRACE_IS_EVENT | WMI_TRACE_HEADER_PROVIDER32)) &&
        (Request.Header.HeaderType != (WMI_TRACE_IS_EVENT | WMI_TRACE_HEADER_PROVIDER64)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    Status = WmipReferenceRegistration(Handle, AccessMode, &Object, &Provider, &SessionMask);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Provider->Combined.IsEnabled)
        Status = WmipWriteProviderEvent(Provider, SessionMask, &Request, AccessMode);

    ObDereferenceObject(Object);
    return Status;
}

/* EXPORTS ********************************************************************/

/*
 * @implemented
 */
_IRQL_requires_max_(HIGH_LEVEL)
NTSTATUS
NTAPI
WmiTraceMessageVa(
    _In_ TRACEHANDLE LoggerHandle,
    _In_ ULONG MessageFlags,
    _In_ LPGUID MessageGuid,
    _In_ USHORT MessageNumber,
    _In_ va_list MessageArgList)
{
    WMIP_MESSAGE_ARGUMENTS SizeArguments, Arguments;
    NTSTATUS Status;

    RtlZeroMemory(&SizeArguments, sizeof(SizeArguments));
    RtlZeroMemory(&Arguments, sizeof(Arguments));
    va_copy(SizeArguments.List, MessageArgList);
    va_copy(Arguments.List, MessageArgList);

    Status = WmipWriteMessage(LoggerHandle,
                              MessageFlags,
                              MessageGuid,
                              MessageNumber,
                              &SizeArguments,
                              &Arguments);

    va_end(Arguments.List);
    va_end(SizeArguments.List);
    return Status;
}

/*
 * @implemented
 */
_IRQL_requires_max_(HIGH_LEVEL)
NTSTATUS
__cdecl
WmiTraceMessage(
    _In_ TRACEHANDLE LoggerHandle,
    _In_ ULONG MessageFlags,
    _In_ LPGUID MessageGuid,
    _In_ USHORT MessageNumber,
    ...)
{
    va_list Arguments;
    NTSTATUS Status;

    va_start(Arguments, MessageNumber);
    Status = WmiTraceMessageVa(LoggerHandle,
                               MessageFlags,
                               MessageGuid,
                               MessageNumber,
                               Arguments);
    va_end(Arguments);
    return Status;
}

/*
 * @implemented
 */
NTSTATUS
FASTCALL
WmiTraceFastEvent(
    _In_ PWNODE_HEADER Wnode)
{
    return WmipWriteEvent(0, Wnode, KernelMode);
}

/*
 * @implemented
 */
LONG64
FASTCALL
WmiGetClock(
    _In_ WMI_CLOCK_TYPE ClockType,
    _In_opt_ PVOID Context)
{
    UNREFERENCED_PARAMETER(Context);

    switch (ClockType)
    {
        case WMICT_DEFAULT:
        case WMICT_PERFCOUNTER:
            return WmipReadTraceClock(WMI_TRACE_CLOCK_PERFORMANCE);

        case WMICT_PROCESS:
        case WMICT_THREAD:
            return 0;

        case WMICT_CPUCYCLE:
            return WmipReadTraceClock(WMI_TRACE_CLOCK_CYCLES);

        default:
            return WmipReadTraceClock(WMI_TRACE_CLOCK_SYSTEM);
    }
}

/*
 * @implemented
 */
NTSTATUS
NTAPI
NtTraceEvent(
    _In_ ULONG TraceHandle,
    _In_ ULONG Flags,
    _In_ ULONG TraceHeaderLength,
    _In_ struct _EVENT_TRACE_HEADER *TraceHeader)
{
    KPROCESSOR_MODE PreviousMode = ExGetPreviousMode();
    NTSTATUS Status = STATUS_INVALID_PARAMETER;

    /* A suspended thread would keep the session from writing the buffer */
    KeEnterCriticalRegion();

    if ((USHORT)Flags == WMI_TRACE_WRITE_EVENT)
    {
        Status = WmipWriteEvent(TraceHandle, (PWNODE_HEADER)TraceHeader, PreviousMode);
    }
    else if (((USHORT)Flags == WMI_TRACE_WRITE_MESSAGE) &&
             (TraceHeaderLength == sizeof(WMI_TRACE_MESSAGE_REQUEST)))
    {
        if (PreviousMode == KernelMode)
        {
            Status = STATUS_NOT_SUPPORTED;
        }
        else
        {
            Status = WmipWriteUserMessage(TraceHandle,
                                          (PWMI_TRACE_MESSAGE_REQUEST)TraceHeader);
        }
    }
    else if (((USHORT)Flags == WMI_TRACE_WRITE_PROVIDER_EVENT) ||
             ((USHORT)Flags == WMI_TRACE_WRITE_SECURITY_EVENT))
    {
        Status = WmipWriteRequestedEvent(UlongToHandle(TraceHandle),
                                         TraceHeader,
                                         (USHORT)Flags == WMI_TRACE_WRITE_SECURITY_EVENT,
                                         PreviousMode);
    }
    else if (((USHORT)Flags == WMI_TRACE_WRITE_MARK) &&
             (WMIP_SESSION_ID_FROM_HANDLE(TraceHandle) == WMIP_KERNEL_SESSION_ID))
    {
        Status = WmipWriteMark((PWMI_TRACE_MARK)TraceHeader, TraceHeaderLength, PreviousMode);
    }

    KeLeaveCriticalRegion();
    return Status;
}

/**
 * @brief Finds the session that a handle belongs to. The kernel session has no number here.
 */
static
NTSTATUS
WmipGetHandleParts(
    _In_opt_ PWNODE_HEADER Wnode,
    _In_ TRACE_INFORMATION_CLASS InformationClass,
    _Out_ PULONG Value)
{
    TRACEHANDLE Handle;

    if (!Wnode)
        return STATUS_INVALID_PARAMETER_MIX;

    Handle = Wnode->HistoricalContext;
    if (!Handle || (Handle == MAXULONG))
        return STATUS_INVALID_HANDLE;

    if (InformationClass == TraceEnableFlagsClass)
        *Value = (ULONG)(Handle >> 32);
    else if (InformationClass == TraceEnableLevelClass)
        *Value = (UCHAR)(Handle >> 16);
    else if ((USHORT)Handle < WMIP_MAX_TRACE_SESSIONS)
        *Value = (USHORT)Handle;
    else
        return STATUS_INVALID_HANDLE;

    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipListSessionHandles(
    _Out_writes_bytes_(Length) PTRACEHANDLE Handles,
    _In_ ULONG Length,
    _Out_ PULONG ReturnSize)
{
    ULONG MaximumCount = Length / sizeof(*Handles), Count = 0, i;
    PWMIP_TRACE_SESSION Session;

    if (!MaximumCount || !Handles)
        return STATUS_INFO_LENGTH_MISMATCH;

    /* The kernel session isn't listed */
    for (i = WMIP_KERNEL_SESSION_ID + 1; i < WMIP_MAX_TRACE_SESSIONS; i++)
    {
        Session = WmipReferenceSession(i);
        if (!Session)
            continue;

        WmipDereferenceSession(Session);
        if (Count < MaximumCount)
            Handles[Count] = i;
        Count++;
    }

    *ReturnSize = Count * sizeof(*Handles);
    return (Count > MaximumCount) ? STATUS_MORE_ENTRIES : STATUS_SUCCESS;
}

static
NTSTATUS
WmipFindSessionHandle(
    _In_opt_ PCUNICODE_STRING Name,
    _Out_ PTRACEHANDLE Handle)
{
    PWMIP_TRACE_SESSION Session;
    UNICODE_STRING Captured;
    NTSTATUS Status;

    if (!Name)
        return STATUS_INVALID_PARAMETER;

    Status = WmipCaptureTraceString(Name, ExGetPreviousMode(), &Captured);
    if (!NT_SUCCESS(Status))
        return Status;

    Session = WmipFindSessionByName(&Captured);
    ExFreePoolWithTag(Captured.Buffer, TAG_WMI_TRACE);
    if (!Session)
        return STATUS_WMI_INSTANCE_NOT_FOUND;

    *Handle = Session->Id ? Session->Id : WMI_KERNEL_SESSION_HANDLE;
    WmipDereferenceSession(Session);
    return STATUS_SUCCESS;
}

static
NTSTATUS
WmipGetSessionSettings(
    _In_ TRACEHANDLE Handle,
    _Out_ PETW_TRACE_SESSION_SETTINGS Settings)
{
    PWMIP_TRACE_SESSION Session;

    Session = WmipReferenceSession(WMIP_SESSION_ID_FROM_HANDLE(Handle));
    if (!Session)
        return STATUS_WMI_INSTANCE_NOT_FOUND;

    Settings->Version = 1;
    Settings->BufferSize = Session->BufferSize;
    Settings->MinimumBuffers = Session->MinimumBuffers;
    Settings->MaximumBuffers = Session->MaximumBuffers;
    Settings->LoggerMode = Session->Mode;
    Settings->FlushTimer = Session->FlushTimer;
    Settings->FlushThreshold = Session->AgeLimit;
    Settings->ClockType = Session->ClockType;
    WmipDereferenceSession(Session);
    return STATUS_SUCCESS;
}

/**
 * @brief Gets the information that has a fixed size. TraceInformation is optional.
 */
static
NTSTATUS
WmipGetTraceInformation(
    _In_ TRACE_INFORMATION_CLASS InformationClass,
    _Out_writes_bytes_opt_(Length) PVOID Information,
    _In_ ULONG Length,
    _In_opt_ PVOID Buffer,
    _Out_ PULONG ReturnSize)
{
    PWMIP_TRACE_SESSION Session;
    TRACEHANDLE Handle = 0;
    ULONG Value = 0;
    NTSTATUS Status = STATUS_SUCCESS;

    switch (InformationClass)
    {
        case TraceIdClass:
        case TraceEnableFlagsClass:
        case TraceEnableLevelClass:
            *ReturnSize = sizeof(Value);
            if ((Length < sizeof(Value)) ||
                ((InformationClass == TraceIdClass) && (Length != sizeof(Value))))
            {
                return STATUS_INFO_LENGTH_MISMATCH;
            }
            Status = WmipGetHandleParts(Buffer, InformationClass, &Value);
            break;

        case LoggerEventsLostClass:
            *ReturnSize = sizeof(Value);
            if (Length != sizeof(Value))
                return STATUS_INFO_LENGTH_MISMATCH;
            if (!Buffer)
                return STATUS_INVALID_PARAMETER_MIX;

            Session = WmipReferenceSession(WMIP_SESSION_ID_FROM_HANDLE(*(PULONG)Buffer));
            if (!Session)
                return STATUS_NOT_FOUND;
            Value = Session->EventsLost;
            WmipDereferenceSession(Session);
            break;

        case TraceHandleClass:
            *ReturnSize = sizeof(Handle);
            if (Length != sizeof(Handle))
                return STATUS_INFO_LENGTH_MISMATCH;
            if (!Buffer)
                return STATUS_INVALID_PARAMETER_MIX;
            if (*(PULONG)Buffer >= WMIP_MAX_TRACE_SESSIONS)
                return STATUS_INVALID_HANDLE;
            Handle = *(PULONG)Buffer ? *(PULONG)Buffer : WMI_KERNEL_SESSION_HANDLE;
            break;

        case GlobalLoggerHandleClass:
            *ReturnSize = sizeof(Handle);
            if (Length != sizeof(Handle))
                return STATUS_INFO_LENGTH_MISMATCH;

            Session = WmipReferenceSession(WMIP_GLOBAL_SESSION_ID);
            if (!Session)
                return STATUS_NOT_FOUND;
            Handle = Session->Id;
            WmipDereferenceSession(Session);
            break;

        case TraceHandleByNameClass:
            *ReturnSize = sizeof(Handle);
            if (Length != sizeof(Handle))
                return STATUS_INFO_LENGTH_MISMATCH;
            Status = WmipFindSessionHandle(Buffer, &Handle);
            break;

        default:
            return STATUS_INVALID_INFO_CLASS;
    }

    if (NT_SUCCESS(Status) && Information)
    {
        if (*ReturnSize == sizeof(Value))
            *(PULONG)Information = Value;
        else
            *(PTRACEHANDLE)Information = Handle;
    }

    return Status;
}

/*
 * @implemented
 */
_IRQL_requires_max_(APC_LEVEL)
NTSTATUS
NTAPI
WmiQueryTraceInformation(
    _In_ TRACE_INFORMATION_CLASS TraceInformationClass,
    _Out_writes_bytes_(TraceInformationLength) PVOID TraceInformation,
    _In_ ULONG TraceInformationLength,
    _Out_opt_ PULONG RequiredLength,
    _In_opt_ PVOID Buffer)
{
    ULONG ReturnSize = 0;
    NTSTATUS Status;

    _SEH2_TRY
    {
        if (RequiredLength)
            *RequiredLength = 0;

        if (TraceInformationClass == AllLoggerHandlesClass)
        {
            Status = WmipListSessionHandles(TraceInformation,
                                            TraceInformationLength,
                                            &ReturnSize);
        }
        else if (TraceInformationClass == TraceSessionSettingsClass)
        {
            ReturnSize = sizeof(ETW_TRACE_SESSION_SETTINGS);
            if (!Buffer)
            {
                Status = STATUS_INVALID_PARAMETER_5;
            }
            else if (!RequiredLength)
            {
                Status = STATUS_INVALID_PARAMETER_4;
            }
            else if (TraceInformationLength < ReturnSize)
            {
                *RequiredLength = ReturnSize;
                Status = STATUS_INFO_LENGTH_MISMATCH;
            }
            else if (!TraceInformation)
            {
                *RequiredLength = ReturnSize;
                Status = STATUS_INVALID_PARAMETER_2;
            }
            else
            {
                Status = WmipGetSessionSettings(*(PTRACEHANDLE)Buffer, TraceInformation);
            }
        }
        else
        {
            Status = WmipGetTraceInformation(TraceInformationClass,
                                             TraceInformation,
                                             TraceInformationLength,
                                             Buffer,
                                             &ReturnSize);
        }

        if (NT_SUCCESS(Status) && RequiredLength)
            *RequiredLength = ReturnSize;
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    return Status;
}
