/*
 * PROJECT:     ReactOS ACPI to WMI Mapping Driver
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Runs ACPI control methods and converts their results for WMI
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "wmiacpi.h"

#define NDEBUG
#include <debug.h>

/**
 * @brief Sends a request for a control method to the ACPI driver and waits for it.
 */
static
CODE_SEG("PAGE")
NTSTATUS
SendEvaluation(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_reads_bytes_(InputSize) PVOID Input,
    _In_ ULONG InputSize,
    _Out_writes_bytes_(OutputSize) PACPI_EVAL_OUTPUT_BUFFER Output,
    _In_ ULONG OutputSize,
    _Out_ PULONG BytesReturned)
{
    IO_STATUS_BLOCK IoStatus = { 0 };
    NTSTATUS Status;
    KEVENT Event;
    PIRP Irp;

    PAGED_CODE();

    *BytesReturned = 0;

    KeInitializeEvent(&Event, SynchronizationEvent, FALSE);
    Irp = IoBuildDeviceIoControlRequest(IOCTL_ACPI_EVAL_METHOD,
                                        PhysicalDevice,
                                        Input,
                                        InputSize,
                                        Output,
                                        OutputSize,
                                        FALSE,
                                        &Event,
                                        &IoStatus);
    if (!Irp)
        return STATUS_INSUFFICIENT_RESOURCES;

    Status = IoCallDriver(PhysicalDevice, Irp);
    if (Status == STATUS_PENDING)
    {
        KeWaitForSingleObject(&Event, Executive, KernelMode, FALSE, NULL);
        Status = IoStatus.Status;
    }

    *BytesReturned = (ULONG)IoStatus.Information;
    return Status;
}

/**
 * @brief Appends one value of a result, or only adds up the size if there is no room.
 *
 * Strings become counted Unicode strings with a terminator, all else is copied.
 */
static
CODE_SEG("PAGE")
NTSTATUS
AppendArgument(
    _In_ PACPI_METHOD_ARGUMENT Argument,
    _Out_writes_bytes_opt_(ResultSize) PUCHAR Result,
    _In_ ULONG ResultSize,
    _Inout_ PULONG Offset)
{
    UNICODE_STRING UnicodeString;
    ANSI_STRING AnsiString;
    ULONG Start, Size;
    NTSTATUS Status;

    PAGED_CODE();

    Size = Argument->DataLength;
    Start = *Offset;

    if (Argument->Type == ACPI_METHOD_ARGUMENT_STRING)
    {
        while ((Size > 0) && (Argument->Data[Size - 1] == ANSI_NULL))
            Size--;

        AnsiString.Buffer = (PCHAR)Argument->Data;
        AnsiString.Length = (USHORT)Size;
        AnsiString.MaximumLength = AnsiString.Length;

        Start = ALIGN_UP_BY(Start, sizeof(WCHAR));
        Size = sizeof(USHORT) + RtlAnsiStringToUnicodeSize(&AnsiString);
    }
    else if (Argument->Type == ACPI_METHOD_ARGUMENT_INTEGER)
    {
        Start = ALIGN_UP_BY(Start, sizeof(ULONG));
    }

    *Offset = Start + Size;
    if (!Result || (*Offset > ResultSize))
        return STATUS_BUFFER_TOO_SMALL;

    if (Argument->Type != ACPI_METHOD_ARGUMENT_STRING)
    {
        RtlCopyMemory(&Result[Start], Argument->Data, Size);
        return STATUS_SUCCESS;
    }

    if (Size - sizeof(USHORT) > UNICODE_STRING_MAX_BYTES)
        return STATUS_NAME_TOO_LONG;

    UnicodeString.Buffer = (PWCHAR)&Result[Start + sizeof(USHORT)];
    UnicodeString.Length = 0;
    UnicodeString.MaximumLength = (USHORT)(Size - sizeof(USHORT));
    Status = RtlAnsiStringToUnicodeString(&UnicodeString, &AnsiString, FALSE);
    if (NT_SUCCESS(Status))
        *(PUSHORT)&Result[Start] = UnicodeString.Length + sizeof(UNICODE_NULL);

    return Status;
}

