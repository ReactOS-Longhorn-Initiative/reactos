/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: reader of XML projects, the format of the SDK's AeroStyle.xml
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define MAX_INCLUDE_DEPTH   32
#define MAX_REFERENCE_DEPTH 32

/**
 * State of the reader.
 *
 * The project is walked once to collect its settings and variants, then once per variant with
 * VARIANT, SIZE and COLOR set to collect the classes.
 */
typedef struct _PROJECT_READER
{
    PSTYLE Style;
    VARIABLE_LIST Variables;
    BOOLEAN IsScan;
    ULONG Variant;
    PCXML_NODE *VariantNodes;
    ULONG IncludeDepth;
    PXML_NODE *Includes;
    ULONG IncludeCount;
    ULONG IncludeCapacity;
} PROJECT_READER, *PPROJECT_READER;

/** The class, part and state the reader is in. */
typedef struct _CLASS_SCOPE
{
    PSTYLE_CLASS Class;
    PCSCHEMA_CLASS Schema;
    LONG Part;
    LONG State;
} CLASS_SCOPE, *PCLASS_SCOPE;

/** Handles an element that is not a preprocessor directive. */
typedef
VOID
ELEMENT_HANDLER(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context);

static
VOID
WalkChildren(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Parent,
    _In_ ELEMENT_HANDLER *Handler,
    _Inout_opt_ PVOID Context);

/** Fails when an element has an attribute outside a list separated by spaces. */
static
VOID
CheckAttributes(
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Known)
{
    ULONG i;

    for (i = 0; i < Node->AttributeCount; i++)
    {
        PCSTR Name = Node->Attributes[i].Name;
        PCSTR Found = strstr(Known, Name);
        SIZE_T Length = strlen(Name);

        while (Found && ((Found != Known && Found[-1] != ' ') || (Found[Length] && Found[Length] != ' ')))
            Found = strstr(Found + 1, Name);
        if (!Found)
            Fail(&Node->Where, "element %s has no attribute %s", Node->Name, Name);
    }
}

/** Returns an attribute with its variables replaced, or NULL when it is missing. */
static
PSTR
GetExpandedAttribute(
    _In_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Name)
{
    PCSTR Value = GetAttribute(Node, Name);

    return Value ? ExpandVariables(&Reader->Variables, &Node->Where, Value, NULL) : NULL;
}

static
PSTR
GetRequiredAttribute(
    _In_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Name)
{
    PSTR Value = GetExpandedAttribute(Reader, Node, Name);

    if (!Value || !*Value)
        Fail(&Node->Where, "element %s needs the attribute %s", Node->Name, Name);
    return Value;
}

static
BOOLEAN
IsRootName(
    _In_z_ PCSTR Name)
{
    return !strcmp(Name, "visualstyle") || !strcmp(Name, "visualstyleguide");
}

static
VOID
ReadDefine(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node)
{
    PCSTR Value = GetAttribute(Node, "value");
    PCSTR Name = GetAttribute(Node, "name");
    BOOLEAN IsUndefined = FALSE;
    PSTR Expanded;

    CheckAttributes(Node, "name value");
    if (!Name || !*Name)
        Fail(&Node->Where, "define needs a name");
    if (!Value)
        Value = TrimCopy(Node->Text);
    Expanded = ExpandVariables(&Reader->Variables, &Node->Where, Value, Reader->IsScan ? &IsUndefined : NULL);
    /* The scan does not know the variant yet, so what depends on it stays undefined */
    SetVariable(&Reader->Variables, Name, IsUndefined ? NULL : Expanded, FALSE);
}

/** Reads another file in place. Paths inside it are relative to that file. */
static
VOID
ReadInclude(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_ ELEMENT_HANDLER *Handler,
    _Inout_opt_ PVOID Context)
{
    PXML_NODE Root = NULL;
    PCSTR File = GetAttribute(Node, "file");
    BOOLEAN IsUndefined = FALSE;
    PSTR Path;
    ULONG i;

    CheckAttributes(Node, "file");
    if (!File || !*File)
        Fail(&Node->Where, "include needs a file");
    Path = ExpandVariables(&Reader->Variables, &Node->Where, File, Reader->IsScan ? &IsUndefined : NULL);
    if (IsUndefined)
        return;
    Path = JoinPath(GetFolder(Node->Where.File), Path);

    for (i = 0; i < Reader->IncludeCount && !Root; i++)
    {
        if (!strcmp(Reader->Includes[i]->Where.File, Path))
            Root = Reader->Includes[i];
    }
    if (!Root)
    {
        BUFFER Buffer;

        if (!ReadWholeFile(Path, &Buffer))
            Fail(&Node->Where, "cannot read %s", Path);
        Root = ParseXml(Path);
        if (!IsRootName(Root->Name) && strcmp(Root->Name, "fragment"))
            Fail(&Root->Where, "the root of an included file is fragment or visualstyle, not %s", Root->Name);
        Reader->Includes = GrowArray(Reader->Includes, Reader->IncludeCount, &Reader->IncludeCapacity,
                                     sizeof(*Reader->Includes));
        Reader->Includes[Reader->IncludeCount++] = Root;
    }

    if (++Reader->IncludeDepth > MAX_INCLUDE_DEPTH)
        Fail(&Node->Where, "includes nest too deep, does %s include itself?", Path);
    WalkChildren(Reader, Root, Handler, Context);
    Reader->IncludeDepth -= 1;
}

