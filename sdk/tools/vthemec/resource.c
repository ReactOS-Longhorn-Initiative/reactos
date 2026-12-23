/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: resource list, string table and version resource
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

/** Adds an empty resource and returns it, valid until the next call. */
_Ret_notnull_
PRESOURCE
AddResource(
    _Inout_ PRESOURCE_SET Set,
    _In_opt_z_ PCSTR TypeName,
    _In_ ULONG TypeId,
    _In_opt_z_ PCSTR Name,
    _In_ ULONG NameId)
{
    PRESOURCE Resource;

    Set->Items = GrowArray(Set->Items, Set->Count, &Set->Capacity, sizeof(*Set->Items));
    Resource = &Set->Items[Set->Count++];
    memset(Resource, 0, sizeof(*Resource));
    Resource->TypeName = TypeName;
    Resource->TypeId = TypeId;
    Resource->Name = Name;
    Resource->NameId = NameId;
    return Resource;
}

VOID
AddTableString(
    _Inout_ PRESOURCE_SET Set,
    _In_ ULONG Id,
    _In_z_ PCSTR Text)
{
    Set->Strings = GrowArray(Set->Strings, Set->StringCount, &Set->StringCapacity, sizeof(*Set->Strings));
    Set->Strings[Set->StringCount].Id = Id;
    Set->Strings[Set->StringCount++].Text = Text;
}

static
int
CompareStrings(
    const VOID *First,
    const VOID *Second)
{
    const TABLE_STRING *A = First;
    const TABLE_STRING *B = Second;

    return A->Id < B->Id ? -1 : A->Id > B->Id;
}

/** Sorts the strings and packs them into blocks of 16. */
VOID
BuildStringTable(
    _Inout_ PRESOURCE_SET Set)
{
    ULONG i = 0, Slot;

    if (!Set->StringCount)
        return;
    qsort(Set->Strings, Set->StringCount, sizeof(*Set->Strings), CompareStrings);
    while (i < Set->StringCount)
    {
        ULONG Block = Set->Strings[i].Id >> 4;
        PBUFFER Data = &AddResource(Set, NULL, RESOURCE_STRING, NULL, Block + 1)->Data;

        if (Block > 0xFFF)
            Fail(NULL, "string id %u is out of range", (unsigned int)Set->Strings[i].Id);
        for (Slot = 0; Slot < 16; Slot++)
        {
            SIZE_T Start = Data->Size;

            AppendUshort(Data, 0);
            if (i < Set->StringCount && Set->Strings[i].Id == (Block << 4) + Slot)
            {
                ULONG Length = AppendUtf16(Data, Set->Strings[i].Text);

                if (Length > 0xFFFF)
                    Fail(NULL, "string %u is too long", (unsigned int)Set->Strings[i].Id);
                StoreUshort(Data->Data + Start, (USHORT)Length);
                i++;
            }
        }
    }
}

/** Opens a version node and returns its position for CloseVersionNode. */
static
SIZE_T
OpenVersionNode(
    _Inout_ PBUFFER Data,
    _In_z_ PCSTR Key,
    _In_ ULONG ValueLength,
    _In_ BOOLEAN IsText)
{
    SIZE_T Start;

    PadBuffer(Data, 4);
    Start = Data->Size;
    AppendUshort(Data, 0);
    AppendUshort(Data, (USHORT)ValueLength);
    AppendUshort(Data, IsText);
    AppendUtf16Z(Data, Key);
    return Start;
}

/** Fills in the length of a node, which leaves out the padding after it. */
static
VOID
CloseVersionNode(
    _Inout_ PBUFFER Data,
    _In_ SIZE_T Start)
{
    if (Data->Size - Start > 0xFFFF)
        Fail(NULL, "the version resource is too long");
    StoreUshort(Data->Data + Start, (USHORT)(Data->Size - Start));
}

VOID
BuildVersionResource(
    _In_ PCVERSION_INFO Version,
    _Out_ PBUFFER Data)
{
    SIZE_T Root, Info, Block;
    ULONG i, j;

    memset(Data, 0, sizeof(*Data));
    Root = OpenVersionNode(Data, "VS_VERSION_INFO", 52, FALSE);
    PadBuffer(Data, 4);
    AppendUlong(Data, 0xFEEF04BD);
    AppendUlong(Data, 0x10000);
    AppendUlong(Data, ((ULONG)Version->FileVersion[0] << 16) | Version->FileVersion[1]);
    AppendUlong(Data, ((ULONG)Version->FileVersion[2] << 16) | Version->FileVersion[3]);
    AppendUlong(Data, ((ULONG)Version->ProductVersion[0] << 16) | Version->ProductVersion[1]);
    AppendUlong(Data, ((ULONG)Version->ProductVersion[2] << 16) | Version->ProductVersion[3]);
    AppendUlong(Data, Version->FileFlagsMask);
    AppendUlong(Data, Version->FileFlags);
    AppendUlong(Data, Version->FileOs);
    AppendUlong(Data, Version->FileType);
    AppendUlong(Data, Version->FileSubtype);
    AppendUlong(Data, (ULONG)(Version->FileDate >> 32));
    AppendUlong(Data, (ULONG)Version->FileDate);

    if (Version->BlockCount)
    {
        Info = OpenVersionNode(Data, "StringFileInfo", 0, TRUE);
        for (i = 0; i < Version->BlockCount; i++)
        {
            Block = OpenVersionNode(Data, Version->Blocks[i].Name, 0, TRUE);
            for (j = 0; j < Version->Blocks[i].Count; j++)
            {
                PCSTR Value = Version->Blocks[i].Strings[j].Value;
                BUFFER Text = { 0 };
                ULONG Length = AppendUtf16Z(&Text, Value);
                SIZE_T String = OpenVersionNode(Data, Version->Blocks[i].Strings[j].Name, Length, TRUE);

                PadBuffer(Data, 4);
                AppendBytes(Data, Text.Data, Text.Size);
                CloseVersionNode(Data, String);
            }
            CloseVersionNode(Data, Block);
        }
        CloseVersionNode(Data, Info);
    }
    if (Version->HasTranslation)
    {
        Info = OpenVersionNode(Data, "VarFileInfo", 0, TRUE);
        Block = OpenVersionNode(Data, "Translation", 2 * Version->TranslationCount, FALSE);
        PadBuffer(Data, 4);
        for (i = 0; i < Version->TranslationCount; i++)
            AppendUshort(Data, Version->Translations[i]);
        CloseVersionNode(Data, Block);
        CloseVersionNode(Data, Info);
    }
    CloseVersionNode(Data, Root);
}
