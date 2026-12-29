/*
 * PROJECT:     ReactOS Kernel
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Process, thread and image events of the NT Kernel Logger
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

#define WMIP_MAX_EVENT_PARTS 7
#define WMIP_MAX_COMMAND_LINE 1024
#define WMIP_NAME_BUFFER_SIZE 0x2000

/* A process that ended, but still has references */
#define WMIP_EVENT_TYPE_DEFUNCT 39

/* Images don't use EVENT_TRACE_TYPE_START, see EVENT_TRACE_TYPE_LOAD */
#define WMIP_EVENT_TYPE_UNLOAD EVENT_TRACE_TYPE_END

/* Followed by the user, the name of the image and the command line */
typedef struct _WMIP_PROCESS_RECORD
{
    PVOID Key;
    ULONG ProcessId;
    ULONG ParentId;
    ULONG SessionId;
    NTSTATUS ExitStatus;
} WMIP_PROCESS_RECORD, *PWMIP_PROCESS_RECORD;

typedef struct _WMIP_THREAD_RECORD
{
    ULONG ProcessId;
    ULONG ThreadId;
    PVOID StackBase;
    PVOID StackLimit;
    PVOID UserStackBase;
    PVOID UserStackLimit;
    PVOID StartAddress;
    PVOID Win32StartAddress;
    PVOID Teb;
    ULONG SubProcessTag;
} WMIP_THREAD_RECORD, *PWMIP_THREAD_RECORD;

/* Followed by the name of the file */
typedef struct _WMIP_IMAGE_RECORD
{
    PVOID ImageBase;
    SIZE_T ImageSize;
    ULONG ProcessId;
    ULONG CheckSum;
    ULONG TimeDateStamp;
    ULONG Reserved;
    PVOID DefaultBase;
    ULONG Reserved2[4];
} WMIP_IMAGE_RECORD, *PWMIP_IMAGE_RECORD;

/* An event that is put together from several places */
typedef struct _WMIP_EVENT_PARTS
{
    ULONG Count;
    ULONG Size;
    struct
    {
        const VOID *Data;
        ULONG Size;
    } Parts[WMIP_MAX_EVENT_PARTS];
} WMIP_EVENT_PARTS, *PWMIP_EVENT_PARTS;

/* The type of the only event in the group of marks */
#define WMIP_EVENT_MARK 0x22

/* The events that the kernel session wants, or 0 without one */
static volatile LONG SystemFlags;

static const ULONG Zero;

/* WRITING ********************************************************************/

static
VOID
WmipAddPart(
    _Inout_ PWMIP_EVENT_PARTS Event,
    _In_reads_bytes_(Size) const VOID *Data,
    _In_ ULONG Size)
{
    ASSERT(Event->Count < WMIP_MAX_EVENT_PARTS);

    Event->Parts[Event->Count].Data = Data;
    Event->Parts[Event->Count].Size = Size;
    Event->Count++;
    Event->Size += Size;
}

/**
 * @brief Writes an event of the current thread to the kernel session.
 */
static
VOID
WmipWriteSystemEvent(
    _In_ UCHAR Group,
    _In_ UCHAR Type,
    _In_ PWMIP_EVENT_PARTS Parts)
{
    PETHREAD Thread = PsGetCurrentThread();
    PWMI_TRACE_SYSTEM_EVENT Event;
    PWMIP_TRACE_SESSION Session;
    PWMIP_TRACE_BUFFER Buffer;
    LARGE_INTEGER TimeStamp;
    PUCHAR Output;
    ULONG Size, i;

    Session = WmipReferenceSession(WMIP_KERNEL_SESSION_ID);
    if (!Session)
        return;

    Size = sizeof(*Event) + Parts->Size;
    Event = WmipReserveEvent(Session, Size, &Buffer, &TimeStamp);
    if (Event)
    {
        Event->Version = WMI_TRACE_SYSTEM_VERSION;
        Event->HeaderType = WMI_TRACE_HEADER_SYSTEM;
        Event->Marker = WMI_TRACE_IS_EVENT >> 8;
        Event->Size = (USHORT)Size;
        Event->Type = Type;
        Event->Group = Group;
        Event->ThreadId = HandleToUlong(Thread->Cid.UniqueThread);
        Event->ProcessId = HandleToUlong(Thread->Cid.UniqueProcess);
        Event->TimeStamp = TimeStamp;
        Event->KernelTime = Thread->Tcb.KernelTime;
        Event->UserTime = Thread->Tcb.UserTime;

        Output = (PUCHAR)(Event + 1);
        for (i = 0; i < Parts->Count; i++)
        {
            RtlCopyMemory(Output, Parts->Parts[i].Data, Parts->Parts[i].Size);
            Output += Parts->Parts[i].Size;
        }
        WmipFinishEvent(Buffer);
    }

    WmipDereferenceSession(Session);
}

