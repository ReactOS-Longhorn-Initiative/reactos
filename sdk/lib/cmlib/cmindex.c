/*
 * PROJECT:     ReactOS Configuration Manager Library
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Sorted subkey lists: lookup, insertion and removal
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "cmlib.h"
#define NDEBUG
#include <debug.h>

/* DEFINITIONS ****************************************************************/

#define CMP_FAST_LEAF_LIMIT         507
#define CMP_LEAF_LIMIT              1013
#define CMP_FIRST_HASH_LEAF_LIMIT   1012
#define CMP_ROOT_LIMIT              65535

#define CMP_NAME_HINT_LENGTH        4
#define CMP_INDEX_HEADER_SIZE       FIELD_OFFSET(CM_KEY_INDEX, List)

/* Where an entry sits. RootCell is HCELL_NIL if the key points to the leaf. */
typedef struct _CMP_INDEX_POSITION
{
    HCELL_INDEX RootCell;
    HCELL_INDEX LeafCell;
    ULONG LeafNumber;
    ULONG Entry;
} CMP_INDEX_POSITION, *PCMP_INDEX_POSITION;

/* LIST CELL HELPERS **********************************************************/

static
ULONG
CmpIndexEntrySize(
    _In_ USHORT Signature)
{
    if (Signature == CM_KEY_FAST_LEAF || Signature == CM_KEY_HASH_LEAF)
        return sizeof(CM_INDEX);

    return sizeof(HCELL_INDEX);
}

static
ULONG
CmpIndexLimit(
    _In_ USHORT Signature)
{
    if (Signature == CM_KEY_INDEX_ROOT)
        return CMP_ROOT_LIMIT;

    return (Signature == CM_KEY_FAST_LEAF) ? CMP_FAST_LEAF_LIMIT : CMP_LEAF_LIMIT;
}

static
ULONG
CmpIndexCellSize(
    _In_ USHORT Signature,
    _In_ ULONG Entries)
{
    return CMP_INDEX_HEADER_SIZE + Entries * CmpIndexEntrySize(Signature);
}

static
PVOID
CmpIndexEntry(
    _In_ PCM_KEY_INDEX Index,
    _In_ ULONG Entry)
{
    return (PUCHAR)Index->List + Entry * CmpIndexEntrySize(Index->Signature);
}

/* The cell number comes first in every kind of entry */
static
HCELL_INDEX
CmpIndexEntryCell(
    _In_ PCM_KEY_INDEX Index,
    _In_ ULONG Entry)
{
    return *(PHCELL_INDEX)CmpIndexEntry(Index, Entry);
}

/**
 * @brief
 * Gets a list cell and checks that it can be used. On success the
 * caller has to release the cell.
 *
 * @param[in] AllowRoot
 * FALSE if only a leaf is valid here.
 */
static
NTSTATUS
CmpGetIndex(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX Cell,
    _In_ BOOLEAN AllowRoot,
    _Out_ PCM_KEY_INDEX *Index)
{
    PCM_KEY_INDEX Data;
    BOOLEAN Valid;
    LONG Size;

    *Index = NULL;

    if (!CmpIsCellInHive(Hive, Cell))
        return STATUS_REGISTRY_CORRUPT;

    Data = (PCM_KEY_INDEX)HvGetCell(Hive, Cell);
    if (!Data)
        return STATUS_INSUFFICIENT_RESOURCES;

    Size = HvGetCellSize(Hive, Data);
    Valid = (Size >= (LONG)CMP_INDEX_HEADER_SIZE);
    if (Valid)
    {
        switch (Data->Signature)
        {
            case CM_KEY_INDEX_LEAF:
            case CM_KEY_FAST_LEAF:
            case CM_KEY_HASH_LEAF:
                break;

            case CM_KEY_INDEX_ROOT:
                Valid = AllowRoot;
                break;

            default:
                Valid = FALSE;
                break;
        }
    }

    if (!Valid || (ULONG)Size < CmpIndexCellSize(Data->Signature, Data->Count))
    {
        DPRINT1("Damaged subkey list in cell 0x%x\n", Cell);
        HvReleaseCell(Hive, Cell);
        return STATUS_REGISTRY_CORRUPT;
    }

    *Index = Data;
    return STATUS_SUCCESS;
}

/* Makes room for one entry. The caller fills it in. */
static
PVOID
CmpOpenIndexEntry(
    _Inout_ PCM_KEY_INDEX Index,
    _In_ ULONG Entry)
{
    PVOID Target = CmpIndexEntry(Index, Entry);

    ASSERT(Entry <= Index->Count);

    RtlMoveMemory(CmpIndexEntry(Index, Entry + 1),
                  Target,
                  (Index->Count - Entry) * CmpIndexEntrySize(Index->Signature));
    Index->Count++;
    return Target;
}

static
VOID
CmpCloseIndexEntry(
    _Inout_ PCM_KEY_INDEX Index,
    _In_ ULONG Entry)
{
    ASSERT(Entry < Index->Count);

    Index->Count--;
    RtlMoveMemory(CmpIndexEntry(Index, Entry),
                  CmpIndexEntry(Index, Entry + 1),
                  (Index->Count - Entry) * CmpIndexEntrySize(Index->Signature));
}

/* NAME HELPERS ***************************************************************/

static
VOID
CmpViewString(
    _In_ PCUNICODE_STRING String,
    _Out_ PCM_NAME_VIEW Name)
{
    Name->Buffer = String->Buffer;
    Name->Length = String->Length / sizeof(WCHAR);
    Name->Compressed = FALSE;
}

/**
 * @brief
 * Gets a key and describes its name in place. On success the caller has
 * to release the key's cell, and must not use the name after that.
 */
static
NTSTATUS
CmpGetKeyName(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX KeyCell,
    _Out_ PCM_NAME_VIEW Name)
{
    PCM_KEY_NODE KeyNode;
    LONG Size;

    if (!CmpIsCellInHive(Hive, KeyCell))
        return STATUS_REGISTRY_CORRUPT;

    KeyNode = (PCM_KEY_NODE)HvGetCell(Hive, KeyCell);
    if (!KeyNode)
        return STATUS_INSUFFICIENT_RESOURCES;

    Size = HvGetCellSize(Hive, KeyNode);
    if (Size < (LONG)FIELD_OFFSET(CM_KEY_NODE, Name) ||
        (ULONG)Size - FIELD_OFFSET(CM_KEY_NODE, Name) < KeyNode->NameLength)
    {
        DPRINT1("Damaged key name in cell 0x%x\n", KeyCell);
        HvReleaseCell(Hive, KeyCell);
        return STATUS_REGISTRY_CORRUPT;
    }

    Name->Buffer = KeyNode->Name;
    Name->Compressed = (KeyNode->Flags & KEY_COMP_NAME) != 0;
    Name->Length = KeyNode->NameLength;
    if (!Name->Compressed)
        Name->Length /= sizeof(WCHAR);

    return STATUS_SUCCESS;
}