/** Walks the children of an element, handling define, include, error and if chains on the way. */
static
VOID
WalkChildren(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Parent,
    _In_ ELEMENT_HANDLER *Handler,
    _Inout_opt_ PVOID Context)
{
    enum
    {
        ChainNone,      /* Not after an if */
        ChainOpen,      /* No branch was taken so far */
        ChainDone       /* A branch was taken, or the scan cannot tell */
    } Chain = ChainNone;
    PCXML_NODE Node;

    if (*TrimCopy(Parent->Text))
        Fail(&Parent->Where, "element %s holds text next to other elements", Parent->Name);

    for (Node = Parent->FirstChild; Node; Node = Node->Next)
    {
        BOOLEAN IsElseIf = !strcmp(Node->Name, "elseif");

        if (IsElseIf || !strcmp(Node->Name, "if"))
        {
            BOOLEAN IsUndefined = FALSE;
            PCSTR Test = GetAttribute(Node, "test");

            CheckAttributes(Node, "test");
            if (!Test)
                Fail(&Node->Where, "element %s needs a test", Node->Name);
            if (IsElseIf && Chain == ChainNone)
                Fail(&Node->Where, "elseif without an if before it");
            if (!IsElseIf)
                Chain = ChainOpen;
            if (Chain == ChainDone)
                continue;
            if (EvaluateCondition(&Reader->Variables, &Node->Where, Test, Reader->IsScan ? &IsUndefined : NULL) &&
                !IsUndefined)
            {
                WalkChildren(Reader, Node, Handler, Context);
                Chain = ChainDone;
            }
            if (IsUndefined)
                Chain = ChainDone;
            continue;
        }
        if (!strcmp(Node->Name, "else"))
        {
            CheckAttributes(Node, "");
            if (Chain == ChainNone)
                Fail(&Node->Where, "else without an if before it");
            if (Chain == ChainOpen)
                WalkChildren(Reader, Node, Handler, Context);
            Chain = ChainNone;
            continue;
        }

        Chain = ChainNone;
        if (!strcmp(Node->Name, "define"))
            ReadDefine(Reader, Node);
        else if (!strcmp(Node->Name, "include"))
            ReadInclude(Reader, Node, Handler, Context);
        else if (!strcmp(Node->Name, "error"))
            Fail(&Node->Where, "%s", TrimCopy(Node->Text));
        else
            Handler(Reader, Node, Context);
    }
}

/* Properties */

static
BOOLEAN
IsFileType(
    _In_ LONG Symbol,
    _In_ LONG Type,
    _Out_ REFERENCE_KIND *Reference)
{
    *Reference = ReferenceNone;
    /* TYPE_CUBICBEZIER has the value of TYPE_BITMAPIMAGETYPE */
    if (Symbol == SYMBOL_TIMINGFUNCTION)
        return FALSE;
    if ((Type == TYPE_FILENAME && IsImageSymbol(Symbol)) || Type == TYPE_BITMAPIMAGETYPE ||
        Type == TYPE_COMPOSEDIMAGETYPE)
    {
        *Reference = ReferenceImage;
    }
    else if (Type == TYPE_DISKSTREAM || Type == TYPE_STREAM)
    {
        *Reference = ReferenceStream;
    }
    return *Reference != ReferenceNone;
}

static
ULONG
ParseResourceId(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text)
{
    LONG Id = ParseInteger(Where, Text);

    if (Id <= 0 || Id > 0xFFFF)
        Fail(Where, "resource id %s is not 1 to 65535", Text);
    return (ULONG)Id;
}

static
ULONG
ReadNumberAttribute(
    _In_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Name,
    _In_ ULONG Default)
{
    PSTR Value = GetExpandedAttribute(Reader, Node, Name);

    return Value ? (ULONG)ParseInteger(&Node->Where, Value) : Default;
}

