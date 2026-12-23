/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: compiler for the format of Windows Vista and later
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define FORMAT_VERSION          4
#define FIRST_FILE_ID           501
#define FIRST_STRING_ID         101
#define IMAGE_RECORD_LENGTH     16
#define STREAM_RECORD_LENGTH    8
#define MAX_ID                  0xFFFF

/** An IMAGE or STREAM resource. */
typedef struct _FILE_ITEM
{
    REFERENCE_KIND Kind;
    ULONG Id;
    PCSTR Path;
    BUFFER Data;
} FILE_ITEM, *PFILE_ITEM;

/** A record on its way to a map. */
typedef struct _RECORD
{
    PCPROPERTY Property;
    ULONG Class;
    ULONG Order;                /**< Source position, keeps repeated properties in order */
    ULONG ResourceId;
    PCSTR AutoText;             /**< Text whose string id is not known yet */
    ULONG Length;
    BUFFER Data;
} RECORD, *PRECORD;

typedef struct _RECORD_LIST
{
    PRECORD Items;
    ULONG Count;
    ULONG Capacity;
} RECORD_LIST, *PRECORD_LIST;

typedef struct _STRING_ITEM
{
    ULONG Id;
    PCSTR Text;
    BOOLEAN IsAutomatic;
} STRING_ITEM, *PSTRING_ITEM;

typedef struct _COMPILER
{
    PCSTYLE Style;
    PFILE_ITEM Files;
    ULONG FileCount;
    ULONG FileCapacity;
    PSTRING_ITEM Strings;
    ULONG StringCount;
    ULONG StringCapacity;
    STRING_LIST ClassMap;
    ULONG RootCount;
    ULONG SpecialCount;
    ULONG DesktopCount;
    ULONG ImmersiveCount;
    ULONG AnimationCount;
    const STYLE_CLASS **Order;  /**< Classes in class map order, after the root entries */
} COMPILER, *PCOMPILER;

/* Files */

/** Finds the file item of a property, by path or by contents for files made in memory. */
static
PFILE_ITEM
FindFile(
    _In_ const COMPILER *Compiler,
    _In_ PCPROPERTY Property)
{
    ULONG i;

    for (i = 0; i < Compiler->FileCount; i++)
    {
        PFILE_ITEM Item = &Compiler->Files[i];

        if (Item->Kind != Property->Reference)
            continue;
        if (Property->Data)
        {
            if (Item->Data.Size == Property->Data->Size &&
                !memcmp(Item->Data.Data, Property->Data->Data, Item->Data.Size))
            {
                return Item;
            }
        }
        else if (!strcmp(Item->Path, Property->Text))
        {
            return Item;
        }
    }
    return NULL;
}

static
PFILE_ITEM
FindFileById(
    _In_ const COMPILER *Compiler,
    _In_ REFERENCE_KIND Kind,
    _In_ ULONG Id)
{
    ULONG i;

    for (i = 0; i < Compiler->FileCount; i++)
    {
        if (Compiler->Files[i].Kind == Kind && Compiler->Files[i].Id == Id)
            return &Compiler->Files[i];
    }
    return NULL;
}

static
VOID
AddFile(
    _Inout_ PCOMPILER Compiler,
    _In_ PCPROPERTY Property,
    _In_ ULONG Id)
{
    PFILE_ITEM Item;

    Compiler->Files = GrowArray(Compiler->Files, Compiler->FileCount, &Compiler->FileCapacity,
                                sizeof(*Compiler->Files));
    Item = &Compiler->Files[Compiler->FileCount++];
    memset(Item, 0, sizeof(*Item));
    Item->Kind = Property->Reference;
    Item->Id = Id;
    Item->Path = Property->Text;
    if (Property->Data)
        Item->Data = *Property->Data;
    else
        LoadFile(&Property->Where, Property->Text, &Item->Data);
    if (Item->Kind == ReferenceImage)
        CheckImageFormat(&Property->Where, Item->Path, &Item->Data);
}