/**
 * @brief Writes the text of an application to the kernel session, so it can be found later.
 */
NTSTATUS
NTAPI
WmipWriteMark(
    _In_reads_bytes_(Size) PWMI_TRACE_MARK Mark,
    _In_ ULONG Size,
    _In_ KPROCESSOR_MODE AccessMode)
{
    WMIP_EVENT_PARTS Parts = { 0 };
    ULONG TextSize = Size - FIELD_OFFSET(WMI_TRACE_MARK, Text);
    NTSTATUS Status = STATUS_SUCCESS;
    PVOID Text;

    if (Size <= FIELD_OFFSET(WMI_TRACE_MARK, Text))
        return STATUS_INVALID_PARAMETER;
    if (Size > MAXUSHORT - sizeof(WMI_TRACE_SYSTEM_EVENT) - sizeof(WCHAR))
        return STATUS_INTEGER_OVERFLOW;

    Text = ExAllocatePoolWithTag(PagedPool, TextSize, TAG_WMI_TRACE);
    if (!Text)
        return STATUS_NO_MEMORY;

    _SEH2_TRY
    {
        if (AccessMode != KernelMode)
            ProbeForRead(Mark, Size, sizeof(ULONG));
        RtlCopyMemory(Text, Mark->Text, TextSize);
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        Status = _SEH2_GetExceptionCode();
    }
    _SEH2_END;

    if (NT_SUCCESS(Status))
    {
        WmipAddPart(&Parts, Text, TextSize);
        WmipAddPart(&Parts, &Zero, sizeof(WCHAR));
        WmipWriteSystemEvent(WMI_TRACE_GROUP_MARK, WMIP_EVENT_MARK, &Parts);
    }

    ExFreePoolWithTag(Text, TAG_WMI_TRACE);
    return Status;
}

/**
 * @brief Attaches to a process to read its user memory. Fails if that is already gone.
 */
static
BOOLEAN
WmipAttachToProcess(
    _In_ PEPROCESS Process,
    _Out_ PKAPC_STATE ApcState,
    _Out_ PBOOLEAN IsAttached)
{
    *IsAttached = FALSE;
    if (Process == PsGetCurrentProcess())
        return TRUE;

    /* The idle process never had any */
    if ((Process == PsIdleProcess) || !ExAcquireRundownProtection(&Process->RundownProtect))
        return FALSE;

    KeStackAttachProcess(&Process->Pcb, ApcState);
    *IsAttached = TRUE;
    return TRUE;
}

static
VOID
WmipDetachFromProcess(
    _In_ PEPROCESS Process,
    _In_ PKAPC_STATE ApcState,
    _In_ BOOLEAN IsAttached)
{
    if (!IsAttached)
        return;

    KeUnstackDetachProcess(ApcState);
    ExReleaseRundownProtection(&Process->RundownProtect);
}

/* PROCESSES ******************************************************************/

/**
 * @brief Copies the command line of the current process, which has to be freed.
 */
