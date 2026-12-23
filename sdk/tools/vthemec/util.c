/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: messages, memory, strings, byte buffers and files
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <wchar.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif


static
VOID
PrintMessage(
    _In_opt_ PCLOCATION Where,
    _In_z_ PCSTR Severity,
    _In_z_ PCSTR Format,
    _In_ va_list Arguments)
{
    fflush(stdout);
    if (Where && Where->File && Where->Line)
        fprintf(stderr, "%s(%u): %s: ", Where->File, (unsigned int)Where->Line, Severity);
    else if (Where && Where->File)
        fprintf(stderr, "%s: %s: ", Where->File, Severity);
    else
        fprintf(stderr, "vthemec: %s: ", Severity);
    vfprintf(stderr, Format, Arguments);
    fputc('\n', stderr);
}

/** Prints an error and ends the program. Nothing is written before a compile has succeeded. */
DECLSPEC_NORETURN
VOID
Fail(
    _In_opt_ PCLOCATION Where,
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...)
{
    va_list Arguments;

    va_start(Arguments, Format);
    PrintMessage(Where, "error", Format, Arguments);
    va_end(Arguments);
    exit(1);
}

/** Prints a warning. */
VOID
Warn(
    _In_opt_ PCLOCATION Where,
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...)
{
    va_list Arguments;

    va_start(Arguments, Format);
    PrintMessage(Where, "warning", Format, Arguments);
    va_end(Arguments);
}

/** Returns zeroed memory. The tool runs once and exits, so nothing is freed. */
_Ret_notnull_
PVOID
Allocate(
    _In_ SIZE_T Size)
{
    PVOID Memory = calloc(1, Size ? Size : 1);

    if (!Memory)
        Fail(NULL, "out of memory");
    return Memory;
}

/**
 * Makes room for one more item in an array.
 *
 * @param Array     The array, NULL when it is still empty.
 * @param Count     Items in use.
 * @param Capacity  Items allocated, updated when the array grows.
 * @param ItemSize  Size of one item.
 * @return The array, which may have moved. New items are zeroed.
 */
_Ret_notnull_
PVOID
GrowArray(
    _In_opt_ PVOID Array,
    _In_ ULONG Count,
    _Inout_ PULONG Capacity,
    _In_ SIZE_T ItemSize)
{
    ULONG NewCapacity;
    PVOID NewArray;

    if (Array && Count < *Capacity)
        return Array;

    NewCapacity = *Capacity ? *Capacity * 2 : 8;
    NewArray = realloc(Array, NewCapacity * ItemSize);
    if (!NewArray)
        Fail(NULL, "out of memory");
    memset((PUCHAR)NewArray + Count * ItemSize, 0, (NewCapacity - Count) * ItemSize);
    *Capacity = NewCapacity;
    return NewArray;
}

/* Strings */

_Ret_z_
PSTR
CopyRange(
    _In_reads_(Length) PCSTR Text,
    _In_ SIZE_T Length)
{
    PSTR Copy = Allocate(Length + 1);

    memcpy(Copy, Text, Length);
    return Copy;
}

_Ret_z_
PSTR
CopyString(
    _In_z_ PCSTR Text)
{
    return CopyRange(Text, strlen(Text));
}

static
PSTR
FormatArguments(
    _In_z_ PCSTR Format,
    _In_ va_list Arguments)
{
    va_list Copy;
    int Length;
    PSTR Text;

    va_copy(Copy, Arguments);
    Length = vsnprintf(NULL, 0, Format, Copy);
    va_end(Copy);
    if (Length < 0)
        Fail(NULL, "bad format string");
    Text = Allocate((SIZE_T)Length + 1);
    vsnprintf(Text, (SIZE_T)Length + 1, Format, Arguments);
    return Text;
}

/** printf into a new string. */
_Ret_z_
PSTR
FormatString(
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...)
{
    va_list Arguments;
    PSTR Text;

    va_start(Arguments, Format);
    Text = FormatArguments(Format, Arguments);
    va_end(Arguments);
    return Text;
}

/** TRUE for the characters XML counts as white space. */
BOOLEAN
IsSpace(
    _In_ CHAR Character)
{
    return Character == ' ' || Character == '\t' || Character == '\r' || Character == '\n';
}