/** Gives every image and stream an id: first the ones the project fixes, then the free ids from 501 on. */
static
VOID
CollectFiles(
    _Inout_ PCOMPILER Compiler)
{
    ULONG NextId[2] = { FIRST_FILE_ID, FIRST_FILE_ID };
    ULONG Pass, i, j, k;

    for (Pass = 0; Pass < 2; Pass++)
    {
        for (i = 0; i < Compiler->Style->VariantCount; i++)
        {
            for (j = 0; j < Compiler->Style->ClassCount; j++)
            {
                PCPROPERTY_LIST List = &Compiler->Style->Classes[j].Properties[i];

                for (k = 0; k < List->Count; k++)
                {
                    PCPROPERTY Property = &List->Items[k];
                    PULONG Next = &NextId[Property->Reference == ReferenceStream];
                    PFILE_ITEM Item;

                    if ((Property->Reference != ReferenceImage && Property->Reference != ReferenceStream) ||
                        !Property->ResourceId != (Pass == 1))
                    {
                        continue;
                    }
                    if (Pass == 0)
                    {
                        Item = FindFileById(Compiler, Property->Reference, Property->ResourceId);
                        if (!Item)
                            AddFile(Compiler, Property, Property->ResourceId);
                        else if (Property->Data ? Item->Data.Size != Property->Data->Size ||
                                                  memcmp(Item->Data.Data, Property->Data->Data, Item->Data.Size) :
                                                  strcmp(Item->Path, Property->Text))
                            Fail(&Property->Where, "id %u already belongs to %s", (unsigned int)Item->Id, Item->Path);
                        continue;
                    }
                    if (FindFile(Compiler, Property))
                        continue;
                    while (FindFileById(Compiler, Property->Reference, *Next))
                        (*Next)++;
                    if (*Next > MAX_ID)
                        Fail(&Property->Where, "too many images");
                    AddFile(Compiler, Property, *Next);
                }
            }
        }
    }
}

/* Strings */

static
VOID
AddStringItem(
    _Inout_ PCOMPILER Compiler,
    _In_ ULONG Id,
    _In_z_ PCSTR Text,
    _In_ BOOLEAN IsAutomatic)
{
    PSTRING_ITEM Item;

    Compiler->Strings = GrowArray(Compiler->Strings, Compiler->StringCount, &Compiler->StringCapacity,
                                  sizeof(*Compiler->Strings));
    Item = &Compiler->Strings[Compiler->StringCount++];
    Item->Id = Id;
    Item->Text = Text;
    Item->IsAutomatic = IsAutomatic;
}

/** Notes a string and returns its id, 0 when that is assigned later. */
static
ULONG
UseString(
    _Inout_ PCOMPILER Compiler,
    _In_ PCPROPERTY Property)
{
    ULONG Id = Property->Reference == ReferenceString ? Property->ResourceId : 0;
    ULONG i;

    for (i = 0; i < Compiler->StringCount; i++)
    {
        PSTRING_ITEM Item = &Compiler->Strings[i];

        if (Id && !Item->IsAutomatic && Item->Id == Id)
        {
            if (strcmp(Item->Text, Property->Text))
                Fail(&Property->Where, "string %u already holds \"%s\"", (unsigned int)Id, Item->Text);
            return Id;
        }
        if (!Id && Item->IsAutomatic && !strcmp(Item->Text, Property->Text))
            return 0;
    }
    AddStringItem(Compiler, Id, Property->Text, !Id);
    return Id;
}

/** Numbers the automatic strings after the highest fixed id. */
static
VOID
AssignStringIds(
    _Inout_ PCOMPILER Compiler)
{
    ULONG Next = FIRST_STRING_ID;
    ULONG i;

    for (i = 0; i < Compiler->StringCount; i++)
    {
        if (!Compiler->Strings[i].IsAutomatic && Compiler->Strings[i].Id >= Next)
            Next = Compiler->Strings[i].Id + 1;
    }
    for (i = 0; i < Compiler->StringCount; i++)
    {
        if (Compiler->Strings[i].IsAutomatic)
            Compiler->Strings[i].Id = Next++;
    }
    if (Next > MAX_ID + 1)
        Fail(NULL, "too many strings");
}

static
ULONG
FindAutomaticString(
    _In_ const COMPILER *Compiler,
    _In_z_ PCSTR Text)
{
    ULONG i;

    for (i = 0; i < Compiler->StringCount; i++)
    {
        if (Compiler->Strings[i].IsAutomatic && !strcmp(Compiler->Strings[i].Text, Text))
            return Compiler->Strings[i].Id;
    }
    return 0;
}

/* Records */