static
PWCHAR
WmipCaptureCommandLine(
    _In_ PPEB Peb,
    _Out_ PULONG Size)
{
    PRTL_USER_PROCESS_PARAMETERS Parameters;
    PWCHAR CommandLine = NULL;
    UNICODE_STRING String;
    ULONG i;

    *Size = 0;
    _SEH2_TRY
    {
        ProbeForRead(Peb, sizeof(*Peb), sizeof(ULONG));
        Parameters = Peb->ProcessParameters;
        if (!Parameters)
            _SEH2_LEAVE;

        ProbeForRead(Parameters, sizeof(*Parameters), sizeof(ULONG));
        String = Parameters->CommandLine;
        String.Length = min(String.Length, WMIP_MAX_COMMAND_LINE) & ~(sizeof(WCHAR) - 1);
        if (!String.Length || !String.Buffer)
            _SEH2_LEAVE;

        /* A process that didn't run yet still has offsets there */
        if (!(Parameters->Flags & RTL_USER_PROCESS_PARAMETERS_NORMALIZED))
            String.Buffer = (PWCHAR)((ULONG_PTR)Parameters + (ULONG_PTR)String.Buffer);

        ProbeForRead(String.Buffer, String.Length, sizeof(WCHAR));
        CommandLine = ExAllocatePoolWithTag(PagedPool, String.Length, TAG_WMI_TRACE);
        if (!CommandLine)
            _SEH2_LEAVE;

        RtlCopyMemory(CommandLine, String.Buffer, String.Length);
        *Size = String.Length;
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        if (CommandLine)
            ExFreePoolWithTag(CommandLine, TAG_WMI_TRACE);
        CommandLine = NULL;
    }
    _SEH2_END;

    /* The event ends it with a 0, so there can't be others */
    for (i = 0; i < *Size / sizeof(WCHAR); i++)
    {
        if (!CommandLine[i])
            CommandLine[i] = L' ';
    }

    return CommandLine;
}

static
PTOKEN_USER
WmipQueryProcessUser(
    _In_ PEPROCESS Process)
{
    PVOID User = NULL;
    PACCESS_TOKEN Token;
    NTSTATUS Status;

    Token = PsReferencePrimaryToken(Process);
    Status = SeQueryInformationToken(Token, TokenUser, &User);
    PsDereferencePrimaryToken(Token);

    return NT_SUCCESS(Status) ? User : NULL;
}

/**
 * @brief Gets the name of the executable without its path. FileName has to be freed.
 */
static
VOID
WmipQueryProcessName(
    _In_ PEPROCESS Process,
    _Out_ PANSI_STRING FileName,
    _Out_ PANSI_STRING Name)
{
    PUNICODE_STRING Path = NULL;
    USHORT Start;

    RtlInitEmptyAnsiString(FileName, NULL, 0);
    if (NT_SUCCESS(SeLocateProcessImageName(Process, &Path)))
    {
        if (Path->Length && !NT_SUCCESS(RtlUnicodeStringToAnsiString(FileName, Path, TRUE)))
            RtlInitEmptyAnsiString(FileName, NULL, 0);
        ExFreePoolWithTag(Path, TAG_SEPA);
    }

    if (!FileName->Length)
    {
        Name->Buffer = (PCHAR)Process->ImageFileName;
        Name->Length = (USHORT)strnlen(Name->Buffer, sizeof(Process->ImageFileName));
        Name->MaximumLength = Name->Length;
        return;
    }

    for (Start = FileName->Length; Start && (FileName->Buffer[Start - 1] != '\\'); Start--)
        NOTHING;

    Name->Buffer = FileName->Buffer + Start;
    Name->Length = FileName->Length - Start;
    Name->MaximumLength = Name->Length;
}

/**
 * @brief Writes a process event. The user memory is only there while attached to the process.
 */
static
VOID
WmipReportProcess(
    _In_ PEPROCESS Process,
    _In_ UCHAR Type,
    _In_ BOOLEAN HasUserMemory)
{
    WMIP_EVENT_PARTS Parts = { 0 };
    WMIP_PROCESS_RECORD Event;
    ANSI_STRING FileName, Name;
    PWCHAR CommandLine = NULL;
    ULONG CommandLineSize = 0;
    PTOKEN_USER User;

    Event.Key = Process;
    Event.ProcessId = HandleToUlong(Process->UniqueProcessId);
    Event.ParentId = HandleToUlong(Process->InheritedFromUniqueProcessId);
    Event.SessionId = MmGetSessionId(Process);
    Event.ExitStatus = Process->ExitStatus;
    WmipAddPart(&Parts, &Event, sizeof(Event));

    /* The SID follows the structure that points to it, or a 0 stands for both */
    User = WmipQueryProcessUser(Process);
    if (User)
    {
        WmipAddPart(&Parts, User, sizeof(*User));
        WmipAddPart(&Parts, User->User.Sid, RtlLengthSid(User->User.Sid));
    }
    else
    {
        WmipAddPart(&Parts, &Zero, sizeof(Zero));
    }

    WmipQueryProcessName(Process, &FileName, &Name);
    WmipAddPart(&Parts, Name.Buffer, Name.Length);
    WmipAddPart(&Parts, &Zero, sizeof(CHAR));

    if (HasUserMemory && Process->Peb)
        CommandLine = WmipCaptureCommandLine(Process->Peb, &CommandLineSize);
    if (CommandLine)
        WmipAddPart(&Parts, CommandLine, CommandLineSize);
    WmipAddPart(&Parts, &Zero, sizeof(WCHAR));

    WmipWriteSystemEvent(WMI_TRACE_GROUP_PROCESS, Type, &Parts);

    if (CommandLine)
        ExFreePoolWithTag(CommandLine, TAG_WMI_TRACE);
    if (User)
        ExFreePool(User);
    RtlFreeAnsiString(&FileName);
}

