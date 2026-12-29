/*
 * PROJECT:     ReactOS NT User-Mode Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Starts, stops and controls event trace sessions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "etw.h"
#include <initguid.h>

/* The kernel session, defined here because advapi32 also links this library */
DEFINE_GUID(TraceKernelSessionGuid,
            0x9E814AAD, 0x3204, 0x11D2, 0x9A, 0x82, 0x00, 0x60, 0x08, 0xA8, 0x69, 0x39);

#define NDEBUG
#include <debug.h>

/* The kernel can return a name that is longer than the one it got */
#define TRACE_EXTRA_NAME_SIZE (1024 * sizeof(WCHAR))

/* Either kind of string, depending on the function that the application called */
typedef struct _TRACE_TEXT
{
    LPCVOID Text;
    BOOLEAN IsAnsi;
} TRACE_TEXT;

static
ULONG
TraceGetTextLength(
    _In_ TRACE_TEXT Text)
{
    return (ULONG)(Text.IsAnsi ? strlen(Text.Text) : wcslen(Text.Text));
}

/**
 * @brief Copies a string to the heap, together with room for a longer answer.
 */
static
NTSTATUS
TraceCaptureText(
    _In_ TRACE_TEXT Text,
    _Out_ PUNICODE_STRING String)
{
    SIZE_T Size = TraceGetTextLength(Text) * sizeof(WCHAR);
    ULONG Length = (ULONG)Size;
    NTSTATUS Status = STATUS_SUCCESS;

    if (Size > UNICODE_STRING_MAX_BYTES - sizeof(UNICODE_NULL) - TRACE_EXTRA_NAME_SIZE)
        return STATUS_NAME_TOO_LONG;

    Size += sizeof(UNICODE_NULL) + TRACE_EXTRA_NAME_SIZE;
    String->Buffer = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!String->Buffer)
        return STATUS_NO_MEMORY;

    if (Text.IsAnsi)
    {
        Status = RtlMultiByteToUnicodeN(String->Buffer,
                                        Length,
                                        &Length,
                                        Text.Text,
                                        Length / sizeof(WCHAR));
    }
    else
    {
        RtlCopyMemory(String->Buffer, Text.Text, Length);
    }

    String->Length = (USHORT)Length;
    String->MaximumLength = (USHORT)Size;
    return Status;
}

/**
 * @brief Replaces the name of a log file with its full path. The kernel has no current directory.
 */
static
NTSTATUS
TraceMakeFullPath(
    _Inout_ PUNICODE_STRING FileName)
{
    static const UNICODE_STRING RootVariable = RTL_CONSTANT_STRING(L"%SystemRoot%");
    PWSTR NewBuffer;
    ULONG Size, Length;
    UNICODE_STRING NewName;
    NTSTATUS Status;

    Size = UNICODE_STRING_MAX_BYTES & ~1;
    NewBuffer = RtlAllocateHeap(RtlGetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!NewBuffer)
        return STATUS_NO_MEMORY;

    RtlInitEmptyUnicodeString(&NewName, NewBuffer, (USHORT)Size);
    if (RtlPrefixUnicodeString(&RootVariable, FileName, TRUE))
    {
        Status = RtlExpandEnvironmentStrings_U(NULL, FileName, &NewName, NULL);
    }
    else
    {
        Length = RtlGetFullPathName_U(FileName->Buffer, Size, NewBuffer, NULL);
        NewName.Length = (USHORT)Length;
        Status = (Length && (Length < Size)) ? STATUS_SUCCESS : STATUS_OBJECT_NAME_INVALID;
    }

    if (!NT_SUCCESS(Status))
    {
        RtlFreeHeap(RtlGetProcessHeap(), 0, NewBuffer);
        return Status;
    }

    RtlFreeHeap(RtlGetProcessHeap(), 0, FileName->Buffer);
    *FileName = NewName;
    return STATUS_SUCCESS;
}

static
VOID
TraceSetSessionInfo(
    _In_ PEVENT_TRACE_PROPERTIES Properties,
    _Inout_ PWMI_TRACE_SESSION_INFO Info)
{
    Info->Wnode = Properties->Wnode;
    Info->BufferSize = Properties->BufferSize;
    Info->MinimumBuffers = Properties->MinimumBuffers;
    Info->MaximumBuffers = Properties->MaximumBuffers;
    Info->MaximumFileSize = Properties->MaximumFileSize;
    Info->LogFileMode = Properties->LogFileMode;
    Info->FlushTimer = Properties->FlushTimer;
    Info->EnableFlags = Properties->EnableFlags;
    Info->AgeLimit = Properties->AgeLimit;
}