/** Windows reads fonts and the documentation strings from the string table. */
static
BOOLEAN
IsStringTableValue(
    _In_ PCPROPERTY Property)
{
    if (Property->Reference == ReferenceString)
        return TRUE;
    if (Property->Type == TYPE_FONT)
        return !IsInlineFont(Property->Text);
    return Property->Type == TYPE_STRING && Property->Symbol >= SYMBOL_DISPLAYNAME &&
           Property->Symbol <= SYMBOL_DESCRIPTION;
}

static
VOID
AddRecord(
    _Inout_ PCOMPILER Compiler,
    _Inout_ PRECORD_LIST List,
    _In_ ULONG Class,
    _In_ PCPROPERTY Property)
{
    PRECORD Record;

    List->Items = GrowArray(List->Items, List->Count, &List->Capacity, sizeof(*List->Items));
    Record = &List->Items[List->Count];
    memset(Record, 0, sizeof(*Record));
    Record->Property = Property;
    Record->Class = Class;
    Record->Order = List->Count++;

    if (Property->Storyboard)
    {
        EncodeStoryboard(Property->Storyboard, &Record->Data);
        Record->Length = (ULONG)Record->Data.Size;
    }
    else if (Property->Reference == ReferenceImage || Property->Reference == ReferenceStream)
    {
        PFILE_ITEM Item = Property->ResourceId ?
                          FindFileById(Compiler, Property->Reference, Property->ResourceId) :
                          FindFile(Compiler, Property);

        Record->ResourceId = Item->Id;
        if (Property->Reference == ReferenceImage)
            Record->Length = IMAGE_RECORD_LENGTH;
        else if (Property->Type == TYPE_DISKSTREAM)
            Record->Length = STREAM_RECORD_LENGTH;
        else
            Record->Length = (ULONG)Item->Data.Size;
    }
    else if (IsStringTableValue(Property))
    {
        Record->Length = GetResourceLength(Property->Symbol, Property->Type, Property->Text);
        if (!Record->Length)
            Fail(&Property->Where, "%s values cannot live in the string table", GetTypeName(Property->Type));
        Record->ResourceId = UseString(Compiler, Property);
        if (!Record->ResourceId)
            Record->AutoText = Property->Text;
    }
    else
    {
        if (IsImageSymbol(Property->Symbol) && Property->Type == TYPE_FILENAME)
            Fail(&Property->Where, "%s needs an image", GetSymbolName(Property->Symbol));
        EncodeValue(Property, &Record->Data);
        Record->Length = (ULONG)Record->Data.Size;
    }
}

static
int
CompareRecords(
    const VOID *First,
    const VOID *Second)
{
    const RECORD *A = First;
    const RECORD *B = Second;

    if (A->Class != B->Class)
        return A->Class < B->Class ? -1 : 1;
    if (A->Property->Part != B->Property->Part)
        return A->Property->Part < B->Property->Part ? -1 : 1;
    if (A->Property->State != B->Property->State)
        return A->Property->State < B->Property->State ? -1 : 1;
    if (A->Property->Symbol != B->Property->Symbol)
        return A->Property->Symbol < B->Property->Symbol ? -1 : 1;
    return A->Order < B->Order ? -1 : A->Order > B->Order;
}

static
VOID
PackRecords(
    _In_ const COMPILER *Compiler,
    _Inout_ PRECORD_LIST List,
    _Inout_ PBUFFER Data)
{
    ULONG i;

    qsort(List->Items, List->Count, sizeof(*List->Items), CompareRecords);
    for (i = 0; i < List->Count; i++)
    {
        PRECORD Record = &List->Items[i];

        if (Record->AutoText)
            Record->ResourceId = FindAutomaticString(Compiler, Record->AutoText);
        AppendUlong(Data, (ULONG)Record->Property->Symbol);
        AppendUlong(Data, (ULONG)Record->Property->Type);
        AppendUlong(Data, Record->Class);
        AppendUlong(Data, (ULONG)Record->Property->Part);
        AppendUlong(Data, (ULONG)Record->Property->State);
        AppendUlong(Data, Record->ResourceId);
        AppendUlong(Data, 0);
        AppendUlong(Data, Record->Length);
        AppendBytes(Data, Record->Data.Data, Record->Data.Size);
        PadBuffer(Data, 8);
    }
}

/* Class map */

typedef enum _CLASS_GROUP
{
    GroupSpecial,       /**< globals, then sysmetrics */
    GroupDesktop,
    GroupImmersive,
    GroupAnimation,
    GroupCount
} CLASS_GROUP;