static
VOID
ReadTransform(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    PSTORYBOARD Storyboard = Context;
    PTRANSFORM Transforms = Allocate((Storyboard->TransformCount + 1) * sizeof(*Transforms));
    PTRANSFORM Transform = &Transforms[Storyboard->TransformCount];
    PSTR Flags = GetExpandedAttribute(Reader, Node, "flags");
    STRING_LIST Words;
    ULONG i;

    CheckAttributes(Node, "timing start duration flags");
    if (Storyboard->TransformCount)
        memcpy(Transforms, Storyboard->Transforms, Storyboard->TransformCount * sizeof(*Transforms));
    Storyboard->Transforms = Transforms;
    Storyboard->TransformCount++;

    Transform->Kind = FindTransformByName(Node->Name);
    if (!Transform->Kind)
        Fail(&Node->Where, "unknown transform %s", Node->Name);
    Transform->Timing = ReadNumberAttribute(Reader, Node, "timing", 0);
    Transform->Start = ReadNumberAttribute(Reader, Node, "start", 0);
    Transform->Duration = ReadNumberAttribute(Reader, Node, "duration", 0);
    if (Flags)
        Transform->Flags = ParseFlags(&Node->Where, Flags, TransformFlags);

    SplitValue(ExpandVariables(&Reader->Variables, &Node->Where, Node->Text, NULL), &Words);
    if (Words.Count > Transform->Kind->ValueCount)
    {
        Fail(&Node->Where, "%s takes %u values, not %u", Transform->Kind->Name,
             (unsigned int)Transform->Kind->ValueCount, (unsigned int)Words.Count);
    }
    for (i = 0; i < Words.Count; i++)
        Transform->Values[i] = ParseFloat(&Node->Where, Words.Items[i]);
}

static
PSTORYBOARD
ReadStoryboard(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node)
{
    PSTORYBOARD Storyboard = Allocate(sizeof(*Storyboard));
    PSTR Value;

    CheckAttributes(Node, "flags stagger zorder perspective property256 property257 reserved repeat");
    InitializeStoryboard(Storyboard);
    if ((Value = GetExpandedAttribute(Reader, Node, "flags")) != NULL)
        Storyboard->Flags = ParseFlags(&Node->Where, Value, StoryboardFlags);
    if ((Value = GetExpandedAttribute(Reader, Node, "stagger")) != NULL)
    {
        STRING_LIST Words;

        if (SplitValue(Value, &Words) != 3)
            Fail(&Node->Where, "stagger is a delay, a cap and a factor");
        Storyboard->StaggerDelay = (ULONG)ParseInteger(&Node->Where, Words.Items[0]);
        Storyboard->StaggerCap = (ULONG)ParseInteger(&Node->Where, Words.Items[1]);
        Storyboard->StaggerFactor = ParseFloat(&Node->Where, Words.Items[2]);
    }
    if ((Value = GetExpandedAttribute(Reader, Node, "perspective")) != NULL)
        Storyboard->Perspective = ParseFloat(&Node->Where, Value);
    Storyboard->ZOrder = (LONG)ReadNumberAttribute(Reader, Node, "zorder", (ULONG)Storyboard->ZOrder);
    Storyboard->Property256 = (LONG)ReadNumberAttribute(Reader, Node, "property256", (ULONG)Storyboard->Property256);
    Storyboard->Property257 = (LONG)ReadNumberAttribute(Reader, Node, "property257", (ULONG)Storyboard->Property257);
    Storyboard->Reserved = (LONG)ReadNumberAttribute(Reader, Node, "reserved", (ULONG)Storyboard->Reserved);
    WalkChildren(Reader, Node, ReadTransform, Storyboard);
    return Storyboard;
}

/** Works out the symbol and type of a property element. */
static
VOID
ReadSymbol(
    _In_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_ PPROPERTY Property)
{
    PCSCHEMA_PROPERTY Schema;
    PSTR TypeName = GetExpandedAttribute(Reader, Node, "type");

    if (!strcmp(Node->Name, "Property"))
    {
        Property->Symbol = ParseInteger(&Node->Where, GetRequiredAttribute(Reader, Node, "symbol"));
        Schema = FindProperty(Property->Symbol);
    }
    else
    {
        if (GetAttribute(Node, "symbol"))
            Fail(&Node->Where, "only the element Property takes a symbol");
        Schema = FindPropertyByName(Node->Name);
        if (!Schema)
            Fail(&Node->Where, "unknown property %s", Node->Name);
        Property->Symbol = Schema->Symbol;
    }

    Property->Type = Schema ? Schema->Type : TYPE_NONE;
    if (TypeName)
    {
        Property->Type = FindType(TypeName);
        if (Property->Type == TYPE_NONE)
            Fail(&Node->Where, "unknown type %s", TypeName);
    }
    if (Property->Type == TYPE_NONE)
        Fail(&Node->Where, "%s needs a type", Node->Name);
}

