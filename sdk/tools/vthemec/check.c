/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: checks a compiled style and compares two of them
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define ANY_LENGTH          ((ULONG)-1)
#define MAX_SHOWN_RECORDS   10

/** Where Windows loads a value from when its record names a resource. */
typedef enum _LOADER_KIND
{
    LoaderNone,
    LoaderImage,
    LoaderStream,
    LoaderString
} LOADER_KIND;

typedef struct _TYPE_RULE
{
    LONG Symbol;                /**< 0 for every other symbol of the type */
    LONG Type;
    ULONG Length;
    LOADER_KIND Loader;
} TYPE_RULE;

/** Record lengths and loaders of uxtheme's property map. */
static const TYPE_RULE TypeRules[] =
{
    { SYMBOL_ATLASINPUTIMAGE, TYPE_STRING, 16, LoaderString },
    { SYMBOL_ANIMATION, TYPE_STORYBOARD, ANY_LENGTH, LoaderNone },
    { SYMBOL_TIMINGFUNCTION, TYPE_CUBICBEZIER, ANY_LENGTH, LoaderNone },
    { 0, TYPE_ENUM, 4, LoaderString },
    { 0, TYPE_STRING, ANY_LENGTH, LoaderString },
    { 0, TYPE_INT, 4, LoaderString },
    { 0, TYPE_BOOL, 4, LoaderString },
    { 0, TYPE_COLOR, 4, LoaderString },
    { 0, TYPE_MARGINS, 16, LoaderString },
    { 0, TYPE_FILENAME, ANY_LENGTH, LoaderString },
    { 0, TYPE_SIZE, 4, LoaderString },
    { 0, TYPE_POSITION, 8, LoaderString },
    { 0, TYPE_RECT, 16, LoaderString },
    { 0, TYPE_FONT, LOGFONT_SIZE, LoaderString },
    { 0, TYPE_INTLIST, ANY_LENGTH, LoaderString },
    { 0, TYPE_DISKSTREAM, ANY_LENGTH, LoaderStream },
    { 0, TYPE_STREAM, ANY_LENGTH, LoaderStream },
    { 0, TYPE_SIMPLIFIEDIMAGETYPE, ANY_LENGTH, LoaderNone },
    { 0, TYPE_HCCOLOR, 4, LoaderNone },
    { 0, TYPE_BITMAPIMAGETYPE, 16, LoaderImage },
    { 0, TYPE_COMPOSEDIMAGETYPE, 16, LoaderImage },
    { 0, TYPE_FLOAT, 4, LoaderNone },
    { 0, TYPE_FLOATLIST, ANY_LENGTH, LoaderNone },
};

static const TYPE_RULE ImageRule = { 0, TYPE_FILENAME, 16, LoaderImage };

typedef struct _CHECKER
{
    PCCOMPILED_STYLE Compiled;
    ULONG ErrorCount;
} CHECKER, *PCHECKER;

static
const TYPE_RULE *
FindTypeRule(
    _In_ PCRECORD_VIEW Record)
{
    ULONG i;

    if (Record->Type == TYPE_FILENAME && IsImageSymbol(Record->Symbol))
        return &ImageRule;
    for (i = 0; i < ARRAYSIZE(TypeRules); i++)
    {
        if (TypeRules[i].Type == Record->Type && (!TypeRules[i].Symbol || TypeRules[i].Symbol == Record->Symbol))
            return &TypeRules[i];
    }
    return NULL;
}

static
VOID
ReportRecord(
    _Inout_ PCHECKER Checker,
    _In_z_ PCSTR MapName,
    _In_ PCRECORD_VIEW Record,
    _In_z_ PCSTR Problem)
{
    PCSTRING_LIST Names = &Checker->Compiled->ClassNames;

    Checker->ErrorCount++;
    printf("error: %s class %s part %d state %d %s: %s\n", MapName,
           (ULONG)Record->Class < Names->Count ? Names->Items[Record->Class] : "?", (int)Record->Part,
           (int)Record->State, GetSymbolName(Record->Symbol), Problem);
}

static
VOID
Report(
    _Inout_ PCHECKER Checker,
    _In_z_ PCSTR Problem)
{
    Checker->ErrorCount++;
    printf("error: %s\n", Problem);
}