static
VOID
TraceGetSessionInfo(
    _In_ PWMI_TRACE_SESSION_INFO Info,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    ULONG BufferSize = Properties->Wnode.BufferSize;

    Properties->Wnode = Info->Wnode;
    Properties->Wnode.BufferSize = BufferSize;
    Properties->BufferSize = Info->BufferSize;
    Properties->MinimumBuffers = Info->MinimumBuffers;
    Properties->MaximumBuffers = Info->MaximumBuffers;
    Properties->MaximumFileSize = Info->MaximumFileSize;
    Properties->LogFileMode = Info->LogFileMode;
    Properties->FlushTimer = Info->FlushTimer;
    Properties->EnableFlags = Info->EnableFlags;
    Properties->AgeLimit = Info->AgeLimit;
    Properties->NumberOfBuffers = Info->NumberOfBuffers;
    Properties->FreeBuffers = Info->FreeBuffers;
    Properties->EventsLost = Info->EventsLost;
    Properties->BuffersWritten = Info->BuffersWritten;
    Properties->LogBuffersLost = Info->LogBuffersLost;
    Properties->RealTimeBuffersLost = Info->RealTimeBuffersLost;
    Properties->LoggerThreadId = Info->ThreadId;
}

/**
 * @brief Returns a name behind the properties. The room for it ends at the other name.
 */
static
ULONG
TraceReturnName(
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ PUNICODE_STRING Name,
    _In_ BOOLEAN IsAnsi,
    _Inout_ PULONG Offset,
    _In_ ULONG OtherOffset,
    _Out_ PULONG NextOffset)
{
    ULONG Room, Size, End = OtherOffset;
    PUCHAR Output = (PUCHAR)Properties + *Offset;

    Size = IsAnsi ? RtlxUnicodeStringToAnsiSize(Name) : Name->Length + sizeof(UNICODE_NULL);
    *NextOffset = *Offset + Size;
    if (*Offset > End)
        End = Properties->Wnode.BufferSize;

    Room = (End > *Offset) ? End - *Offset : 0;
    if (Size > Room)
    {
        if (!Name->Length)
            return ERROR_SUCCESS;

        Properties->Wnode.Flags |= WNODE_FLAG_TOO_SMALL;
        Properties->BufferSize = Properties->Wnode.BufferSize + Size - Room;
        return ERROR_MORE_DATA;
    }

    RtlZeroMemory(Output, Room);
    if (IsAnsi)
        RtlUnicodeToMultiByteN((PCHAR)Output, Room - 1, NULL, Name->Buffer, Name->Length);
    else
        RtlCopyMemory(Output, Name->Buffer, Name->Length);

    return ERROR_SUCCESS;
}

static
ULONG
TraceReturnNames(
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ PWMI_TRACE_SESSION_INFO Info,
    _In_ BOOLEAN IsAnsi)
{
    ULONG Error, NameOffset, FileOffset, NextOffset;

    NameOffset = Properties->LoggerNameOffset;
    if (!NameOffset)
        NameOffset = sizeof(*Properties);

    Error = TraceReturnName(Properties,
                            &Info->SessionName,
                            IsAnsi,
                            &NameOffset,
                            Properties->LogFileNameOffset,
                            &NextOffset);
    if (Error != ERROR_SUCCESS)
        return Error;

    if (NextOffset <= Properties->Wnode.BufferSize)
        Properties->LoggerNameOffset = NameOffset;
    if (!Info->LogFileName.Length)
        return ERROR_SUCCESS;

    FileOffset = Properties->LogFileNameOffset;
    if (!FileOffset)
        FileOffset = NextOffset;

    Error = TraceReturnName(Properties,
                            &Info->LogFileName,
                            IsAnsi,
                            &FileOffset,
                            NameOffset,
                            &NextOffset);
    if (Error == ERROR_SUCCESS)
        Properties->LogFileNameOffset = FileOffset;

    return Error;
}

/**
 * @brief Returns the names after a start. It worked, so it's no error if there is no room.
 */
