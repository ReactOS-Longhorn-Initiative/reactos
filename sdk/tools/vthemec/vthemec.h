/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: shared definitions of the visual style compiler
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <typedefs.h>

#ifdef _MSC_VER
#include <sal.h>
#define DECLSPEC_NORETURN __declspec(noreturn)
#define PRINTF_LIKE(Format, First)
#else
#define _In_
#define _In_opt_
#define _In_z_
#define _In_opt_z_
#define _In_reads_(Count)
#define _In_reads_bytes_(Count)
#define _In_reads_bytes_opt_(Count)
#define _Out_
#define _Out_opt_
#define _Out_writes_(Count)
#define _Inout_
#define _Inout_opt_
#define _Printf_format_string_
#define _Ret_z_
#define _Ret_notnull_
#define _Success_(Condition)
#define DECLSPEC_NORETURN __attribute__((noreturn))
#define PRINTF_LIKE(Format, First) __attribute__((format(printf, Format, First)))
#endif

#ifndef ARRAYSIZE
#define ARRAYSIZE(Array) (sizeof(Array) / sizeof((Array)[0]))
#endif

#ifndef UNREFERENCED_PARAMETER
#define UNREFERENCED_PARAMETER(Parameter) ((VOID)(Parameter))
#endif

#ifndef ANSI_NULL
#define ANSI_NULL ((CHAR)0)
#endif

#define ALIGN_UP_TO(Value, Boundary) (((Value) + (Boundary) - 1) & ~((SIZE_T)(Boundary) - 1))

/** @name Target versions, encoded like DLL_EXPORT_VERSION
 * @{ */
#define TARGET_XP       0x501
#define TARGET_WIN2003  0x502
#define TARGET_VISTA    0x600
#define TARGET_WIN7     0x601
#define TARGET_WIN8     0x602
#define TARGET_WIN81    0x603
#define TARGET_WIN10    0xA00
/** @} */

/** @name Primitive types of a property record
 * @{ */
#define TYPE_NONE               0
#define TYPE_ENUM               200
#define TYPE_STRING             201
#define TYPE_INT                202
#define TYPE_BOOL               203
#define TYPE_COLOR              204
#define TYPE_MARGINS            205
#define TYPE_FILENAME           206
#define TYPE_SIZE               207
#define TYPE_POSITION           208
#define TYPE_RECT               209
#define TYPE_FONT               210
#define TYPE_INTLIST            211
#define TYPE_HBITMAP            212
#define TYPE_DISKSTREAM         213
#define TYPE_STREAM             214
#define TYPE_BITMAPREF          215
#define TYPE_FLOAT              216
#define TYPE_FLOATLIST          217
#define TYPE_SIMPLIFIEDIMAGETYPE 240
#define TYPE_HCCOLOR            241
#define TYPE_BITMAPIMAGETYPE    242
#define TYPE_COMPOSEDIMAGETYPE  243
/** @} */

/** @name Types only the animation map uses; the values overlap the ones above
 * @{ */
#define TYPE_STORYBOARD         241
#define TYPE_CUBICBEZIER        242
/** @} */

/** @name Property symbols the compiler treats specially
 * @{ */
#define SYMBOL_DISKSTREAM       213
#define SYMBOL_DISPLAYNAME      601
#define SYMBOL_TOOLTIP          602
#define SYMBOL_DESCRIPTION      608
#define SYMBOL_FIRST_IMAGE      3001
#define SYMBOL_LAST_IMAGE       3010
#define SYMBOL_SIMPLIFIEDIMAGE  5100
#define SYMBOL_HCGLYPHBGCOLOR   5102
#define SYMBOL_ATLASINPUTIMAGE  8001
#define SYMBOL_ATLASRECT        8002
#define SYMBOL_ANIMATION        20000
#define SYMBOL_TIMINGFUNCTION   20100
/** @} */

/** @name Predefined resource types
 * @{ */
