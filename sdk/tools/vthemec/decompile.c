/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: turns a compiled style back into the in-memory style
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

/** Resource types a style is made of. Anything else would be lost, so it is an error. */
static PCSTR const KnownTypes[] =
{
    "PACKTHEM_VERSION", "CMAP", "BCMAP", "VMAP", "VARIANT", "RMAP", "AMAP", "DESKTOP", "IMMERSIVE", "PVL",
    "MINCOLORDEPTH", "IMAGE", "STREAM"
};

typedef struct _DECOMPILER
{
    PCCOMPILED_STYLE Compiled;
    PSTYLE Style;
    LOCATION Where;
    BOOLEAN *IsUsed;            /**< One flag per resource of the module */
} DECOMPILER, *PDECOMPILER;

static
DECLSPEC_NORETURN
VOID
FailRecord(
    _In_ const DECOMPILER *Decompiler,
    _In_ PCRECORD_VIEW Record,
    _In_z_ PCSTR Problem)
{
    PCSTRING_LIST Names = &Decompiler->Compiled->ClassNames;

    Fail(&Decompiler->Where, "class %s part %d state %d %s: %s",
         (ULONG)Record->Class < Names->Count ? Names->Items[Record->Class] : "?", (int)Record->Part,
         (int)Record->State, GetSymbolName(Record->Symbol), Problem);
}

/** Reads a value that lives in a resource. */
static
VOID
ReadResourceValue(
    _In_ PDECOMPILER Decompiler,
    _In_ PCRECORD_VIEW Record,
    _Inout_ PPROPERTY Property)
{
    PCMODULE Module = Decompiler->Compiled->Module;
    BOOLEAN IsImage = (Record->Type == TYPE_FILENAME && IsImageSymbol(Record->Symbol)) ||
                      Record->Type == TYPE_BITMAPIMAGETYPE || Record->Type == TYPE_COMPOSEDIMAGETYPE;
    BOOLEAN IsStream = Record->Type == TYPE_DISKSTREAM || Record->Type == TYPE_STREAM;
    PCMODULE_RESOURCE Resource;

    Property->ResourceId = Record->ResourceId;
    if (IsImage || IsStream)
    {
        Resource = FindModuleResource(Module, IsImage ? "IMAGE" : "STREAM", 0, NULL, Record->ResourceId);
        if (!Resource)
            FailRecord(Decompiler, Record, FormatString("resource %u is missing", (unsigned int)Record->ResourceId));
        if (Record->Length != (IsImage ? 16 : Record->Type == TYPE_DISKSTREAM ? 8 : Resource->Size))
            FailRecord(Decompiler, Record, "unexpected record length");
        Decompiler->IsUsed[Resource - Module->Resources] = TRUE;
        Property->Reference = IsImage ? ReferenceImage : ReferenceStream;
        Property->Data = Allocate(sizeof(*Property->Data));
        Property->Data->Data = (PUCHAR)Resource->Data;
        Property->Data->Size = Resource->Size;
        return;
    }

    Property->Reference = ReferenceString;
    Property->Text = GetStyleString(Decompiler->Compiled, Record->ResourceId);
    if (!Property->Text)
        FailRecord(Decompiler, Record, FormatString("string %u is missing", (unsigned int)Record->ResourceId));
    if (Record->Length != GetResourceLength(Record->Symbol, Record->Type, Property->Text))
        FailRecord(Decompiler, Record, "unexpected record length");
}

static
VOID
ReadRecord(
    _In_ PDECOMPILER Decompiler,
    _In_ PCRECORD_VIEW Record,
    _In_ BOOLEAN IsAnimation,
    _Inout_ PPROPERTY_LIST List)
{
    PROPERTY Property;
    PCSTR Problem = NULL;

    memset(&Property, 0, sizeof(Property));
    Property.Where = Decompiler->Where;
    Property.Symbol = Record->Symbol;
    Property.Type = Record->Type;
    Property.Part = Record->Part;
    Property.State = Record->State;
    Property.Text = "";
    if (Record->Part < 0 || Record->State < 0)
        FailRecord(Decompiler, Record, "negative part or state");

    if (IsAnimation && Record->ResourceId)
        Problem = "an animation cannot be a resource";
    else if (IsAnimation && Record->Symbol == SYMBOL_ANIMATION)
        Problem = DecodeStoryboard(Record, &Property.Storyboard);
    else if (IsAnimation && Record->Symbol == SYMBOL_TIMINGFUNCTION)
        Problem = DecodeTimingFunction(Record, &Property.Text);
    else if (IsAnimation)
        Problem = "unknown animation record";
    else if (Record->ResourceId)
        ReadResourceValue(Decompiler, Record, &Property);
    else
        Problem = DecodeValue(Record, &Property.Text);
    if (Problem)
        FailRecord(Decompiler, Record, Problem);
    AddProperty(List, &Property);
}