/* THREADS ********************************************************************/

/**
 * @brief Reads what an event needs from a TEB in the current process.
 */
static
VOID
WmipReadTeb(
    _In_ PTEB Teb,
    _Inout_ PWMIP_THREAD_RECORD Event,
    _In_ BOOLEAN IsTagOnly)
{
    _SEH2_TRY
    {
        ProbeForRead(Teb, sizeof(*Teb), sizeof(ULONG));
        Event->SubProcessTag = PtrToUlong(Teb->SubProcessTag);
        if (!IsTagOnly)
        {
            Event->UserStackBase = Teb->NtTib.StackBase;
            Event->UserStackLimit = Teb->NtTib.StackLimit;
        }
    }
    _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
    {
        /* The event goes on without it */
        NOTHING;
    }
    _SEH2_END;
}

static
VOID
WmipFillThreadEvent(
    _In_ PETHREAD Thread,
    _Out_ PWMIP_THREAD_RECORD Event)
{
    RtlZeroMemory(Event, sizeof(*Event));
    Event->ProcessId = HandleToUlong(Thread->Cid.UniqueProcess);
    Event->ThreadId = HandleToUlong(Thread->Cid.UniqueThread);
    Event->StackBase = (PVOID)Thread->Tcb.StackBase;
    Event->StackLimit = (PVOID)Thread->Tcb.StackLimit;
    Event->Win32StartAddress = Thread->Win32StartAddress;
    Event->Teb = Thread->Tcb.Teb;

    /* The start address shares its place with a message id */
    if (!Thread->LpcReceivedMsgIdValid)
        Event->StartAddress = (PVOID)Thread->StartAddress;
}

static
VOID
WmipWriteThreadEvent(
    _In_ PWMIP_THREAD_RECORD Event,
    _In_ UCHAR Type)
{
    WMIP_EVENT_PARTS Parts = { 0 };

    WmipAddPart(&Parts, Event, RTL_SIZEOF_THROUGH_FIELD(WMIP_THREAD_RECORD, SubProcessTag));
    WmipWriteSystemEvent(WMI_TRACE_GROUP_THREAD, Type, &Parts);
}

/**
 * @brief Writes an event for a thread that already runs.
 */
static
VOID
WmipReportThread(
    _In_ PETHREAD Thread,
    _In_ UCHAR Type,
    _In_ BOOLEAN HasUserMemory)
{
    WMIP_THREAD_RECORD Event;

    if (Thread->Terminated && KeReadStateThread(&Thread->Tcb))
        return;

    WmipFillThreadEvent(Thread, &Event);
    if (HasUserMemory && Event.Teb)
        WmipReadTeb(Event.Teb, &Event, FALSE);
    WmipWriteThreadEvent(&Event, Type);
}

/* IMAGES *********************************************************************/

/**
 * @brief Writes an image event. Without a process id it is for an image of the kernel.
 */