/** Checks the type, length, data and resource of one record. */
static
VOID
CheckRecord(
    _Inout_ PCHECKER Checker,
    _In_z_ PCSTR MapName,
    _In_ PCRECORD_VIEW Record)
{
    PCMODULE Module = Checker->Compiled->Module;
    const TYPE_RULE *Rule = FindTypeRule(Record);
    PCSTR Problem = NULL;
    PSTR Text;

    if ((ULONG)Record->Class >= Checker->Compiled->ClassNames.Count)
    {
        ReportRecord(Checker, MapName, Record, "class outside the class map");
        return;
    }
    if (!Rule)
    {
        ReportRecord(Checker, MapName, Record, FormatString("type %d is unknown", (int)Record->Type));
        return;
    }
    if (Rule->Length != ANY_LENGTH && (Record->ResourceId || Rule->Loader != LoaderString || Rule->Symbol == 0) &&
        Record->Length != Rule->Length)
    {
        Problem = FormatString("%u bytes instead of %u", (unsigned int)Record->Length, (unsigned int)Rule->Length);
    }
    else if (!Record->ResourceId)
    {
        if (Record->Symbol != SYMBOL_ANIMATION && Record->Symbol != SYMBOL_TIMINGFUNCTION)
            Problem = DecodeValue(Record, &Text);
    }
    else if (Rule->Loader == LoaderNone)
    {
        Problem = "Windows cannot load this type from a resource";
    }
    else if (Rule->Loader == LoaderString)
    {
        if (!GetStyleString(Checker->Compiled, Record->ResourceId))
            Problem = FormatString("string %u is missing", (unsigned int)Record->ResourceId);
    }
    else
    {
        PCSTR TypeName = Rule->Loader == LoaderImage ? "IMAGE" : "STREAM";

        if (!FindModuleResource(Module, TypeName, 0, NULL, Record->ResourceId))
            Problem = FormatString("%s %u is missing", TypeName, (unsigned int)Record->ResourceId);
    }
    if (Problem)
        ReportRecord(Checker, MapName, Record, Problem);
}

/** Checks that uxtheme can decode every image: PNG, or BMP with 24 or 32 bits. */
static
VOID
CheckImages(
    _Inout_ PCHECKER Checker)
{
    static const UCHAR Signature[] = { 0x89, 'P', 'N', 'G' };
    PCMODULE Module = Checker->Compiled->Module;
    ULONG i;

    for (i = 0; i < Module->ResourceCount; i++)
    {
        PCMODULE_RESOURCE Resource = &Module->Resources[i];
        const UCHAR *Data = Resource->Data;

        if (!Resource->TypeName || CompareNoCase(Resource->TypeName, "IMAGE"))
            continue;
        if (Resource->Size >= sizeof(Signature) && !memcmp(Data, Signature, sizeof(Signature)))
            continue;
        if (Resource->Size > 54 && !memcmp(Data, "BM", 2) && (LoadUshort(Data + 28) == 24 || LoadUshort(Data + 28) == 32))
            continue;
        /*Report(Checker, FormatString("IMAGE %u is not a PNG, or a BMP with 24 or 32 bits per pixel",
                                     (unsigned int)Resource->NameId));*/
    }
}

static
int
CompareSlots(
    _In_ PCRECORD_VIEW First,
    _In_ PCRECORD_VIEW Second)
{
    LONG const Left[] = { First->Class, First->Part, First->State, First->Symbol };
    LONG const Right[] = { Second->Class, Second->Part, Second->State, Second->Symbol };
    ULONG i;

    for (i = 0; i < ARRAYSIZE(Left); i++)
    {
        if (Left[i] != Right[i])
            return Left[i] < Right[i] ? -1 : 1;
    }
    return 0;
}

/** Checks the records of a variant and returns how many classes they cover. */
static
ULONG
CheckVariant(
    _Inout_ PCHECKER Checker,
    _In_ ULONG Variant)
{
    PCRECORD_MAP Map = &Checker->Compiled->VariantMaps[Variant];
    PSTR MapName = FormatString("VARIANT %s", Checker->Compiled->Variants[Variant].Name);
    ULONG ClassCount = 0, i;

    for (i = 0; i < Map->Count; i++)
    {
        PCRECORD_VIEW Record = &Map->Records[i];
        int Order = i ? CompareSlots(Record - 1, Record) : -1;

        CheckRecord(Checker, MapName, Record);
        if (Order > 0)
            ReportRecord(Checker, MapName, Record, "record is out of order");
        if (!Order)
        {
            printf("note: %s class %s part %d state %d sets %s twice\n", MapName,
                   (ULONG)Record->Class < Checker->Compiled->ClassNames.Count ?
                   Checker->Compiled->ClassNames.Items[Record->Class] : "?",
                   (int)Record->Part, (int)Record->State, GetSymbolName(Record->Symbol));
        }
        if (!i || Record->Class != Record[-1].Class)
        {
            /* Windows numbers the classes in the order it loads them, BCMAP depends on that */
            if ((ULONG)Record->Class != Checker->Compiled->RootCount + ClassCount)
                ReportRecord(Checker, MapName, Record, "the classes do not follow the class map without gaps");
            ClassCount++;
        }
    }
    return ClassCount;
}