/** Checks that nothing in the module would get lost. */
static
VOID
CheckResources(
    _In_ const DECOMPILER *Decompiler)
{
    PCMODULE Module = Decompiler->Compiled->Module;
    ULONG i, j;

    for (i = 0; i < Module->ResourceCount; i++)
    {
        PCMODULE_RESOURCE Resource = &Module->Resources[i];

        if (Resource->Language != Module->Resources[0].Language)
            Fail(&Decompiler->Where, "the resources use several languages");
        if (Resource->TypeName && !CompareNoCase(Resource->TypeName, "MUI"))
        {
            Warn(&Decompiler->Where, "the MUI resource is left out, the strings go into the project");
            continue;
        }
        if (!Resource->TypeName)
        {
            if (Resource->TypeId == RESOURCE_MANIFEST)
                Warn(&Decompiler->Where, "the manifest is left out");
            else if (Resource->TypeId != RESOURCE_STRING && Resource->TypeId != RESOURCE_VERSION)
                Fail(&Decompiler->Where, "resource type %u is unknown", (unsigned int)Resource->TypeId);
            continue;
        }
        for (j = 0; j < ARRAYSIZE(KnownTypes) && CompareNoCase(KnownTypes[j], Resource->TypeName); j++);
        if (j == ARRAYSIZE(KnownTypes))
            Fail(&Decompiler->Where, "resource type %s is unknown", Resource->TypeName);
    }
}

/* Version information */

typedef struct _VERSION_NODE
{
    PSTR Key;
    const UCHAR *Value;
    ULONG ValueSize;
    ULONG Children;             /**< Offset of the first child */
    ULONG End;
} VERSION_NODE, *PVERSION_NODE;

/** Reads the version node at an offset and returns FALSE when it is damaged. */
static
BOOLEAN
ReadVersionNode(
    _In_ PCMODULE_RESOURCE Resource,
    _In_ ULONG Offset,
    _Out_ PVERSION_NODE Node)
{
    const UCHAR *Data = Resource->Data + Offset;
    ULONG Left = Resource->Size - Offset;
    ULONG Length, Position = 6;

    memset(Node, 0, sizeof(*Node));
    if (Offset > Resource->Size || Left < 8)
        return FALSE;
    Length = LoadUshort(Data);
    if (Length < 8 || Length > Left)
        return FALSE;
    while (Position + 2 <= Length && LoadUshort(Data + Position))
        Position += 2;
    if (Position + 2 > Length)
        return FALSE;
    Node->Key = CopyUtf16(Data + 6, (Position - 6) / 2);
    Position = (ULONG)ALIGN_UP_TO(Offset + Position + 2, 4);
    Node->End = Offset + Length;
    Node->ValueSize = LoadUshort(Data + 2) * (LoadUshort(Data + 4) == 1 ? 2 : 1);
    if (Node->ValueSize && (Position > Node->End || Node->ValueSize > Node->End - Position))
        return FALSE;
    Node->Value = Resource->Data + Position;
    Node->Children = (ULONG)ALIGN_UP_TO(Position + Node->ValueSize, 4);
    return TRUE;
}

static
BOOLEAN
ReadVersionStrings(
    _In_ PCMODULE_RESOURCE Resource,
    _In_ const VERSION_NODE *Info,
    _Inout_ PVERSION_INFO Version)
{
    VERSION_NODE Table, String;
    ULONG Position, Inner;

    for (Position = Info->Children; Position < Info->End; Position = (ULONG)ALIGN_UP_TO(Table.End, 4))
    {
        PVERSION_BLOCK Block;

        if (!ReadVersionNode(Resource, Position, &Table))
            return FALSE;
        Block = AddVersionBlock(Version, Table.Key);
        for (Inner = Table.Children; Inner < Table.End; Inner = (ULONG)ALIGN_UP_TO(String.End, 4))
        {
            ULONG Length;

            if (!ReadVersionNode(Resource, Inner, &String))
                return FALSE;
            Length = String.ValueSize / 2;
            if (Length && !LoadUshort(String.Value + 2 * (Length - 1)))
                Length -= 1;
            AddVersionString(Block, String.Key, CopyUtf16(String.Value, Length));
        }
    }
    return TRUE;
}