#define RESOURCE_BITMAP     2
#define RESOURCE_STRING     6
#define RESOURCE_VERSION    16
#define RESOURCE_MANIFEST   24
/** @} */

#define DEFAULT_LANGUAGE    1033
#define DEFAULT_COLOR_DEPTH 15
#define LOGFONT_SIZE        92
#define FACE_NAME_LENGTH    32
#define MAX_TRANSFORM_VALUES 9

/** Part number of the state names that apply to every part of a class. */
#define PART_ANY (-1)

/** A growable byte array. */
typedef struct _BUFFER
{
    PUCHAR Data;
    SIZE_T Size;
    SIZE_T Capacity;
} BUFFER, *PBUFFER;
typedef const BUFFER *PCBUFFER;

/** Where a value was written, for messages. Line 0 means the whole file. */
typedef struct _LOCATION
{
    PCSTR File;
    ULONG Line;
} LOCATION, *PLOCATION;
typedef const LOCATION *PCLOCATION;

/** A growable list of UTF-8 strings. */
typedef struct _STRING_LIST
{
    PSTR *Items;
    ULONG Count;
    ULONG Capacity;
} STRING_LIST, *PSTRING_LIST;
typedef const STRING_LIST *PCSTRING_LIST;

/* Schema tables */

typedef struct _SCHEMA_PROPERTY
{
    LONG Symbol;
    LONG Type;          /**< Usual primitive type, TYPE_NONE when it must be written out */
    BOOLEAN IsInXp;     /**< The version 3 INI parser knows the name */
    PCSTR Name;
} SCHEMA_PROPERTY;
typedef const SCHEMA_PROPERTY *PCSCHEMA_PROPERTY;

#define NAME_IN_SDK 1
#define NAME_IN_XP  2

/** A part name when State is 0, a state name otherwise. */
typedef struct _SCHEMA_NAME
{
    LONG Part;
    LONG State;
    ULONG Flags;
    PCSTR Name;
} SCHEMA_NAME;
typedef const SCHEMA_NAME *PCSCHEMA_NAME;

typedef struct _SCHEMA_CLASS
{
    PCSTR Name;
    PCSCHEMA_NAME Names;
    ULONG NameCount;
} SCHEMA_CLASS;
typedef const SCHEMA_CLASS *PCSCHEMA_CLASS;

typedef struct _SCHEMA_TRANSFORM
{
    ULONG Id;
    ULONG ValueCount;
    PCSTR Name;
} SCHEMA_TRANSFORM;
typedef const SCHEMA_TRANSFORM *PCSCHEMA_TRANSFORM;

typedef struct _SCHEMA_FLAG
{
    ULONG Bit;
    PCSTR Name;
} SCHEMA_FLAG;
typedef const SCHEMA_FLAG *PCSCHEMA_FLAG;

extern const SCHEMA_CLASS SchemaClasses[];
extern const ULONG SchemaClassCount;
extern const SCHEMA_FLAG StoryboardFlags[];
extern const SCHEMA_FLAG TransformFlags[];

/* The style as read from a project or a compiled style */

typedef struct _TRANSFORM
{
    PCSCHEMA_TRANSFORM Kind;
    ULONG Timing;
    ULONG Start;
    ULONG Duration;
    ULONG Flags;
    FLOAT Values[MAX_TRANSFORM_VALUES];
} TRANSFORM, *PTRANSFORM;
typedef const TRANSFORM *PCTRANSFORM;

typedef struct _STORYBOARD
{
    ULONG Flags;
    ULONG StaggerDelay;
    ULONG StaggerCap;
    FLOAT StaggerFactor;
    LONG ZOrder;
    LONG Property256;
    LONG Property257;
    FLOAT Perspective;
    LONG Reserved;
    PTRANSFORM Transforms;
    ULONG TransformCount;
} STORYBOARD, *PSTORYBOARD;
typedef const STORYBOARD *PCSTORYBOARD;

