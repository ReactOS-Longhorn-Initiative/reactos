/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: reads the resources and maps of a compiled style
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define RECORD_HEADER_SIZE  32
#define MAX_SECTIONS        96

PCSTR const RangeNames[RANGE_COUNT] = { "DESKTOP", "IMMERSIVE", "PVL" };

/** The resource section while its tree is walked. */
typedef struct _TREE_WALK
{
    PMODULE Module;
    LOCATION Where;
    ULONG Base;                 /**< File offset of the resource directory */
    ULONG SectionTable;
    ULONG SectionCount;
    ULONG Capacity;
} TREE_WALK, *PTREE_WALK;

/** Returns Size bytes at a file offset, and fails when the file is shorter. */
static
const UCHAR *
GetFileData(
    _In_ const TREE_WALK *Walk,
    _In_ ULONGLONG Offset,
    _In_ ULONGLONG Size)
{
    if (Offset > Walk->Module->File.Size || Size > Walk->Module->File.Size - Offset)
        Fail(&Walk->Where, "the file ends inside its headers or resources");
    return Walk->Module->File.Data + Offset;
}

/** Turns an image address into a file offset. */
static
ULONG
GetFileOffset(
    _In_ const TREE_WALK *Walk,
    _In_ ULONG Address)
{
    ULONG i;

    for (i = 0; i < Walk->SectionCount; i++)
    {
        const UCHAR *Section = GetFileData(Walk, (ULONGLONG)Walk->SectionTable + 40 * i, 40);
        ULONG Start = LoadUlong(Section + 12);

        if (Address >= Start && Address - Start < LoadUlong(Section + 16))
            return Address - Start + LoadUlong(Section + 20);
    }
    Fail(&Walk->Where, "address 0x%X has no data in the file", (unsigned int)Address);
}

static
VOID
WalkDirectory(
    _Inout_ PTREE_WALK Walk,
    _In_ ULONG Offset,
    _In_ ULONG Depth,
    _Inout_ PMODULE_RESOURCE Current)
{
    const UCHAR *Directory = GetFileData(Walk, (ULONGLONG)Walk->Base + Offset, 16);
    ULONG Count = (ULONG)LoadUshort(Directory + 12) + LoadUshort(Directory + 14);
    ULONG i;

    for (i = 0; i < Count; i++)
    {
        const UCHAR *Entry = GetFileData(Walk, (ULONGLONG)Walk->Base + Offset + 16 + 8 * (ULONGLONG)i, 8);
        ULONG Id = LoadUlong(Entry);
        ULONG Target = LoadUlong(Entry + 4);
        PSTR Name = NULL;

        if (Id & 0x80000000)
        {
            ULONGLONG Position = (ULONGLONG)Walk->Base + (Id & 0x7FFFFFFF);
            USHORT Length = LoadUshort(GetFileData(Walk, Position, 2));

            Name = CopyUtf16(GetFileData(Walk, Position + 2, 2 * (ULONGLONG)Length), Length);
            Id = 0;
        }
        if (!(Target & 0x80000000) != (Depth == 2))
            Fail(&Walk->Where, "the resource tree does not have three levels");

        if (Depth == 0)
        {
            Current->TypeName = Name;
            Current->TypeId = Id;
        }
        else if (Depth == 1)
        {
            Current->Name = Name;
            Current->NameId = Id;
        }
        else
        {
            const UCHAR *Data = GetFileData(Walk, (ULONGLONG)Walk->Base + Target, 16);
            PMODULE Module = Walk->Module;

            Current->Language = Id;
            Current->Size = LoadUlong(Data + 4);
            Current->Data = Current->Size ?
                            GetFileData(Walk, GetFileOffset(Walk, LoadUlong(Data)), Current->Size) : (const UCHAR *)"";
            Module->Resources = GrowArray(Module->Resources, Module->ResourceCount, &Walk->Capacity,
                                          sizeof(*Module->Resources));
            Module->Resources[Module->ResourceCount++] = *Current;
            continue;
        }
        WalkDirectory(Walk, Target & 0x7FFFFFFF, Depth + 1, Current);
    }
}