static
VOID
ReadVersionResource(
    _In_ const DECOMPILER *Decompiler,
    _In_ PCMODULE_RESOURCE Resource)
{
    PVERSION_INFO Version = CreateVersionInfo();
    VERSION_NODE Root, Child, Translation;
    ULONG Fields[13];
    ULONG Position, i;

    memset(&Translation, 0, sizeof(Translation));
    if (!ReadVersionNode(Resource, 0, &Root) || strcmp(Root.Key, "VS_VERSION_INFO") ||
        Root.ValueSize != sizeof(Fields))
    {
        Fail(&Decompiler->Where, "the version resource is damaged");
    }
    for (i = 0; i < ARRAYSIZE(Fields); i++)
        Fields[i] = LoadUlong(Root.Value + 4 * i);
    for (i = 0; i < 4; i++)
    {
        Version->FileVersion[i] = (USHORT)(Fields[2 + i / 2] >> (i % 2 ? 0 : 16));
        Version->ProductVersion[i] = (USHORT)(Fields[4 + i / 2] >> (i % 2 ? 0 : 16));
    }
    Version->FileFlagsMask = Fields[6];
    Version->FileFlags = Fields[7];
    Version->FileOs = Fields[8];
    Version->FileType = Fields[9];
    Version->FileSubtype = Fields[10];
    Version->FileDate = ((ULONGLONG)Fields[11] << 32) | Fields[12];

    for (Position = Root.Children; Position < Root.End; Position = (ULONG)ALIGN_UP_TO(Child.End, 4))
    {
        BOOLEAN IsRead = ReadVersionNode(Resource, Position, &Child);

        if (IsRead && !strcmp(Child.Key, "StringFileInfo"))
        {
            IsRead = ReadVersionStrings(Resource, &Child, Version);
        }
        else if (IsRead)
        {
            IsRead = !strcmp(Child.Key, "VarFileInfo") && ReadVersionNode(Resource, Child.Children, &Translation) &&
                     !strcmp(Translation.Key, "Translation");
            if (IsRead)
            {
                Version->HasTranslation = TRUE;
                Version->TranslationCount = Translation.ValueSize / 2;
                Version->Translations = Allocate((Version->TranslationCount + 1) * sizeof(*Version->Translations));
                for (i = 0; i < Version->TranslationCount; i++)
                    Version->Translations[i] = LoadUshort(Translation.Value + 2 * i);
            }
        }
        if (!IsRead)
            Fail(&Decompiler->Where, "the version resource is damaged");
    }
    Decompiler->Style->Version = Version;
}

/* Classes */

static
BOOLEAN
IsImmersiveClass(
    _In_ PCCOMPILED_STYLE Compiled,
    _In_ ULONG Class)
{
    const CLASS_RANGE *Range = &Compiled->Ranges[RANGE_IMMERSIVE];

    return Range->IsPresent && Class >= Range->First && Class - Range->First < Range->Count;
}

/** Creates the classes in class map order, so compiling the result gives the same map. */
static
VOID
CreateClasses(
    _In_ const DECOMPILER *Decompiler)
{
    PCCOMPILED_STYLE Compiled = Decompiler->Compiled;
    PCSTRING_LIST Names = &Compiled->ClassNames;
    ULONG i;

    if (!Compiled->HasBases || Compiled->BaseCount != Names->Count - Compiled->RootCount)
        Fail(&Decompiler->Where, "BCMAP does not match the class map");
    for (i = Compiled->RootCount; i < Names->Count; i++)
    {
        LONG Base = Compiled->Bases[i - Compiled->RootCount];

        if (Base < -1 || Base >= (LONG)Compiled->BaseCount)
            Fail(&Decompiler->Where, "class %s has an unknown base", Names->Items[i]);
        if (FindClass(Decompiler->Style, Names->Items[i]))
            Fail(&Decompiler->Where, "class %s is listed twice", Names->Items[i]);
        AddClass(Decompiler->Style, &Decompiler->Where, Names->Items[i],
                 Base == -1 ? NULL : Names->Items[Compiled->RootCount + Base], IsImmersiveClass(Compiled, i));
    }
}