/**
 * @brief Runs a control method and stores its values one after another.
 *
 * @param[in,out] ResultSize
 * The size of the buffer, and then the size of the data or how much room it needs.
 *
 * @return STATUS_BUFFER_TOO_SMALL if there are values that don't fit.
 */
CODE_SEG("PAGE")
NTSTATUS
NTAPI
EvaluateMethod(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_reads_bytes_(InputSize) PVOID Input,
    _In_ ULONG InputSize,
    _Out_writes_bytes_to_opt_(*ResultSize, *ResultSize) PVOID Result,
    _Inout_ PULONG ResultSize)
{
    ULONG OutputSize, BytesReturned, Position, Needed = 0;
    PACPI_EVAL_OUTPUT_BUFFER Output;
    PACPI_METHOD_ARGUMENT Argument;
    NTSTATUS Status, FinalStatus = STATUS_SUCCESS;

    PAGED_CODE();

    Status = RtlULongAdd(*ResultSize, sizeof(*Output), &OutputSize);
    if (!NT_SUCCESS(Status))
        return Status;

    Output = ExAllocatePoolWithTag(NonPagedPool, OutputSize, TAG_WMIACPI);
    if (!Output)
        return STATUS_INSUFFICIENT_RESOURCES;

    Status = SendEvaluation(PhysicalDevice, Input, InputSize, Output, OutputSize, &BytesReturned);
    if ((Status == STATUS_BUFFER_OVERFLOW) &&
        (BytesReturned >= FIELD_OFFSET(ACPI_EVAL_OUTPUT_BUFFER, Argument)))
    {
        /* A guess that has room for strings, which get twice as large */
        *ResultSize = 2 * (Output->Length + Output->Count * sizeof(ULONG));
        FinalStatus = STATUS_BUFFER_TOO_SMALL;
        goto Exit;
    }

    if (!NT_SUCCESS(Status))
    {
        DPRINT("ACPI returned 0x%08lx\n", Status);
        FinalStatus = STATUS_UNSUCCESSFUL;
        goto Exit;
    }

    /* Control methods don't need to return anything */
    if (BytesReturned == 0)
    {
        *ResultSize = 0;
        goto Exit;
    }

    if ((BytesReturned < FIELD_OFFSET(ACPI_EVAL_OUTPUT_BUFFER, Argument)) ||
        (Output->Signature != ACPI_EVAL_OUTPUT_BUFFER_SIGNATURE))
    {
        FinalStatus = STATUS_UNSUCCESSFUL;
        goto Exit;
    }

    Position = FIELD_OFFSET(ACPI_EVAL_OUTPUT_BUFFER, Argument);
    BytesReturned = min(BytesReturned, Output->Length);
    while (Output->Count &&
           (Position + FIELD_OFFSET(ACPI_METHOD_ARGUMENT, Data) <= BytesReturned))
    {
        Argument = (PACPI_METHOD_ARGUMENT)((PUCHAR)Output + Position);
        Position += ACPI_METHOD_ARGUMENT_LENGTH_FROM_ARGUMENT(Argument);
        if (Position > BytesReturned)
        {
            FinalStatus = STATUS_UNSUCCESSFUL;
            goto Exit;
        }

        /* Go on without room, the caller wants to know the full size */
        Status = AppendArgument(Argument, Result, *ResultSize, &Needed);
        if (!NT_SUCCESS(Status))
            FinalStatus = Status;
    }
    *ResultSize = Needed;

Exit:
    ExFreePoolWithTag(Output, TAG_WMIACPI);
    return FinalStatus;
}

/**
 * @brief Runs a control method that takes one integer.
 */
CODE_SEG("PAGE")
NTSTATUS
NTAPI
EvaluateWithInteger(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_ ULONG MethodName,
    _In_ ULONG Integer,
    _Out_writes_bytes_to_opt_(*ResultSize, *ResultSize) PVOID Result,
    _Inout_ PULONG ResultSize)
{
    ACPI_EVAL_INPUT_BUFFER_SIMPLE_INTEGER Input;

    PAGED_CODE();

    Input.Signature = ACPI_EVAL_INPUT_BUFFER_SIMPLE_INTEGER_SIGNATURE;
    Input.MethodNameAsUlong = MethodName;
    Input.IntegerArgument = Integer;
    return EvaluateMethod(PhysicalDevice, &Input, sizeof(Input), Result, ResultSize);
}