/** What the text of a property stands for. */
typedef enum _REFERENCE_KIND
{
    ReferenceNone,      /**< The value itself */
    ReferenceImage,     /**< Path of an image file */
    ReferenceStream,    /**< Path of a file stored as is */
    ReferenceString     /**< String table text at a fixed id */
} REFERENCE_KIND;

typedef struct _PROPERTY
{
    LOCATION Where;
    LONG Symbol;
    LONG Type;
    LONG Part;
    LONG State;
    REFERENCE_KIND Reference;
    ULONG ResourceId;           /**< Fixed resource id, 0 to have one assigned */
    PSTR Text;
    PBUFFER Data;               /**< File contents when they are already in memory */
    PSTORYBOARD Storyboard;
} PROPERTY, *PPROPERTY;
typedef const PROPERTY *PCPROPERTY;

typedef struct _PROPERTY_LIST
{
    PPROPERTY Items;
    ULONG Count;
    ULONG Capacity;
} PROPERTY_LIST, *PPROPERTY_LIST;
typedef const PROPERTY_LIST *PCPROPERTY_LIST;

/** Settings of an atlas element. */
typedef struct _ATLAS
{
    BOOLEAN IsPresent;
    LOCATION Where;
    ULONG MaximumWidth;         /**< 0 to pick one from the image area */
    ULONG Padding;
    ULONG ResourceId;
} ATLAS, *PATLAS;

typedef struct _STYLE_CLASS
{
    LOCATION Where;
    PSTR Name;
    PSTR Base;                  /**< NULL without a base class */
    BOOLEAN IsImmersive;
    PPROPERTY_LIST Properties;  /**< One list per variant */
    PATLAS Atlases;             /**< One per variant */
} STYLE_CLASS, *PSTYLE_CLASS;

typedef struct _STYLE_VARIANT
{
    PSTR Name;
    PSTR Size;
    PSTR Color;
} STYLE_VARIANT, *PSTYLE_VARIANT;

/** Documentation strings of the style, one size or one color. */
typedef struct _STYLE_DOCUMENT
{
    PSTR ClassName;
    PROPERTY_LIST Properties;
} STYLE_DOCUMENT, *PSTYLE_DOCUMENT;

typedef struct _VERSION_STRING
{
    PSTR Name;
    PSTR Value;
} VERSION_STRING, *PVERSION_STRING;

typedef struct _VERSION_BLOCK
{
    PSTR Name;
    PVERSION_STRING Strings;
    ULONG Count;
} VERSION_BLOCK, *PVERSION_BLOCK;

typedef struct _VERSION_INFO
{
    USHORT FileVersion[4];
    USHORT ProductVersion[4];
    ULONG FileFlagsMask;
    ULONG FileFlags;
    ULONG FileOs;
    ULONG FileType;
    ULONG FileSubtype;
    ULONGLONG FileDate;
    PVERSION_BLOCK Blocks;
    ULONG BlockCount;
    BOOLEAN HasTranslation;
    PUSHORT Translations;
    ULONG TranslationCount;
} VERSION_INFO, *PVERSION_INFO;
typedef const VERSION_INFO *PCVERSION_INFO;

typedef struct _STYLE
{
    PCSTR Path;
    ULONG Target;
    ULONG Language;
    PCSTR Machine;              /**< NULL to use the command line or the default */
    BOOLEAN HasColorDepth;
    ULONG ColorDepth;
    BOOLEAN HasClassRanges;
    STRING_LIST Sizes;
    STRING_LIST Colors;
    PSTYLE_VARIANT Variants;
    ULONG VariantCount;
    PSTYLE_DOCUMENT Documents;
    ULONG DocumentCount;
    PVERSION_INFO Version;
    PSTYLE_CLASS Classes;
    ULONG ClassCount;
    ULONG ClassCapacity;
} STYLE, *PSTYLE;
typedef const STYLE *PCSTYLE;