/** Reads a property element. */
static
VOID
ReadProperty(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Out_ PPROPERTY Property)
{
    PCSTR Space = GetAttribute(Node, "xml:space");
    PSTR Id, StringId;
    PSTR Text;

    memset(Property, 0, sizeof(*Property));
    Property->Where = Node->Where;
    ReadSymbol(Reader, Node, Property);
    if (Property->Symbol == SYMBOL_ANIMATION)
    {
        Property->Storyboard = ReadStoryboard(Reader, Node);
        Property->Text = "";
        return;
    }

    CheckAttributes(Node, "symbol type id stringid repeat xml:space");
    if (Node->FirstChild)
        Fail(&Node->Where, "property %s holds other elements", Node->Name);
    Text = ExpandVariables(&Reader->Variables, &Node->Where, Node->Text, NULL);
    if (!Space || strcmp(Space, "preserve"))
        Text = TrimCopy(Text);
    Property->Text = Text;

    Id = GetExpandedAttribute(Reader, Node, "id");
    StringId = GetExpandedAttribute(Reader, Node, "stringid");
    if (IsFileType(Property->Symbol, Property->Type, &Property->Reference))
    {
        if (StringId)
            Fail(&Node->Where, "%s names a file, use id", Node->Name);
        if (!*Text)
            Fail(&Node->Where, "%s needs a file", Node->Name);
        if (Id)
            Property->ResourceId = ParseResourceId(&Node->Where, Id);
        if (strncmp(Text, "##", 2))
            Property->Text = JoinPath(GetFolder(Node->Where.File), Text);
    }
    else if (Id)
    {
        Fail(&Node->Where, "%s does not name a file, use stringid", Node->Name);
    }
    else if (StringId)
    {
        Property->Reference = ReferenceString;
        Property->ResourceId = ParseResourceId(&Node->Where, StringId);
    }
}

/* Classes */

/** Reads the number of a part or state from its id or name attribute. */
static
LONG
ReadNumber(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_ const CLASS_SCOPE *Scope,
    _In_ BOOLEAN IsState)
{
    PSTR Id = GetExpandedAttribute(Reader, Node, "id");
    PSTR Name = GetExpandedAttribute(Reader, Node, "name");
    LONG Number;

    CheckAttributes(Node, "id name replace");
    if (!Id == !Name)
        Fail(&Node->Where, "element %s needs either a name or an id", Node->Name);
    if (Id)
    {
        Number = ParseInteger(&Node->Where, Id);
        if (Number <= 0)
            Fail(&Node->Where, "%s id %s is not positive", Node->Name, Id);
        return Number;
    }

    if (!Scope->Schema)
        Fail(&Node->Where, "the SDK names no parts of class %s, use id", Scope->Class->Name);
    if (IsState)
        Number = FindStateByName(Scope->Schema, Scope->Part, Name);
    else
        Number = FindPartByName(Scope->Schema, Name);
    if (!Number)
        Fail(&Node->Where, "class %s has no %s named %s here", Scope->Class->Name, Node->Name, Name);
    return Number;
}

/**
 * Drops what a class, part or state holds so far when its element has replace="true".
 *
 * @param Part   Part to drop, 0 for the whole class unless a state is given.
 * @param State  State to drop, 0 for all states of the part.
 */
static
VOID
ReplaceContents(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_ PSTYLE_CLASS Class,
    _In_ LONG Part,
    _In_ LONG State)
{
    PPROPERTY_LIST List = &Class->Properties[Reader->Variant];
    PSTR Replace = GetExpandedAttribute(Reader, Node, "replace");
    ULONG Kept = 0;
    ULONG i;

    if (!Replace || !ParseBoolean(&Node->Where, Replace))
        return;
    for (i = 0; i < List->Count; i++)
    {
        PCPROPERTY Property = &List->Items[i];

        if (((Part || State) && Property->Part != Part) || (State && Property->State != State))
            List->Items[Kept++] = *Property;
    }
    if (Kept == List->Count)
        Fail(&Node->Where, "this %s of class %s has nothing to replace", Node->Name, Class->Name);
    List->Count = Kept;
    if (!Part && !State)
        memset(&Class->Atlases[Reader->Variant], 0, sizeof(*Class->Atlases));
}

static
VOID
ReadAtlas(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_ const CLASS_SCOPE *Scope)
{
    PATLAS Atlas = &Scope->Class->Atlases[Reader->Variant];
    PSTR Id = GetExpandedAttribute(Reader, Node, "id");

    CheckAttributes(Node, "id width padding");
    if (Scope->Part || Scope->State)
        Fail(&Node->Where, "an atlas belongs to the whole class");
    Atlas->IsPresent = TRUE;
    Atlas->Where = Node->Where;
    Atlas->MaximumWidth = ReadNumberAttribute(Reader, Node, "width", 0);
    Atlas->Padding = ReadNumberAttribute(Reader, Node, "padding", 0);
    Atlas->ResourceId = Id ? ParseResourceId(&Node->Where, Id) : 0;
}