static
VOID
TraceReturnStartNames(
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ PWMI_TRACE_SESSION_INFO Info,
    _In_ BOOLEAN IsAnsi)
{
    ULONG BufferSize = Properties->BufferSize, NextOffset;

    if (Properties->LoggerNameOffset)
    {
        Properties->LoggerNameOffset = sizeof(*Properties);
        TraceReturnName(Properties,
                        &Info->SessionName,
                        IsAnsi,
                        &Properties->LoggerNameOffset,
                        Properties->LogFileNameOffset,
                        &NextOffset);
    }

    if (Properties->LogFileNameOffset && Info->LogFileName.Length)
    {
        TraceReturnName(Properties,
                        &Info->LogFileName,
                        IsAnsi,
                        &Properties->LogFileNameOffset,
                        Properties->LoggerNameOffset,
                        &NextOffset);
    }

    Properties->Wnode.Flags &= ~WNODE_FLAG_TOO_SMALL;
    Properties->BufferSize = BufferSize;
}

static
ULONG
TraceValidateProperties(
    _In_opt_ PEVENT_TRACE_PROPERTIES Properties)
{
    ULONG Size;

    if (!Properties)
        return ERROR_INVALID_PARAMETER;

    Size = Properties->Wnode.BufferSize;
    if (Size < sizeof(*Properties))
        return ERROR_BAD_LENGTH;

    if (Properties->LoggerNameOffset &&
        ((Properties->LoggerNameOffset < sizeof(*Properties)) ||
         (Properties->LoggerNameOffset > Size)))
    {
        return ERROR_INVALID_PARAMETER;
    }

    if (Properties->LogFileNameOffset &&
        ((Properties->LogFileNameOffset < sizeof(*Properties)) ||
         (Properties->LogFileNameOffset > Size)))
    {
        return ERROR_INVALID_PARAMETER;
    }

    return ERROR_SUCCESS;
}

/**
 * @brief Checks if a new session can have this mode. The kernel checks some more.
 */
static
ULONG
TraceValidateMode(
    _In_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ BOOLEAN HasFile)
{
    ULONG Mode = Properties->LogFileMode;

    if (!HasFile && !(Mode & (EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_BUFFERING_MODE)))
        return ERROR_BAD_PATHNAME;

    if ((Mode & EVENT_TRACE_FILE_MODE_APPEND) &&
        (Mode & (EVENT_TRACE_FILE_MODE_CIRCULAR | EVENT_TRACE_REAL_TIME_MODE)))
    {
        return ERROR_INVALID_PARAMETER;
    }

    if ((Mode & (EVENT_TRACE_FILE_MODE_PREALLOCATE |
                 EVENT_TRACE_USE_KBYTES_FOR_SIZE |
                 EVENT_TRACE_FILE_MODE_NEWFILE)) &&
        (!Properties->MaximumFileSize || !HasFile))
    {
        return ERROR_INVALID_PARAMETER;
    }

    if ((Mode & EVENT_TRACE_FILE_MODE_CIRCULAR) && !Properties->MaximumFileSize)
        return ERROR_INVALID_PARAMETER;

    if ((Mode & EVENT_TRACE_FILE_MODE_NEWFILE) &&
        ((Mode & (EVENT_TRACE_FILE_MODE_CIRCULAR | EVENT_TRACE_FILE_MODE_PREALLOCATE)) ||
         IsEqualGUID(&Properties->Wnode.Guid, &TraceKernelSessionGuid)))
    {
        return ERROR_INVALID_PARAMETER;
    }

    /* FIXME: Sessions that live in the process of the application */
    if (Mode & (EVENT_TRACE_PRIVATE_LOGGER_MODE |
                EVENT_TRACE_PRIVATE_IN_PROC |
                EVENT_TRACE_RELOG_MODE |
                EVENT_TRACE_NONSTOPPABLE_MODE))
    {
        return ERROR_INVALID_PARAMETER;
    }

    return ERROR_SUCCESS;
}

/**
 * @brief Checks that a file name has one place for the number, and no other percent sign.
 */
static
BOOLEAN
TraceIsNumberedName(
    _In_ PCUNICODE_STRING FileName)
{
    PCWSTR Number = wcschr(FileName->Buffer, L'%');

    return Number && (Number[1] == L'd') && !wcschr(Number + 1, L'%');
}

static
BOOLEAN
TraceIsKernelSessionName(
    _In_ TRACE_TEXT Name)
{
    if (Name.IsAnsi)
        return !_stricmp(Name.Text, KERNEL_LOGGER_NAMEA);

    return !_wcsicmp(Name.Text, KERNEL_LOGGER_NAMEW);
}