static
VOID
WmipReportImage(
    _In_ UCHAR Group,
    _In_ UCHAR Type,
    _In_opt_ PCUNICODE_STRING Name,
    _In_opt_ HANDLE ProcessId,
    _In_ PVOID ImageBase,
    _In_ SIZE_T ImageSize,
    _In_ ULONG CheckSum)
{
    WMIP_EVENT_PARTS Parts = { 0 };
    PIMAGE_NT_HEADERS Headers;
    WMIP_IMAGE_RECORD Event;

    if (!Name || !Name->Length || !Name->Buffer)
        return;

    RtlZeroMemory(&Event, sizeof(Event));
    Event.ImageBase = ImageBase;
    Event.ImageSize = ImageSize;
    Event.ProcessId = HandleToUlong(ProcessId);
    Event.CheckSum = CheckSum;

    if (ProcessId)
    {
        _SEH2_TRY
        {
            ProbeForRead(ImageBase, ImageSize, sizeof(ULONG64));
            Headers = RtlImageNtHeader(ImageBase);
            if (Headers)
            {
                Event.CheckSum = Headers->OptionalHeader.CheckSum;
                Event.TimeDateStamp = Headers->FileHeader.TimeDateStamp;
                Event.DefaultBase = (PVOID)(ULONG_PTR)Headers->OptionalHeader.ImageBase;
            }
        }
        _SEH2_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
        {
            /* The application can change its images */
            NOTHING;
        }
        _SEH2_END;
    }

    WmipAddPart(&Parts, &Event, sizeof(Event));
    WmipAddPart(&Parts, Name->Buffer, Name->Length);
    WmipAddPart(&Parts, &Zero, sizeof(WCHAR));
    WmipWriteSystemEvent(Group, Type, &Parts);
}

static
VOID
NTAPI
WmipImageLoaded(
    _In_opt_ PUNICODE_STRING FullImageName,
    _In_ HANDLE ProcessId,
    _In_ PIMAGE_INFO ImageInfo)
{
    if (!(SystemFlags & EVENT_TRACE_FLAG_IMAGE_LOAD))
        return;

    WmipReportImage(WMI_TRACE_GROUP_PROCESS,
                    EVENT_TRACE_TYPE_LOAD,
                    FullImageName,
                    ProcessId,
                    ImageInfo->ImageBase,
                    ImageInfo->ImageSize,
                    0);
}

/**
 * @brief Writes an event for each image in a process, which has to be the current one.
 */
static
VOID
WmipReportProcessImages(
    _In_ PEPROCESS Process,
    _In_ UCHAR Type)
{
    POBJECT_NAME_INFORMATION NameInfo;
    PFILE_OBJECT FileObject;
    PVOID Address = NULL;
    SIZE_T ImageSize;
    NTSTATUS Status;
    ULONG Length;

    NameInfo = ExAllocatePoolWithTag(PagedPool, WMIP_NAME_BUFFER_SIZE, TAG_WMI_TRACE);
    if (!NameInfo)
        return;

    while ((FileObject = MmReferenceNextImage(Process, &Address, &ImageSize)))
    {
        Status = ObQueryNameString(FileObject, NameInfo, WMIP_NAME_BUFFER_SIZE, &Length);
        if (NT_SUCCESS(Status))
        {
            WmipReportImage(WMI_TRACE_GROUP_IMAGE,
                            Type,
                            &NameInfo->Name,
                            Process->UniqueProcessId,
                            Address,
                            ImageSize,
                            0);
        }

        ObDereferenceObject(FileObject);
        Address = (PUCHAR)Address + ImageSize;
    }

    ExFreePoolWithTag(NameInfo, TAG_WMI_TRACE);
}

static
VOID
WmipReportSystemImages(
    _In_ UCHAR Type)
{
    PLDR_DATA_TABLE_ENTRY LdrEntry;
    PLIST_ENTRY Entry;

    KeEnterCriticalRegion();
    ExAcquireResourceSharedLite(&PsLoadedModuleResource, TRUE);

    for (Entry = PsLoadedModuleList.Flink; Entry != &PsLoadedModuleList; Entry = Entry->Flink)
    {
        LdrEntry = CONTAINING_RECORD(Entry, LDR_DATA_TABLE_ENTRY, InLoadOrderLinks);
        WmipReportImage(WMI_TRACE_GROUP_IMAGE,
                        Type,
                        &LdrEntry->FullDllName,
                        NULL,
                        LdrEntry->DllBase,
                        LdrEntry->SizeOfImage,
                        LdrEntry->CheckSum);
    }

    ExReleaseResourceLite(&PsLoadedModuleResource);
    KeLeaveCriticalRegion();
}

/* SESSION ********************************************************************/

static
VOID
WmipListThreads(
    _In_ PEPROCESS Process,
    _In_ UCHAR Type,
    _In_ BOOLEAN HasUserMemory)
{
    PETHREAD Thread = NULL;
    LONG i;

    if (Process != PsIdleProcess)
    {
        while ((Thread = PsGetNextProcessThread(Process, Thread)))
            WmipReportThread(Thread, Type, HasUserMemory);
        return;
    }

    for (i = 0; i < KeNumberProcessors; i++)
    {
        Thread = CONTAINING_RECORD(KiProcessorBlock[i]->IdleThread, ETHREAD, Tcb);
        WmipReportThread(Thread, Type, FALSE);
    }
}