/** Reads a PE file and lists its resources. */
static
_Ret_notnull_
PMODULE
OpenModule(
    _In_z_ PCSTR Path)
{
    PMODULE Module = Allocate(sizeof(*Module));
    TREE_WALK Walk = { 0 };
    MODULE_RESOURCE Current = { 0 };
    ULONG Headers, Magic, Address;
    const UCHAR *Data;

    Module->Path = CopyString(Path);
    Walk.Module = Module;
    Walk.Where.File = Module->Path;
    LoadFile(NULL, Path, &Module->File);
    Data = GetFileData(&Walk, 0, 0x40);
    Headers = LoadUlong(Data + 0x3C);
    if (memcmp(Data, "MZ", 2) || memcmp(GetFileData(&Walk, Headers, 4), "PE\0\0", 4))
        Fail(&Walk.Where, "not a PE file");

    Data = GetFileData(&Walk, (ULONGLONG)Headers + 4, 22);
    Module->Machine = LoadUshort(Data);
    Walk.SectionCount = LoadUshort(Data + 2);
    Walk.SectionTable = Headers + 24 + LoadUshort(Data + 16);
    Magic = LoadUshort(Data + 20);
    if ((Magic != 0x10B && Magic != 0x20B) || Walk.SectionCount > MAX_SECTIONS)
        Fail(&Walk.Where, "unknown PE headers");
    Address = LoadUlong(GetFileData(&Walk, (ULONGLONG)Headers + 24 + (Magic == 0x10B ? 96 : 112) + 16, 8));
    if (Address)
    {
        Walk.Base = GetFileOffset(&Walk, Address);
        WalkDirectory(&Walk, 0, 0, &Current);
    }
    return Module;
}

static
BOOLEAN
IsKey(
    _In_opt_z_ PCSTR Name,
    _In_ ULONG Id,
    _In_opt_z_ PCSTR OtherName,
    _In_ ULONG OtherId)
{
    if (!Name != !OtherName)
        return FALSE;
    return Name ? !CompareNoCase(Name, OtherName) : Id == OtherId;
}

/** Finds a resource by type and name in any language, or returns NULL. */
PCMODULE_RESOURCE
FindModuleResource(
    _In_ PCMODULE Module,
    _In_opt_z_ PCSTR TypeName,
    _In_ ULONG TypeId,
    _In_opt_z_ PCSTR Name,
    _In_ ULONG NameId)
{
    ULONG i;

    for (i = 0; i < Module->ResourceCount; i++)
    {
        PCMODULE_RESOURCE Resource = &Module->Resources[i];

        if (IsKey(Resource->TypeName, Resource->TypeId, TypeName, TypeId) &&
            IsKey(Resource->Name, Resource->NameId, Name, NameId))
        {
            return Resource;
        }
    }
    return NULL;
}

/** Returns a string of the string table, or NULL when it is missing or empty. */
static
PSTR
GetModuleString(
    _In_ PCMODULE Module,
    _In_ ULONG Id)
{
    PCMODULE_RESOURCE Block = FindModuleResource(Module, NULL, RESOURCE_STRING, NULL, (Id >> 4) + 1);
    ULONG Position = 0, Slot;

    if (!Block)
        return NULL;
    for (Slot = 0; ; Slot++)
    {
        ULONG Length;

        if (Block->Size - Position < 2)
            return NULL;
        Length = LoadUshort(Block->Data + Position);
        Position += 2;
        if (Block->Size - Position < 2 * Length)
            return NULL;
        if (Slot == (Id & 15))
            return Length ? CopyUtf16(Block->Data + Position, Length) : NULL;
        Position += 2 * Length;
    }
}

/** Finds the .mui file in a language folder next to the style. */
static
PMODULE
FindMui(
    _In_z_ PCSTR Path)
{
    PSTR Folder = GetFolder(Path);
    STRING_LIST Names = { 0 };
    ULONG i;

    ListFolder(Folder, &Names);
    for (i = 0; i < Names.Count; i++)
    {
        PSTR Candidate = FormatString("%s/%s/%s.mui", Folder, Names.Items[i], GetFileName(Path));
        BUFFER File;

        if (strcmp(Names.Items[i], "..") && ReadWholeFile(Candidate, &File))
            return OpenModule(Candidate);
    }
    return NULL;
}

/* Maps */

static
BOOLEAN
IsZero(
    _In_reads_bytes_(Size) const UCHAR *Data,
    _In_ SIZE_T Size)
{
    SIZE_T i;

    for (i = 0; i < Size; i++)
    {
        if (Data[i])
            return FALSE;
    }
    return TRUE;
}