static
VOID
CheckAnimations(
    _Inout_ PCHECKER Checker)
{
    PCRECORD_MAP Map = &Checker->Compiled->Animations;
    ULONG i, j, k;

    for (i = 0; i < Map->Count; i++)
    {
        PCRECORD_VIEW Record = &Map->Records[i];
        PSTORYBOARD Storyboard;
        PCSTR Problem = NULL;
        PSTR Text;

        CheckRecord(Checker, "AMAP", Record);
        if (Record->ResourceId)
            continue;
        if (Record->Symbol == SYMBOL_TIMINGFUNCTION)
        {
            Problem = DecodeTimingFunction(Record, &Text);
        }
        else if (Record->Symbol == SYMBOL_ANIMATION)
        {
            Problem = DecodeStoryboard(Record, &Storyboard);
            for (j = 0; !Problem && j < Storyboard->TransformCount; j++)
            {
                for (k = 0; k < Map->Count; k++)
                {
                    if (Map->Records[k].Symbol == SYMBOL_TIMINGFUNCTION &&
                        (ULONG)Map->Records[k].Part == Storyboard->Transforms[j].Timing)
                    {
                        break;
                    }
                }
                if (k == Map->Count)
                {
                    Problem = FormatString("timing function %u is not defined",
                                           (unsigned int)Storyboard->Transforms[j].Timing);
                }
            }
        }
        if (Problem)
            ReportRecord(Checker, "AMAP", Record, Problem);
    }
}

/**
 * Walks a style the way uxtheme loads it and prints what would go wrong.
 *
 * @return The number of errors.
 */
ULONG
CheckStyle(
    _In_ PCCOMPILED_STYLE Compiled)
{
    CHECKER Checker = { 0 };
    ULONG NameCount = Compiled->ClassNames.Count;
    ULONG ClassCount = 0, i;

    Checker.Compiled = Compiled;
    for (i = 0; i < Compiled->VariantCount; i++)
    {
        ULONG Count = CheckVariant(&Checker, i);

        if (i && Count != ClassCount)
            Report(&Checker, FormatString("variant %s has %u classes instead of %u", Compiled->Variants[i].Name,
                                          (unsigned int)Count, (unsigned int)ClassCount));
        ClassCount = i ? ClassCount : Count;
    }
    for (i = 0; i < Compiled->Root.Count; i++)
    {
        PCRECORD_VIEW Record = &Compiled->Root.Records[i];

        CheckRecord(&Checker, "RMAP", Record);
        if ((ULONG)Record->Class >= Compiled->RootCount)
            ReportRecord(&Checker, "RMAP", Record, "class is not a documentation, size or color entry");
    }
    CheckAnimations(&Checker);
    CheckImages(&Checker);

    if (!Compiled->HasBases)
        printf("note: the style has no BCMAP\n");
    else if (Compiled->BaseCount != NameCount - Compiled->RootCount)
        Report(&Checker, "BCMAP does not have one entry per class");
    for (i = 0; i < Compiled->BaseCount; i++)
    {
        if (Compiled->Bases[i] != -1 && (ULONG)Compiled->Bases[i] >= ClassCount)
            Report(&Checker, FormatString("BCMAP entry %u is %d", (unsigned int)i, (int)Compiled->Bases[i]));
    }
    for (i = 0; i < RANGE_COUNT; i++)
    {
        if ((ULONG)Compiled->Ranges[i].First + Compiled->Ranges[i].Count > NameCount)
            Report(&Checker, FormatString("%s passes the end of the class map", RangeNames[i]));
    }
    printf("%s: %u class map entries, %u classes with properties, %u errors\n", Compiled->Path,
           (unsigned int)NameCount, (unsigned int)ClassCount, (unsigned int)Checker.ErrorCount);
    return Checker.ErrorCount;
}

/* Comparing */

static
BOOLEAN
IsSameText(
    _In_opt_z_ PCSTR First,
    _In_opt_z_ PCSTR Second)
{
    if (!First || !Second)
        return First == Second;
    return !strcmp(First, Second);
}

static
PSTR
DescribeRecord(
    _In_ PCCOMPILED_STYLE Compiled,
    _In_ PCRECORD_VIEW Record)
{
    PSTR Text = NULL;

    if (Record->ResourceId)
        Text = GetStyleString(Compiled, Record->ResourceId);
    else if (DecodeValue(Record, &Text))
        Text = NULL;
    return FormatString("%s.%d.%d %s (%s) id %u, %u bytes: %s",
                        (ULONG)Record->Class < Compiled->ClassNames.Count ?
                        Compiled->ClassNames.Items[Record->Class] : "?",
                        (int)Record->Part, (int)Record->State, GetSymbolName(Record->Symbol),
                        GetTypeName(Record->Type), (unsigned int)Record->ResourceId, (unsigned int)Record->Length,
                        Text ? Text : "-");
}