/**
 * @brief Reads a counted Unicode string that came from a WMI client.
 */
static
CODE_SEG("PAGE")
NTSTATUS
ReadCountedString(
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _Out_ PUNICODE_STRING String)
{
    USHORT Length;

    PAGED_CODE();

    RtlInitEmptyUnicodeString(String, NULL, 0);
    if (DataSize == 0)
        return STATUS_SUCCESS;

    if (DataSize < sizeof(Length))
        return STATUS_INVALID_PARAMETER;

    Length = *(PUSHORT)Data;
    if (Length > DataSize - sizeof(Length))
        return STATUS_INVALID_PARAMETER;

    String->Buffer = (PWCHAR)((PUCHAR)Data + sizeof(Length));
    String->Length = Length;
    String->MaximumLength = Length;
    return STATUS_SUCCESS;
}

/**
 * @brief Runs a control method that takes integers and then data from a WMI client.
 */
CODE_SEG("PAGE")
NTSTATUS
NTAPI
EvaluateWithData(
    _In_ PDEVICE_OBJECT PhysicalDevice,
    _In_ ULONG MethodName,
    _In_reads_(IntegerCount) const ULONG *Integers,
    _In_ ULONG IntegerCount,
    _In_ BOOLEAN IsString,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _Out_writes_bytes_to_opt_(*ResultSize, *ResultSize) PVOID Result,
    _Inout_ PULONG ResultSize)
{
    PACPI_EVAL_INPUT_BUFFER_COMPLEX Input;
    PACPI_METHOD_ARGUMENT Argument;
    UNICODE_STRING UnicodeString;
    ANSI_STRING AnsiString;
    ULONG InputSize, i;
    NTSTATUS Status;

    PAGED_CODE();

    if (IsString)
    {
        Status = ReadCountedString(Data, DataSize, &UnicodeString);
        if (!NT_SUCCESS(Status))
            return Status;

        DataSize = RtlUnicodeStringToAnsiSize(&UnicodeString);
    }

    /* The length of an argument has only 16 bits */
    if (DataSize > MAXUSHORT)
        return STATUS_INVALID_PARAMETER;

    InputSize = FIELD_OFFSET(ACPI_EVAL_INPUT_BUFFER_COMPLEX, Argument) +
                IntegerCount * ACPI_METHOD_ARGUMENT_LENGTH(sizeof(ULONG)) +
                ACPI_METHOD_ARGUMENT_LENGTH(DataSize);
    Input = ExAllocatePoolWithTag(PagedPool, InputSize, TAG_WMIACPI);
    if (!Input)
        return STATUS_INSUFFICIENT_RESOURCES;

    RtlZeroMemory(Input, InputSize);
    Input->Signature = ACPI_EVAL_INPUT_BUFFER_COMPLEX_SIGNATURE;
    Input->MethodNameAsUlong = MethodName;
    Input->Size = InputSize;
    Input->ArgumentCount = IntegerCount + 1;

    Argument = Input->Argument;
    for (i = 0; i < IntegerCount; i++)
    {
        ACPI_METHOD_SET_ARGUMENT_INTEGER(Argument, Integers[i]);
        Argument = ACPI_METHOD_NEXT_ARGUMENT(Argument);
    }

    Argument->DataLength = (USHORT)DataSize;
    if (IsString)
    {
        Argument->Type = ACPI_METHOD_ARGUMENT_STRING;
        RtlInitEmptyAnsiString(&AnsiString, (PCHAR)Argument->Data, (USHORT)DataSize);
        Status = RtlUnicodeStringToAnsiString(&AnsiString, &UnicodeString, FALSE);
    }
    else
    {
        Argument->Type = ACPI_METHOD_ARGUMENT_BUFFER;
        RtlCopyMemory(Argument->Data, Data, DataSize);
        Status = STATUS_SUCCESS;
    }

    if (NT_SUCCESS(Status))
        Status = EvaluateMethod(PhysicalDevice, Input, InputSize, Result, ResultSize);

    ExFreePoolWithTag(Input, TAG_WMIACPI);
    return Status;
}