/** Splits a map into its records. */
static
VOID
ReadRecords(
    _In_opt_ PCMODULE_RESOURCE Resource,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR MapName,
    _Out_ PRECORD_MAP Map)
{
    ULONG Capacity = 0, Position = 0;

    memset(Map, 0, sizeof(*Map));
    if (!Resource)
        return;
    Map->IsPresent = TRUE;
    while (Position < Resource->Size)
    {
        const UCHAR *Data = Resource->Data + Position;
        PRECORD_VIEW Record;
        ULONGLONG Stride;
        ULONG Inline;

        if (Resource->Size - Position < RECORD_HEADER_SIZE)
            Fail(Where, "%s ends inside a record header at %u", MapName, (unsigned int)Position);
        Map->Records = GrowArray(Map->Records, Map->Count, &Capacity, sizeof(*Map->Records));
        Record = &Map->Records[Map->Count++];
        Record->Symbol = (LONG)LoadUlong(Data);
        Record->Type = (LONG)LoadUlong(Data + 4);
        Record->Class = (LONG)LoadUlong(Data + 8);
        Record->Part = (LONG)LoadUlong(Data + 12);
        Record->State = (LONG)LoadUlong(Data + 16);
        Record->ResourceId = LoadUlong(Data + 20);
        Record->Length = LoadUlong(Data + 28);
        Record->Data = Record->ResourceId ? NULL : Data + RECORD_HEADER_SIZE;

        Inline = Record->ResourceId ? 0 : Record->Length;
        Stride = ((ULONGLONG)RECORD_HEADER_SIZE + Inline + 7) & ~(ULONGLONG)7;
        if (Stride > Resource->Size - Position)
            Fail(Where, "%s ends inside a record at %u", MapName, (unsigned int)Position);
        if (LoadUlong(Data + 24) ||
            !IsZero(Data + RECORD_HEADER_SIZE + Inline, (SIZE_T)Stride - RECORD_HEADER_SIZE - Inline))
        {
            Fail(Where, "%s has data in the reserved bytes at %u", MapName, (unsigned int)Position);
        }
        Position += (ULONG)Stride;
    }
}

static
VOID
ReadClassMap(
    _In_ PCMODULE_RESOURCE Resource,
    _In_ PCLOCATION Where,
    _Inout_ PSTRING_LIST Names)
{
    ULONG Position = 0;

    while (Position < Resource->Size)
    {
        ULONG Length = 0;

        while (Resource->Size - Position >= 2 * Length + 2 && LoadUshort(Resource->Data + Position + 2 * Length))
            Length++;
        if (!Length || Resource->Size - Position < ALIGN_UP_TO(2 * Length + 2, 8))
            Fail(Where, "CMAP is damaged at %u", (unsigned int)Position);
        AddString(Names, CopyUtf16(Resource->Data + Position, Length));
        Position += (ULONG)ALIGN_UP_TO(2 * Length + 2, 8);
    }
}

static
VOID
ReadVariantMap(
    _In_ PCMODULE_RESOURCE Resource,
    _In_ PCLOCATION Where,
    _Inout_ PCOMPILED_STYLE Compiled)
{
    ULONG Position = 0, Capacity = 0, i;

    while (Position < Resource->Size)
    {
        PSTR Texts[3];

        for (i = 0; i < ARRAYSIZE(Texts); i++)
        {
            ULONG Length = Resource->Size - Position < 4 ? 0 : LoadUlong(Resource->Data + Position);

            if (!Length || Length > (Resource->Size - Position - 4) / 2 ||
                LoadUshort(Resource->Data + Position + 4 + 2 * (Length - 1)))
            {
                Fail(Where, "VMAP is damaged at %u", (unsigned int)Position);
            }
            Position += 4;
            Texts[i] = CopyUtf16(Resource->Data + Position, Length - 1);
            Position += (ULONG)ALIGN_UP_TO(2 * (SIZE_T)Length, 8);
            if (Position > Resource->Size)
                Fail(Where, "VMAP ends early");
        }
        Compiled->Variants = GrowArray(Compiled->Variants, Compiled->VariantCount, &Capacity,
                                       sizeof(*Compiled->Variants));
        Compiled->Variants[Compiled->VariantCount].Name = Texts[0];
        Compiled->Variants[Compiled->VariantCount].Size = Texts[1];
        Compiled->Variants[Compiled->VariantCount++].Color = Texts[2];
    }
}

/** Counts the documentation, size and color entries that open the class map. */
static
ULONG
CountRootEntries(
    _In_ PCSTRING_LIST Names)
{
    ULONG i;

    if (!Names->Count || CompareNoCase(Names->Items[0], ROOT_CLASS))
        return 0;
    for (i = 1; i < Names->Count; i++)
    {
        if (!StartsWithNoCase(Names->Items[i], SIZE_PREFIX) && !StartsWithNoCase(Names->Items[i], COLOR_PREFIX))
            break;
    }
    return i;
}

