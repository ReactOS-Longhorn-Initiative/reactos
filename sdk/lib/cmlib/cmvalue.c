/*
 * PROJECT:     ReactOS Configuration Manager Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Value lists and value data: small, single cell and big
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 *              Copyright 2014 Aleksandar Andrejevic (CmpCopyKeyValueList)
 *              Copyright 2016 Alex Ionescu (CmpCopyCell)
 *              Copyright 2017 Hermès Bélusca-Maïto (CmpCopyCell, CmpCopyKeyValueList)
 */

#include "cmlib.h"
#define NDEBUG
#include <debug.h>

/* DEFINES *******************************************************************/

/* The chunk count on disk has 16 bits */
#define CMP_MAX_CHUNKS  0xFFFF

/* PRIVATE FUNCTIONS *********************************************************/

static
ULONG
CmpChunksForLength(
    _In_ ULONG Length)
{
    return (Length / CM_KEY_VALUE_BIG) + ((Length % CM_KEY_VALUE_BIG) != 0);
}

/* Gets a cell only if it's in the hive and holds at least that many bytes */
static
PCELL_DATA
CmpHoldCell(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX Cell,
    _In_ ULONG MinimumSize)
{
    PCELL_DATA CellData;
    LONG CellSize;

    if (!CmpIsCellInHive(Hive, Cell))
        return NULL;

    CellData = HvGetCell(Hive, Cell);
    if (!CellData)
        return NULL;

    /* A free cell has a negative size here */
    CellSize = HvGetCellSize(Hive, CellData);
    if (CellSize < 0 || (ULONG)CellSize < MinimumSize)
    {
        DPRINT1("Cell 0x%x is damaged or smaller than %lu bytes\n", Cell, MinimumSize);
        HvReleaseCell(Hive, Cell);
        return NULL;
    }

    return CellData;
}

/**
 * @brief
 * Opens the header and the chunk list of a big value and checks them
 * against the value's length. Both stay held until CmpCloseBigData.
 */
static
BOOLEAN
CmpOpenBigData(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX DataCell,
    _In_ ULONG Length,
    _Out_ PCM_BIG_DATA *BigData,
    _Out_ PCELL_DATA *ChunkList)
{
    PCM_BIG_DATA Header;
    PCELL_DATA List;

    *BigData = NULL;
    *ChunkList = NULL;

    Header = (PCM_BIG_DATA)CmpHoldCell(Hive, DataCell, sizeof(*Header));
    if (!Header)
        return FALSE;

    if (Header->Signature != CM_BIG_DATA_SIGNATURE ||
        Header->Count != CmpChunksForLength(Length))
    {
        DPRINT1("Damaged big value header in cell 0x%x\n", DataCell);
        HvReleaseCell(Hive, DataCell);
        return FALSE;
    }

    List = CmpHoldCell(Hive, Header->List, Header->Count * sizeof(HCELL_INDEX));
    if (!List)
    {
        HvReleaseCell(Hive, DataCell);
        return FALSE;
    }

    *BigData = Header;
    *ChunkList = List;
    return TRUE;
}

static
VOID
CmpCloseBigData(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX DataCell,
    _In_ PCM_BIG_DATA BigData)
{
    HvReleaseCell(Hive, BigData->List);
    HvReleaseCell(Hive, DataCell);
}

/* Copies the first bytes of a big value */
static
BOOLEAN
CmpReadBigData(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX DataCell,
    _In_ ULONG Length,
    _Out_writes_bytes_(Size) PUCHAR Buffer,
    _In_ ULONG Size)
{
    PCM_BIG_DATA BigData;
    PCELL_DATA ChunkList, Chunk;
    ULONG i, Part;

    ASSERT(Size <= Length);

    if (!CmpOpenBigData(Hive, DataCell, Length, &BigData, &ChunkList))
        return FALSE;

    for (i = 0; Size != 0; i++)
    {
        Chunk = CmpHoldCell(Hive, ChunkList->u.KeyList[i], CM_KEY_VALUE_BIG);
        if (!Chunk)
            break;

        Part = min(Size, CM_KEY_VALUE_BIG);
        RtlCopyMemory(Buffer, Chunk, Part);
        HvReleaseCell(Hive, ChunkList->u.KeyList[i]);

        Buffer += Part;
        Size -= Part;
    }

    CmpCloseBigData(Hive, DataCell, BigData);
    return (Size == 0);
}