static
VOID
ReadClassElement(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    PCLASS_SCOPE Scope = Context;
    PPROPERTY_LIST List = &Scope->Class->Properties[Reader->Variant];
    CLASS_SCOPE Inner = *Scope;
    PROPERTY Property;
    PPROPERTY Existing;
    PSTR Repeat;

    if (!strcmp(Node->Name, "part"))
    {
        if (Scope->Part || Scope->State)
            Fail(&Node->Where, "a part belongs directly in a class");
        Inner.Part = ReadNumber(Reader, Node, Scope, FALSE);
        ReplaceContents(Reader, Node, Scope->Class, Inner.Part, 0);
        WalkChildren(Reader, Node, ReadClassElement, &Inner);
        return;
    }
    if (!strcmp(Node->Name, "state"))
    {
        if (Scope->State)
            Fail(&Node->Where, "a state cannot hold another state");
        Inner.State = ReadNumber(Reader, Node, Scope, TRUE);
        ReplaceContents(Reader, Node, Scope->Class, Scope->Part, Inner.State);
        WalkChildren(Reader, Node, ReadClassElement, &Inner);
        return;
    }
    if (!strcmp(Node->Name, "atlas"))
    {
        ReadAtlas(Reader, Node, Scope);
        return;
    }
    if (!CompareNoCase(Node->Name, "caption") || !CompareNoCase(Node->Name, "colorhints") ||
        !strcmp(Node->Name, "group"))
    {
        CheckAttributes(Node, "name");
        WalkChildren(Reader, Node, ReadClassElement, Scope);
        return;
    }

    /* A ClassicValue with a type is style guide documentation, compiled styles do not carry it */
    if (!CompareNoCase(Node->Name, "ClassicValue") && GetAttribute(Node, "type"))
        return;

    ReadProperty(Reader, Node, &Property);
    Property.Part = Scope->Part;
    Property.State = Scope->State;
    Repeat = GetExpandedAttribute(Reader, Node, "repeat");
    Existing = FindStyleProperty(List, Property.Part, Property.State, Property.Symbol);
    if (Existing && !(Repeat && ParseBoolean(&Node->Where, Repeat)))
        *Existing = Property;
    else
        AddProperty(List, &Property);
}

static
VOID
ReadClass(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Name)
{
    PSTR Base = GetExpandedAttribute(Reader, Node, "base");
    PSTR Immersive = GetExpandedAttribute(Reader, Node, "immersive");
    CLASS_SCOPE Scope = { 0 };

    Scope.Class = AddClass(Reader->Style, &Node->Where, Name, Base, FALSE);
    if (Base)
    {
        if (Scope.Class->Base && strcmp(Scope.Class->Base, Base))
            Fail(&Node->Where, "class %s already has the base %s", Name, Scope.Class->Base);
        Scope.Class->Base = Base;
    }
    if (Immersive)
        Scope.Class->IsImmersive = ParseBoolean(&Node->Where, Immersive);
    Scope.Schema = FindSchemaClass(Name);
    ReplaceContents(Reader, Node, Scope.Class, 0, 0);
    WalkChildren(Reader, Node, ReadClassElement, &Scope);
}

/* Settings */

static
VOID
ReadDocumentElement(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    PPROPERTY_LIST List = Context;
    PROPERTY Property;

    ReadProperty(Reader, Node, &Property);
    if (Property.Type != TYPE_STRING)
        Fail(&Node->Where, "documentation values are strings");
    if (FindStyleProperty(List, 0, 0, Property.Symbol))
        Fail(&Node->Where, "%s is given twice", Node->Name);
    AddProperty(List, &Property);
}

static
VOID
ReadDocument(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Prefix,
    _In_z_ PCSTR Name)
{
    PROPERTY_LIST Properties = { 0 };

    WalkChildren(Reader, Node, ReadDocumentElement, &Properties);
    if (Properties.Count)
        AddDocument(Reader->Style, &Node->Where, Prefix, Name)->Properties = Properties;
}

/** Reads a size or color element. Its name joins the list even without any strings. */
static
VOID
ReadSizeOrColor(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_ PSTRING_LIST List,
    _In_z_ PCSTR Prefix)
{
    PSTR Name = GetRequiredAttribute(Reader, Node, "name");

    CheckAttributes(Node, "name");
    if (!Reader->IsScan)
    {
        if (!ContainsString(List, Name))
            Fail(&Node->Where, "%s %s depends on the variant, declare it outside the condition", Node->Name, Name);
        return;
    }
    if (ContainsString(List, Name))
        Fail(&Node->Where, "%s %s is declared twice", Node->Name, Name);
    AddString(List, Name);
    ReadDocument(Reader, Node, Prefix, Name);
}