/**
 * @brief Writes what there is of a process, so a log file knows more than what changed.
 */
static
VOID
WmipListProcess(
    _In_ PEPROCESS Process,
    _In_ ULONG Flags,
    _In_ BOOLEAN IsStart)
{
    UCHAR Type = IsStart ? EVENT_TRACE_TYPE_DC_START : EVENT_TRACE_TYPE_DC_END;
    BOOLEAN HasUserMemory, IsAttached;
    KAPC_STATE ApcState;

    if (Process->ProcessExiting &&
        Process->Pcb.Header.SignalState &&
        !Process->ActiveThreads)
    {
        if (!IsStart && (Flags & EVENT_TRACE_FLAG_PROCESS))
            WmipReportProcess(Process, WMIP_EVENT_TYPE_DEFUNCT, FALSE);
        return;
    }

    HasUserMemory = WmipAttachToProcess(Process, &ApcState, &IsAttached);

    if (IsStart && (Flags & EVENT_TRACE_FLAG_PROCESS))
        WmipReportProcess(Process, Type, HasUserMemory);
    if (IsStart && (Flags & EVENT_TRACE_FLAG_THREAD))
        WmipListThreads(Process, Type, HasUserMemory);

    if (Flags & EVENT_TRACE_FLAG_IMAGE_LOAD)
    {
        if (Process == PsInitialSystemProcess)
            WmipReportSystemImages(Type);
        else if (HasUserMemory)
            WmipReportProcessImages(Process, Type);
    }

    if (!IsStart && (Flags & EVENT_TRACE_FLAG_THREAD))
        WmipListThreads(Process, Type, HasUserMemory);
    if (!IsStart && (Flags & EVENT_TRACE_FLAG_PROCESS))
        WmipReportProcess(Process, Type, HasUserMemory);

    WmipDetachFromProcess(Process, &ApcState, IsAttached);
}

static
VOID
WmipListAllProcesses(
    _In_ ULONG Flags,
    _In_ BOOLEAN IsStart)
{
    PEPROCESS Process = NULL;
    BOOLEAN OldMode;

    Flags &= EVENT_TRACE_FLAG_PROCESS | EVENT_TRACE_FLAG_THREAD | EVENT_TRACE_FLAG_IMAGE_LOAD;
    if (!Flags)
        return;

    /* Nobody can answer a message about a missing disk here */
    OldMode = IoSetThreadHardErrorMode(FALSE);
    WmipListProcess(PsIdleProcess, Flags, IsStart);
    while ((Process = PsGetNextProcess(Process)))
        WmipListProcess(Process, Flags, IsStart);
    IoSetThreadHardErrorMode(OldMode);
}

/**
 * @brief Changes which events the kernel session gets, and lists what runs for new and old ones.
 */
_Requires_lock_held_(Session->ControlMutex)
VOID
NTAPI
WmipSetSystemFlags(
    _Inout_ PWMIP_TRACE_SESSION Session,
    _In_ ULONG NewFlags)
{
    BOOLEAN IsListed = !(Session->Mode & EVENT_TRACE_BUFFERING_MODE);
    ULONG OldFlags = SystemFlags;

    /* Nothing may happen unnoticed between a list and the events themselves */
    if (IsListed)
        WmipListAllProcesses(OldFlags & ~NewFlags, FALSE);
    InterlockedExchange(&SystemFlags, NewFlags);
    if (IsListed)
        WmipListAllProcesses(NewFlags & ~OldFlags, TRUE);
}

/**
 * @brief Forgets the flags of a session that ended by itself.
 */
VOID
NTAPI
WmipClearSystemFlags(VOID)
{
    InterlockedExchange(&SystemFlags, 0);
}

VOID
NTAPI
WmipInitializeSystemEvents(VOID)
{
    PsSetLoadImageNotifyRoutine(WmipImageLoaded);
}

/* HOOKS **********************************************************************/

/**
 * @brief Tells the kernel session that a process has its first thread, or lost its last one.
 */