/** Finds a map that is its own name, such as CMAP. */
static
PCMODULE_RESOURCE
FindMap(
    _In_ PCMODULE Module,
    _In_z_ PCSTR Name)
{
    return FindModuleResource(Module, Name, 0, Name, 0);
}

/**
 * Opens a compiled style of the version 4 format.
 *
 * @param MuiPath  File with the strings, NULL to look for one in the language folders.
 */
_Ret_notnull_
PCOMPILED_STYLE
OpenCompiledStyle(
    _In_z_ PCSTR Path,
    _In_opt_z_ PCSTR MuiPath)
{
    PCOMPILED_STYLE Compiled = Allocate(sizeof(*Compiled));
    PMODULE Module = OpenModule(Path);
    LOCATION Where = { Module->Path, 0 };
    PCMODULE_RESOURCE Resource, Variants;
    ULONG i;

    Compiled->Path = Module->Path;
    Compiled->Module = Module;
    Resource = FindModuleResource(Module, "PACKTHEM_VERSION", 0, NULL, 1);
    if (!Resource || Resource->Size != 2)
        Fail(&Where, "not a visual style");
    if (LoadUshort(Resource->Data) != 4)
        Fail(&Where, "the style has format version %u, only version 4 can be read", LoadUshort(Resource->Data));
    Compiled->Mui = MuiPath ? OpenModule(MuiPath) : FindMui(Path);

    Resource = FindMap(Module, "CMAP");
    Variants = FindMap(Module, "VMAP");
    if (!Resource || !Variants)
        Fail(&Where, "CMAP or VMAP is missing");
    ReadClassMap(Resource, &Where, &Compiled->ClassNames);
    Compiled->RootCount = CountRootEntries(&Compiled->ClassNames);
    ReadVariantMap(Variants, &Where, Compiled);
    if (!Compiled->VariantCount)
        Fail(&Where, "the style has no variants");
    Compiled->VariantMaps = Allocate(Compiled->VariantCount * sizeof(*Compiled->VariantMaps));
    for (i = 0; i < Compiled->VariantCount; i++)
    {
        PSTR Name = FormatString("VARIANT %s", Compiled->Variants[i].Name);

        Resource = FindModuleResource(Module, "VARIANT", 0, Compiled->Variants[i].Name, 0);
        if (!Resource)
            Fail(&Where, "%s is missing", Name);
        ReadRecords(Resource, &Where, Name, &Compiled->VariantMaps[i]);
    }
    ReadRecords(FindMap(Module, "RMAP"), &Where, "RMAP", &Compiled->Root);
    ReadRecords(FindMap(Module, "AMAP"), &Where, "AMAP", &Compiled->Animations);

    Resource = FindMap(Module, "BCMAP");
    if (Resource)
    {
        if (Resource->Size < 4 || Resource->Size % 4 || LoadUlong(Resource->Data) != Resource->Size / 4 - 1)
            Fail(&Where, "BCMAP does not match its count");
        Compiled->HasBases = TRUE;
        Compiled->BaseCount = Resource->Size / 4 - 1;
        Compiled->Bases = Allocate((Compiled->BaseCount + 1) * sizeof(*Compiled->Bases));
        for (i = 0; i < Compiled->BaseCount; i++)
            Compiled->Bases[i] = (LONG)LoadUlong(Resource->Data + 4 + 4 * i);
    }
    for (i = 0; i < RANGE_COUNT; i++)
    {
        Resource = FindModuleResource(Module, RangeNames[i], 0, NULL, 1);
        if (!Resource)
            continue;
        if (Resource->Size != 4)
            Fail(&Where, "%s has %u bytes", RangeNames[i], (unsigned int)Resource->Size);
        Compiled->Ranges[i].IsPresent = TRUE;
        Compiled->Ranges[i].First = LoadUshort(Resource->Data);
        Compiled->Ranges[i].Count = LoadUshort(Resource->Data + 2);
    }
    Resource = FindModuleResource(Module, "MINCOLORDEPTH", 0, NULL, 1);
    if (Resource)
    {
        if (Resource->Size != 2)
            Fail(&Where, "MINCOLORDEPTH has %u bytes", (unsigned int)Resource->Size);
        Compiled->HasColorDepth = TRUE;
        Compiled->ColorDepth = LoadUshort(Resource->Data);
    }
    return Compiled;
}

/** Returns a string of the style or its .mui file, or NULL. */
PSTR
GetStyleString(
    _In_ PCCOMPILED_STYLE Compiled,
    _In_ ULONG Id)
{
    PSTR Text = GetModuleString(Compiled->Module, Id);

    if (!Text && Compiled->Mui)
        Text = GetModuleString(Compiled->Mui, Id);
    return Text;
}