/** Copies a string without the white space around it. */
_Ret_z_
PSTR
TrimCopy(
    _In_z_ PCSTR Text)
{
    SIZE_T Length;

    while (IsSpace(*Text))
        Text++;
    Length = strlen(Text);
    while (Length && IsSpace(Text[Length - 1]))
        Length -= 1;
    return CopyRange(Text, Length);
}

static
int
ToLower(
    _In_ CHAR Character)
{
    if (Character >= 'A' && Character <= 'Z')
        return Character + ('a' - 'A');
    return (UCHAR)Character;
}

/** strcmp that ignores the case of ASCII letters, whatever the locale is. */
int
CompareNoCase(
    _In_z_ PCSTR First,
    _In_z_ PCSTR Second)
{
    while (*First && ToLower(*First) == ToLower(*Second))
    {
        First++;
        Second++;
    }
    return ToLower(*First) - ToLower(*Second);
}

BOOLEAN
StartsWithNoCase(
    _In_z_ PCSTR Text,
    _In_z_ PCSTR Prefix)
{
    while (*Prefix)
    {
        if (ToLower(*Text) != ToLower(*Prefix))
            return FALSE;
        Text++;
        Prefix++;
    }
    return TRUE;
}

VOID
AddString(
    _Inout_ PSTRING_LIST List,
    _In_z_ PCSTR Text)
{
    List->Items = GrowArray(List->Items, List->Count, &List->Capacity, sizeof(*List->Items));
    List->Items[List->Count++] = CopyString(Text);
}

BOOLEAN
ContainsString(
    _In_ PCSTRING_LIST List,
    _In_z_ PCSTR Text)
{
    ULONG i;

    for (i = 0; i < List->Count; i++)
    {
        if (!strcmp(List->Items[i], Text))
            return TRUE;
    }
    return FALSE;
}

/* Byte buffers; every number is stored little endian */

/** Appends bytes, or zeros when Data is NULL. */
VOID
AppendBytes(
    _Inout_ PBUFFER Buffer,
    _In_reads_bytes_opt_(Size) const VOID *Data,
    _In_ SIZE_T Size)
{
    if (!Size)
        return;

    if (Buffer->Capacity - Buffer->Size < Size)
    {
        SIZE_T Capacity = Buffer->Capacity ? Buffer->Capacity : 64;
        PUCHAR NewData;

        while (Capacity - Buffer->Size < Size)
            Capacity *= 2;
        NewData = realloc(Buffer->Data, Capacity);
        if (!NewData)
            Fail(NULL, "out of memory");
        Buffer->Data = NewData;
        Buffer->Capacity = Capacity;
    }

    if (Data)
        memcpy(Buffer->Data + Buffer->Size, Data, Size);
    else
        memset(Buffer->Data + Buffer->Size, 0, Size);
    Buffer->Size += Size;
}

VOID
StoreUshort(
    _Out_writes_(2) PUCHAR Data,
    _In_ USHORT Value)
{
    Data[0] = (UCHAR)Value;
    Data[1] = (UCHAR)(Value >> 8);
}

VOID
StoreUlong(
    _Out_writes_(4) PUCHAR Data,
    _In_ ULONG Value)
{
    StoreUshort(Data, (USHORT)Value);
    StoreUshort(Data + 2, (USHORT)(Value >> 16));
}

USHORT
LoadUshort(
    _In_reads_bytes_(2) const UCHAR *Data)
{
    return (USHORT)(Data[0] | (Data[1] << 8));
}

ULONG
LoadUlong(
    _In_reads_bytes_(4) const UCHAR *Data)
{
    return LoadUshort(Data) | ((ULONG)LoadUshort(Data + 2) << 16);
}

FLOAT
LoadFloat(
    _In_reads_bytes_(4) const UCHAR *Data)
{
    ULONG Bits = LoadUlong(Data);
    FLOAT Value;

    memcpy(&Value, &Bits, sizeof(Value));
    return Value;
}

VOID
AppendUshort(
    _Inout_ PBUFFER Buffer,
    _In_ USHORT Value)
{
    UCHAR Data[2];

    StoreUshort(Data, Value);
    AppendBytes(Buffer, Data, sizeof(Data));
}

