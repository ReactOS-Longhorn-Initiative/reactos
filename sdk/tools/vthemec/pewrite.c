/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: writes the resources as a module without code
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define FILE_ALIGNMENT      0x200
#define SECTION_ALIGNMENT   0x1000
#define NT_HEADERS_OFFSET   0x40
#define FILE_HEADER_SIZE    20
#define SECTION_HEADER_SIZE 40
#define CHECKSUM_OFFSET     (NT_HEADERS_OFFSET + 4 + FILE_HEADER_SIZE + 64)

#define MACHINE_AMD64       0x8664
#define MACHINE_ARM64       0xAA64

#define DIRECTORY_SIZE      16
#define ENTRY_SIZE          8
#define DATA_ENTRY_SIZE     16
#define IS_NAME             0x80000000
#define IS_DIRECTORY        0x80000000

/** Names sort by their uppercase UTF-16 code units, and come before the ids. */
static
int
CompareKeys(
    _In_opt_z_ PCSTR FirstName,
    _In_ ULONG FirstId,
    _In_opt_z_ PCSTR SecondName,
    _In_ ULONG SecondId)
{
    BUFFER First = { 0 }, Second = { 0 };
    ULONG FirstLength, SecondLength, i;

    if (!FirstName != !SecondName)
        return FirstName ? -1 : 1;
    if (!FirstName)
        return FirstId < SecondId ? -1 : FirstId > SecondId;
    if (!strcmp(FirstName, SecondName))
        return 0;
    FirstLength = AppendUtf16(&First, FirstName);
    SecondLength = AppendUtf16(&Second, SecondName);
    for (i = 0; i < FirstLength && i < SecondLength; i++)
    {
        USHORT A = LoadUshort(First.Data + 2 * i);
        USHORT B = LoadUshort(Second.Data + 2 * i);

        if (A != B)
            return A < B ? -1 : 1;
    }
    return FirstLength < SecondLength ? -1 : FirstLength > SecondLength;
}

static
int
CompareTypes(
    _In_ PCRESOURCE First,
    _In_ PCRESOURCE Second)
{
    return CompareKeys(First->TypeName, First->TypeId, Second->TypeName, Second->TypeId);
}

static
int
CompareResources(
    const VOID *First,
    const VOID *Second)
{
    PCRESOURCE A = First;
    PCRESOURCE B = Second;
    int Result = CompareTypes(A, B);

    return Result ? Result : CompareKeys(A->Name, A->NameId, B->Name, B->NameId);
}

/** Resource names are looked up in uppercase. */
static
PSTR
UppercaseCopy(
    _In_z_ PCSTR Text)
{
    PSTR Copy = CopyString(Text);
    PSTR Cursor;

    for (Cursor = Copy; *Cursor; Cursor++)
    {
        if (*Cursor >= 'a' && *Cursor <= 'z')
            *Cursor = (CHAR)(*Cursor - 'a' + 'A');
    }
    return Copy;
}

/** Collects the distinct names of the tree behind the directories. */
typedef struct _NAME_POOL
{
    STRING_LIST Names;
    PULONG Offsets;
    ULONG Base;
    BUFFER Data;
} NAME_POOL, *PNAME_POOL;

static
ULONG
GetPooledName(
    _Inout_ PNAME_POOL Pool,
    _In_z_ PCSTR Name)
{
    SIZE_T Start = Pool->Data.Size;
    ULONG i;

    for (i = 0; i < Pool->Names.Count; i++)
    {
        if (!strcmp(Pool->Names.Items[i], Name))
            return Pool->Offsets[i];
    }
    AddString(&Pool->Names, Name);
    Pool->Offsets[i] = Pool->Base + (ULONG)Start;
    AppendUshort(&Pool->Data, 0);
    StoreUshort(Pool->Data.Data + Start, (USHORT)AppendUtf16(&Pool->Data, Name));
    return Pool->Offsets[i];
}

static
VOID
StoreDirectory(
    _Out_writes_(DIRECTORY_SIZE) PUCHAR Data,
    _In_ ULONG NamedCount,
    _In_ ULONG IdCount)
{
    StoreUshort(Data + 12, (USHORT)NamedCount);
    StoreUshort(Data + 14, (USHORT)IdCount);
}

/**
 * Builds the resource section.
 *
 * The directories come first, each type followed by its names and languages. The names, the data entries and
 * the data, aligned to 8 bytes, follow.
 */