/** Sorts the records of a map into the classes. */
static
VOID
ReadMap(
    _In_ PDECOMPILER Decompiler,
    _In_ PCRECORD_MAP Map,
    _In_ ULONG Variant,
    _In_ BOOLEAN IsAnimation)
{
    ULONG RootCount = Decompiler->Compiled->RootCount;
    ULONG i;

    for (i = 0; i < Map->Count; i++)
    {
        PCRECORD_VIEW Record = &Map->Records[i];

        if ((ULONG)Record->Class < RootCount || (ULONG)Record->Class - RootCount >= Decompiler->Style->ClassCount)
            FailRecord(Decompiler, Record, "class outside the class map");
        ReadRecord(Decompiler, Record, IsAnimation,
                   &Decompiler->Style->Classes[Record->Class - RootCount].Properties[Variant]);
    }
}

static
VOID
ReadRoot(
    _In_ PDECOMPILER Decompiler)
{
    PCCOMPILED_STYLE Compiled = Decompiler->Compiled;
    PSTYLE Style = Decompiler->Style;
    ULONG i, j;

    for (i = 0; i < Compiled->RootCount; i++)
    {
        PCSTR Name = Compiled->ClassNames.Items[i];
        PROPERTY_LIST List = { 0 };

        if (i && StartsWithNoCase(Name, SIZE_PREFIX))
            AddString(&Style->Sizes, Name + strlen(SIZE_PREFIX));
        else if (i)
            AddString(&Style->Colors, Name + strlen(COLOR_PREFIX));
        for (j = 0; j < Compiled->Root.Count; j++)
        {
            if ((ULONG)Compiled->Root.Records[j].Class == i)
                ReadRecord(Decompiler, &Compiled->Root.Records[j], FALSE, &List);
        }
        if (List.Count)
            AddDocument(Style, &Decompiler->Where, Name, "")->Properties = List;
    }
    for (j = 0; j < Compiled->Root.Count; j++)
    {
        if ((ULONG)Compiled->Root.Records[j].Class >= Compiled->RootCount)
            FailRecord(Decompiler, &Compiled->Root.Records[j], "RMAP record outside the root classes");
    }
}

/** Reads a compiled style into the form the project writer takes. */
_Ret_notnull_
PSTYLE
DecompileStyle(
    _In_ PCCOMPILED_STYLE Compiled)
{
    DECOMPILER Decompiler = { 0 };
    PSTYLE Style = CreateStyle(Compiled->Path);
    PCMODULE Module = Compiled->Module;
    PCMODULE_RESOURCE Version;
    ULONG i;

    Decompiler.Compiled = Compiled;
    Decompiler.Style = Style;
    Decompiler.Where.File = Compiled->Path;
    Decompiler.IsUsed = Allocate((Module->ResourceCount + 1) * sizeof(*Decompiler.IsUsed));
    CheckResources(&Decompiler);

    Style->Language = Module->Resources[0].Language;
    Style->Machine = GetMachineName(Module->Machine);
    Style->HasColorDepth = Compiled->HasColorDepth;
    Style->ColorDepth = Compiled->ColorDepth;
    Style->HasClassRanges = Compiled->Ranges[RANGE_DESKTOP].IsPresent;
    for (i = 0; i < Compiled->VariantCount; i++)
        AddVariant(Style, Compiled->Variants[i].Name, Compiled->Variants[i].Size, Compiled->Variants[i].Color);

    ReadRoot(&Decompiler);
    CreateClasses(&Decompiler);
    for (i = 0; i < Compiled->VariantCount; i++)
    {
        ReadMap(&Decompiler, &Compiled->VariantMaps[i], i, FALSE);
        ReadMap(&Decompiler, &Compiled->Animations, i, TRUE);
    }
    Version = FindModuleResource(Module, NULL, RESOURCE_VERSION, NULL, 1);
    if (Version)
        ReadVersionResource(&Decompiler, Version);

    for (i = 0; i < Module->ResourceCount; i++)
    {
        PCMODULE_RESOURCE Resource = &Module->Resources[i];

        if (!Decompiler.IsUsed[i] && Resource->TypeName &&
            (!CompareNoCase(Resource->TypeName, "IMAGE") || !CompareNoCase(Resource->TypeName, "STREAM")))
        {
            Warn(&Decompiler.Where, "%s %u is not used by any property and is left out", Resource->TypeName,
                 (unsigned int)Resource->NameId);
        }
    }
    return Style;
}