VOID
AppendUlong(
    _Inout_ PBUFFER Buffer,
    _In_ ULONG Value)
{
    UCHAR Data[4];

    StoreUlong(Data, Value);
    AppendBytes(Buffer, Data, sizeof(Data));
}

VOID
AppendFloat(
    _Inout_ PBUFFER Buffer,
    _In_ FLOAT Value)
{
    ULONG Bits;

    memcpy(&Bits, &Value, sizeof(Bits));
    AppendUlong(Buffer, Bits);
}

/** printf onto the end of a buffer, without a terminator. */
VOID
AppendFormat(
    _Inout_ PBUFFER Buffer,
    _In_z_ _Printf_format_string_ PCSTR Format,
    ...)
{
    va_list Arguments;
    PSTR Text;

    va_start(Arguments, Format);
    Text = FormatArguments(Format, Arguments);
    va_end(Arguments);
    AppendBytes(Buffer, Text, strlen(Text));
}

/** Appends zeros up to the next multiple of Boundary, a power of two. */
VOID
PadBuffer(
    _Inout_ PBUFFER Buffer,
    _In_ SIZE_T Boundary)
{
    AppendBytes(Buffer, NULL, ALIGN_UP_TO(Buffer->Size, Boundary) - Buffer->Size);
}

/* Text encodings. Lone surrogates survive a round trip, Windows does not reject them either. */

static
BOOLEAN
ReadUtf8Character(
    _Inout_ PCSTR *Cursor,
    _Out_ PULONG Character)
{
    const UCHAR *Text = (const UCHAR *)*Cursor;
    static const ULONG Minimum[] = { 0, 0x80, 0x800, 0x10000 };
    ULONG Extra, Value, i;

    if (Text[0] < 0x80)
    {
        *Character = Text[0];
        *Cursor += 1;
        return TRUE;
    }
    if (Text[0] >= 0xC0 && Text[0] < 0xE0)
    {
        Extra = 1;
        Value = Text[0] & 0x1F;
    }
    else if (Text[0] >= 0xE0 && Text[0] < 0xF0)
    {
        Extra = 2;
        Value = Text[0] & 0x0F;
    }
    else if (Text[0] >= 0xF0 && Text[0] < 0xF8)
    {
        Extra = 3;
        Value = Text[0] & 0x07;
    }
    else
    {
        return FALSE;
    }

    for (i = 1; i <= Extra; i++)
    {
        if ((Text[i] & 0xC0) != 0x80)
            return FALSE;
        Value = (Value << 6) | (Text[i] & 0x3F);
    }
    if (Value < Minimum[Extra] || Value > 0x10FFFF)
        return FALSE;
    *Character = Value;
    *Cursor += Extra + 1;
    return TRUE;
}

BOOLEAN
IsValidUtf8(
    _In_z_ PCSTR Text)
{
    ULONG Character;

    while (*Text)
    {
        if (!ReadUtf8Character(&Text, &Character))
            return FALSE;
    }
    return TRUE;
}

/** Appends UTF-8 text as UTF-16 and returns the number of code units. */
ULONG
AppendUtf16(
    _Inout_ PBUFFER Buffer,
    _In_z_ PCSTR Text)
{
    ULONG Character, Count = 0;

    while (*Text)
    {
        if (!ReadUtf8Character(&Text, &Character))
            Fail(NULL, "text is not valid UTF-8");
        if (Character >= 0x10000)
        {
            Character -= 0x10000;
            AppendUshort(Buffer, (USHORT)(0xD800 + (Character >> 10)));
            Character = 0xDC00 + (Character & 0x3FF);
            Count++;
        }
        AppendUshort(Buffer, (USHORT)Character);
        Count++;
    }
    return Count;
}

/** Like AppendUtf16, with a terminator that is part of the count. */
ULONG
AppendUtf16Z(
    _Inout_ PBUFFER Buffer,
    _In_z_ PCSTR Text)
{
    ULONG Count = AppendUtf16(Buffer, Text);

    AppendUshort(Buffer, 0);
    return Count + 1;
}

