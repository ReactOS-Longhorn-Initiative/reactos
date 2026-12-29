/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Writes events and messages to event trace sessions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "etw.h"

#define NDEBUG
#include <debug.h>

#define TRACE_MAX_FIELDS_SIZE (MAX_MOF_FIELDS * sizeof(MOF_FIELD))
#define TRACE_MAX_MESSAGE_DATA (TRACE_MESSAGE_MAXIMUM_SIZE - sizeof(WMI_TRACE_MESSAGE_REQUEST))

/* The first field of an event for the kernel, the header type and the marker follow the size */
#define TRACE_EVENT_TYPE_FLAGS(HeaderType) (USHORT)(WMI_TRACE_IS_EVENT | (HeaderType))

static
BOOLEAN
TraceIsSessionHandle(
    _In_ TRACEHANDLE TraceHandle)
{
    USHORT SessionId = (USHORT)TraceHandle;

    return (SessionId == WMI_KERNEL_SESSION_HANDLE) || (SessionId < TRACE_MAX_SESSIONS);
}

static
ULONG
TraceWriteEvent(
    _In_ TRACEHANDLE TraceHandle,
    _In_ PVOID Event)
{
    NTSTATUS Status;

    Status = NtTraceEvent((USHORT)TraceHandle,
                          WMI_TRACE_WRITE_EVENT,
                          sizeof(EVENT_TRACE_HEADER),
                          Event);
    return RtlNtStatusToDosError(Status);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwTraceEvent(
    _In_ TRACEHANDLE SessionHandle,
    _Inout_ PEVENT_TRACE_HEADER EventTrace)
{
    USHORT OldTypeFlags;
    ULONG OldFlags, Error;

    if (!EventTrace || (EventTrace->Size < sizeof(*EventTrace)))
        return TraceSetError(ERROR_INVALID_PARAMETER);

    /* The data follows the header, so the kernel needs the changes right there */
    OldTypeFlags = EventTrace->FieldTypeFlags;
    OldFlags = EventTrace->Flags;
    EventTrace->FieldTypeFlags = TRACE_EVENT_TYPE_FLAGS(WMI_TRACE_HEADER_FULL);
    EventTrace->Flags |= WNODE_FLAG_TRACED_GUID;

    Error = TraceWriteEvent(SessionHandle, EventTrace);

    EventTrace->FieldTypeFlags = OldTypeFlags;
    EventTrace->Flags = OldFlags;
    return TraceSetError(Error);
}

/**
 * @brief Copies the header and the fields of an instance event, with the GUIDs of the classes.
 */
static
BOOLEAN
TraceBuildInstanceEvent(
    _In_ PEVENT_INSTANCE_HEADER EventTrace,
    _In_ PEVENT_INSTANCE_INFO InstInfo,
    _In_opt_ PEVENT_INSTANCE_INFO ParentInstInfo,
    _Out_ PWMI_TRACE_INSTANCE_EVENT Event,
    _Out_writes_bytes_(TRACE_MAX_FIELDS_SIZE) PMOF_FIELD Fields)
{
    PEVENT_TRACE_HEADER Header = (PEVENT_TRACE_HEADER)&Event->Header;
    ULONG DataSize, FieldsSize;

    if ((EventTrace->Size < sizeof(*EventTrace)) || !InstInfo->RegHandle)
        return FALSE;

    RtlZeroMemory(Event, sizeof(*Event));
    RtlCopyMemory(Header, EventTrace, FIELD_OFFSET(EVENT_INSTANCE_HEADER, RegHandle));
    Header->FieldTypeFlags = TRACE_EVENT_TYPE_FLAGS(WMI_TRACE_HEADER_INSTANCE);
    Header->Flags = EventTrace->Flags | WNODE_FLAG_TRACED_GUID;
    Header->Flags &= ~WNODE_FLAG_USE_GUID_PTR;

    /* The registration handle points to the GUID of the class */
    Header->Guid = *(LPCGUID)InstInfo->RegHandle;
    Event->InstanceId = InstInfo->InstanceId;
    if (ParentInstInfo)
    {
        if (!ParentInstInfo->RegHandle)
            return FALSE;

        Event->ParentGuid = *(LPCGUID)ParentInstInfo->RegHandle;
        Event->ParentInstanceId = ParentInstInfo->InstanceId;
    }

    DataSize = EventTrace->Size - sizeof(*EventTrace);
    if (Header->Flags & WNODE_FLAG_USE_MOF_PTR)
    {
        if ((DataSize % sizeof(*Fields)) || (DataSize > TRACE_MAX_FIELDS_SIZE))
            return FALSE;

        RtlCopyMemory(Fields, EventTrace + 1, DataSize);
        FieldsSize = DataSize;
    }
    else
    {
        Header->Flags |= WNODE_FLAG_USE_MOF_PTR;
        Fields[0].DataPtr = (ULONG_PTR)(EventTrace + 1);
        Fields[0].Length = DataSize;
        Fields[0].DataType = 0;
        FieldsSize = sizeof(*Fields);
    }

    Header->Size = (USHORT)(sizeof(*Event) + FieldsSize);
    return TRUE;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwTraceEventInstance(
    _In_ TRACEHANDLE SessionHandle,
    _In_ PEVENT_INSTANCE_HEADER EventTrace,
    _In_ PEVENT_INSTANCE_INFO InstInfo,
    _In_opt_ PEVENT_INSTANCE_INFO ParentInstInfo)
{
    struct
    {
        WMI_TRACE_INSTANCE_EVENT Event;
        MOF_FIELD Fields[MAX_MOF_FIELDS];
    } Data;
    BOOLEAN IsValid;

    C_ASSERT(FIELD_OFFSET(EVENT_INSTANCE_HEADER, RegHandle) ==
             FIELD_OFFSET(EVENT_TRACE_HEADER, Guid));

    if (!EventTrace || !InstInfo)
        return TraceSetError(ERROR_INVALID_PARAMETER);

    _SEH2_TRY
    {
        IsValid = TraceBuildInstanceEvent(EventTrace,
                                          InstInfo,
                                          ParentInstInfo,
                                          &Data.Event,
                                          Data.Fields);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        IsValid = FALSE;
    }
    _SEH2_END;

    if (!IsValid)
        return TraceSetError(ERROR_INVALID_PARAMETER);

    return TraceSetError(TraceWriteEvent(SessionHandle, &Data));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwTraceMessageVa(
    _In_ TRACEHANDLE SessionHandle,
    _In_ ULONG MessageFlags,
    _In_opt_ LPCGUID MessageGuid,
    _In_ USHORT MessageNumber,
    _In_ va_list MessageArgList)
{
    WMI_TRACE_MESSAGE_REQUEST Request = { { 0 } };
    SIZE_T TotalSize = 0, Size;
    ULONG ArgumentCount = 0;
    va_list Arguments;
    NTSTATUS Status = STATUS_SUCCESS;

    _SEH2_TRY
    {
        va_copy(Arguments, MessageArgList);
        while (va_arg(Arguments, PVOID))
        {
            Size = va_arg(Arguments, SIZE_T);
            if (Size > TRACE_MAX_MESSAGE_DATA - TotalSize)
            {
                Status = STATUS_BUFFER_OVERFLOW;
                break;
            }

            TotalSize += Size;
            ArgumentCount++;
        }
        va_end(Arguments);

        if (MessageFlags & TRACE_MESSAGE_COMPONENTID)
            Request.Guid.Data1 = MessageGuid->Data1;
        else if (MessageFlags & TRACE_MESSAGE_GUID)
            Request.Guid = *MessageGuid;
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    if (!NT_SUCCESS(Status))
        return RtlNtStatusToDosError(Status);

    /* All arguments take the size of a pointer, so the list is what the kernel expects */
    Request.Number = MessageNumber;
    Request.Flags = MessageFlags;
    Request.ArgumentsSize = (2 * ArgumentCount + 1) * sizeof(PVOID);
    Request.Arguments = *(PVOID*)&MessageArgList;

    Status = NtTraceEvent((USHORT)SessionHandle,
                          WMI_TRACE_WRITE_MESSAGE,
                          sizeof(Request),
                          (PEVENT_TRACE_HEADER)&Request);
    return RtlNtStatusToDosError(Status);
}

/*
 * @implemented
 */
ULONG
CDECL
EtwTraceMessage(
    _In_ TRACEHANDLE SessionHandle,
    _In_ ULONG MessageFlags,
    _In_opt_ LPCGUID MessageGuid,
    _In_ USHORT MessageNumber,
    ...)
{
    va_list Arguments;
    ULONG Error;

    va_start(Arguments, MessageNumber);
    Error = EtwTraceMessageVa(SessionHandle,
                              MessageFlags,
                              MessageGuid,
                              MessageNumber,
                              Arguments);
    va_end(Arguments);
    return Error;
}

/*
 * @implemented
 */
TRACEHANDLE
NTAPI
EtwGetTraceLoggerHandle(
    _In_ PVOID Buffer)
{
    PWNODE_HEADER Wnode = Buffer;
    ULONG Error = ERROR_SUCCESS;

    if (!Wnode)
        Error = ERROR_INVALID_PARAMETER;
    else if (Wnode->BufferSize < sizeof(*Wnode))
        Error = ERROR_BAD_LENGTH;
    else if (!TraceIsSessionHandle(Wnode->HistoricalContext))
        Error = ERROR_INVALID_HANDLE;

    if (TraceSetError(Error) != ERROR_SUCCESS)
        return (TRACEHANDLE)(LONG_PTR)-1;

    return Wnode->HistoricalContext;
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwGetTraceEnableFlags(
    _In_ TRACEHANDLE TraceHandle)
{
    if (!TraceHandle || !TraceIsSessionHandle(TraceHandle))
    {
        TraceSetError(ERROR_INVALID_HANDLE);
        return 0;
    }

    return (ULONG)(TraceHandle >> 32);
}

/*
 * @implemented
 */
UCHAR
NTAPI
EtwGetTraceEnableLevel(
    _In_ TRACEHANDLE TraceHandle)
{
    if (!TraceHandle || !TraceIsSessionHandle(TraceHandle))
    {
        TraceSetError(ERROR_INVALID_HANDLE);
        return 0;
    }

    return (UCHAR)(TraceHandle >> 16);
}