static
BOOLEAN
IsSameRecord(
    _In_ PCCOMPILED_STYLE First,
    _In_ PCRECORD_VIEW A,
    _In_ PCCOMPILED_STYLE Second,
    _In_ PCRECORD_VIEW B)
{
    if (CompareSlots(A, B) || A->Type != B->Type || A->ResourceId != B->ResourceId || A->Length != B->Length)
        return FALSE;
    if (!A->ResourceId)
        return !memcmp(A->Data, B->Data, A->Length);
    /* Images and streams are compared on their own */
    return IsSameText(GetStyleString(First, A->ResourceId), GetStyleString(Second, B->ResourceId));
}

static
ULONG
CompareMaps(
    _In_z_ PCSTR MapName,
    _In_ PCCOMPILED_STYLE First,
    _In_ PCRECORD_MAP A,
    _In_ PCCOMPILED_STYLE Second,
    _In_ PCRECORD_MAP B)
{
    ULONG Count = A->Count > B->Count ? A->Count : B->Count;
    ULONG Different = 0, i;

    if (A->IsPresent != B->IsPresent)
    {
        printf("%s is only in one style\n", MapName);
        return 1;
    }
    for (i = 0; i < Count; i++)
    {
        if (i < A->Count && i < B->Count && IsSameRecord(First, &A->Records[i], Second, &B->Records[i]))
            continue;
        if (++Different > MAX_SHOWN_RECORDS)
            continue;
        printf("%s record %u:\n  %s\n  %s\n", MapName, (unsigned int)i,
               i < A->Count ? DescribeRecord(First, &A->Records[i]) : "missing",
               i < B->Count ? DescribeRecord(Second, &B->Records[i]) : "missing");
    }
    if (Different)
    {
        printf("%s: %u records differ, %u and %u in total\n", MapName, (unsigned int)Different,
               (unsigned int)A->Count, (unsigned int)B->Count);
    }
    return Different;
}

/** Compares the resources that are not records or strings, one way. */
static
ULONG
CompareResourceData(
    _In_ PCCOMPILED_STYLE First,
    _In_ PCCOMPILED_STYLE Second,
    _In_ BOOLEAN IsReverse)
{
    ULONG Different = 0, i;

    for (i = 0; i < First->Module->ResourceCount; i++)
    {
        PCMODULE_RESOURCE A = &First->Module->Resources[i];
        PCMODULE_RESOURCE B = FindModuleResource(Second->Module, A->TypeName, A->TypeId, A->Name, A->NameId);
        PSTR Name = FormatString("%s %s", A->TypeName ? A->TypeName : FormatString("type %u", (unsigned int)A->TypeId),
                                 A->Name ? A->Name : FormatString("%u", (unsigned int)A->NameId));

        /* Strings can live in the style or its .mui file, the records compare what they load */
        if (!A->TypeName && A->TypeId == RESOURCE_STRING)
            continue;
        if (!B)
        {
            Different++;
            printf("%s is only in %s\n", Name, First->Path);
        }
        else if (!IsReverse && A->TypeId == RESOURCE_VERSION && A->Size > 2 && B->Size > 2)
        {
            ULONG Length = LoadUshort(A->Data);

            if (Length != LoadUshort(B->Data) || Length > A->Size || Length > B->Size ||
                memcmp(A->Data, B->Data, Length))
            {
                Different++;
                printf("the version information differs\n");
            }
        }
        else if (!IsReverse && (A->Size != B->Size || memcmp(A->Data, B->Data, A->Size)) &&
                 (!A->TypeName || (CompareNoCase(A->TypeName, "VARIANT") && CompareNoCase(A->TypeName, "RMAP") &&
                                   CompareNoCase(A->TypeName, "AMAP"))))
        {
            Different++;
            printf("%s differs\n", Name);
        }
    }
    return Different;
}

/**
 * Compares two styles record by record and prints the differences.
 *
 * @return The number of differences.
 */
ULONG
CompareStyles(
    _In_ PCCOMPILED_STYLE First,
    _In_ PCCOMPILED_STYLE Second)
{
    ULONG Different, i, j;

    Different = CompareResourceData(First, Second, FALSE) + CompareResourceData(Second, First, TRUE);
    for (i = 0; i < First->VariantCount; i++)
    {
        for (j = 0; j < Second->VariantCount; j++)
        {
            if (!CompareNoCase(First->Variants[i].Name, Second->Variants[j].Name))
            {
                Different += CompareMaps(FormatString("VARIANT %s", First->Variants[i].Name), First,
                                         &First->VariantMaps[i], Second, &Second->VariantMaps[j]);
            }
        }
    }
    Different += CompareMaps("RMAP", First, &First->Root, Second, &Second->Root);
    Different += CompareMaps("AMAP", First, &First->Animations, Second, &Second->Animations);
    printf("%u differences\n", (unsigned int)Different);
    return Different;
}