VOID
AppendUtf8Character(
    _Inout_ PBUFFER Buffer,
    _In_ ULONG Character)
{
    UCHAR Data[4];
    ULONG Size;

    if (Character < 0x80)
    {
        Data[0] = (UCHAR)Character;
        Size = 1;
    }
    else if (Character < 0x800)
    {
        Data[0] = (UCHAR)(0xC0 | (Character >> 6));
        Data[1] = (UCHAR)(0x80 | (Character & 0x3F));
        Size = 2;
    }
    else if (Character < 0x10000)
    {
        Data[0] = (UCHAR)(0xE0 | (Character >> 12));
        Data[1] = (UCHAR)(0x80 | ((Character >> 6) & 0x3F));
        Data[2] = (UCHAR)(0x80 | (Character & 0x3F));
        Size = 3;
    }
    else
    {
        Data[0] = (UCHAR)(0xF0 | (Character >> 18));
        Data[1] = (UCHAR)(0x80 | ((Character >> 12) & 0x3F));
        Data[2] = (UCHAR)(0x80 | ((Character >> 6) & 0x3F));
        Data[3] = (UCHAR)(0x80 | (Character & 0x3F));
        Size = 4;
    }
    AppendBytes(Buffer, Data, Size);
}

/** Converts UTF-16 data to a new UTF-8 string. */
_Ret_z_
PSTR
CopyUtf16(
    _In_reads_bytes_(Count * 2) const UCHAR *Data,
    _In_ SIZE_T Count)
{
    BUFFER Buffer = { 0 };
    SIZE_T i;

    for (i = 0; i < Count; i++)
    {
        ULONG Character = LoadUshort(Data + 2 * i);

        if (Character >= 0xD800 && Character < 0xDC00 && i + 1 < Count)
        {
            ULONG Low = LoadUshort(Data + 2 * i + 2);

            if (Low >= 0xDC00 && Low < 0xE000)
            {
                Character = 0x10000 + ((Character - 0xD800) << 10) + (Low - 0xDC00);
                i++;
            }
        }
        AppendUtf8Character(&Buffer, Character);
    }
    AppendBytes(&Buffer, NULL, 1);
    return (PSTR)Buffer.Data;
}

/** Shortest text that reads back as the same float. */
_Ret_z_
PSTR
FormatFloat(
    _In_ FLOAT Value)
{
    CHAR Text[64];
    int Digits;

    for (Digits = 1; Digits < 10; Digits++)
    {
        snprintf(Text, sizeof(Text), "%.*g", Digits, Value);
        if ((FLOAT)strtod(Text, NULL) == Value)
            break;
    }
    /* Few digits make %g write 30 as 3e+01 */
    if (strchr(Text, 'e') && (Value >= 1.0f || Value <= -1.0f) && Value < 1e9f && Value > -1e9f)
        snprintf(Text, sizeof(Text), "%.0f", Value);
    if (!strpbrk(Text, ".en"))
        strcat(Text, ".0");
    return CopyString(Text);
}

/* Files. Paths are UTF-8 and use forward slashes. */

#ifdef _WIN32
static
wchar_t *
WidePath(
    _In_z_ PCSTR Path)
{
    BUFFER Buffer = { 0 };

    AppendUtf16Z(&Buffer, Path);
    return (wchar_t *)Buffer.Data;
}
#endif

static
FILE *
OpenPath(
    _In_z_ PCSTR Path,
    _In_ BOOLEAN IsWrite)
{
#ifdef _WIN32
    return _wfopen(WidePath(Path), IsWrite ? L"wb" : L"rb");
#else
    return fopen(Path, IsWrite ? "wb" : "rb");
#endif
}

/** Reads a file and returns FALSE when it cannot be opened. */
BOOLEAN
ReadWholeFile(
    _In_z_ PCSTR Path,
    _Out_ PBUFFER Buffer)
{
    FILE *File = OpenPath(Path, FALSE);
    UCHAR Chunk[16384];
    SIZE_T Size;
    BOOLEAN IsRead;

    memset(Buffer, 0, sizeof(*Buffer));
    if (!File)
        return FALSE;
    while ((Size = fread(Chunk, 1, sizeof(Chunk), File)) != 0)
        AppendBytes(Buffer, Chunk, Size);
    IsRead = !ferror(File);
    fclose(File);
    return IsRead;
}

/* Files the compile read, for the dependency file */
static STRING_LIST Dependencies;