/* Frees the listed chunks and sets their entries to HCELL_NIL */
static
VOID
CmpFreeChunks(
    _In_ PHHIVE Hive,
    _Inout_ PCELL_DATA ChunkList,
    _In_ ULONG First,
    _In_ ULONG Count)
{
    HCELL_INDEX Cell;
    ULONG i;

    for (i = First; i < Count; i++)
    {
        Cell = ChunkList->u.KeyList[i];
        ChunkList->u.KeyList[i] = HCELL_NIL;
        if (Cell != HCELL_NIL)
            HvFreeCell(Hive, Cell);
    }
}

/**
 * @brief
 * Allocates a chunk list and the chunks from First on. The entries before
 * that are left at HCELL_NIL. The list stays held on success.
 */
static
PCELL_DATA
CmpAllocateChunks(
    _In_ PHHIVE Hive,
    _In_ HSTORAGE_TYPE StorageType,
    _In_ ULONG First,
    _In_ ULONG Count,
    _Out_ PHCELL_INDEX ListCell)
{
    PCELL_DATA List;
    ULONG i;

    *ListCell = HvAllocateCell(Hive,
                               Count * sizeof(HCELL_INDEX),
                               StorageType,
                               HCELL_NIL);
    if (*ListCell == HCELL_NIL)
        return NULL;

    List = HvGetCell(Hive, *ListCell);
    if (List)
    {
        for (i = 0; i < Count; i++)
            List->u.KeyList[i] = HCELL_NIL;

        for (i = First; i < Count; i++)
        {
            List->u.KeyList[i] = HvAllocateCell(Hive,
                                                CM_KEY_VALUE_BIG,
                                                StorageType,
                                                HCELL_NIL);
            if (List->u.KeyList[i] == HCELL_NIL)
                break;
        }

        if (i == Count)
            return List;

        CmpFreeChunks(Hive, List, First, i);
        HvReleaseCell(Hive, *ListCell);
    }

    HvFreeCell(Hive, *ListCell);
    *ListCell = HCELL_NIL;
    return NULL;
}

/**
 * @brief
 * Gets every listed chunk and keeps it held, so that a later HvGetCell
 * can't fail. Holds nothing if one of them can't be read.
 */
static
BOOLEAN
CmpHoldChunks(
    _In_ PHHIVE Hive,
    _In_ PCELL_DATA ChunkList,
    _In_ ULONG Count)
{
    ULONG i;

    for (i = 0; i < Count; i++)
    {
        if (!CmpHoldCell(Hive, ChunkList->u.KeyList[i], CM_KEY_VALUE_BIG))
        {
            while (i-- > 0)
                HvReleaseCell(Hive, ChunkList->u.KeyList[i]);

            return FALSE;
        }
    }

    return TRUE;
}

/* Fills chunks that CmpHoldChunks holds, and lets them go */
static
VOID
CmpFillHeldChunks(
    _In_ PHHIVE Hive,
    _In_ PCELL_DATA ChunkList,
    _In_ ULONG Count,
    _In_reads_bytes_(Size) const UCHAR *Data,
    _In_ ULONG Size)
{
    PCELL_DATA Chunk;
    ULONG i, Part;

    for (i = 0; i < Count; i++)
    {
        Chunk = HvGetCell(Hive, ChunkList->u.KeyList[i]);
        ASSERT(Chunk);

        Part = min(Size, CM_KEY_VALUE_BIG);
        RtlCopyMemory(Chunk, Data, Part);
        Data += Part;
        Size -= Part;

        HvReleaseCell(Hive, ChunkList->u.KeyList[i]);
        HvReleaseCell(Hive, ChunkList->u.KeyList[i]);
    }

    ASSERT(Size == 0);
}