#define ROOT_CLASS      "documentation"
#define SIZE_PREFIX     "sizevariant."
#define COLOR_PREFIX    "colorvariant."

/* Resources ready to be linked or written out */

typedef struct _RESOURCE
{
    PCSTR TypeName;             /**< NULL to use TypeId */
    ULONG TypeId;
    PCSTR Name;                 /**< NULL to use NameId */
    ULONG NameId;
    BUFFER Data;
} RESOURCE, *PRESOURCE;
typedef const RESOURCE *PCRESOURCE;

typedef struct _TABLE_STRING
{
    ULONG Id;
    PCSTR Text;
} TABLE_STRING, *PTABLE_STRING;

typedef struct _RESOURCE_SET
{
    PRESOURCE Items;
    ULONG Count;
    ULONG Capacity;
    PTABLE_STRING Strings;
    ULONG StringCount;
    ULONG StringCapacity;
    PCVERSION_INFO Version;
    ULONG Language;
} RESOURCE_SET, *PRESOURCE_SET;
typedef const RESOURCE_SET *PCRESOURCE_SET;

/* An image in memory, 32 bits per pixel, red first, top row first */

typedef struct _IMAGE
{
    ULONG Width;
    ULONG Height;
    BOOLEAN HasAlpha;
    PUCHAR Pixels;
} IMAGE, *PIMAGE;
typedef const IMAGE *PCIMAGE;

/* A parsed XML element */

typedef struct _XML_ATTRIBUTE
{
    PSTR Name;
    PSTR Value;
} XML_ATTRIBUTE, *PXML_ATTRIBUTE;

typedef struct _XML_NODE
{
    LOCATION Where;
    PSTR Name;
    PXML_ATTRIBUTE Attributes;
    ULONG AttributeCount;
    PSTR Text;                  /**< Character data, entities already replaced */
    struct _XML_NODE *FirstChild;
    struct _XML_NODE *LastChild;
    struct _XML_NODE *Next;
} XML_NODE, *PXML_NODE;
typedef const XML_NODE *PCXML_NODE;

/* Preprocessor variables */

typedef struct _VARIABLE
{
    PSTR Name;
    PSTR Value;
    BOOLEAN IsFixed;            /**< Set by the tool or the command line, the project cannot change it */
} VARIABLE, *PVARIABLE;

typedef struct _VARIABLE_LIST
{
    PVARIABLE Items;
    ULONG Count;
    ULONG Capacity;
} VARIABLE_LIST, *PVARIABLE_LIST;
typedef const VARIABLE_LIST *PCVARIABLE_LIST;

/** Command line settings the project readers need. */
typedef struct _LOAD_OPTIONS
{
    ULONG Target;               /**< 0 to use the project's own target */
    VARIABLE_LIST Definitions;
} LOAD_OPTIONS, *PLOAD_OPTIONS;
typedef const LOAD_OPTIONS *PCLOAD_OPTIONS;

/* A compiled style opened for reading */

typedef struct _MODULE_RESOURCE
{
    PSTR TypeName;
    ULONG TypeId;
    PSTR Name;
    ULONG NameId;
    ULONG Language;
    const UCHAR *Data;
    ULONG Size;
} MODULE_RESOURCE, *PMODULE_RESOURCE;
typedef const MODULE_RESOURCE *PCMODULE_RESOURCE;

typedef struct _MODULE
{
    PCSTR Path;
    BUFFER File;
    USHORT Machine;
    PMODULE_RESOURCE Resources;
    ULONG ResourceCount;
} MODULE, *PMODULE;
typedef const MODULE *PCMODULE;

/** A property record as stored in the maps. */
typedef struct _RECORD_VIEW
{
    LONG Symbol;
    LONG Type;
    LONG Class;
    LONG Part;
    LONG State;
    ULONG ResourceId;
    ULONG Length;
    const UCHAR *Data;          /**< NULL when the value is a resource */
} RECORD_VIEW, *PRECORD_VIEW;
typedef const RECORD_VIEW *PCRECORD_VIEW;