static
VOID
AddDependency(
    _In_z_ PCSTR Path)
{
    if (!ContainsString(&Dependencies, Path))
        AddString(&Dependencies, Path);
}

/** Reads a file the output depends on, and fails when that is not possible. */
VOID
LoadFile(
    _In_opt_ PCLOCATION Where,
    _In_z_ PCSTR Path,
    _Out_ PBUFFER Buffer)
{
    if (!ReadWholeFile(Path, Buffer))
        Fail(Where, "cannot read %s", Path);
    AddDependency(Path);
}

VOID
SaveFile(
    _In_z_ PCSTR Path,
    _In_ PCBUFFER Buffer)
{
    FILE *File = OpenPath(Path, TRUE);
    BOOLEAN IsWritten;

    if (!File)
        Fail(NULL, "cannot write %s: %s", Path, strerror(errno));
    IsWritten = fwrite(Buffer->Data, 1, Buffer->Size, File) == Buffer->Size;
    if (fclose(File) || !IsWritten)
        Fail(NULL, "cannot write %s", Path);
}

/** Creates a folder and the ones above it. */
VOID
CreateFolders(
    _In_z_ PCSTR Path)
{
    PSTR Copy = CopyString(Path);
    PSTR Cursor;

    for (Cursor = Copy; ; Cursor++)
    {
        if (*Cursor && *Cursor != '/' && *Cursor != '\\')
            continue;
        if (Cursor != Copy && Cursor[-1] != ':')
        {
            CHAR Saved = *Cursor;

            /* A folder that is really missing shows up when its first file is written */
            *Cursor = ANSI_NULL;
#ifdef _WIN32
            _wmkdir(WidePath(Copy));
#else
            mkdir(Copy, 0777);
#endif
            *Cursor = Saved;
        }
        if (!*Cursor)
            break;
    }
}

/** Lists the entries of a folder in name order. */
VOID
ListFolder(
    _In_z_ PCSTR Path,
    _Inout_ PSTRING_LIST Names)
{
    ULONG i, j;
#ifdef _WIN32
    struct _wfinddata_t Data;
    intptr_t Handle = _wfindfirst(WidePath(FormatString("%s/*", Path)), &Data);

    if (Handle == -1)
        return;
    do
    {
        AddString(Names, CopyUtf16((const UCHAR *)Data.name, wcslen(Data.name)));
    } while (!_wfindnext(Handle, &Data));
    _findclose(Handle);
#else
    DIR *Folder = opendir(Path);
    struct dirent *Entry;

    if (!Folder)
        return;
    while ((Entry = readdir(Folder)) != NULL)
        AddString(Names, Entry->d_name);
    closedir(Folder);
#endif

    for (i = 1; i < Names->Count; i++)
    {
        PSTR Name = Names->Items[i];

        for (j = i; j && strcmp(Names->Items[j - 1], Name) > 0; j -= 1)
            Names->Items[j] = Names->Items[j - 1];
        Names->Items[j] = Name;
    }
}

/** Returns the name after the last separator. */
PCSTR
GetFileName(
    _In_z_ PCSTR Path)
{
    PCSTR Name = Path;

    for (; *Path; Path++)
    {
        if (*Path == '/' || *Path == '\\')
            Name = Path + 1;
    }
    return Name;
}

/** Returns the folder of a file, "." when the path has none. */
_Ret_z_
PSTR
GetFolder(
    _In_z_ PCSTR Path)
{
    PCSTR Name = GetFileName(Path);

    if (Name == Path)
        return CopyString(".");
    if (Name == Path + 1)
        return CopyRange(Path, 1);
    return CopyRange(Path, Name - Path - 1);
}

static
BOOLEAN
IsAbsolutePath(
    _In_z_ PCSTR Path)
{
    return Path[0] == '/' || Path[0] == '\\' || (Path[0] && Path[1] == ':');
}