static
VOID
ReadVariant(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node)
{
    PSTYLE Style = Reader->Style;
    PSTR Name = GetRequiredAttribute(Reader, Node, "name");
    PCXML_NODE *Nodes;
    ULONG i;

    CheckAttributes(Node, "name size color");
    if (!Reader->IsScan)
    {
        for (i = 0; i < Style->VariantCount; i++)
        {
            if (!strcmp(Style->Variants[i].Name, Name))
                return;
        }
        Fail(&Node->Where, "variant %s depends on another variant, declare it outside the condition", Name);
    }

    Nodes = Allocate((Style->VariantCount + 1) * sizeof(*Nodes));
    for (i = 0; i < Style->VariantCount; i++)
        Nodes[i] = Reader->VariantNodes[i];
    Nodes[Style->VariantCount] = Node;
    Reader->VariantNodes = Nodes;
    AddVariant(Style, Name, GetRequiredAttribute(Reader, Node, "size"), GetRequiredAttribute(Reader, Node, "color"));
}

static
VOID
ReadVersionString(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    CheckAttributes(Node, "name xml:space");
    if (strcmp(Node->Name, "string"))
        Fail(&Node->Where, "strings holds string elements, not %s", Node->Name);
    AddVersionString(Context, GetRequiredAttribute(Reader, Node, "name"),
                     ExpandVariables(&Reader->Variables, &Node->Where, Node->Text, NULL));
}

static
VOID
ReadVersionBlock(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    CheckAttributes(Node, "block");
    if (strcmp(Node->Name, "strings"))
        Fail(&Node->Where, "versioninfo holds strings elements, not %s", Node->Name);
    WalkChildren(Reader, Node, ReadVersionString,
                 AddVersionBlock(Context, GetRequiredAttribute(Reader, Node, "block")));
}

static
VOID
ReadVersionInfo(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node)
{
    PVERSION_INFO Version = CreateVersionInfo();
    PSTR Value;

    CheckAttributes(Node, "fileversion productversion fileflagsmask fileflags fileos filetype filesubtype "
                          "filedate translation");
    if (Reader->Style->Version)
        Fail(&Node->Where, "versioninfo is given twice");
    ParseVersionNumber(&Node->Where, GetRequiredAttribute(Reader, Node, "fileversion"), Version->FileVersion);
    ParseVersionNumber(&Node->Where, GetRequiredAttribute(Reader, Node, "productversion"), Version->ProductVersion);
    Version->FileFlagsMask = ReadNumberAttribute(Reader, Node, "fileflagsmask", Version->FileFlagsMask);
    Version->FileFlags = ReadNumberAttribute(Reader, Node, "fileflags", Version->FileFlags);
    Version->FileOs = ReadNumberAttribute(Reader, Node, "fileos", Version->FileOs);
    Version->FileType = ReadNumberAttribute(Reader, Node, "filetype", Version->FileType);
    Version->FileSubtype = ReadNumberAttribute(Reader, Node, "filesubtype", Version->FileSubtype);
    if ((Value = GetExpandedAttribute(Reader, Node, "filedate")) != NULL)
    {
        LONGLONG Date;

        if (!TryParseInteger(Value, &Date))
            Fail(&Node->Where, "filedate %s is not an integer", Value);
        Version->FileDate = (ULONGLONG)Date;
    }
    if ((Value = GetExpandedAttribute(Reader, Node, "translation")) != NULL)
    {
        STRING_LIST Words;
        ULONG i;

        if (SplitValue(Value, &Words) % 2 || !Words.Count)
            Fail(&Node->Where, "translation is pairs of a language and a code page");
        Version->HasTranslation = TRUE;
        Version->TranslationCount = Words.Count;
        Version->Translations = Allocate(Words.Count * sizeof(*Version->Translations));
        for (i = 0; i < Words.Count; i++)
            Version->Translations[i] = (USHORT)ParseInteger(&Node->Where, Words.Items[i]);
    }
    WalkChildren(Reader, Node, ReadVersionBlock, Version);
    Reader->Style->Version = Version;
}