static
VOID
BuildResourceSection(
    _Inout_ PRESOURCE_SET Set,
    _In_ ULONG SectionAddress,
    _Out_ PBUFFER Section)
{
    PRESOURCE Items = Set->Items;
    ULONG TypeCount = 0, NamedTypes = 0;
    ULONG DirectorySize, DataEntry, i, j;
    ULONG TypeEntry, TypeDirectory;
    NAME_POOL Pool;

    memset(&Pool, 0, sizeof(Pool));
    memset(Section, 0, sizeof(*Section));
    for (i = 0; i < Set->Count; i++)
    {
        if (Items[i].TypeName)
            Items[i].TypeName = UppercaseCopy(Items[i].TypeName);
        if (Items[i].Name)
            Items[i].Name = UppercaseCopy(Items[i].Name);
    }
    qsort(Items, Set->Count, sizeof(*Items), CompareResources);
    for (i = 0; i < Set->Count; i++)
    {
        if (i && !CompareResources(&Items[i - 1], &Items[i]))
        {
            Fail(NULL, "resource %s %s is given twice", Items[i].TypeName ? Items[i].TypeName : "",
                 Items[i].Name ? Items[i].Name : FormatString("%u", (unsigned int)Items[i].NameId));
        }
        if (!i || CompareTypes(&Items[i - 1], &Items[i]))
        {
            TypeCount++;
            if (Items[i].TypeName)
                NamedTypes++;
        }
    }

    /* Every resource has one language, so it takes an entry in its type and a directory with one entry */
    DirectorySize = DIRECTORY_SIZE + TypeCount * (ENTRY_SIZE + DIRECTORY_SIZE) +
                    Set->Count * (ENTRY_SIZE + DIRECTORY_SIZE + ENTRY_SIZE);
    AppendBytes(Section, NULL, DirectorySize);
    Pool.Base = DirectorySize;
    Pool.Offsets = Allocate((TypeCount + Set->Count + 1) * sizeof(*Pool.Offsets));

    StoreDirectory(Section->Data, NamedTypes, TypeCount - NamedTypes);
    for (i = 0; i < Set->Count; i++)
    {
        if (Items[i].TypeName)
            GetPooledName(&Pool, Items[i].TypeName);
    }
    for (i = 0; i < Set->Count; i++)
    {
        if (Items[i].Name)
            GetPooledName(&Pool, Items[i].Name);
    }
    DataEntry = (ULONG)ALIGN_UP_TO(DirectorySize + Pool.Data.Size, 4);

    TypeEntry = DIRECTORY_SIZE;
    TypeDirectory = DIRECTORY_SIZE + TypeCount * ENTRY_SIZE;
    for (i = 0; i < Set->Count; i = j)
    {
        ULONG NamedCount = 0, NameEntry, Language;

        for (j = i; j < Set->Count && !CompareTypes(&Items[i], &Items[j]); j++)
        {
            if (Items[j].Name)
                NamedCount++;
        }
        StoreUlong(Section->Data + TypeEntry, Items[i].TypeName ? IS_NAME | GetPooledName(&Pool, Items[i].TypeName) :
                                                                  Items[i].TypeId);
        StoreUlong(Section->Data + TypeEntry + 4, IS_DIRECTORY | TypeDirectory);
        TypeEntry += ENTRY_SIZE;
        StoreDirectory(Section->Data + TypeDirectory, NamedCount, j - i - NamedCount);

        NameEntry = TypeDirectory + DIRECTORY_SIZE;
        Language = NameEntry + (j - i) * ENTRY_SIZE;
        for (; i < j; i++)
        {
            StoreUlong(Section->Data + NameEntry, Items[i].Name ? IS_NAME | GetPooledName(&Pool, Items[i].Name) :
                                                                  Items[i].NameId);
            StoreUlong(Section->Data + NameEntry + 4, IS_DIRECTORY | Language);
            NameEntry += ENTRY_SIZE;
            StoreDirectory(Section->Data + Language, 0, 1);
            StoreUlong(Section->Data + Language + DIRECTORY_SIZE, Set->Language);
            StoreUlong(Section->Data + Language + DIRECTORY_SIZE + 4, DataEntry + i * DATA_ENTRY_SIZE);
            Language += DIRECTORY_SIZE + ENTRY_SIZE;
        }
        TypeDirectory = Language;
    }

    AppendBytes(Section, Pool.Data.Data, Pool.Data.Size);
    PadBuffer(Section, 4);
    AppendBytes(Section, NULL, (SIZE_T)Set->Count * DATA_ENTRY_SIZE);
    for (i = 0; i < Set->Count; i++)
    {
        PadBuffer(Section, 8);
        StoreUlong(Section->Data + DataEntry + i * DATA_ENTRY_SIZE, SectionAddress + (ULONG)Section->Size);
        StoreUlong(Section->Data + DataEntry + i * DATA_ENTRY_SIZE + 4, (ULONG)Items[i].Data.Size);
        AppendBytes(Section, Items[i].Data.Data, Items[i].Data.Size);
    }
}

/** Computes the image checksum over a file whose checksum field is still zero. */
static
ULONG
ComputeChecksum(
    _In_ PCBUFFER Image)
{
    ULONG Sum = 0;
    SIZE_T i;

    for (i = 0; i + 1 < Image->Size; i += 2)
    {
        Sum += LoadUshort(Image->Data + i);
        Sum = (Sum & 0xFFFF) + (Sum >> 16);
    }
    Sum = (Sum & 0xFFFF) + (Sum >> 16);
    return Sum + (ULONG)Image->Size;
}