static PCSTR const SpecialClasses[] = { "globals", "sysmetrics" };

/** Works out the group of a class and checks its contents. */
static
CLASS_GROUP
GetClassGroup(
    _In_ PCSTYLE Style,
    _In_ const STYLE_CLASS *Class)
{
    ULONG Animated = 0, Plain = 0;
    ULONG i, j;

    for (i = 0; i < Style->VariantCount; i++)
    {
        PCPROPERTY_LIST List = &Class->Properties[i];

        for (j = 0; j < List->Count; j++)
        {
            if (IsAnimationProperty(&List->Items[j]))
                Animated++;
            else
                Plain++;
        }
    }
    if (Animated && Plain)
        Fail(&Class->Where, "class %s mixes properties with animations", Class->Name);
    if (!Animated && !Plain)
        Fail(&Class->Where, "class %s has no properties, Windows would never list it", Class->Name);
    if (Style->Target < TARGET_WIN8 && (Animated || Class->IsImmersive))
        Fail(&Class->Where, "class %s needs Windows 8 or later", Class->Name);
    if (Animated)
    {
        if (Class->IsImmersive)
            Fail(&Class->Where, "animation class %s cannot be immersive", Class->Name);
        return GroupAnimation;
    }

    for (i = 0; i < Style->VariantCount; i++)
    {
        if (!Class->Properties[i].Count)
            Fail(&Class->Where, "class %s has no properties in variant %s", Class->Name, Style->Variants[i].Name);
    }
    for (i = 0; i < ARRAYSIZE(SpecialClasses); i++)
    {
        if (!CompareNoCase(Class->Name, SpecialClasses[i]))
            return GroupSpecial;
    }
    return Class->IsImmersive ? GroupImmersive : GroupDesktop;
}

/** Orders the class map: root entries, globals, sysmetrics, desktop, immersive and animation classes. */
static
VOID
BuildClassMap(
    _Inout_ PCOMPILER Compiler)
{
    PCSTYLE Style = Compiler->Style;
    ULONG Counts[GroupCount] = { 0 };
    CLASS_GROUP *Groups = Allocate((Style->ClassCount + 1) * sizeof(*Groups));
    ULONG Position = 0, Group, i, j;

    AddString(&Compiler->ClassMap, ROOT_CLASS);
    for (i = 0; i < Style->Sizes.Count; i++)
        AddString(&Compiler->ClassMap, FormatString("%s%s", SIZE_PREFIX, Style->Sizes.Items[i]));
    for (i = 0; i < Style->Colors.Count; i++)
        AddString(&Compiler->ClassMap, FormatString("%s%s", COLOR_PREFIX, Style->Colors.Items[i]));
    Compiler->RootCount = Compiler->ClassMap.Count;
    for (i = 1; i < Compiler->RootCount; i++)
    {
        for (j = 0; j < i; j++)
        {
            if (!CompareNoCase(Compiler->ClassMap.Items[i], Compiler->ClassMap.Items[j]))
                Fail(NULL, "%s is listed twice", Compiler->ClassMap.Items[i]);
        }
    }

    Compiler->Order = Allocate((Style->ClassCount + 1) * sizeof(*Compiler->Order));
    for (i = 0; i < Style->ClassCount; i++)
    {
        Groups[i] = GetClassGroup(Style, &Style->Classes[i]);
        Counts[Groups[i]]++;
    }
    for (i = 0; i < ARRAYSIZE(SpecialClasses); i++)
    {
        const STYLE_CLASS *Class = FindClass(Style, SpecialClasses[i]);

        if (Class)
            Compiler->Order[Position++] = Class;
    }
    for (Group = GroupDesktop; Group < GroupCount; Group++)
    {
        for (i = 0; i < Style->ClassCount; i++)
        {
            if (Groups[i] == (CLASS_GROUP)Group)
                Compiler->Order[Position++] = &Style->Classes[i];
        }
    }
    for (i = 0; i < Style->ClassCount; i++)
        AddString(&Compiler->ClassMap, Compiler->Order[i]->Name);
    Compiler->SpecialCount = Counts[GroupSpecial];
    Compiler->DesktopCount = Counts[GroupDesktop];
    Compiler->ImmersiveCount = Counts[GroupImmersive];
    Compiler->AnimationCount = Counts[GroupAnimation];
    if (Compiler->ClassMap.Count > MAX_ID)
        Fail(NULL, "too many classes");
}