static
VOID
ReadTopElement(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    UNREFERENCED_PARAMETER(Context);

    if (!strcmp(Node->Name, "class"))
    {
        CheckAttributes(Node, "name base immersive replace");
        if (!Reader->IsScan)
            ReadClass(Reader, Node, GetRequiredAttribute(Reader, Node, "name"));
    }
    else if (!strcmp(Node->Name, "globals") || !strcmp(Node->Name, "sysmetrics"))
    {
        CheckAttributes(Node, "replace");
        if (!Reader->IsScan)
            ReadClass(Reader, Node, Node->Name);
    }
    else if (!strcmp(Node->Name, "documentation"))
    {
        CheckAttributes(Node, "");
        if (Reader->IsScan)
            ReadDocument(Reader, Node, ROOT_CLASS, "");
    }
    else if (!strcmp(Node->Name, "size"))
    {
        ReadSizeOrColor(Reader, Node, &Reader->Style->Sizes, SIZE_PREFIX);
    }
    else if (!strcmp(Node->Name, "color"))
    {
        ReadSizeOrColor(Reader, Node, &Reader->Style->Colors, COLOR_PREFIX);
    }
    else if (!strcmp(Node->Name, "variant"))
    {
        ReadVariant(Reader, Node);
    }
    else if (!strcmp(Node->Name, "versioninfo"))
    {
        if (Reader->IsScan)
            ReadVersionInfo(Reader, Node);
    }
    else if (strcmp(Node->Name, "symbolfile"))
    {
        /* AeroStyle.xml names its schema with symbolfile, here the schema is built in */
        Fail(&Node->Where, "unknown element %s", Node->Name);
    }
}

static
VOID
RejectVariantElement(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Node,
    _Inout_opt_ PVOID Context)
{
    UNREFERENCED_PARAMETER(Reader);
    UNREFERENCED_PARAMETER(Context);

    Fail(&Node->Where, "a variant only holds define elements, not %s", Node->Name);
}

/** Reads the attributes of the root element. */
static
VOID
ReadSettings(
    _Inout_ PPROJECT_READER Reader,
    _In_ PCXML_NODE Root,
    _In_ PCLOAD_OPTIONS Options)
{
    PSTYLE Style = Reader->Style;
    USHORT Machine;
    PSTR Value;

    CheckAttributes(Root, "target language machine mincolordepth classranges");
    if ((Value = GetExpandedAttribute(Reader, Root, "target")) != NULL && !ParseTarget(Value, &Style->Target))
        Fail(&Root->Where, "unknown target %s", Value);
    if (Options->Target)
        Style->Target = Options->Target;
    Style->HasClassRanges = Style->Target >= TARGET_WIN8;
    SetVariable(&Reader->Variables, "TARGET", FormatString("0x%X", (unsigned int)Style->Target), TRUE);

    Style->Language = ReadNumberAttribute(Reader, Root, "language", DEFAULT_LANGUAGE);
    if ((Value = GetExpandedAttribute(Reader, Root, "machine")) != NULL)
    {
        if (!FindMachine(Value, &Machine))
            Fail(&Root->Where, "unknown machine %s", Value);
        Style->Machine = Value;
    }
    if ((Value = GetExpandedAttribute(Reader, Root, "mincolordepth")) != NULL)
    {
        Style->HasColorDepth = CompareNoCase(Value, "none") != 0;
        if (Style->HasColorDepth)
            Style->ColorDepth = (ULONG)ParseInteger(&Root->Where, Value);
    }
    if ((Value = GetExpandedAttribute(Reader, Root, "classranges")) != NULL)
        Style->HasClassRanges = ParseBoolean(&Root->Where, Value);
}

/* References */

/**
 * Finds the property a ##Class.Part.State.Property reference names.
 *
 * A property the state does not set is looked up in the part, then in the class, then in the base class.
 */
static
PPROPERTY
FindReferenced(
    _In_ PCSTYLE Style,
    _In_ ULONG Variant,
    _In_ PCPROPERTY Source)
{
    PCSCHEMA_PROPERTY Symbol;
    STRING_LIST Names = { 0 };
    LONG Numbers[2] = { 0, 0 };
    PCSTR Cursor = Source->Text + 2;
    PSTYLE_CLASS Class;
    ULONG i;

    for (;;)
    {
        SIZE_T Length = strcspn(Cursor, ".");

        AddString(&Names, CopyRange(Cursor, Length));
        Cursor += Length;
        if (!*Cursor)
            break;
        Cursor++;
    }
    if (Names.Count < 2 || Names.Count > 4)
        Fail(&Source->Where, "%s is not ##Class.Part.State.Property", Source->Text);
    Class = FindClass(Style, Names.Items[0]);
    if (!Class)
        Fail(&Source->Where, "%s names an unknown class", Source->Text);
    Symbol = FindPropertyByName(Names.Items[Names.Count - 1]);
    if (!Symbol)
        Fail(&Source->Where, "%s names an unknown property", Source->Text);

    for (i = 1; i < Names.Count - 1; i++)
    {
        PCSCHEMA_CLASS Schema = FindSchemaClass(Class->Name);
        LONGLONG Number;

        if (TryParseInteger(Names.Items[i], &Number))
            Numbers[i - 1] = (LONG)Number;
        else if (Schema && i == 1)
            Numbers[0] = FindPartByName(Schema, Names.Items[i]);
        else if (Schema)
            Numbers[1] = FindStateByName(Schema, Numbers[0], Names.Items[i]);
        if (Numbers[i - 1] <= 0)
            Fail(&Source->Where, "%s names an unknown part or state", Source->Text);
    }

    for (i = 0; Class && i < Style->ClassCount; i++)
    {
        PCPROPERTY_LIST List = &Class->Properties[Variant];
        PPROPERTY Found = FindStyleProperty(List, Numbers[0], Numbers[1], Symbol->Symbol);

        if (!Found)
            Found = FindStyleProperty(List, Numbers[0], 0, Symbol->Symbol);
        if (!Found)
            Found = FindStyleProperty(List, 0, 0, Symbol->Symbol);
        if (Found)
            return Found;
        Class = Class->Base ? FindClass(Style, Class->Base) : NULL;
    }
    Fail(&Source->Where, "%s is not set anywhere", Source->Text);
}