/**
 * Writes a module that only holds resources.
 *
 * @param Set      The resources; they are sorted on the way.
 * @param Machine  Machine type of the file header.
 * @param Target   Target version, which picks the subsystem version.
 */
VOID
SaveModule(
    _Inout_ PRESOURCE_SET Set,
    _In_ USHORT Machine,
    _In_ ULONG Target,
    _In_z_ PCSTR Path)
{
    static const USHORT DosHeader[] = { 0x5A4D, 0x90, 3, 0, 4, 0, 0xFFFF, 0, 0xB8, 0, 0, 0, NT_HEADERS_OFFSET, 0 };
    BOOLEAN IsWide = Machine == MACHINE_AMD64 || Machine == MACHINE_ARM64;
    ULONG OptionalSize = IsWide ? 240 : 224;
    ULONG HeaderSize = (ULONG)ALIGN_UP_TO(NT_HEADERS_OFFSET + 4 + FILE_HEADER_SIZE + OptionalSize +
                                          SECTION_HEADER_SIZE, FILE_ALIGNMENT);
    USHORT Version = Target < TARGET_VISTA ? 4 : 6;
    BUFFER Section;
    BUFFER Image = { 0 };
    ULONG RawSize, i;

    BuildResourceSection(Set, SECTION_ALIGNMENT, &Section);
    RawSize = (ULONG)ALIGN_UP_TO(Section.Size, FILE_ALIGNMENT);

    for (i = 0; i < ARRAYSIZE(DosHeader); i++)
        AppendUshort(&Image, DosHeader[i]);
    AppendBytes(&Image, NULL, 0x3C - Image.Size);
    AppendUlong(&Image, NT_HEADERS_OFFSET);

    AppendBytes(&Image, "PE\0\0", 4);
    AppendUshort(&Image, Machine);
    AppendUshort(&Image, 1);
    AppendUlong(&Image, 0);
    AppendUlong(&Image, 0);
    AppendUlong(&Image, 0);
    AppendUshort(&Image, (USHORT)OptionalSize);
    AppendUshort(&Image, 0x2002 | (IsWide ? 0x20 : 0x100));

    AppendUshort(&Image, IsWide ? 0x20B : 0x10B);
    AppendUshort(&Image, 0);
    AppendUlong(&Image, 0);
    AppendUlong(&Image, RawSize);
    AppendUlong(&Image, 0);
    AppendUlong(&Image, 0);
    AppendUlong(&Image, 0);
    if (IsWide)
    {
        AppendUlong(&Image, 0x80000000);
        AppendUlong(&Image, 1);
    }
    else
    {
        AppendUlong(&Image, 0);
        AppendUlong(&Image, 0x10000000);
    }
    AppendUlong(&Image, SECTION_ALIGNMENT);
    AppendUlong(&Image, FILE_ALIGNMENT);
    AppendUshort(&Image, Version);
    AppendUshort(&Image, 0);
    AppendUlong(&Image, 0);
    AppendUshort(&Image, Version);
    AppendUshort(&Image, 0);
    AppendUlong(&Image, 0);
    AppendUlong(&Image, (ULONG)ALIGN_UP_TO(SECTION_ALIGNMENT + Section.Size, SECTION_ALIGNMENT));
    AppendUlong(&Image, HeaderSize);
    AppendUlong(&Image, 0);
    AppendUshort(&Image, 2);
    AppendUshort(&Image, IsWide ? 0x160 : 0x540);
    for (i = 0; i < 4; i++)
    {
        /* Stack and heap sizes, reserved and committed */
        static const ULONG Sizes[4] = { 0x40000, 0x1000, 0x100000, 0x1000 };

        AppendUlong(&Image, Sizes[i]);
        if (IsWide)
            AppendUlong(&Image, 0);
    }
    AppendUlong(&Image, 0);
    AppendUlong(&Image, 16);
    AppendBytes(&Image, NULL, 2 * 8);
    AppendUlong(&Image, SECTION_ALIGNMENT);
    AppendUlong(&Image, (ULONG)Section.Size);
    AppendBytes(&Image, NULL, 13 * 8);

    AppendBytes(&Image, ".rsrc\0\0\0", 8);
    AppendUlong(&Image, (ULONG)Section.Size);
    AppendUlong(&Image, SECTION_ALIGNMENT);
    AppendUlong(&Image, RawSize);
    AppendUlong(&Image, HeaderSize);
    AppendBytes(&Image, NULL, 12);
    AppendUlong(&Image, 0x40000040);

    PadBuffer(&Image, FILE_ALIGNMENT);
    AppendBytes(&Image, Section.Data, Section.Size);
    PadBuffer(&Image, FILE_ALIGNMENT);
    StoreUlong(Image.Data + CHECKSUM_OFFSET, ComputeChecksum(&Image));
    SaveFile(Path, &Image);
}