static
ULONG
FindInClassMap(
    _In_ const COMPILER *Compiler,
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < Compiler->ClassMap.Count; i++)
    {
        if (!CompareNoCase(Compiler->ClassMap.Items[i], Name))
            return i;
    }
    return (ULONG)-1;
}

/** Writes the base class map: an index for each class after the root entries, -1 without a base. */
static
VOID
BuildBaseMap(
    _In_ const COMPILER *Compiler,
    _Inout_ PBUFFER Data)
{
    ULONG DataCount = Compiler->Style->ClassCount - Compiler->AnimationCount;
    ULONG i;

    AppendUlong(Data, Compiler->Style->ClassCount);
    for (i = 0; i < Compiler->Style->ClassCount; i++)
    {
        const STYLE_CLASS *Class = Compiler->Order[i];
        ULONG Base = (ULONG)-1;

        if (Class->Base)
        {
            Base = FindInClassMap(Compiler, Class->Base);
            if (Base == (ULONG)-1 || Base < Compiler->RootCount || Base - Compiler->RootCount >= DataCount)
                Fail(&Class->Where, "base class %s is not a class with properties", Class->Base);
            Base -= Compiler->RootCount;
            if (Base == i)
                Fail(&Class->Where, "class %s is its own base", Class->Name);
        }
        AppendUlong(Data, Base);
    }
}

static
VOID
BuildVariantMap(
    _In_ PCSTYLE Style,
    _Inout_ PBUFFER Data)
{
    ULONG i, j;

    for (i = 0; i < Style->VariantCount; i++)
    {
        PCSTR const Texts[] = { Style->Variants[i].Name, Style->Variants[i].Size, Style->Variants[i].Color };

        for (j = 0; j < ARRAYSIZE(Texts); j++)
        {
            BUFFER Text = { 0 };

            AppendUlong(Data, AppendUtf16Z(&Text, Texts[j]));
            PadBuffer(&Text, 8);
            AppendBytes(Data, Text.Data, Text.Size);
        }
    }
}

static
VOID
AddClassRange(
    _Inout_ PRESOURCE_SET Resources,
    _In_ ULONG Range,
    _In_ ULONG First,
    _In_ ULONG Count)
{
    PBUFFER Data = &AddResource(Resources, RangeNames[Range], 0, NULL, 1)->Data;

    AppendUshort(Data, (USHORT)First);
    AppendUshort(Data, (USHORT)Count);
}

/** Adds the maps that list the classes. */
static
VOID
AddClassResources(
    _In_ const COMPILER *Compiler,
    _Inout_ PRESOURCE_SET Resources)
{
    PBUFFER Data = &AddResource(Resources, "CMAP", 0, "CMAP", 0)->Data;
    ULONG First, i;

    for (i = 0; i < Compiler->ClassMap.Count; i++)
    {
        AppendUtf16Z(Data, Compiler->ClassMap.Items[i]);
        PadBuffer(Data, 8);
    }
    BuildBaseMap(Compiler, &AddResource(Resources, "BCMAP", 0, "BCMAP", 0)->Data);
    BuildVariantMap(Compiler->Style, &AddResource(Resources, "VMAP", 0, "VMAP", 0)->Data);

    if (!Compiler->Style->HasClassRanges)
        return;
    First = Compiler->RootCount + Compiler->SpecialCount;
    AddClassRange(Resources, RANGE_DESKTOP, First, Compiler->DesktopCount);
    First += Compiler->DesktopCount;
    AddClassRange(Resources, RANGE_IMMERSIVE, First, Compiler->ImmersiveCount);
    First += Compiler->ImmersiveCount;
    AddClassRange(Resources, RANGE_PVL, First, Compiler->AnimationCount);
}