/** Resolves "." and "..", and turns backslashes into slashes. */
static
PSTR
NormalizePath(
    _In_z_ PCSTR Path)
{
    STRING_LIST Parts = { 0 };
    BUFFER Buffer = { 0 };
    ULONG i, Skip = 0, Floor;
    PCSTR Start = Path;

    if (Path[0] && Path[1] == ':')
        Skip = 2;
    AppendBytes(&Buffer, Path, Skip);
    Path += Skip;
    if (*Path == '/' || *Path == '\\')
    {
        AppendBytes(&Buffer, "/", 1);
        /* A second slash opens a UNC name */
        if (!Skip && (Path[1] == '/' || Path[1] == '\\'))
            AppendBytes(&Buffer, "/", 1);
    }

    while (*Path)
    {
        SIZE_T Length = strcspn(Path, "/\\");

        if (Length == 2 && !memcmp(Path, "..", 2) && Parts.Count &&
            strcmp(Parts.Items[Parts.Count - 1], ".."))
        {
            Parts.Count -= 1;
        }
        else if (Length && !(Length == 1 && *Path == '.') &&
                 !(Length == 2 && !memcmp(Path, "..", 2) && IsAbsolutePath(Start)))
        {
            AddString(&Parts, CopyRange(Path, Length));
        }
        Path += Length;
        if (*Path)
            Path++;
    }

    Floor = (ULONG)Buffer.Size;
    for (i = 0; i < Parts.Count; i++)
        AppendFormat(&Buffer, "%s%s", i ? "/" : "", Parts.Items[i]);
    if (!Floor && !Parts.Count)
        AppendBytes(&Buffer, ".", 1);
    AppendBytes(&Buffer, NULL, 1);
    return (PSTR)Buffer.Data;
}

/** Resolves a path against a folder, unless it is absolute already. */
_Ret_z_
PSTR
JoinPath(
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Path)
{
    if (IsAbsolutePath(Path))
        return NormalizePath(Path);
    return NormalizePath(FormatString("%s/%s", Folder, Path));
}

/** Resolves a path against the current folder. */
_Ret_z_
PSTR
GetFullPath(
    _In_z_ PCSTR Path)
{
#ifdef _WIN32
    wchar_t *Folder = _wgetcwd(NULL, 0);

    if (!Folder)
        Fail(NULL, "cannot get the current folder");
    return JoinPath(CopyUtf16((const UCHAR *)Folder, wcslen(Folder)), Path);
#else
    CHAR Folder[4096];

    if (!getcwd(Folder, sizeof(Folder)))
        Fail(NULL, "cannot get the current folder");
    return JoinPath(Folder, Path);
#endif
}

/** Writes a path relative to a folder, or in full when they share no root. */
_Ret_z_
PSTR
GetRelativePath(
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Path)
{
    PSTR From = FormatString("%s/", GetFullPath(Folder));
    PSTR To = GetFullPath(Path);
    SIZE_T i, Common = 0;
    BUFFER Buffer = { 0 };

    for (i = 0; From[i] && To[i] && ToLower(From[i]) == ToLower(To[i]); i++)
    {
        if (From[i] == '/')
            Common = i + 1;
    }
    if (!Common)
        return To;
    for (i = Common; From[i]; i++)
    {
        if (From[i] == '/')
            AppendBytes(&Buffer, "../", 3);
    }
    AppendFormat(&Buffer, "%s", To + Common);
    AppendBytes(&Buffer, NULL, 1);
    return (PSTR)Buffer.Data;
}

static
VOID
AppendMakePath(
    _Inout_ PBUFFER Buffer,
    _In_z_ PCSTR Path)
{
    for (; *Path; Path++)
    {
        if (*Path == ' ' || *Path == '#')
            AppendBytes(Buffer, "\\", 1);
        else if (*Path == '$')
            AppendBytes(Buffer, "$", 1);
        AppendBytes(Buffer, *Path == '\\' ? "/" : Path, 1);
    }
}

/** Writes a make rule that lists every file read so far. */
VOID
SaveDependencies(
    _In_z_ PCSTR Path,
    _In_z_ PCSTR Output)
{
    BUFFER Buffer = { 0 };
    ULONG i;

    AppendMakePath(&Buffer, Output);
    AppendBytes(&Buffer, ":", 1);
    for (i = 0; i < Dependencies.Count; i++)
    {
        AppendBytes(&Buffer, " \\\n  ", 5);
        AppendMakePath(&Buffer, GetFullPath(Dependencies.Items[i]));
    }
    AppendBytes(&Buffer, "\n", 1);
    SaveFile(Path, &Buffer);
}