/**
 * @brief Sends a request for a session with the names, and returns what the kernel knows of it.
 */
static
ULONG
TraceRequestSession(
    _In_ ULONG IoControlCode,
    _In_ TRACEHANDLE SessionHandle,
    _In_ PUNICODE_STRING SessionName,
    _In_ PUNICODE_STRING FileName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _Out_ PWMI_TRACE_SESSION_INFO Info)
{
    NTSTATUS Status;

    RtlZeroMemory(Info, sizeof(*Info));
    TraceSetSessionInfo(Properties, Info);
    Info->Wnode.BufferSize = sizeof(*Info);
    Info->Wnode.Flags |= WNODE_FLAG_TRACED_GUID;
    Info->Wnode.HistoricalContext = SessionHandle;
    Info->SessionName = *SessionName;
    Info->LogFileName = *FileName;

    Status = TraceSendRequest(IoControlCode, Info, sizeof(*Info), Info, sizeof(*Info), NULL);
    if (!NT_SUCCESS(Status))
        return RtlNtStatusToDosError(Status);

    /* The strings are where they were, but the kernel may have changed their lengths */
    Info->SessionName.Buffer = SessionName->Buffer;
    Info->LogFileName.Buffer = FileName->Buffer;
    TraceGetSessionInfo(Info, Properties);
    return ERROR_SUCCESS;
}

static
VOID
TraceFreeText(
    _Inout_ PUNICODE_STRING String)
{
    if (String->Buffer)
        RtlFreeHeap(RtlGetProcessHeap(), 0, String->Buffer);
}

/**
 * @brief Captures both names of a request, and completes the path of the log file.
 */
static
ULONG
TraceCaptureNames(
    _In_ TRACE_TEXT Name,
    _In_ TRACE_TEXT File,
    _Out_ PUNICODE_STRING SessionName,
    _Out_ PUNICODE_STRING FileName)
{
    static const TRACE_TEXT EmptyText = { L"", FALSE };
    NTSTATUS Status;

    RtlInitEmptyUnicodeString(FileName, NULL, 0);
    Status = TraceCaptureText(Name.Text ? Name : EmptyText, SessionName);
    if (NT_SUCCESS(Status))
        Status = TraceCaptureText(File.Text ? File : EmptyText, FileName);
    if (NT_SUCCESS(Status) && FileName->Length)
        Status = TraceMakeFullPath(FileName);

    return RtlNtStatusToDosError(Status);
}

static
ULONG
TraceStartSession(
    _Out_ PTRACEHANDLE SessionHandle,
    _In_ TRACE_TEXT Name,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    UNICODE_STRING SessionName = { 0 }, FileName = { 0 };
    TRACE_TEXT File = { NULL, Name.IsAnsi };
    WMI_TRACE_SESSION_INFO Info;
    ULONG Error, NeededSize, CharSize;

    if (!Properties || !SessionHandle)
        return ERROR_INVALID_PARAMETER;
    if (!Name.Text)
        return ERROR_INVALID_NAME;

    Error = TraceValidateProperties(Properties);
    if (Error != ERROR_SUCCESS)
        return Error;

    if (TraceIsKernelSessionName(Name))
        Properties->Wnode.Guid = TraceKernelSessionGuid;
    else if (IsEqualGUID(&Properties->Wnode.Guid, &TraceKernelSessionGuid))
        return ERROR_INVALID_PARAMETER;

    /* There has to be room for the names, even if the caller doesn't want them back */
    CharSize = Name.IsAnsi ? sizeof(CHAR) : sizeof(WCHAR);
    NeededSize = sizeof(*Properties) + (TraceGetTextLength(Name) + 1) * CharSize;
    if (Properties->LogFileNameOffset)
    {
        File.Text = (PUCHAR)Properties + Properties->LogFileNameOffset;
        NeededSize += (TraceGetTextLength(File) + 1) * CharSize;
    }
    if (Properties->Wnode.BufferSize < NeededSize)
        return ERROR_BAD_LENGTH;

    if (!TraceGetTextLength(Name))
        return ERROR_INVALID_NAME;

    Error = TraceValidateMode(Properties, File.Text && TraceGetTextLength(File));
    if (Error != ERROR_SUCCESS)
        return Error;

    Error = TraceCaptureNames(Name, File, &SessionName, &FileName);
    if ((Error == ERROR_SUCCESS) &&
        (Properties->LogFileMode & EVENT_TRACE_FILE_MODE_NEWFILE) &&
        !TraceIsNumberedName(&FileName))
    {
        Error = ERROR_INVALID_NAME;
    }

    if (Error == ERROR_SUCCESS)
    {
        *SessionHandle = 0;
        Error = TraceRequestSession(IOCTL_WMI_START_TRACE,
                                    0,
                                    &SessionName,
                                    &FileName,
                                    Properties,
                                    &Info);
    }

    if (Error == ERROR_SUCCESS)
    {
        TraceReturnStartNames(Properties, &Info, Name.IsAnsi);
        *SessionHandle = Info.Wnode.HistoricalContext;
    }

    TraceFreeText(&SessionName);
    TraceFreeText(&FileName);
    return Error;
}