static
NTSTATUS
CmpStoreBigData(
    _In_ PHHIVE Hive,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _In_ HSTORAGE_TYPE StorageType,
    _Out_ PHCELL_INDEX DataCell)
{
    HCELL_INDEX HeaderCell, ListCell;
    PCM_BIG_DATA Header;
    PCELL_DATA List;
    ULONG Count;
    BOOLEAN Stored = FALSE;

    Count = CmpChunksForLength(DataSize);
    if (Count > CMP_MAX_CHUNKS)
        return STATUS_INSUFFICIENT_RESOURCES;

    HeaderCell = HvAllocateCell(Hive, sizeof(*Header), StorageType, HCELL_NIL);
    if (HeaderCell == HCELL_NIL)
        return STATUS_INSUFFICIENT_RESOURCES;

    List = CmpAllocateChunks(Hive, StorageType, 0, Count, &ListCell);
    if (List)
    {
        Header = (PCM_BIG_DATA)HvGetCell(Hive, HeaderCell);
        if (Header)
        {
            if (CmpHoldChunks(Hive, List, Count))
            {
                CmpFillHeldChunks(Hive, List, Count, Data, DataSize);
                Header->Signature = CM_BIG_DATA_SIGNATURE;
                Header->Count = (USHORT)Count;
                Header->List = ListCell;
                Stored = TRUE;
            }
            HvReleaseCell(Hive, HeaderCell);
        }

        if (!Stored)
            CmpFreeChunks(Hive, List, 0, Count);

        HvReleaseCell(Hive, ListCell);
        if (!Stored)
            HvFreeCell(Hive, ListCell);
    }

    if (!Stored)
    {
        HvFreeCell(Hive, HeaderCell);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    *DataCell = HeaderCell;
    return STATUS_SUCCESS;
}

static
BOOLEAN
CmpFreeBigData(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX DataCell,
    _In_ ULONG Length)
{
    PCM_BIG_DATA BigData;
    PCELL_DATA ChunkList;
    HCELL_INDEX ListCell;
    ULONG i;

    if (!CmpOpenBigData(Hive, DataCell, Length, &BigData, &ChunkList))
        return FALSE;

    /* Free all of it or nothing */
    for (i = 0; i < BigData->Count; i++)
    {
        if (!CmpHoldCell(Hive, ChunkList->u.KeyList[i], 0))
        {
            CmpCloseBigData(Hive, DataCell, BigData);
            return FALSE;
        }
        HvReleaseCell(Hive, ChunkList->u.KeyList[i]);
    }

    CmpFreeChunks(Hive, ChunkList, 0, BigData->Count);
    ListCell = BigData->List;
    CmpCloseBigData(Hive, DataCell, BigData);
    HvFreeCell(Hive, ListCell);
    HvFreeCell(Hive, DataCell);
    return TRUE;
}

/* Copies a value and its data into another hive, which may have another version */
static
HCELL_INDEX
CmpCopyValue(
    _In_ PHHIVE SourceHive,
    _In_ HCELL_INDEX SourceValueCell,
    _In_ PHHIVE DestinationHive,
    _In_ HSTORAGE_TYPE StorageType)
{
    HCELL_INDEX NewValueCell, CellToRelease, NewData = 0;
    PCM_KEY_VALUE Value, NewValue;
    BOOLEAN BufferAllocated;
    ULONG Length = 0;
    PVOID Buffer;
    NTSTATUS Status = STATUS_SUCCESS;

    PAGED_CODE();

    Value = (PCM_KEY_VALUE)HvGetCell(SourceHive, SourceValueCell);
    if (!Value)
        return HCELL_NIL;

    NewValueCell = CmpCopyCell(SourceHive,
                               SourceValueCell,
                               DestinationHive,
                               StorageType);
    if (NewValueCell == HCELL_NIL)
    {
        HvReleaseCell(SourceHive, SourceValueCell);
        return HCELL_NIL;
    }

    if (!CmpGetValueData(SourceHive,
                         Value,
                         &Length,
                         &Buffer,
                         &BufferAllocated,
                         &CellToRelease))
    {
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }
    else
    {
        if (Length > CM_KEY_VALUE_SMALL)
        {
            Status = CmpSetValueDataNew(DestinationHive,
                                        Buffer,
                                        Length,
                                        StorageType,
                                        &NewData);
        }
        else
        {
            RtlCopyMemory(&NewData, Buffer, Length);
        }

        if (BufferAllocated)
            SourceHive->Free(Buffer, Length);
        if (CellToRelease != HCELL_NIL)
            HvReleaseCell(SourceHive, CellToRelease);
    }
    HvReleaseCell(SourceHive, SourceValueCell);

    if (NT_SUCCESS(Status))
    {
        if (Length <= CM_KEY_VALUE_SMALL)
            Length += CM_KEY_VALUE_SPECIAL_SIZE;

        NewValue = (PCM_KEY_VALUE)HvGetCell(DestinationHive, NewValueCell);
        if (NewValue)
        {
            NewValue->DataLength = Length;
            NewValue->Data = NewData;
            HvReleaseCell(DestinationHive, NewValueCell);
            return NewValueCell;
        }

        CmpFreeValueData(DestinationHive, NewData, Length);
    }

    HvFreeCell(DestinationHive, NewValueCell);
    return HCELL_NIL;
}

/* PUBLIC FUNCTIONS **********************************************************/

HCELL_INDEX
NTAPI
CmpFindValueByName(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE KeyNode,
    _In_ PCUNICODE_STRING Name)
{
    HCELL_INDEX Cell;

    if (!CmpFindNameInList(Hive, &KeyNode->ValueList, Name, NULL, &Cell))
        return HCELL_NIL;

    return Cell;
}

/**
 * @brief
 * Gets a value's data as one block.
 *
 * @param[out] Buffer
 * Points into the hive, or for a big value to a copy.
 *
 * @param[out] BufferAllocated
 * TRUE if the caller has to free the buffer with Hive->Free.
 *
 * @param[out] CellToRelease
 * The cell to release after use, or HCELL_NIL.
 *
 * @return
 * FALSE if the data can't be read. There's nothing to free or release then.
 */
BOOLEAN
NTAPI
CmpGetValueData(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_VALUE Value,
    _Out_ PULONG Length,
    _Out_ PVOID *Buffer,
    _Out_ PBOOLEAN BufferAllocated,
    _Out_ PHCELL_INDEX CellToRelease)
{
    BOOLEAN IsSmall;
    PVOID Copy;

    PAGED_CODE();

    *Buffer = NULL;
    *BufferAllocated = FALSE;
    *CellToRelease = HCELL_NIL;

    IsSmall = CmpIsKeyValueSmall(Length, Value->DataLength);
    if (IsSmall && *Length > CM_KEY_VALUE_SMALL)
        return FALSE;

    if (IsSmall || *Length == 0)
    {
        *Buffer = &Value->Data;
        return TRUE;
    }

    if (!CmpIsKeyValueBig(Hive, *Length))
    {
        *Buffer = CmpHoldCell(Hive, Value->Data, *Length);
        if (!*Buffer)
            return FALSE;

        *CellToRelease = Value->Data;
        return TRUE;
    }

    /* Flat hives may have no allocator */
    if (!Hive->Allocate || !Hive->Free)
        return FALSE;

    Copy = Hive->Allocate(*Length, TRUE, TAG_CM);
    if (!Copy)
        return FALSE;

    if (!CmpReadBigData(Hive, Value->Data, *Length, Copy, *Length))
    {
        Hive->Free(Copy, *Length);
        return FALSE;
    }

    *Buffer = Copy;
    *BufferAllocated = TRUE;
    return TRUE;
}

/**
 * @brief
 * Gets a pointer to a value's data inside the hive.
 *
 * @return
 * NULL if the data can't be read or is big. Use CmpCopyValueData for those.
 */
PCELL_DATA
NTAPI
CmpValueToData(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_VALUE Value,
    _Out_ PULONG Length)
{
    HCELL_INDEX CellToRelease;
    BOOLEAN BufferAllocated;
    PVOID Buffer;

    PAGED_CODE();

    if (!CmpIsKeyValueSmall(Length, Value->DataLength) &&
        CmpIsKeyValueBig(Hive, *Length))
    {
        DPRINT1("Big value data (%lu bytes) has no single cell\n", *Length);
        return NULL;
    }

    if (!CmpGetValueData(Hive,
                         Value,
                         Length,
                         &Buffer,
                         &BufferAllocated,
                         &CellToRelease))
    {
        return NULL;
    }

    /* The callers only use hives whose cells never move */
    ASSERT(!BufferAllocated);
    if (CellToRelease != HCELL_NIL)
        HvReleaseCell(Hive, CellToRelease);

    return Buffer;
}

/**
 * @brief
 * Copies as much of a value's data as fits. Allocates nothing.
 *
 * @param[out] Length
 * The full length of the data, also if less of it was copied.
 */
BOOLEAN
NTAPI
CmpCopyValueData(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_VALUE Value,
    _Out_writes_bytes_opt_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_ PULONG Length)
{
    HCELL_INDEX CellToRelease;
    BOOLEAN BufferAllocated;
    PVOID Data;
    ULONG Size;

    PAGED_CODE();

    if (!CmpIsKeyValueSmall(Length, Value->DataLength) &&
        CmpIsKeyValueBig(Hive, *Length))
    {
        Size = Buffer ? min(BufferSize, *Length) : 0;
        return (Size == 0) ||
               CmpReadBigData(Hive, Value->Data, *Length, Buffer, Size);
    }

    if (!CmpGetValueData(Hive,
                         Value,
                         Length,
                         &Data,
                         &BufferAllocated,
                         &CellToRelease))
    {
        return FALSE;
    }

    ASSERT(!BufferAllocated);
    if (Buffer)
        RtlCopyMemory(Buffer, Data, min(BufferSize, *Length));

    if (CellToRelease != HCELL_NIL)
        HvReleaseCell(Hive, CellToRelease);

    return TRUE;
}

/**
 * @brief
 * Stores data that doesn't fit into the value cell in new cells.
 *
 * @param[out] DataCell
 * The new data cell, or HCELL_NIL on failure.
 */
NTSTATUS
NTAPI
CmpSetValueDataNew(
    _In_ PHHIVE Hive,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _In_ HSTORAGE_TYPE StorageType,
    _Out_ PHCELL_INDEX DataCell)
{
    PCELL_DATA CellData;
    HCELL_INDEX NewCell;

    PAGED_CODE();
    ASSERT(DataSize > CM_KEY_VALUE_SMALL);

    *DataCell = HCELL_NIL;

    if (CmpIsKeyValueBig(Hive, DataSize))
        return CmpStoreBigData(Hive, Data, DataSize, StorageType, DataCell);

    NewCell = HvAllocateCell(Hive, DataSize, StorageType, HCELL_NIL);
    if (NewCell == HCELL_NIL)
        return STATUS_INSUFFICIENT_RESOURCES;

    CellData = HvGetCell(Hive, NewCell);
    if (!CellData)
    {
        HvFreeCell(Hive, NewCell);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    RtlCopyMemory(CellData, Data, DataSize);
    HvReleaseCell(Hive, NewCell);

    *DataCell = NewCell;
    return STATUS_SUCCESS;
}

/**
 * @brief
 * Replaces the data of a big value with other big data. The header cell
 * stays the same. The caller has marked the old data dirty and sets the
 * new length in the value.
 *
 * @return
 * On failure the old data is still complete.
 */
NTSTATUS
NTAPI
CmpResizeBigValueData(
    _In_ PHHIVE Hive,
    _In_reads_bytes_(DataSize) PVOID Data,
    _In_ ULONG DataSize,
    _In_ HSTORAGE_TYPE StorageType,
    _In_ HCELL_INDEX DataCell,
    _In_ ULONG OldDataSize)
{
    HCELL_INDEX NewListCell = HCELL_NIL, OldListCell;
    PCELL_DATA OldList, NewList = NULL, List;
    ULONG OldCount, NewCount, Kept, i;
    PCM_BIG_DATA BigData;

    PAGED_CODE();
    ASSERT(CmpIsKeyValueBig(Hive, DataSize));
    ASSERT(CmpIsKeyValueBig(Hive, OldDataSize));

    NewCount = CmpChunksForLength(DataSize);
    if (NewCount > CMP_MAX_CHUNKS)
        return STATUS_INSUFFICIENT_RESOURCES;

    if (!CmpOpenBigData(Hive, DataCell, OldDataSize, &BigData, &OldList))
        return STATUS_INSUFFICIENT_RESOURCES;

    OldCount = BigData->Count;
    OldListCell = BigData->List;
    Kept = min(OldCount, NewCount);
    List = OldList;

    if (NewCount > OldCount)
    {
        NewList = CmpAllocateChunks(Hive,
                                    StorageType,
                                    OldCount,
                                    NewCount,
                                    &NewListCell);
        if (!NewList)
        {
            CmpCloseBigData(Hive, DataCell, BigData);
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        for (i = 0; i < Kept; i++)
            NewList->u.KeyList[i] = OldList->u.KeyList[i];
        List = NewList;
    }

    if (!CmpHoldChunks(Hive, List, NewCount))
    {
        if (NewList)
        {
            CmpFreeChunks(Hive, NewList, OldCount, NewCount);
            HvReleaseCell(Hive, NewListCell);
            HvFreeCell(Hive, NewListCell);
        }
        CmpCloseBigData(Hive, DataCell, BigData);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    /* Nothing can fail from here on */
    CmpFillHeldChunks(Hive, List, NewCount, Data, DataSize);
    BigData->Count = (USHORT)NewCount;
    CmpFreeChunks(Hive, OldList, NewCount, OldCount);
    HvReleaseCell(Hive, OldListCell);

    if (NewList)
    {
        BigData->List = NewListCell;
        HvReleaseCell(Hive, NewListCell);
        HvFreeCell(Hive, OldListCell);
    }

    HvReleaseCell(Hive, DataCell);
    return STATUS_SUCCESS;
}

/**
 * @brief
 * Checks that the cells of a value's data exist, are large enough and fit
 * the length in the value.
 */
BOOLEAN
NTAPI
CmpIsValueDataValid(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_VALUE Value)
{
    PCM_BIG_DATA BigData;
    PCELL_DATA ChunkList;
    ULONG Length, i, Count;

    PAGED_CODE();

    if (CmpIsKeyValueSmall(&Length, Value->DataLength))
        return (Length <= CM_KEY_VALUE_SMALL);

    if (Length == 0)
        return (Value->Data == HCELL_NIL);

    if (!CmpIsKeyValueBig(Hive, Length))
    {
        if (!CmpHoldCell(Hive, Value->Data, Length))
            return FALSE;

        HvReleaseCell(Hive, Value->Data);
        return TRUE;
    }

    if (!CmpOpenBigData(Hive, Value->Data, Length, &BigData, &ChunkList))
        return FALSE;

    Count = BigData->Count;
    for (i = 0; i < Count; i++)
    {
        if (!CmpHoldCell(Hive, ChunkList->u.KeyList[i], CM_KEY_VALUE_BIG))
            break;

        HvReleaseCell(Hive, ChunkList->u.KeyList[i]);
    }

    CmpCloseBigData(Hive, Value->Data, BigData);
    return (i == Count);
}

/* Marks every cell that holds a value's data. The value cell isn't one of them. */
BOOLEAN
NTAPI
CmpMarkValueDataDirty(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_VALUE Value)
{
    PCM_BIG_DATA BigData;
    PCELL_DATA ChunkList;
    BOOLEAN Marked;
    ULONG Length, i;

    PAGED_CODE();

    if (CmpIsKeyValueSmall(&Length, Value->DataLength) || Length == 0)
        return TRUE;

    if (!CmpIsKeyValueBig(Hive, Length))
    {
        return CmpIsCellInHive(Hive, Value->Data) &&
               HvMarkCellDirty(Hive, Value->Data, FALSE);
    }

    if (!CmpOpenBigData(Hive, Value->Data, Length, &BigData, &ChunkList))
        return FALSE;

    Marked = HvMarkCellDirty(Hive, Value->Data, FALSE) &&
             HvMarkCellDirty(Hive, BigData->List, FALSE);
    for (i = 0; i < BigData->Count && Marked; i++)
    {
        Marked = CmpIsCellInHive(Hive, ChunkList->u.KeyList[i]) &&
                 HvMarkCellDirty(Hive, ChunkList->u.KeyList[i], FALSE);
    }

    CmpCloseBigData(Hive, Value->Data, BigData);
    return Marked;
}

/**
 * @brief
 * Frees the cells that hold a value's data.
 *
 * @param[in] DataLength
 * The length as it is in the value cell, with the flag for small data.
 *
 * @return
 * FALSE if a cell can't be read. Nothing is freed then.
 */
BOOLEAN
NTAPI
CmpFreeValueData(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX DataCell,
    _In_ ULONG DataLength)
{
    ULONG Length;

    PAGED_CODE();

    if (CmpIsKeyValueSmall(&Length, DataLength) || Length == 0)
        return TRUE;

    if (CmpIsKeyValueBig(Hive, Length))
        return CmpFreeBigData(Hive, DataCell, Length);

    if (!CmpHoldCell(Hive, DataCell, 0))
        return FALSE;

    HvReleaseCell(Hive, DataCell);
    HvFreeCell(Hive, DataCell);
    return TRUE;
}

/* Frees a value and its data. If the data can't be freed, the value stays. */
BOOLEAN
NTAPI
CmpFreeValue(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX Cell)
{
    PCM_KEY_VALUE Value;
    BOOLEAN Freed;

    PAGED_CODE();

    Value = (PCM_KEY_VALUE)HvGetCell(Hive, Cell);
    if (!Value)
        return FALSE;

    Freed = CmpFreeValueData(Hive, Value->Data, Value->DataLength);
    HvReleaseCell(Hive, Cell);

    if (Freed)
        HvFreeCell(Hive, Cell);

    return Freed;
}

/**
 * @brief
 * Inserts a value cell into a value list.
 *
 * @param[in] ExpectedCount
 * How many values the caller is going to add. Only used for a new list.
 *
 * @param[in,out] ChildList
 * Changes only on success. The caller has marked its cell dirty.
 */
NTSTATUS
NTAPI
CmpAddValueToListEx(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ValueCell,
    _In_ ULONG Index,
    _In_ HSTORAGE_TYPE StorageType,
    _Inout_ PCHILD_LIST ChildList,
    _In_ ULONG ExpectedCount)
{
    ULONG Count = ChildList->Count;
    HCELL_INDEX ListCell = HCELL_NIL;
    PCELL_DATA List;
    ULONG Capacity;

    PAGED_CODE();

    if (Index > Count)
        return STATUS_INVALID_PARAMETER;

    /* The List cell of an empty list can be stale */
    if (Count == 0)
    {
        Capacity = (ExpectedCount != 0) ? ExpectedCount : 1;
        if (Capacity <= MAXULONG / sizeof(HCELL_INDEX))
        {
            ListCell = HvAllocateCell(Hive,
                                      Capacity * sizeof(HCELL_INDEX),
                                      StorageType,
                                      HCELL_NIL);
        }
    }
    else
    {
        List = CmpHoldCell(Hive, ChildList->List, 0);
        if (!List)
            return STATUS_INSUFFICIENT_RESOURCES;

        Capacity = HvGetCellSize(Hive, List) / sizeof(HCELL_INDEX);
        HvReleaseCell(Hive, ChildList->List);
        if (Capacity < Count)
            return STATUS_REGISTRY_CORRUPT;

        if (Capacity > Count)
        {
            if (HvMarkCellDirty(Hive, ChildList->List, FALSE))
                ListCell = ChildList->List;
        }
        else
        {
            ListCell = HvReallocateCell(Hive,
                                        ChildList->List,
                                        (Count + Count / 2 + 1) * sizeof(HCELL_INDEX));
            if (ListCell == HCELL_NIL)
            {
                ListCell = HvReallocateCell(Hive,
                                            ChildList->List,
                                            (Count + 1) * sizeof(HCELL_INDEX));
            }

            /* The old cell is gone if the list moved */
            if (ListCell != HCELL_NIL)
                ChildList->List = ListCell;
        }
    }

    if (ListCell == HCELL_NIL)
        return STATUS_INSUFFICIENT_RESOURCES;

    List = HvGetCell(Hive, ListCell);
    if (!List)
    {
        if (Count == 0)
            HvFreeCell(Hive, ListCell);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    RtlMoveMemory(&List->u.KeyList[Index + 1],
                  &List->u.KeyList[Index],
                  (Count - Index) * sizeof(HCELL_INDEX));
    List->u.KeyList[Index] = ValueCell;
    HvReleaseCell(Hive, ListCell);

    ChildList->List = ListCell;
    ChildList->Count = Count + 1;
    return STATUS_SUCCESS;
}

NTSTATUS
NTAPI
CmpAddValueToList(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ValueCell,
    _In_ ULONG Index,
    _In_ HSTORAGE_TYPE StorageType,
    _Inout_ PCHILD_LIST ChildList)
{
    return CmpAddValueToListEx(Hive, ValueCell, Index, StorageType, ChildList, 1);
}

/* Takes a value out of a list. The value itself is up to the caller. */
NTSTATUS
NTAPI
CmpRemoveValueFromList(
    _In_ PHHIVE Hive,
    _In_ ULONG Index,
    _Inout_ PCHILD_LIST ChildList)
{
    PCELL_DATA List;

    PAGED_CODE();

    if (Index >= ChildList->Count)
        return STATUS_INVALID_PARAMETER;

    List = CmpHoldCell(Hive, ChildList->List, 0);
    if (!List)
        return STATUS_INSUFFICIENT_RESOURCES;

    if (HvGetCellSize(Hive, List) / sizeof(HCELL_INDEX) < ChildList->Count)
    {
        HvReleaseCell(Hive, ChildList->List);
        return STATUS_REGISTRY_CORRUPT;
    }

    if (ChildList->Count == 1)
    {
        HvReleaseCell(Hive, ChildList->List);
        HvFreeCell(Hive, ChildList->List);
        ChildList->List = HCELL_NIL;
        ChildList->Count = 0;
        return STATUS_SUCCESS;
    }

    if (!HvMarkCellDirty(Hive, ChildList->List, FALSE))
    {
        HvReleaseCell(Hive, ChildList->List);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    ChildList->Count--;
    RtlMoveMemory(&List->u.KeyList[Index],
                  &List->u.KeyList[Index + 1],
                  (ChildList->Count - Index) * sizeof(HCELL_INDEX));
    HvReleaseCell(Hive, ChildList->List);
    return STATUS_SUCCESS;
}

HCELL_INDEX
NTAPI
CmpCopyCell(
    _In_ PHHIVE SourceHive,
    _In_ HCELL_INDEX SourceCell,
    _In_ PHHIVE DestinationHive,
    _In_ HSTORAGE_TYPE StorageType)
{
    PCELL_DATA SourceData, DestinationData;
    HCELL_INDEX DestinationCell;
    LONG DataSize;

    PAGED_CODE();

    SourceData = HvGetCell(SourceHive, SourceCell);
    if (!SourceData)
        return HCELL_NIL;

    DataSize = HvGetCellSize(SourceHive, SourceData);

    /* Allocate a new cell in the destination hive */
    DestinationCell = HvAllocateCell(DestinationHive,
                                     DataSize,
                                     StorageType,
                                     HCELL_NIL);
    if (DestinationCell == HCELL_NIL)
        goto Cleanup;

    DestinationData = HvGetCell(DestinationHive, DestinationCell);
    if (!DestinationData)
    {
        HvFreeCell(DestinationHive, DestinationCell);
        DestinationCell = HCELL_NIL;
        goto Cleanup;
    }

    RtlCopyMemory(DestinationData, SourceData, DataSize);
    HvReleaseCell(DestinationHive, DestinationCell);

Cleanup:
    HvReleaseCell(SourceHive, SourceCell);
    return DestinationCell;
}

NTSTATUS
NTAPI
CmpCopyKeyValueList(
    _In_ PHHIVE SourceHive,
    _In_ PCHILD_LIST SrcValueList,
    _In_ PHHIVE DestinationHive,
    _Inout_ PCHILD_LIST DestValueList,
    _In_ HSTORAGE_TYPE StorageType)
{
    NTSTATUS Status = STATUS_SUCCESS;
    PCELL_DATA SrcListData, DestListData;
    HCELL_INDEX NewValue;
    ULONG Index;

    PAGED_CODE();

    /* Reset the destination value list */
    DestValueList->Count = 0;
    DestValueList->List = HCELL_NIL;

    /* Check if the list is empty */
    if (!SrcValueList->Count)
        return STATUS_SUCCESS;

    /* Get the source value list */
    SrcListData = HvGetCell(SourceHive, SrcValueList->List);
    if (!SrcListData)
        return STATUS_INSUFFICIENT_RESOURCES;

    /* Copy the actual values */
    for (Index = 0; Index < SrcValueList->Count; Index++)
    {
        NewValue = CmpCopyValue(SourceHive,
                                SrcListData->u.KeyList[Index],
                                DestinationHive,
                                StorageType);
        if (NewValue == HCELL_NIL)
        {
            /* Not enough storage space, stop there and cleanup afterwards */
            Status = STATUS_INSUFFICIENT_RESOURCES;
            break;
        }

        /* Add this value cell to the child list */
        Status = CmpAddValueToListEx(DestinationHive,
                                     NewValue,
                                     Index,
                                     StorageType,
                                     DestValueList,
                                     SrcValueList->Count);
        if (!NT_SUCCESS(Status))
        {
            /* This value isn't on the list, so free it here */
            if (!CmpFreeValue(DestinationHive, NewValue))
                HvFreeCell(DestinationHive, NewValue);
            break;
        }
    }

    /* On failure, free every value that was copied, then the list */
    if (!NT_SUCCESS(Status) && DestValueList->List != HCELL_NIL)
    {
        DestListData = HvGetCell(DestinationHive, DestValueList->List);
        if (DestListData)
        {
            while (Index--)
            {
                NewValue = DestListData->u.KeyList[Index];
                if (!CmpFreeValue(DestinationHive, NewValue))
                    HvFreeCell(DestinationHive, NewValue);
            }

            HvReleaseCell(DestinationHive, DestValueList->List);
        }

        HvFreeCell(DestinationHive, DestValueList->List);
        DestValueList->Count = 0;
        DestValueList->List = HCELL_NIL;
    }

    HvReleaseCell(SourceHive, SrcValueList->List);
    return Status;
}