/** Turns the timing functions and storyboards into the animation map. */
static
VOID
CollectAnimations(
    _Inout_ PCOMPILER Compiler,
    _Inout_ PRECORD_LIST List)
{
    ULONG First = Compiler->Style->ClassCount - Compiler->AnimationCount;
    ULONG i, j;

    for (i = First; i < Compiler->Style->ClassCount; i++)
    {
        /* The animation map has no variants; the readers fill every variant from the same elements */
        PCPROPERTY_LIST Properties = &Compiler->Order[i]->Properties[0];

        if (!Properties->Count)
            Fail(&Compiler->Order[i]->Where, "animation class %s has to be in the first variant", Compiler->Order[i]->Name);
        for (j = 0; j < Properties->Count; j++)
        {
            PCPROPERTY Property = &Properties->Items[j];
            PCPROPERTY Other = FindStyleProperty(Properties, Property->Part, Property->State,
                                                 Property->Symbol == SYMBOL_ANIMATION ? SYMBOL_TIMINGFUNCTION :
                                                                                        SYMBOL_ANIMATION);

            if (Other || FindStyleProperty(Properties, Property->Part, Property->State, Property->Symbol) != Property)
            {
                Fail(&Property->Where, "second animation for part %d state %d", (int)Property->Part,
                     (int)Property->State);
            }
            AddRecord(Compiler, List, Compiler->RootCount + i, Property);
        }
    }
}

/**
 * Compiles a style into the resources of the version 4 format.
 *
 * @param Style      Style with its atlases built.
 * @param Resources  Receives the resources.
 */
VOID
CompileStyle(
    _In_ PCSTYLE Style,
    _Out_ PRESOURCE_SET Resources)
{
    COMPILER Compiler = { 0 };
    PRECORD_LIST Variants = Allocate(Style->VariantCount * sizeof(*Variants));
    RECORD_LIST Root = { 0 }, Animations = { 0 };
    ULONG i, j, k;

    memset(Resources, 0, sizeof(*Resources));
    Resources->Language = Style->Language;
    Resources->Version = Style->Version;
    Compiler.Style = Style;
    BuildClassMap(&Compiler);
    CollectFiles(&Compiler);

    for (i = 0; i < Style->VariantCount; i++)
    {
        for (j = 0; j < Style->ClassCount - Compiler.AnimationCount; j++)
        {
            PCPROPERTY_LIST List = &Compiler.Order[j]->Properties[i];

            for (k = 0; k < List->Count; k++)
                AddRecord(&Compiler, &Variants[i], Compiler.RootCount + j, &List->Items[k]);
        }
    }
    for (i = 0; i < Style->DocumentCount; i++)
    {
        const STYLE_DOCUMENT *Document = &Style->Documents[i];
        ULONG Class = FindInClassMap(&Compiler, Document->ClassName);

        if (Class >= Compiler.RootCount)
            Fail(NULL, "%s is not a size or color of the style", Document->ClassName);
        for (j = 0; j < Document->Properties.Count; j++)
        {
            PCPROPERTY Property = &Document->Properties.Items[j];

            if (FindStyleProperty(&Document->Properties, 0, 0, Property->Symbol) != Property)
                Fail(&Property->Where, "%s is given twice", GetSymbolName(Property->Symbol));
            AddRecord(&Compiler, &Root, Class, Property);
        }
    }
    CollectAnimations(&Compiler, &Animations);
    AssignStringIds(&Compiler);

    AppendUshort(&AddResource(Resources, "PACKTHEM_VERSION", 0, NULL, 1)->Data, FORMAT_VERSION);
    AddClassResources(&Compiler, Resources);
    for (i = 0; i < Style->VariantCount; i++)
        PackRecords(&Compiler, &Variants[i], &AddResource(Resources, "VARIANT", 0, Style->Variants[i].Name, 0)->Data);
    if (Style->DocumentCount)
        PackRecords(&Compiler, &Root, &AddResource(Resources, "RMAP", 0, "RMAP", 0)->Data);
    if (Compiler.AnimationCount)
        PackRecords(&Compiler, &Animations, &AddResource(Resources, "AMAP", 0, "AMAP", 0)->Data);
    if (Style->HasColorDepth)
        AppendUshort(&AddResource(Resources, "MINCOLORDEPTH", 0, NULL, 1)->Data, (USHORT)Style->ColorDepth);
    for (i = 0; i < Compiler.StringCount; i++)
        AddTableString(Resources, Compiler.Strings[i].Id, Compiler.Strings[i].Text);
    for (i = 0; i < Compiler.FileCount; i++)
    {
        PFILE_ITEM Item = &Compiler.Files[i];

        AddResource(Resources, Item->Kind == ReferenceImage ? "IMAGE" : "STREAM", 0, NULL, Item->Id)->Data = Item->Data;
    }
}