typedef struct _RECORD_MAP
{
    BOOLEAN IsPresent;
    PRECORD_VIEW Records;
    ULONG Count;
} RECORD_MAP, *PRECORD_MAP;
typedef const RECORD_MAP *PCRECORD_MAP;

typedef struct _CLASS_RANGE
{
    BOOLEAN IsPresent;
    USHORT First;
    USHORT Count;
} CLASS_RANGE, *PCLASS_RANGE;

#define RANGE_DESKTOP   0
#define RANGE_IMMERSIVE 1
#define RANGE_PVL       2
#define RANGE_COUNT     3

extern PCSTR const RangeNames[RANGE_COUNT];

/** The maps of a compiled style. */
typedef struct _COMPILED_STYLE
{
    PCSTR Path;
    PMODULE Module;
    PMODULE Mui;                /**< NULL when there is no .mui file */
    STRING_LIST ClassNames;
    ULONG RootCount;            /**< Documentation, size and color entries that open the class map */
    PSTYLE_VARIANT Variants;
    PRECORD_MAP VariantMaps;
    ULONG VariantCount;
    RECORD_MAP Root;
    RECORD_MAP Animations;
    BOOLEAN HasBases;
    PLONG Bases;
    ULONG BaseCount;
    CLASS_RANGE Ranges[RANGE_COUNT];
    BOOLEAN HasColorDepth;
    ULONG ColorDepth;
} COMPILED_STYLE, *PCOMPILED_STYLE;
typedef const COMPILED_STYLE *PCCOMPILED_STYLE;

/* util.c */

DECLSPEC_NORETURN
VOID
Fail(
    _In_opt_ PCLOCATION Where,
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...) PRINTF_LIKE(2, 3);

VOID
Warn(
    _In_opt_ PCLOCATION Where,
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...) PRINTF_LIKE(2, 3);

_Ret_notnull_
PVOID
Allocate(
    _In_ SIZE_T Size);

_Ret_notnull_
PVOID
GrowArray(
    _In_opt_ PVOID Array,
    _In_ ULONG Count,
    _Inout_ PULONG Capacity,
    _In_ SIZE_T ItemSize);

_Ret_z_
PSTR
CopyString(
    _In_z_ PCSTR Text);

_Ret_z_
PSTR
CopyRange(
    _In_reads_(Length) PCSTR Text,
    _In_ SIZE_T Length);

_Ret_z_
PSTR
FormatString(
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...) PRINTF_LIKE(1, 2);

_Ret_z_
PSTR
TrimCopy(
    _In_z_ PCSTR Text);

BOOLEAN
IsSpace(
    _In_ CHAR Character);

int
CompareNoCase(
    _In_z_ PCSTR First,
    _In_z_ PCSTR Second);

BOOLEAN
StartsWithNoCase(
    _In_z_ PCSTR Text,
    _In_z_ PCSTR Prefix);

VOID
AddString(
    _Inout_ PSTRING_LIST List,
    _In_z_ PCSTR Text);

BOOLEAN
ContainsString(
    _In_ PCSTRING_LIST List,
    _In_z_ PCSTR Text);

VOID
AppendBytes(
    _Inout_ PBUFFER Buffer,
    _In_reads_bytes_opt_(Size) const VOID *Data,
    _In_ SIZE_T Size);

VOID
AppendUshort(
    _Inout_ PBUFFER Buffer,
    _In_ USHORT Value);

VOID
AppendUlong(
    _Inout_ PBUFFER Buffer,
    _In_ ULONG Value);

VOID
AppendFloat(
    _Inout_ PBUFFER Buffer,
    _In_ FLOAT Value);

VOID
AppendFormat(
    _Inout_ PBUFFER Buffer,
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...) PRINTF_LIKE(2, 3);

VOID
PadBuffer(
    _Inout_ PBUFFER Buffer,
    _In_ SIZE_T Boundary);