static
ULONG
TraceControlSession(
    _In_ TRACEHANDLE SessionHandle,
    _In_ TRACE_TEXT Name,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ ULONG ControlCode)
{
    static const ULONG IoControlCodes[] =
    {
        IOCTL_WMI_QUERY_TRACE,
        IOCTL_WMI_STOP_TRACE,
        IOCTL_WMI_UPDATE_TRACE,
        IOCTL_WMI_FLUSH_TRACE,
    };
    UNICODE_STRING SessionName = { 0 }, FileName = { 0 };
    TRACE_TEXT File = { NULL, Name.IsAnsi };
    WMI_TRACE_SESSION_INFO Info;
    BOOLEAN HasName, IsKernelSession;
    ULONG Error;

    Error = TraceValidateProperties(Properties);
    if (Error != ERROR_SUCCESS)
        return Error;

    HasName = Name.Text && TraceGetTextLength(Name);
    if (HasName && TraceIsKernelSessionName(Name))
        Properties->Wnode.Guid = TraceKernelSessionGuid;

    IsKernelSession = IsEqualGUID(&Properties->Wnode.Guid, &TraceKernelSessionGuid);
    if (HasName && IsKernelSession && !TraceIsKernelSessionName(Name))
        return ERROR_INVALID_PARAMETER;
    if (!HasName && !SessionHandle && !IsKernelSession)
        return ERROR_INVALID_PARAMETER;

    if ((ControlCode >= RTL_NUMBER_OF(IoControlCodes)) ||
        ((ControlCode == EVENT_TRACE_CONTROL_UPDATE) &&
         (Properties->LogFileMode & EVENT_TRACE_FILE_MODE_APPEND) &&
         Properties->LogFileNameOffset))
    {
        return ERROR_INVALID_PARAMETER;
    }

    /* The other requests have no use for a file name */
    if (Properties->LogFileNameOffset &&
        ((ControlCode == EVENT_TRACE_CONTROL_UPDATE) ||
         (ControlCode == EVENT_TRACE_CONTROL_FLUSH)))
    {
        File.Text = (PUCHAR)Properties + Properties->LogFileNameOffset;
    }

    Error = TraceCaptureNames(Name, File, &SessionName, &FileName);
    if (Error == ERROR_SUCCESS)
    {
        Error = TraceRequestSession(IoControlCodes[ControlCode],
                                    SessionHandle,
                                    &SessionName,
                                    &FileName,
                                    Properties,
                                    &Info);
    }
    if (Error == ERROR_SUCCESS)
        Error = TraceReturnNames(Properties, &Info, Name.IsAnsi);

    TraceFreeText(&SessionName);
    TraceFreeText(&FileName);
    return Error;
}

/**
 * @brief Queries all sessions, including the ones that the caller has no room for.
 */
static
ULONG
TraceQueryAllSessions(
    _Inout_updates_(ArrayCount) PEVENT_TRACE_PROPERTIES *PropertyArray,
    _In_ ULONG ArrayCount,
    _Out_ PULONG SessionCount,
    _In_ BOOLEAN IsAnsi)
{
    EVENT_TRACE_PROPERTIES Unwanted, *Properties;
    TRACE_TEXT Name = { NULL, IsAnsi };
    TRACEHANDLE SessionHandle;
    ULONG Count = 0, Error, i;

    if (!SessionCount || (ArrayCount && (!PropertyArray || !*PropertyArray)))
        return ERROR_INVALID_PARAMETER;

    *SessionCount = 0;
    for (i = 0; i < TRACE_MAX_SESSIONS; i++)
    {
        if (Count < ArrayCount)
        {
            Properties = PropertyArray[Count];
        }
        else
        {
            Properties = &Unwanted;
            RtlZeroMemory(&Unwanted, sizeof(Unwanted));
            Unwanted.Wnode.BufferSize = sizeof(Unwanted);
        }

        SessionHandle = i ? i : WMI_KERNEL_SESSION_HANDLE;
        Error = TraceControlSession(SessionHandle, Name, Properties, EVENT_TRACE_CONTROL_QUERY);
        if ((Error == ERROR_SUCCESS) || (Error == ERROR_MORE_DATA))
            Count++;
    }

    *SessionCount = Count;
    return (Count > ArrayCount) ? ERROR_MORE_DATA : ERROR_SUCCESS;
}