VOID
NTAPI
WmiReportProcess(
    _In_ PEPROCESS Process,
    _In_ BOOLEAN IsCreated)
{
    BOOLEAN HasUserMemory, IsAttached, OldMode;
    ULONG Flags = SystemFlags;
    KAPC_STATE ApcState;

    if (!(Flags & EVENT_TRACE_FLAG_PROCESS))
        return;

    OldMode = IoSetThreadHardErrorMode(FALSE);
    HasUserMemory = WmipAttachToProcess(Process, &ApcState, &IsAttached);

    /* Images that are still there go away without being unmapped */
    if (!IsCreated && HasUserMemory && (Flags & EVENT_TRACE_FLAG_IMAGE_LOAD))
        WmipReportProcessImages(Process, WMIP_EVENT_TYPE_UNLOAD);

    WmipReportProcess(Process,
                      IsCreated ? EVENT_TRACE_TYPE_START : EVENT_TRACE_TYPE_END,
                      HasUserMemory);

    WmipDetachFromProcess(Process, &ApcState, IsAttached);
    IoSetThreadHardErrorMode(OldMode);
}

/**
 * @brief Tells the kernel session about a new thread, or that the current one ends.
 */
VOID
NTAPI
WmiReportThread(
    _In_ PETHREAD Thread,
    _In_opt_ PINITIAL_TEB InitialTeb,
    _In_ BOOLEAN IsCreated)
{
    WMIP_THREAD_RECORD Event;
    PTEB CurrentTeb;

    if (!(SystemFlags & EVENT_TRACE_FLAG_THREAD))
        return;

    WmipFillThreadEvent(Thread, &Event);
    if (!IsCreated)
    {
        if (Event.Teb)
            WmipReadTeb(Event.Teb, &Event, FALSE);
        WmipWriteThreadEvent(&Event, EVENT_TRACE_TYPE_END);
        return;
    }

    if (InitialTeb)
    {
        /* If there is a previous stack, the thread starts on that one */
        if (InitialTeb->PreviousStackBase || InitialTeb->PreviousStackLimit)
        {
            Event.UserStackBase = InitialTeb->PreviousStackBase;
            Event.UserStackLimit = InitialTeb->PreviousStackLimit;
        }
        else
        {
            Event.UserStackBase = InitialTeb->StackBase;
            Event.UserStackLimit = InitialTeb->StackLimit;
        }
    }

    /* The new thread works for the same service as the one that creates it */
    CurrentTeb = PsGetCurrentThreadTeb();
    if (CurrentTeb && !KeIsAttachedProcess())
        WmipReadTeb(CurrentTeb, &Event, TRUE);
    WmipWriteThreadEvent(&Event, EVENT_TRACE_TYPE_START);
}

/**
 * @brief Tells the kernel session that a view is about to be unmapped, if it is one of an image.
 */
VOID
NTAPI
WmiReportImageUnmap(
    _In_ PEPROCESS Process,
    _In_ PVOID Address)
{
    PFILE_OBJECT FileObject;
    PVOID ImageBase = Address;
    KAPC_STATE ApcState;
    BOOLEAN IsAttached;
    SIZE_T ImageSize;

    if (!(SystemFlags & EVENT_TRACE_FLAG_IMAGE_LOAD) ||
        !Process->UniqueProcessId ||
        (Process == PsInitialSystemProcess))
    {
        return;
    }

    FileObject = MmReferenceNextImage(Process, &ImageBase, &ImageSize);
    if (!FileObject)
        return;

    if ((ImageBase <= Address) && WmipAttachToProcess(Process, &ApcState, &IsAttached))
    {
        WmipReportImage(WMI_TRACE_GROUP_IMAGE,
                        WMIP_EVENT_TYPE_UNLOAD,
                        &FileObject->FileName,
                        Process->UniqueProcessId,
                        ImageBase,
                        ImageSize,
                        0);
        WmipDetachFromProcess(Process, &ApcState, IsAttached);
    }

    ObDereferenceObject(FileObject);
}

VOID
NTAPI
WmiReportDriverUnload(
    _In_ PLDR_DATA_TABLE_ENTRY LdrEntry)
{
    if (!(SystemFlags & EVENT_TRACE_FLAG_IMAGE_LOAD))
        return;

    WmipReportImage(WMI_TRACE_GROUP_IMAGE,
                    WMIP_EVENT_TYPE_UNLOAD,
                    &LdrEntry->FullDllName,
                    NULL,
                    LdrEntry->DllBase,
                    LdrEntry->SizeOfImage,
                    0);
}