VOID
StoreUshort(
    _Out_writes_(2) PUCHAR Data,
    _In_ USHORT Value);

VOID
StoreUlong(
    _Out_writes_(4) PUCHAR Data,
    _In_ ULONG Value);

USHORT
LoadUshort(
    _In_reads_bytes_(2) const UCHAR *Data);

ULONG
LoadUlong(
    _In_reads_bytes_(4) const UCHAR *Data);

FLOAT
LoadFloat(
    _In_reads_bytes_(4) const UCHAR *Data);

ULONG
AppendUtf16(
    _Inout_ PBUFFER Buffer,
    _In_z_ PCSTR Text);

ULONG
AppendUtf16Z(
    _Inout_ PBUFFER Buffer,
    _In_z_ PCSTR Text);

VOID
AppendUtf8Character(
    _Inout_ PBUFFER Buffer,
    _In_ ULONG Character);

_Ret_z_
PSTR
CopyUtf16(
    _In_reads_bytes_(Count * 2) const UCHAR *Data,
    _In_ SIZE_T Count);

BOOLEAN
IsValidUtf8(
    _In_z_ PCSTR Text);

_Ret_z_
PSTR
FormatFloat(
    _In_ FLOAT Value);

BOOLEAN
ReadWholeFile(
    _In_z_ PCSTR Path,
    _Out_ PBUFFER Buffer);

VOID
LoadFile(
    _In_opt_ PCLOCATION Where,
    _In_z_ PCSTR Path,
    _Out_ PBUFFER Buffer);

VOID
SaveFile(
    _In_z_ PCSTR Path,
    _In_ PCBUFFER Buffer);

VOID
CreateFolders(
    _In_z_ PCSTR Path);

VOID
ListFolder(
    _In_z_ PCSTR Path,
    _Inout_ PSTRING_LIST Names);

_Ret_z_
PSTR
GetFolder(
    _In_z_ PCSTR Path);

PCSTR
GetFileName(
    _In_z_ PCSTR Path);

_Ret_z_
PSTR
JoinPath(
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Path);

_Ret_z_
PSTR
GetFullPath(
    _In_z_ PCSTR Path);

_Ret_z_
PSTR
GetRelativePath(
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Path);

VOID
SaveDependencies(
    _In_z_ PCSTR Path,
    _In_z_ PCSTR Output);

/* tables.c */

PCSCHEMA_PROPERTY
FindProperty(
    _In_ LONG Symbol);

PCSCHEMA_PROPERTY
FindPropertyByName(
    _In_z_ PCSTR Name);

PCSTR
GetSymbolName(
    _In_ LONG Symbol);

PCSTR
GetTypeName(
    _In_ LONG Type);

LONG
FindType(
    _In_z_ PCSTR Name);

PCSTR
GetEnumName(
    _In_ LONG Symbol,
    _In_ LONG Value);

BOOLEAN
FindEnumValue(
    _In_ LONG Symbol,
    _In_z_ PCSTR Name,
    _Out_ PLONG Value);

PCSTR
GetHighContrastName(
    _In_ ULONG Index);

BOOLEAN
FindHighContrastColor(
    _In_z_ PCSTR Name,
    _Out_ PLONG Index);

PCSCHEMA_TRANSFORM
FindTransform(
    _In_ ULONG Id);

PCSCHEMA_TRANSFORM
FindTransformByName(
    _In_z_ PCSTR Name);

PCSCHEMA_CLASS
FindSchemaClass(
    _In_z_ PCSTR ClassName);

LONG
FindPartByName(
    _In_ PCSCHEMA_CLASS Class,
    _In_z_ PCSTR Name);

LONG
FindStateByName(
    _In_ PCSCHEMA_CLASS Class,
    _In_ LONG Part,
    _In_z_ PCSTR Name);

PCSTR
GetSchemaName(
    _In_ PCSCHEMA_CLASS Class,
    _In_ LONG Part,
    _In_ LONG State,
    _In_ ULONG Flags);