static
ULONG
CmpHashName(
    _In_ ULONG Hash,
    _In_ PCM_NAME_VIEW Name)
{
    ULONG i;

    for (i = 0; i < Name->Length; i++)
        Hash = Hash * 37 + CmpUpcaseNameCharacter(Name, i);

    return Hash;
}

static
VOID
CmpMakeNameHint(
    _In_ PCM_NAME_VIEW Name,
    _Inout_ PCM_INDEX Entry)
{
    WCHAR Character;
    ULONG i;

    RtlZeroMemory(Entry->NameHint, sizeof(Entry->NameHint));
    for (i = 0; i < min(Name->Length, CMP_NAME_HINT_LENGTH); i++)
    {
        Character = CmpGetNameCharacter(Name, i);
        if (Character > 0xFF)
        {
            RtlZeroMemory(Entry->NameHint, sizeof(Entry->NameHint));
            return;
        }

        Entry->NameHint[i] = (UCHAR)Character;
    }
}

/* Compares only what the hint holds, so 0 means the full names are needed */
static
LONG
CmpCompareNameHint(
    _In_ PCM_NAME_VIEW Name,
    _In_ PCM_INDEX Entry)
{
    CM_NAME_VIEW Hint, Start;
    ULONG Length = 0;

    while (Length < min(Name->Length, CMP_NAME_HINT_LENGTH) &&
           Entry->NameHint[Length] != 0)
    {
        Length++;
    }

    Hint.Buffer = Entry->NameHint;
    Hint.Length = Length;
    Hint.Compressed = TRUE;

    Start = *Name;
    Start.Length = Length;
    return CmpCompareNames(&Start, &Hint);
}

/* SEARCH *********************************************************************/

static
NTSTATUS
CmpCompareNameWithEntry(
    _In_ PHHIVE Hive,
    _In_ PCM_NAME_VIEW Name,
    _In_ PCM_KEY_INDEX Leaf,
    _In_ ULONG Entry,
    _Out_ PLONG Result)
{
    HCELL_INDEX KeyCell = CmpIndexEntryCell(Leaf, Entry);
    CM_NAME_VIEW KeyName;
    NTSTATUS Status;

    if (Leaf->Signature == CM_KEY_FAST_LEAF)
    {
        *Result = CmpCompareNameHint(Name, CmpIndexEntry(Leaf, Entry));
        if (*Result != 0)
            return STATUS_SUCCESS;
    }

    *Result = 0;
    Status = CmpGetKeyName(Hive, KeyCell, &KeyName);
    if (!NT_SUCCESS(Status))
        return Status;

    *Result = CmpCompareNames(Name, &KeyName);
    HvReleaseCell(Hive, KeyCell);
    return STATUS_SUCCESS;
}

/**
 * @brief
 * Finds the sorted position of a name in a leaf of any type.
 *
 * @param[out] Entry
 * The entry with this name, or the place where it has to be inserted.
 *
 * @return
 * STATUS_SUCCESS if the name is there, STATUS_OBJECT_NAME_NOT_FOUND if it
 * isn't, or the error that stopped the search.
 */