/* EXPORTS ********************************************************************/

/*
 * @implemented
 */
ULONG
NTAPI
EtwStartTraceW(
    _Out_ PTRACEHANDLE SessionHandle,
    _In_ LPCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    TRACE_TEXT Name = { SessionName, FALSE };

    return TraceSetError(TraceStartSession(SessionHandle, Name, Properties));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwStartTraceA(
    _Out_ PTRACEHANDLE SessionHandle,
    _In_ LPCSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    TRACE_TEXT Name = { SessionName, TRUE };

    return TraceSetError(TraceStartSession(SessionHandle, Name, Properties));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwControlTraceW(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ ULONG ControlCode)
{
    TRACE_TEXT Name = { SessionName, FALSE };

    return TraceSetError(TraceControlSession(SessionHandle, Name, Properties, ControlCode));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwControlTraceA(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties,
    _In_ ULONG ControlCode)
{
    TRACE_TEXT Name = { SessionName, TRUE };

    return TraceSetError(TraceControlSession(SessionHandle, Name, Properties, ControlCode));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwEnableTrace(
    _In_ ULONG Enable,
    _In_ ULONG EnableFlag,
    _In_ ULONG EnableLevel,
    _In_ LPCGUID ControlGuid,
    _In_ TRACEHANDLE SessionHandle)
{
    WMI_ENABLE_TRACE_PROVIDER Request = { { 0 } };
    NTSTATUS Status;

    if (!ControlGuid || !SessionHandle || (EnableLevel > MAXUCHAR))
        return TraceSetError(ERROR_INVALID_PARAMETER);

    Request.Guid = *ControlGuid;
    Request.TraceHandle = (USHORT)SessionHandle |
                          (EnableLevel << 16) |
                          ((ULONG64)EnableFlag << 32);
    Request.Enable = (Enable != 0);

    Status = TraceSendRequest(IOCTL_WMI_ENABLE_TRACE_PROVIDER,
                              &Request,
                              sizeof(Request),
                              NULL,
                              0,
                              NULL);
    return TraceSetError(RtlNtStatusToDosError(Status));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwQueryAllTracesW(
    _Inout_updates_(PropertyArrayCount) PEVENT_TRACE_PROPERTIES *PropertyArray,
    _In_ ULONG PropertyArrayCount,
    _Out_ PULONG SessionCount)
{
    return TraceSetError(TraceQueryAllSessions(PropertyArray,
                                               PropertyArrayCount,
                                               SessionCount,
                                               FALSE));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwQueryAllTracesA(
    _Inout_updates_(PropertyArrayCount) PEVENT_TRACE_PROPERTIES *PropertyArray,
    _In_ ULONG PropertyArrayCount,
    _Out_ PULONG SessionCount)
{
    return TraceSetError(TraceQueryAllSessions(PropertyArray,
                                               PropertyArrayCount,
                                               SessionCount,
                                               TRUE));
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwFlushTraceW(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceW(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_FLUSH);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwFlushTraceA(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceA(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_FLUSH);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwQueryTraceW(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceW(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_QUERY);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwQueryTraceA(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceA(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_QUERY);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwStopTraceW(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceW(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_STOP);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwStopTraceA(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceA(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_STOP);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwUpdateTraceW(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCWSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceW(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_UPDATE);
}

/*
 * @implemented
 */
ULONG
NTAPI
EtwUpdateTraceA(
    _In_ TRACEHANDLE SessionHandle,
    _In_opt_ LPCSTR SessionName,
    _Inout_ PEVENT_TRACE_PROPERTIES Properties)
{
    return EtwControlTraceA(SessionHandle,
                            SessionName,
                            Properties,
                            EVENT_TRACE_CONTROL_UPDATE);
}