BOOLEAN
IsImageSymbol(
    _In_ LONG Symbol);

BOOLEAN
FindMachine(
    _In_z_ PCSTR Name,
    _Out_ PUSHORT Machine);

PCSTR
GetMachineName(
    _In_ USHORT Machine);

BOOLEAN
ParseTarget(
    _In_z_ PCSTR Name,
    _Out_ PULONG Target);

/* style.c */

_Ret_notnull_
PSTYLE
CreateStyle(
    _In_z_ PCSTR Path);

VOID
AddVariant(
    _Inout_ PSTYLE Style,
    _In_z_ PCSTR Name,
    _In_z_ PCSTR Size,
    _In_z_ PCSTR Color);

_Ret_notnull_
PSTYLE_DOCUMENT
AddDocument(
    _Inout_ PSTYLE Style,
    _In_opt_ PCLOCATION Where,
    _In_z_ PCSTR Prefix,
    _In_z_ PCSTR Name);

PSTYLE_CLASS
FindClass(
    _In_ PCSTYLE Style,
    _In_z_ PCSTR Name);

_Ret_notnull_
PSTYLE_CLASS
AddClass(
    _Inout_ PSTYLE Style,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Name,
    _In_opt_z_ PCSTR Base,
    _In_ BOOLEAN IsImmersive);

_Ret_notnull_
PPROPERTY
AddProperty(
    _Inout_ PPROPERTY_LIST List,
    _In_ PCPROPERTY Property);

PPROPERTY
FindStyleProperty(
    _In_ PCPROPERTY_LIST List,
    _In_ LONG Part,
    _In_ LONG State,
    _In_ LONG Symbol);

BOOLEAN
IsAnimationProperty(
    _In_ PCPROPERTY Property);

VOID
CompleteVariants(
    _Inout_ PSTYLE Style);

VOID
InitializeStoryboard(
    _Out_ PSTORYBOARD Storyboard);

_Ret_notnull_
PVERSION_INFO
CreateVersionInfo(VOID);

_Ret_notnull_
PVERSION_BLOCK
AddVersionBlock(
    _Inout_ PVERSION_INFO Version,
    _In_z_ PCSTR Name);

VOID
AddVersionString(
    _Inout_ PVERSION_BLOCK Block,
    _In_z_ PCSTR Name,
    _In_z_ PCSTR Value);

VOID
ParseVersionNumber(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _Out_writes_(4) PUSHORT Version);

/* value.c */

LONG
ParseInteger(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text);

BOOLEAN
TryParseInteger(
    _In_z_ PCSTR Text,
    _Out_ LONGLONG *Value);

FLOAT
ParseFloat(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text);

BOOLEAN
ParseBoolean(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text);

ULONG
SplitValue(
    _In_z_ PCSTR Text,
    _Out_ PSTRING_LIST Words);

ULONG
ParseFlags(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _In_ PCSCHEMA_FLAG Flags);

_Ret_z_
PSTR
FormatFlags(
    _In_ ULONG Value,
    _In_ PCSCHEMA_FLAG Flags);

BOOLEAN
IsInlineFont(
    _In_z_ PCSTR Text);

VOID
EncodeValue(
    _In_ PCPROPERTY Property,
    _Inout_ PBUFFER Data);

VOID
EncodeStoryboard(
    _In_ PCSTORYBOARD Storyboard,
    _Inout_ PBUFFER Data);

PCSTR
DecodeValue(
    _In_ PCRECORD_VIEW Record,
    _Out_ PSTR *Text);

PCSTR
DecodeStoryboard(
    _In_ PCRECORD_VIEW Record,
    _Out_ PSTORYBOARD *Storyboard);

PCSTR
DecodeTimingFunction(
    _In_ PCRECORD_VIEW Record,
    _Out_ PSTR *Text);

ULONG
GetResourceLength(
    _In_ LONG Symbol,
    _In_ LONG Type,
    _In_z_ PCSTR Text);