static
VOID
ResolveReference(
    _In_ PCSTYLE Style,
    _In_ ULONG Variant,
    _Inout_ PPROPERTY Property,
    _In_ ULONG Depth)
{
    PPROPERTY Target;

    if (strncmp(Property->Text, "##", 2))
        return;
    if (Depth > MAX_REFERENCE_DEPTH)
        Fail(&Property->Where, "%s refers back to itself", Property->Text);
    Target = FindReferenced(Style, Variant, Property);
    ResolveReference(Style, Variant, Target, Depth + 1);
    if (Target->Type != Property->Type)
    {
        Fail(&Property->Where, "%s is a %s, %s takes a %s", Property->Text, GetTypeName(Target->Type),
             GetSymbolName(Property->Symbol), GetTypeName(Property->Type));
    }
    Property->Text = Target->Text;
    Property->Reference = Target->Reference;
    Property->ResourceId = Target->ResourceId;
}

/**
 * Reads an XML project.
 *
 * @param Path     Project file.
 * @param Options  Target and variables from the command line.
 */
_Ret_notnull_
PSTYLE
LoadProject(
    _In_z_ PCSTR Path,
    _In_ PCLOAD_OPTIONS Options)
{
    PROJECT_READER Reader = { 0 };
    VARIABLE_LIST Definitions = { 0 };
    PXML_NODE Root = ParseXml(Path);
    PSTYLE Style = CreateStyle(Path);
    ULONG i, j, k;

    if (!IsRootName(Root->Name))
        Fail(&Root->Where, "the root of a project is visualstyle, not %s", Root->Name);

    Reader.Style = Style;
    for (i = 0; i < Options->Definitions.Count; i++)
        SetVariable(&Reader.Variables, Options->Definitions.Items[i].Name, Options->Definitions.Items[i].Value, TRUE);
    SetVariable(&Reader.Variables, "PROJECTDIR", GetFullPath(GetFolder(Path)), TRUE);
    ReadSettings(&Reader, Root, Options);
    for (i = 0; i < Reader.Variables.Count; i++)
        SetVariable(&Definitions, Reader.Variables.Items[i].Name, Reader.Variables.Items[i].Value, TRUE);

    Reader.IsScan = TRUE;
    WalkChildren(&Reader, Root, ReadTopElement, NULL);
    CompleteVariants(Style);

    Reader.IsScan = FALSE;
    for (i = 0; i < Style->VariantCount; i++)
    {
        memset(&Reader.Variables, 0, sizeof(Reader.Variables));
        for (j = 0; j < Definitions.Count; j++)
            SetVariable(&Reader.Variables, Definitions.Items[j].Name, Definitions.Items[j].Value, TRUE);
        SetVariable(&Reader.Variables, "VARIANT", Style->Variants[i].Name, TRUE);
        SetVariable(&Reader.Variables, "SIZE", Style->Variants[i].Size, TRUE);
        SetVariable(&Reader.Variables, "COLOR", Style->Variants[i].Color, TRUE);
        if (Reader.VariantNodes)
        {
            WalkChildren(&Reader, Reader.VariantNodes[i], RejectVariantElement, NULL);
            /* The values of the variant win over the define elements of the project */
            for (j = 0; j < Reader.Variables.Count; j++)
                Reader.Variables.Items[j].IsFixed = TRUE;
        }

        Reader.Variant = i;
        WalkChildren(&Reader, Root, ReadTopElement, NULL);
        for (j = 0; j < Style->ClassCount; j++)
        {
            PPROPERTY_LIST List = &Style->Classes[j].Properties[i];

            for (k = 0; k < List->Count; k++)
                ResolveReference(Style, i, &List->Items[k], 0);
        }
    }
    return Style;
}