static
NTSTATUS
CmpSearchSortedLeaf(
    _In_ PHHIVE Hive,
    _In_ PCM_NAME_VIEW Name,
    _In_ PCM_KEY_INDEX Leaf,
    _Out_ PULONG Entry)
{
    ULONG Low = 0, High = Leaf->Count, Middle;
    NTSTATUS Status;
    LONG Result;

    while (Low < High)
    {
        Middle = Low + (High - Low) / 2;
        Status = CmpCompareNameWithEntry(Hive, Name, Leaf, Middle, &Result);
        if (!NT_SUCCESS(Status) || Result == 0)
        {
            *Entry = Middle;
            return Status;
        }

        if (Result < 0)
            High = Middle;
        else
            Low = Middle + 1;
    }

    *Entry = Low;
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

/* Same as above, but the position is only meaningful if the name was found */
static
NTSTATUS
CmpSearchHashLeaf(
    _In_ PHHIVE Hive,
    _In_ PCM_NAME_VIEW Name,
    _In_ PCM_KEY_INDEX Leaf,
    _Out_ PULONG Entry)
{
    PCM_INDEX List = (PCM_INDEX)Leaf->List;
    ULONG Hash = CmpHashName(0, Name);
    NTSTATUS Status;
    LONG Result;
    ULONG i;

    *Entry = 0;
    for (i = 0; i < Leaf->Count; i++)
    {
        if (List[i].HashKey != Hash)
            continue;

        Status = CmpCompareNameWithEntry(Hive, Name, Leaf, i, &Result);
        if (!NT_SUCCESS(Status) || Result == 0)
        {
            *Entry = i;
            return Status;
        }
    }

#ifdef _BLDR_
    /* The loader can't uppercase these names, so its hash may be wrong */
    for (i = 0; i < Name->Length; i++)
    {
        if (CmpGetNameCharacter(Name, i) > 0x7F)
            break;
    }

    if (i < Name->Length)
    {
        for (i = 0; i < Leaf->Count; i++)
        {
            Status = CmpCompareNameWithEntry(Hive, Name, Leaf, i, &Result);
            if (!NT_SUCCESS(Status) || Result == 0)
            {
                *Entry = i;
                return Status;
            }
        }
    }
#endif

    return STATUS_OBJECT_NAME_NOT_FOUND;
}

/**
 * @brief
 * Finds the first leaf of a root whose last name is not below the given
 * name. No other leaf can hold the name. Empty leaves are stepped over.
 *
 * @param[out] LeafNumber
 * The leaf's place in the root, or the root's count if there is none.
 */
static
NTSTATUS
CmpSearchRoot(
    _In_ PHHIVE Hive,
    _In_ PCM_NAME_VIEW Name,
    _In_ PCM_KEY_INDEX Root,
    _Out_ PULONG LeafNumber)
{
    ULONG Low = 0, High = Root->Count, Middle, Probe;
    PCM_KEY_INDEX Leaf;
    NTSTATUS Status;
    LONG Result;

    *LeafNumber = Root->Count;
    while (Low < High)
    {
        Middle = Low + (High - Low) / 2;
        Result = 0;

        for (Probe = Middle; Probe < High; Probe++)
        {
            BOOLEAN Empty;

            Status = CmpGetIndex(Hive, Root->List[Probe], FALSE, &Leaf);
            if (!NT_SUCCESS(Status))
                return Status;

            Empty = (Leaf->Count == 0);
            if (!Empty)
            {
                Status = CmpCompareNameWithEntry(Hive,
                                                 Name,
                                                 Leaf,
                                                 Leaf->Count - 1,
                                                 &Result);
            }

            HvReleaseCell(Hive, Root->List[Probe]);
            if (!NT_SUCCESS(Status))
                return Status;

            if (!Empty)
                break;
        }

        if (Probe < High && Result > 0)
        {
            Low = Probe + 1;
            continue;
        }

        if (Probe < High)
            *LeafNumber = Probe;
        High = Middle;
    }

    return STATUS_SUCCESS;
}

/**
 * @brief
 * Finds a name in one of a key's two lists.
 *
 * @param[in] ListCell
 * The leaf or root the key points to.
 */
static
NTSTATUS
CmpLocateName(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ListCell,
    _In_ PCM_NAME_VIEW Name,
    _Out_ PCMP_INDEX_POSITION Position,
    _Out_ PHCELL_INDEX Child)
{
    PCM_KEY_INDEX Index;
    NTSTATUS Status;

    *Child = HCELL_NIL;
    Position->RootCell = HCELL_NIL;
    Position->LeafCell = ListCell;
    Position->LeafNumber = 0;
    Position->Entry = 0;

    Status = CmpGetIndex(Hive, ListCell, TRUE, &Index);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Index->Signature == CM_KEY_INDEX_ROOT)
    {
        Position->RootCell = ListCell;
        Status = CmpSearchRoot(Hive, Name, Index, &Position->LeafNumber);
        if (NT_SUCCESS(Status))
        {
            if (Position->LeafNumber < Index->Count)
                Position->LeafCell = Index->List[Position->LeafNumber];
            else
                Status = STATUS_OBJECT_NAME_NOT_FOUND;
        }

        HvReleaseCell(Hive, ListCell);
        if (!NT_SUCCESS(Status))
            return Status;

        Status = CmpGetIndex(Hive, Position->LeafCell, FALSE, &Index);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    if (Index->Signature == CM_KEY_HASH_LEAF)
        Status = CmpSearchHashLeaf(Hive, Name, Index, &Position->Entry);
    else
        Status = CmpSearchSortedLeaf(Hive, Name, Index, &Position->Entry);

    if (NT_SUCCESS(Status))
        *Child = CmpIndexEntryCell(Index, Position->Entry);

    HvReleaseCell(Hive, Position->LeafCell);
    return Status;
}

/* Finds a cell number in a leaf. The child itself is never read. */
static
NTSTATUS
CmpLocateCellInLeaf(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX LeafCell,
    _In_ HCELL_INDEX Child,
    _Out_ PULONG Entry)
{
    PCM_KEY_INDEX Leaf;
    NTSTATUS Status;

    *Entry = 0;
    Status = CmpGetIndex(Hive, LeafCell, FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    while (*Entry < Leaf->Count && CmpIndexEntryCell(Leaf, *Entry) != Child)
        (*Entry)++;

    if (*Entry == Leaf->Count)
        Status = STATUS_OBJECT_NAME_NOT_FOUND;

    HvReleaseCell(Hive, LeafCell);
    return Status;
}

/* Finds a cell number in one of a key's two lists */
static
NTSTATUS
CmpLocateCell(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ListCell,
    _In_ HCELL_INDEX Child,
    _Out_ PCMP_INDEX_POSITION Position)
{
    PCM_KEY_INDEX Index;
    NTSTATUS Status;
    ULONG i;

    Position->RootCell = HCELL_NIL;
    Position->LeafCell = ListCell;
    Position->LeafNumber = 0;
    Position->Entry = 0;

    Status = CmpGetIndex(Hive, ListCell, TRUE, &Index);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Index->Signature != CM_KEY_INDEX_ROOT)
    {
        HvReleaseCell(Hive, ListCell);
        return CmpLocateCellInLeaf(Hive, ListCell, Child, &Position->Entry);
    }

    Position->RootCell = ListCell;
    Status = STATUS_OBJECT_NAME_NOT_FOUND;
    for (i = 0; i < Index->Count && Status == STATUS_OBJECT_NAME_NOT_FOUND; i++)
    {
        Position->LeafCell = Index->List[i];
        Position->LeafNumber = i;
        Status = CmpLocateCellInLeaf(Hive,
                                     Position->LeafCell,
                                     Child,
                                     &Position->Entry);
    }

    HvReleaseCell(Hive, ListCell);
    return Status;
}

static
NTSTATUS
CmpFindNameInKey(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE Parent,
    _In_ PCM_NAME_VIEW Name,
    _Out_ PHCELL_INDEX Child)
{
    CMP_INDEX_POSITION Position;
    NTSTATUS Status;
    ULONG Type;

    *Child = HCELL_NIL;
    if (Name->Length == 0)
        return STATUS_OBJECT_NAME_NOT_FOUND;

    for (Type = Stable; Type < Hive->StorageTypeCount; Type++)
    {
        /* The list cell of an empty list can hold anything */
        if (Parent->SubKeyCounts[Type] == 0)
            continue;

        Status = CmpLocateName(Hive,
                               Parent->SubKeyLists[Type],
                               Name,
                               &Position,
                               Child);
        if (Status != STATUS_OBJECT_NAME_NOT_FOUND)
            return Status;
    }

    return STATUS_OBJECT_NAME_NOT_FOUND;
}

/* INSERTION ******************************************************************/

static
USHORT
CmpNewLeafSignature(
    _In_ PHHIVE Hive)
{
#if !defined(CMLIB_HOST) && !defined(_BLDR_)
    /* Only the kernel can uppercase every name, so only it writes hashes */
    if (Hive->Version >= HSYS_WHISTLER)
        return CM_KEY_HASH_LEAF;
#endif
    return CM_KEY_FAST_LEAF;
}

static
VOID
CmpFillLeafEntry(
    _Inout_ PCM_KEY_INDEX Leaf,
    _In_ ULONG Entry,
    _In_ PCM_NAME_VIEW Name,
    _In_ HCELL_INDEX Child)
{
    PCM_INDEX Target = CmpIndexEntry(Leaf, Entry);

    Target->Cell = Child;
    if (Leaf->Signature == CM_KEY_HASH_LEAF)
        Target->HashKey = CmpHashName(0, Name);
    else if (Leaf->Signature == CM_KEY_FAST_LEAF)
        CmpMakeNameHint(Name, Target);
}

/* Creates a leaf that already holds one child */
static
NTSTATUS
CmpCreateLeaf(
    _In_ PHHIVE Hive,
    _In_ USHORT Signature,
    _In_ ULONG Entries,
    _In_ PCM_NAME_VIEW Name,
    _In_ HCELL_INDEX Child,
    _Out_ PHCELL_INDEX LeafCell)
{
    PCM_KEY_INDEX Leaf;

    *LeafCell = HvAllocateCell(Hive,
                               CmpIndexCellSize(Signature, Entries),
                               HvGetCellType(Child),
                               HCELL_NIL);
    if (*LeafCell == HCELL_NIL)
        return STATUS_INSUFFICIENT_RESOURCES;

    Leaf = (PCM_KEY_INDEX)HvGetCell(Hive, *LeafCell);
    if (!Leaf)
    {
        HvFreeCell(Hive, *LeafCell);
        *LeafCell = HCELL_NIL;
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    Leaf->Signature = Signature;
    Leaf->Count = 1;
    CmpFillLeafEntry(Leaf, 0, Name, Child);

    HvReleaseCell(Hive, *LeafCell);
    return STATUS_SUCCESS;
}

/**
 * @brief
 * Makes sure a list has room for one more entry and is marked dirty.
 *
 * @param[in,out] Owner
 * The field that points to the list. It's updated at once if the list
 * moves, so the caller must have marked its cell dirty.
 */
static
NTSTATUS
CmpReserveIndexEntry(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner)
{
    ULONG Capacity, Limit, NewSize = 0;
    PCM_KEY_INDEX Index;
    HCELL_INDEX NewCell;
    NTSTATUS Status;

    Status = CmpGetIndex(Hive, *Owner, TRUE, &Index);
    if (!NT_SUCCESS(Status))
        return Status;

    Limit = CmpIndexLimit(Index->Signature);
    Capacity = (HvGetCellSize(Hive, Index) - CMP_INDEX_HEADER_SIZE) /
               CmpIndexEntrySize(Index->Signature);

    if (Index->Count >= Limit)
    {
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }
    else if (Index->Count >= Capacity)
    {
        Capacity += (Capacity > 1) ? Capacity / 2 : 1;
        NewSize = CmpIndexCellSize(Index->Signature, min(Capacity, Limit));
    }

    HvReleaseCell(Hive, *Owner);
    if (!NT_SUCCESS(Status))
        return Status;

    if (NewSize != 0)
    {
        NewCell = HvReallocateCell(Hive, *Owner, NewSize);
        if (NewCell == HCELL_NIL)
            return STATUS_INSUFFICIENT_RESOURCES;

        *Owner = NewCell;
    }

    return HvMarkCellDirty(Hive, *Owner, FALSE) ? STATUS_SUCCESS
                                                : STATUS_INSUFFICIENT_RESOURCES;
}

/* Turns a full fast leaf into an index leaf, whose entries are smaller */
static
NTSTATUS
CmpConvertFullFastLeaf(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX LeafCell)
{
    PCM_KEY_INDEX Leaf;
    PCM_INDEX OldList;
    NTSTATUS Status;
    ULONG i;

    Status = CmpGetIndex(Hive, LeafCell, FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Leaf->Signature == CM_KEY_FAST_LEAF && Leaf->Count >= CMP_FAST_LEAF_LIMIT)
    {
        if (HvMarkCellDirty(Hive, LeafCell, FALSE))
        {
            OldList = (PCM_INDEX)Leaf->List;
            for (i = 0; i < Leaf->Count; i++)
                Leaf->List[i] = OldList[i].Cell;

            Leaf->Signature = CM_KEY_INDEX_LEAF;
        }
        else
        {
            Status = STATUS_INSUFFICIENT_RESOURCES;
        }
    }

    HvReleaseCell(Hive, LeafCell);
    return Status;
}

/**
 * @brief
 * Adds a child to a leaf that is below its limit.
 *
 * @param[in,out] Owner
 * The field that points to the leaf, in the key or in the root.
 */
static
NTSTATUS
CmpInsertIntoLeaf(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner,
    _In_ PCM_NAME_VIEW Name,
    _In_ HCELL_INDEX Child)
{
    PCM_KEY_INDEX Leaf;
    NTSTATUS Status;
    ULONG Entry;

    Status = CmpConvertFullFastLeaf(Hive, *Owner);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = CmpReserveIndexEntry(Hive, Owner);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = CmpGetIndex(Hive, *Owner, FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = CmpSearchSortedLeaf(Hive, Name, Leaf, &Entry);
    if (Status == STATUS_OBJECT_NAME_NOT_FOUND)
    {
        CmpOpenIndexEntry(Leaf, Entry);
        CmpFillLeafEntry(Leaf, Entry, Name, Child);
        Status = STATUS_SUCCESS;
    }
    else if (NT_SUCCESS(Status))
    {
        /* The lookup missed this name, so the leaf isn't sorted */
        Status = STATUS_REGISTRY_CORRUPT;
    }

    HvReleaseCell(Hive, *Owner);
    return Status;
}

/* Puts a new root above the leaf that the key points to */
static
NTSTATUS
CmpCreateRoot(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner)
{
    HCELL_INDEX RootCell;
    PCM_KEY_INDEX Root;

    /* A second leaf always follows, so leave room for it */
    RootCell = HvAllocateCell(Hive,
                              CmpIndexCellSize(CM_KEY_INDEX_ROOT, 2),
                              HvGetCellType(*Owner),
                              HCELL_NIL);
    if (RootCell == HCELL_NIL)
        return STATUS_INSUFFICIENT_RESOURCES;

    Root = (PCM_KEY_INDEX)HvGetCell(Hive, RootCell);
    if (!Root)
    {
        HvFreeCell(Hive, RootCell);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    Root->Signature = CM_KEY_INDEX_ROOT;
    Root->Count = 1;
    Root->List[0] = *Owner;
    HvReleaseCell(Hive, RootCell);

    *Owner = RootCell;
    return STATUS_SUCCESS;
}

/* Adds a leaf to a root. The leaf stays with the caller if this fails. */
static
NTSTATUS
CmpInsertIntoRoot(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner,
    _In_ ULONG LeafNumber,
    _In_ HCELL_INDEX LeafCell)
{
    PCM_KEY_INDEX Root;
    NTSTATUS Status;

    Status = CmpReserveIndexEntry(Hive, Owner);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = CmpGetIndex(Hive, *Owner, TRUE, &Root);
    if (!NT_SUCCESS(Status))
        return Status;

    *(PHCELL_INDEX)CmpOpenIndexEntry(Root, LeafNumber) = LeafCell;
    HvReleaseCell(Hive, *Owner);
    return STATUS_SUCCESS;
}

/* Moves the upper half of a leaf into a new leaf right after it */
static
NTSTATUS
CmpSplitLeaf(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner,
    _In_ ULONG LeafNumber,
    _In_ HCELL_INDEX LeafCell)
{
    PCM_KEY_INDEX Leaf, NewLeaf;
    HCELL_INDEX NewCell;
    ULONG Kept, Moved;
    NTSTATUS Status;

    Status = CmpGetIndex(Hive, LeafCell, FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Leaf->Count < 2)
    {
        HvReleaseCell(Hive, LeafCell);
        return STATUS_REGISTRY_CORRUPT;
    }

    Moved = Leaf->Count / 2;
    Kept = Leaf->Count - Moved;
    NewCell = HvAllocateCell(Hive,
                             CmpIndexCellSize(Leaf->Signature, Moved),
                             HvGetCellType(LeafCell),
                             HCELL_NIL);
    if (NewCell == HCELL_NIL)
    {
        HvReleaseCell(Hive, LeafCell);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    Status = STATUS_INSUFFICIENT_RESOURCES;
    NewLeaf = (PCM_KEY_INDEX)HvGetCell(Hive, NewCell);
    if (NewLeaf)
    {
        NewLeaf->Signature = Leaf->Signature;
        NewLeaf->Count = (USHORT)Moved;
        RtlCopyMemory(NewLeaf->List,
                      CmpIndexEntry(Leaf, Kept),
                      Moved * CmpIndexEntrySize(Leaf->Signature));
        HvReleaseCell(Hive, NewCell);

        if (HvMarkCellDirty(Hive, LeafCell, FALSE))
            Status = CmpInsertIntoRoot(Hive, Owner, LeafNumber + 1, NewCell);
    }

    /* The old leaf only shrinks once the root lists the new one */
    if (NT_SUCCESS(Status))
        Leaf->Count = (USHORT)Kept;
    else
        HvFreeCell(Hive, NewCell);

    HvReleaseCell(Hive, LeafCell);
    return Status;
}

/**
 * @brief
 * Picks the leaf of a root that a new name belongs in.
 *
 * @param[out] LeafNumber
 * The leaf's place in the root. For an append this is the last leaf.
 *
 * @param[out] Full
 * TRUE if that leaf is at its limit.
 *
 * @param[out] Append
 * TRUE if the name sorts after every other name.
 */
static
NTSTATUS
CmpSelectLeaf(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_INDEX Root,
    _In_ PCM_NAME_VIEW Name,
    _Out_ PULONG LeafNumber,
    _Out_ PBOOLEAN Full,
    _Out_ PBOOLEAN Append)
{
    PCM_KEY_INDEX Leaf;
    NTSTATUS Status;
    LONG Result = 0;

    *Full = TRUE;
    *Append = FALSE;
    Status = CmpSearchRoot(Hive, Name, Root, LeafNumber);
    if (!NT_SUCCESS(Status))
        return Status;

    if (*LeafNumber == Root->Count)
    {
        *Append = TRUE;
        if (Root->Count == 0)
            return STATUS_SUCCESS;

        (*LeafNumber)--;
    }

    Status = CmpGetIndex(Hive, Root->List[*LeafNumber], FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    /* A fast leaf counts as an index leaf here, because it can become one */
    *Full = (Leaf->Count >= CMP_LEAF_LIMIT);
    if (*Full && !*Append && *LeafNumber > 0)
        Status = CmpCompareNameWithEntry(Hive, Name, Leaf, 0, &Result);

    HvReleaseCell(Hive, Root->List[*LeafNumber]);
    if (!NT_SUCCESS(Status) || Result >= 0)
        return Status;

    /* The name falls between two leaves, so the one before will do as well */
    Status = CmpGetIndex(Hive, Root->List[*LeafNumber - 1], FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Leaf->Count < CMP_LEAF_LIMIT)
    {
        *Full = FALSE;
        (*LeafNumber)--;
        HvReleaseCell(Hive, Root->List[*LeafNumber]);
    }
    else
    {
        HvReleaseCell(Hive, Root->List[*LeafNumber - 1]);
    }

    return STATUS_SUCCESS;
}

/* Adds a new leaf with this child at the end of a root */
static
NTSTATUS
CmpAppendLeaf(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner,
    _In_ PCM_NAME_VIEW Name,
    _In_ HCELL_INDEX Child)
{
    USHORT Signature = CmpNewLeafSignature(Hive);
    HCELL_INDEX LastCell, NewCell;
    PCM_KEY_INDEX Root, Leaf;
    ULONG LeafCount;
    NTSTATUS Status;

    Status = CmpGetIndex(Hive, *Owner, TRUE, &Root);
    if (!NT_SUCCESS(Status))
        return Status;

    LeafCount = Root->Count;
    LastCell = (LeafCount != 0) ? Root->List[LeafCount - 1] : HCELL_NIL;
    HvReleaseCell(Hive, *Owner);

    if (LastCell != HCELL_NIL)
    {
        Status = CmpGetIndex(Hive, LastCell, FALSE, &Leaf);
        if (!NT_SUCCESS(Status))
            return Status;

        Signature = Leaf->Signature;
        HvReleaseCell(Hive, LastCell);
    }

    Status = CmpCreateLeaf(Hive, Signature, 1, Name, Child, &NewCell);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = CmpInsertIntoRoot(Hive, Owner, LeafCount, NewCell);
    if (!NT_SUCCESS(Status))
        HvFreeCell(Hive, NewCell);

    return Status;
}

static
NTSTATUS
CmpAddBelowRoot(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner,
    _In_ PCM_NAME_VIEW Name,
    _In_ HCELL_INDEX Child)
{
    HCELL_INDEX RootCell, LeafCell;
    BOOLEAN Full, Append;
    PCM_KEY_INDEX Root;
    ULONG LeafNumber;
    NTSTATUS Status;

    while (TRUE)
    {
        RootCell = *Owner;
        Status = CmpGetIndex(Hive, RootCell, TRUE, &Root);
        if (!NT_SUCCESS(Status))
            return Status;

        Status = CmpSelectLeaf(Hive, Root, Name, &LeafNumber, &Full, &Append);
        if (NT_SUCCESS(Status) && !Full)
        {
            /* The root changes too if the leaf has to move */
            if (HvMarkCellDirty(Hive, RootCell, FALSE))
            {
                Status = CmpInsertIntoLeaf(Hive,
                                           &Root->List[LeafNumber],
                                           Name,
                                           Child);
            }
            else
            {
                Status = STATUS_INSUFFICIENT_RESOURCES;
            }
        }

        LeafCell = HCELL_NIL;
        if (NT_SUCCESS(Status) && Full && !Append)
            LeafCell = Root->List[LeafNumber];

        HvReleaseCell(Hive, RootCell);
        if (!NT_SUCCESS(Status) || !Full)
            return Status;

        if (Append)
            return CmpAppendLeaf(Hive, Owner, Name, Child);

        /* Split, then pick a leaf again */
        Status = CmpSplitLeaf(Hive, Owner, LeafNumber, LeafCell);
        if (!NT_SUCCESS(Status))
            return Status;
    }
}

/* Adds a child to a list that isn't empty */
static
NTSTATUS
CmpAddToList(
    _In_ PHHIVE Hive,
    _Inout_ PHCELL_INDEX Owner,
    _In_ PCM_NAME_VIEW Name,
    _In_ HCELL_INDEX Child)
{
    BOOLEAN IsRoot, Full;
    PCM_KEY_INDEX Index;
    NTSTATUS Status;

    Status = CmpGetIndex(Hive, *Owner, TRUE, &Index);
    if (!NT_SUCCESS(Status))
        return Status;

    IsRoot = (Index->Signature == CM_KEY_INDEX_ROOT);
    Full = (Index->Count >= CMP_LEAF_LIMIT);
    HvReleaseCell(Hive, *Owner);

    if (!IsRoot)
    {
        if (!Full)
            return CmpInsertIntoLeaf(Hive, Owner, Name, Child);

        Status = CmpCreateRoot(Hive, Owner);
        if (!NT_SUCCESS(Status))
            return Status;
    }

    return CmpAddBelowRoot(Hive, Owner, Name, Child);
}

/* REMOVAL ********************************************************************/

/**
 * @brief
 * Takes an entry out of a key's list, frees the list cells that become
 * empty and lowers the key's count. Changes nothing if it fails.
 */
static
NTSTATUS
CmpRemoveEntry(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ParentCell,
    _Inout_ PCM_KEY_NODE Parent,
    _In_ ULONG Type,
    _In_ PCMP_INDEX_POSITION Position)
{
    PCM_KEY_INDEX Leaf, Root = NULL;
    BOOLEAN LeafEmpty, RootEmpty;
    NTSTATUS Status;

    Status = CmpGetIndex(Hive, Position->LeafCell, FALSE, &Leaf);
    if (!NT_SUCCESS(Status))
        return Status;

    LeafEmpty = (Leaf->Count == 1);
    if (LeafEmpty && Position->RootCell != HCELL_NIL)
    {
        Status = CmpGetIndex(Hive, Position->RootCell, TRUE, &Root);
        if (!NT_SUCCESS(Status))
        {
            HvReleaseCell(Hive, Position->LeafCell);
            return Status;
        }
    }

    if (!HvMarkCellDirty(Hive, ParentCell, FALSE) ||
        !HvMarkCellDirty(Hive, Position->LeafCell, FALSE) ||
        (Root && !HvMarkCellDirty(Hive, Position->RootCell, FALSE)))
    {
        if (Root)
            HvReleaseCell(Hive, Position->RootCell);
        HvReleaseCell(Hive, Position->LeafCell);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    /* Nothing can fail from here on */
    CmpCloseIndexEntry(Leaf, Position->Entry);
    HvReleaseCell(Hive, Position->LeafCell);

    if (LeafEmpty)
    {
        RootEmpty = TRUE;
        if (Root)
        {
            CmpCloseIndexEntry(Root, Position->LeafNumber);
            RootEmpty = (Root->Count == 0);
            HvReleaseCell(Hive, Position->RootCell);
        }

        HvFreeCell(Hive, Position->LeafCell);
        if (RootEmpty)
        {
            if (Root)
                HvFreeCell(Hive, Position->RootCell);

            Parent->SubKeyLists[Type] = HCELL_NIL;
        }
    }

    Parent->SubKeyCounts[Type]--;
    return STATUS_SUCCESS;
}

/**
 * @brief
 * Finds a child by its own name and checks that the entry really is
 * that child.
 */
static
NTSTATUS
CmpLocateChild(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE Parent,
    _In_ HCELL_INDEX Child,
    _Out_ PCMP_INDEX_POSITION Position)
{
    ULONG Type = HvGetCellType(Child);
    HCELL_INDEX FoundCell;
    CM_NAME_VIEW Name;
    NTSTATUS Status;

    if (Type >= Hive->StorageTypeCount || Parent->SubKeyCounts[Type] == 0)
        return STATUS_OBJECT_NAME_NOT_FOUND;

    Status = CmpGetKeyName(Hive, Child, &Name);
    if (!NT_SUCCESS(Status))
        return Status;

    Status = CmpLocateName(Hive,
                           Parent->SubKeyLists[Type],
                           &Name,
                           Position,
                           &FoundCell);
    HvReleaseCell(Hive, Child);

    if (NT_SUCCESS(Status) && FoundCell != Child)
        Status = STATUS_OBJECT_NAME_NOT_FOUND;

    return Status;
}

/* PUBLIC FUNCTIONS ***********************************************************/

/**
 * @brief
 * Computes the hash that a hash leaf stores for a name.
 *
 * @param[in] Hash
 * Where to start, 0 for a new name.
 */
ULONG
NTAPI
CmpComputeHashKey(
    _In_ ULONG Hash,
    _In_ PCUNICODE_STRING Name)
{
    CM_NAME_VIEW View;

    CmpViewString(Name, &View);
    return CmpHashName(Hash, &View);
}

/**
 * @brief
 * Finds a subkey by name.
 *
 * @param[out] Child
 * The subkey's cell, HCELL_NIL if the function fails.
 *
 * @return
 * STATUS_SUCCESS, STATUS_OBJECT_NAME_NOT_FOUND if there's no such subkey,
 * STATUS_INSUFFICIENT_RESOURCES if a cell couldn't be read or
 * STATUS_REGISTRY_CORRUPT if a list is damaged.
 */
NTSTATUS
NTAPI
CmpFindSubKeyByNameWithStatus(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE Parent,
    _In_ PCUNICODE_STRING SearchName,
    _Out_ PHCELL_INDEX Child)
{
    CM_NAME_VIEW Name;

    CmpViewString(SearchName, &Name);
    return CmpFindNameInKey(Hive, Parent, &Name, Child);
}

HCELL_INDEX
NTAPI
CmpFindSubKeyByName(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE Parent,
    _In_ PCUNICODE_STRING SearchName)
{
    HCELL_INDEX Child;

    CmpFindSubKeyByNameWithStatus(Hive, Parent, SearchName, &Child);
    return Child;
}

/**
 * @brief
 * Finds a subkey by number. Stable subkeys come first.
 *
 * @param[out] Child
 * The subkey's cell. HCELL_NIL if the number is past the end, which is
 * not an error, or if the function fails.
 */
NTSTATUS
NTAPI
CmpFindSubKeyByNumberWithStatus(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE Parent,
    _In_ ULONG Number,
    _Out_ PHCELL_INDEX Child)
{
    PCM_KEY_INDEX Index, Leaf;
    HCELL_INDEX ListCell;
    NTSTATUS Status;
    ULONG Type, i;

    *Child = HCELL_NIL;

    for (Type = Stable; Type < Hive->StorageTypeCount; Type++)
    {
        if (Number < Parent->SubKeyCounts[Type])
            break;

        Number -= Parent->SubKeyCounts[Type];
    }

    if (Type >= Hive->StorageTypeCount)
        return STATUS_SUCCESS;

    ListCell = Parent->SubKeyLists[Type];
    Status = CmpGetIndex(Hive, ListCell, TRUE, &Index);
    if (!NT_SUCCESS(Status))
        return Status;

    if (Index->Signature == CM_KEY_INDEX_ROOT)
    {
        for (i = 0; i < Index->Count && *Child == HCELL_NIL; i++)
        {
            Status = CmpGetIndex(Hive, Index->List[i], FALSE, &Leaf);
            if (!NT_SUCCESS(Status))
                break;

            if (Number < Leaf->Count)
            {
                *Child = CmpIndexEntryCell(Leaf, Number);
                HvReleaseCell(Hive, Index->List[i]);
                break;
            }

            Number -= Leaf->Count;
            HvReleaseCell(Hive, Index->List[i]);
        }
    }
    else if (Number < Index->Count)
    {
        *Child = CmpIndexEntryCell(Index, Number);
    }

    HvReleaseCell(Hive, ListCell);

    /* The key counts more subkeys than its list has */
    if (NT_SUCCESS(Status) && *Child == HCELL_NIL)
        Status = STATUS_REGISTRY_CORRUPT;

    return Status;
}

HCELL_INDEX
NTAPI
CmpFindSubKeyByNumber(
    _In_ PHHIVE Hive,
    _In_ PCM_KEY_NODE Parent,
    _In_ ULONG Number)
{
    HCELL_INDEX Child;

    CmpFindSubKeyByNumberWithStatus(Hive, Parent, Number, &Child);
    return Child;
}

/**
 * @brief
 * Adds a subkey to its parent's list.
 *
 * @param[in] Child
 * The new subkey. Its storage type selects the list.
 *
 * @param[in] ExpectedCount
 * How many subkeys the caller is going to add, 0 if it doesn't know. It
 * only affects the size of a new list.
 *
 * @return
 * TRUE if the subkey was added. FALSE if the name is taken or something
 * failed, the parent then still has all its other subkeys.
 */
BOOLEAN
NTAPI
CmpAddSubKeyEx(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ParentKey,
    _In_ HCELL_INDEX Child,
    _In_ ULONG ExpectedCount)
{
    ULONG Type = HvGetCellType(Child);
    HCELL_INDEX ExistingCell, LeafCell;
    PCM_KEY_NODE Parent;
    CM_NAME_VIEW Name;
    USHORT Signature;
    NTSTATUS Status;
    ULONG Limit;

    PAGED_CODE();

    Parent = (PCM_KEY_NODE)HvGetCell(Hive, ParentKey);
    if (!Parent)
        return FALSE;

    /* The name is used in place, so the child stays held until the end */
    Status = CmpGetKeyName(Hive, Child, &Name);
    if (!NT_SUCCESS(Status))
    {
        HvReleaseCell(Hive, ParentKey);
        return FALSE;
    }

    if (Name.Length == 0)
        Status = STATUS_INVALID_PARAMETER;
    else
        Status = CmpFindNameInKey(Hive, Parent, &Name, &ExistingCell);

    if (Status != STATUS_OBJECT_NAME_NOT_FOUND)
    {
        /* The name is taken, or the lookup failed */
        DPRINT1("Can't add subkey 0x%x to key 0x%x\n", Child, ParentKey);
        Status = STATUS_INVALID_PARAMETER;
    }
    else if (!HvMarkCellDirty(Hive, ParentKey, FALSE))
    {
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }
    else if (Parent->SubKeyCounts[Type] == 0)
    {
        Signature = CmpNewLeafSignature(Hive);
        Limit = (Signature == CM_KEY_HASH_LEAF) ? CMP_FIRST_HASH_LEAF_LIMIT
                                                : CMP_FAST_LEAF_LIMIT;
        if (ExpectedCount == 0)
            ExpectedCount = 1;

        Status = CmpCreateLeaf(Hive,
                               Signature,
                               min(ExpectedCount, Limit),
                               &Name,
                               Child,
                               &LeafCell);
        if (NT_SUCCESS(Status))
            Parent->SubKeyLists[Type] = LeafCell;
    }
    else
    {
        Status = CmpAddToList(Hive, &Parent->SubKeyLists[Type], &Name, Child);
    }

    if (NT_SUCCESS(Status))
        Parent->SubKeyCounts[Type]++;

    HvReleaseCell(Hive, Child);
    HvReleaseCell(Hive, ParentKey);
    return NT_SUCCESS(Status);
}

BOOLEAN
NTAPI
CmpAddSubKey(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ParentKey,
    _In_ HCELL_INDEX Child)
{
    return CmpAddSubKeyEx(Hive, ParentKey, Child, 0);
}

/**
 * @brief
 * Removes a subkey from its parent's list. The subkey is found by name.
 *
 * @return
 * TRUE if it was removed. FALSE if it isn't listed or something failed,
 * nothing has changed then.
 */
BOOLEAN
NTAPI
CmpRemoveSubKey(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ParentKey,
    _In_ HCELL_INDEX TargetKey)
{
    CMP_INDEX_POSITION Position;
    PCM_KEY_NODE Parent;
    NTSTATUS Status;

    PAGED_CODE();

    Parent = (PCM_KEY_NODE)HvGetCell(Hive, ParentKey);
    if (!Parent)
        return FALSE;

    Status = CmpLocateChild(Hive, Parent, TargetKey, &Position);
    if (NT_SUCCESS(Status))
    {
        Status = CmpRemoveEntry(Hive,
                                ParentKey,
                                Parent,
                                HvGetCellType(TargetKey),
                                &Position);
    }

    HvReleaseCell(Hive, ParentKey);
    return NT_SUCCESS(Status);
}

/**
 * @brief
 * Removes a subkey from its parent's list by cell number. The subkey
 * itself is never read, so this also works for a damaged one.
 *
 * @return
 * STATUS_SUCCESS if it was removed, STATUS_OBJECT_NAME_NOT_FOUND if it
 * isn't listed, or an error. Nothing has changed in the last two cases.
 */
NTSTATUS
NTAPI
CmpRemoveSubKeyByCell(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ParentKey,
    _In_ HCELL_INDEX TargetKey)
{
    NTSTATUS Status = STATUS_OBJECT_NAME_NOT_FOUND;
    CMP_INDEX_POSITION Position;
    PCM_KEY_NODE Parent;
    ULONG Type;

    PAGED_CODE();

    Parent = (PCM_KEY_NODE)HvGetCell(Hive, ParentKey);
    if (!Parent)
        return STATUS_INSUFFICIENT_RESOURCES;

    /* A damaged cell number says nothing about the list, so try both */
    for (Type = Stable; Type < Hive->StorageTypeCount; Type++)
    {
        if (Parent->SubKeyCounts[Type] == 0)
            continue;

        Status = CmpLocateCell(Hive,
                               Parent->SubKeyLists[Type],
                               TargetKey,
                               &Position);
        if (Status != STATUS_OBJECT_NAME_NOT_FOUND)
            break;
    }

    if (NT_SUCCESS(Status))
        Status = CmpRemoveEntry(Hive, ParentKey, Parent, Type, &Position);

    if (NT_SUCCESS(Status) &&
        Parent->SubKeyCounts[Stable] == 0 &&
        Parent->SubKeyCounts[Volatile] == 0)
    {
        Parent->MaxNameLen = 0;
        Parent->MaxClassLen = 0;
    }

    HvReleaseCell(Hive, ParentKey);
    return Status;
}

/**
 * @brief
 * Marks the list cells that hold a subkey dirty.
 *
 * @return
 * FALSE if the subkey isn't listed or a cell couldn't be marked.
 */
BOOLEAN
NTAPI
CmpMarkIndexDirty(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX ParentKey,
    _In_ HCELL_INDEX TargetKey)
{
    CMP_INDEX_POSITION Position;
    PCM_KEY_NODE Parent;
    NTSTATUS Status;

    PAGED_CODE();

    if (!CmpIsCellInHive(Hive, ParentKey))
        return FALSE;

    Parent = (PCM_KEY_NODE)HvGetCell(Hive, ParentKey);
    if (!Parent)
        return FALSE;

    Status = CmpLocateChild(Hive, Parent, TargetKey, &Position);
    HvReleaseCell(Hive, ParentKey);
    if (!NT_SUCCESS(Status))
        return FALSE;

    if (Position.RootCell != HCELL_NIL &&
        !HvMarkCellDirty(Hive, Position.RootCell, FALSE))
    {
        return FALSE;
    }

    return HvMarkCellDirty(Hive, Position.LeafCell, FALSE);
}

/**
 * @brief
 * Compares the name hints or hashes of a leaf with the names of its keys
 * and corrects the wrong ones. Keys that can't be read are skipped.
 *
 * @remarks
 * Kernel only, since the loader and mkhive can't uppercase every letter.
 */
VOID
NTAPI
CmpRepairLeafHints(
    _In_ PHHIVE Hive,
    _In_ HCELL_INDEX LeafCell,
    _In_ BOOLEAN FixHive)
{
    PCM_KEY_INDEX Leaf;
    CM_INDEX Expected;
    CM_NAME_VIEW Name;
    PCM_INDEX Entry;
    ULONG i;

    PAGED_CODE();

    if (!NT_SUCCESS(CmpGetIndex(Hive, LeafCell, FALSE, &Leaf)))
        return;

    for (i = 0; i < Leaf->Count && Leaf->Signature != CM_KEY_INDEX_LEAF; i++)
    {
        Entry = CmpIndexEntry(Leaf, i);
        if (!NT_SUCCESS(CmpGetKeyName(Hive, Entry->Cell, &Name)))
            continue;

        if (Leaf->Signature == CM_KEY_HASH_LEAF)
            Expected.HashKey = CmpHashName(0, &Name);
        else
            CmpMakeNameHint(&Name, &Expected);
        HvReleaseCell(Hive, Entry->Cell);

        if (Entry->HashKey == Expected.HashKey)
            continue;

        /* Lookups can cope with it, so this never fails the hive */
        DPRINT1("Wrong name hint for key 0x%x\n", Entry->Cell);
        if (!CmIsSelfHealEnabled(FixHive) || !HvMarkCellDirty(Hive, LeafCell, FALSE))
            break;

        Entry->HashKey = Expected.HashKey;
        Hive->BaseBlock->BootType |= HBOOT_TYPE_SELF_HEAL;
    }

    HvReleaseCell(Hive, LeafCell);
}