/* xml.c */

_Ret_notnull_
PXML_NODE
ParseXml(
    _In_z_ PCSTR Path);

PCSTR
GetAttribute(
    _In_ PCXML_NODE Node,
    _In_z_ PCSTR Name);

/* preproc.c */

VOID
SetVariable(
    _Inout_ PVARIABLE_LIST List,
    _In_z_ PCSTR Name,
    _In_opt_z_ PCSTR Value,
    _In_ BOOLEAN IsFixed);

PSTR
ExpandVariables(
    _In_ PCVARIABLE_LIST List,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _Out_opt_ PBOOLEAN IsUndefined);

BOOLEAN
EvaluateCondition(
    _In_ PCVARIABLE_LIST List,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _Out_opt_ PBOOLEAN IsUndefined);

/* project.c, projwrite.c */

_Ret_notnull_
PSTYLE
LoadProject(
    _In_z_ PCSTR Path,
    _In_ PCLOAD_OPTIONS Options);

VOID
SaveProject(
    _In_ PCSTYLE Style,
    _In_z_ PCSTR Path);

/* image.c, atlas.c */

VOID
DecodeImage(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Path,
    _In_ PCBUFFER File,
    _Out_ PIMAGE Image);

VOID
CheckImageFormat(
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Path,
    _In_ PCBUFFER File);

VOID
EncodePng(
    _In_ PCIMAGE Image,
    _Out_ PBUFFER File);

VOID
EncodeDib(
    _In_ PCIMAGE Image,
    _Out_ PBUFFER Dib);

VOID
BuildAtlases(
    _Inout_ PSTYLE Style);

/* compile.c, xpstyle.c */

VOID
CompileStyle(
    _In_ PCSTYLE Style,
    _Out_ PRESOURCE_SET Resources);

VOID
CompileXpStyle(
    _In_ PCSTYLE Style,
    _Out_ PRESOURCE_SET Resources);

/* resource.c, pewrite.c, rcwrite.c */

_Ret_notnull_
PRESOURCE
AddResource(
    _Inout_ PRESOURCE_SET Set,
    _In_opt_z_ PCSTR TypeName,
    _In_ ULONG TypeId,
    _In_opt_z_ PCSTR Name,
    _In_ ULONG NameId);

VOID
AddTableString(
    _Inout_ PRESOURCE_SET Set,
    _In_ ULONG Id,
    _In_z_ PCSTR Text);

VOID
BuildStringTable(
    _Inout_ PRESOURCE_SET Set);

VOID
BuildVersionResource(
    _In_ PCVERSION_INFO Version,
    _Out_ PBUFFER Data);

VOID
SaveModule(
    _Inout_ PRESOURCE_SET Set,
    _In_ USHORT Machine,
    _In_ ULONG Target,
    _In_z_ PCSTR Path);

VOID
SaveResourceScript(
    _In_ PCRESOURCE_SET Set,
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Name);

/* module.c, decompile.c, check.c */

PCMODULE_RESOURCE
FindModuleResource(
    _In_ PCMODULE Module,
    _In_opt_z_ PCSTR TypeName,
    _In_ ULONG TypeId,
    _In_opt_z_ PCSTR Name,
    _In_ ULONG NameId);

_Ret_notnull_
PCOMPILED_STYLE
OpenCompiledStyle(
    _In_z_ PCSTR Path,
    _In_opt_z_ PCSTR MuiPath);

PSTR
GetStyleString(
    _In_ PCCOMPILED_STYLE Compiled,
    _In_ ULONG Id);

_Ret_notnull_
PSTYLE
DecompileStyle(
    _In_ PCCOMPILED_STYLE Compiled);

ULONG
CheckStyle(
    _In_ PCCOMPILED_STYLE Compiled);

ULONG
CompareStyles(
    _In_ PCCOMPILED_STYLE First,
    _In_ PCCOMPILED_STYLE Second);
