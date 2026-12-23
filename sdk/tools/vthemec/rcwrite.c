/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: writes the resources as files with a resource script
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#define BMP_FILE_HEADER_SIZE 14

/** Writes text as a resource script string, with everything outside ASCII escaped. */
static
VOID
AppendScriptString(
    _Inout_ PBUFFER Script,
    _In_z_ PCSTR Text,
    _In_ BOOLEAN IsWide)
{
    BUFFER Units = { 0 };
    ULONG Count = AppendUtf16(&Units, Text);
    ULONG i;

    AppendFormat(Script, IsWide ? "L\"" : "\"");
    for (i = 0; i < Count; i++)
    {
        USHORT Unit = LoadUshort(Units.Data + 2 * i);

        if (Unit == '"')
            AppendFormat(Script, "\"\"");
        else if (Unit == '\\')
            AppendFormat(Script, "\\\\");
        else if (Unit >= 0x20 && Unit < 0x7F)
            AppendFormat(Script, "%c", Unit);
        else
            AppendFormat(Script, "\\x%04X", Unit);
    }
    AppendFormat(Script, "\"");
}

static
VOID
WriteVersionScript(
    _In_ PCVERSION_INFO Version,
    _Inout_ PBUFFER Script)
{
    ULONG i, j;

    AppendFormat(Script, "1 VERSIONINFO\n");
    AppendFormat(Script, "FILEVERSION %u,%u,%u,%u\n", Version->FileVersion[0], Version->FileVersion[1],
                 Version->FileVersion[2], Version->FileVersion[3]);
    AppendFormat(Script, "PRODUCTVERSION %u,%u,%u,%u\n", Version->ProductVersion[0], Version->ProductVersion[1],
                 Version->ProductVersion[2], Version->ProductVersion[3]);
    AppendFormat(Script, "FILEFLAGSMASK 0x%X\nFILEFLAGS 0x%X\nFILEOS 0x%X\nFILETYPE 0x%X\nFILESUBTYPE 0x%X\n",
                 (unsigned int)Version->FileFlagsMask, (unsigned int)Version->FileFlags, (unsigned int)Version->FileOs,
                 (unsigned int)Version->FileType, (unsigned int)Version->FileSubtype);
    AppendFormat(Script, "BEGIN\n");
    if (Version->BlockCount)
    {
        AppendFormat(Script, "    BLOCK \"StringFileInfo\"\n    BEGIN\n");
        for (i = 0; i < Version->BlockCount; i++)
        {
            AppendFormat(Script, "        BLOCK ");
            AppendScriptString(Script, Version->Blocks[i].Name, FALSE);
            AppendFormat(Script, "\n        BEGIN\n");
            for (j = 0; j < Version->Blocks[i].Count; j++)
            {
                AppendFormat(Script, "            VALUE ");
                AppendScriptString(Script, Version->Blocks[i].Strings[j].Name, FALSE);
                AppendFormat(Script, ", ");
                AppendScriptString(Script, Version->Blocks[i].Strings[j].Value, TRUE);
                AppendFormat(Script, "\n");
            }
            AppendFormat(Script, "        END\n");
        }
        AppendFormat(Script, "    END\n");
    }
    if (Version->TranslationCount)
    {
        AppendFormat(Script, "    BLOCK \"VarFileInfo\"\n    BEGIN\n        VALUE \"Translation\"");
        for (i = 0; i < Version->TranslationCount; i++)
            AppendFormat(Script, ", 0x%X", Version->Translations[i]);
        AppendFormat(Script, "\n    END\n");
    }
    AppendFormat(Script, "END\n\n");
}

/** Saves the data of one resource and returns its path relative to the script. */
static
PSTR
SaveResourceData(
    _In_ PCRESOURCE Resource,
    _In_z_ PCSTR Folder)
{
    PSTR Name = Resource->Name ? CopyString(Resource->Name) : FormatString("%u", (unsigned int)Resource->NameId);
    PCSTR Data = (PCSTR)Resource->Data.Data;
    BUFFER File = { 0 };
    PSTR Path, Cursor;

    for (Cursor = Name; *Cursor; Cursor++)
    {
        if (strchr("\\/:*?\"<>| ", *Cursor))
            *Cursor = '_';
    }

    if (!Resource->TypeName)
    {
        ULONG HeaderSize = LoadUlong(Resource->Data.Data);
        ULONG Depth = LoadUshort(Resource->Data.Data + 14);
        ULONG Colors = LoadUlong(Resource->Data.Data + 32);
        ULONG Masks = HeaderSize == 40 && LoadUlong(Resource->Data.Data + 16) == 3 ? 12 : 0;

        /* The resource compiler wants the file header the bitmap resource leaves out */
        if (!Colors && Depth <= 8)
            Colors = 1u << Depth;
        Path = FormatString("bitmaps/%s.bmp", Name);
        AppendBytes(&File, "BM", 2);
        AppendUlong(&File, BMP_FILE_HEADER_SIZE + (ULONG)Resource->Data.Size);
        AppendUlong(&File, 0);
        AppendUlong(&File, BMP_FILE_HEADER_SIZE + HeaderSize + Masks + 4 * Colors);
    }
    else if (!strcmp(Resource->TypeName, "IMAGE"))
    {
        Path = FormatString("images/%s.%s", Name, Resource->Data.Size > 1 && !memcmp(Data, "BM", 2) ? "bmp" : "png");
    }
    else if (!strcmp(Resource->TypeName, "TEXTFILE"))
    {
        Path = FormatString("textfiles/%s.ini", Name);
    }
    else
    {
        BOOLEAN IsNamed = Resource->Name && strcmp(Resource->Name, Resource->TypeName);

        Path = FormatString("data/%s%s%s.bin", Resource->TypeName, IsNamed || Resource->NameId > 1 ? "_" : "",
                            IsNamed || Resource->NameId > 1 ? Name : "");
    }
    AppendBytes(&File, Resource->Data.Data, Resource->Data.Size);
    CreateFolders(GetFolder(FormatString("%s/%s", Folder, Path)));
    SaveFile(FormatString("%s/%s", Folder, Path), &File);
    return Path;
}

/** Writes a CMake project that links the script into a style. */
static
VOID
WriteCMakeLists(
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Name,
    _In_ PCSTRING_LIST Files)
{
    BUFFER Text = { 0 };
    ULONG i;

    AppendFormat(&Text, "# Written by vthemec\n\n");
    AppendFormat(&Text, "if(NOT DEFINED PROJECT_NAME)\n");
    AppendFormat(&Text, "    cmake_minimum_required(VERSION 3.17)\n");
    AppendFormat(&Text, "    project(\"%s\" LANGUAGES C RC)\n", Name);
    AppendFormat(&Text, "endif()\n\n");
    AppendFormat(&Text, "add_library(\"%s\" MODULE \"%s.rc\")\n", Name, Name);
    AppendFormat(&Text, "set_target_properties(\"%s\" PROPERTIES PREFIX \"\" SUFFIX \".msstyles\" LINKER_LANGUAGE C)\n",
                 Name);
    AppendFormat(&Text, "if(COMMAND set_module_type)\n");
    AppendFormat(&Text, "    # Inside the ReactOS tree\n");
    AppendFormat(&Text, "    set_module_type(\"%s\" win32dll UNICODE ENTRYPOINT 0)\n", Name);
    AppendFormat(&Text, "    set_target_properties(\"%s\" PROPERTIES SUFFIX \".msstyles\")\n", Name);
    AppendFormat(&Text, "elseif(MSVC)\n");
    AppendFormat(&Text, "    target_link_options(\"%s\" PRIVATE /NOENTRY /NODEFAULTLIB /MANIFEST:NO)\n", Name);
    AppendFormat(&Text, "else()\n");
    AppendFormat(&Text, "    target_link_options(\"%s\" PRIVATE -nostdlib -Wl,-e,0)\n", Name);
    AppendFormat(&Text, "endif()\n\n");
    AppendFormat(&Text, "set_source_files_properties(\"%s.rc\" PROPERTIES OBJECT_DEPENDS \"", Name);
    for (i = 0; i < Files->Count; i++)
        AppendFormat(&Text, "%s${CMAKE_CURRENT_SOURCE_DIR}/%s", i ? ";" : "", Files->Items[i]);
    AppendFormat(&Text, "\")\n");
    SaveFile(FormatString("%s/CMakeLists.txt", Folder), &Text);
}

/**
 * Writes the resources as separate files, with a script and a CMakeLists.txt that build the style.
 *
 * @param Set     Resources without the string table and version, which go into the script as text.
 * @param Folder  Output folder.
 * @param Name    Name of the script and the CMake target.
 */
VOID
SaveResourceScript(
    _In_ PCRESOURCE_SET Set,
    _In_z_ PCSTR Folder,
    _In_z_ PCSTR Name)
{
    BUFFER Script = { 0 };
    STRING_LIST Files = { 0 };
    ULONG i;

    CreateFolders(Folder);
    AppendFormat(&Script, "/* Written by vthemec */\n\n");
    AppendFormat(&Script, "LANGUAGE 0x%X, 0x%X\n\n", (unsigned int)(Set->Language & 0x3FF),
                 (unsigned int)(Set->Language >> 10));
    if (Set->Version)
        WriteVersionScript(Set->Version, &Script);
    if (Set->StringCount)
    {
        AppendFormat(&Script, "STRINGTABLE\nBEGIN\n");
        for (i = 0; i < Set->StringCount; i++)
        {
            AppendFormat(&Script, "    %u, ", (unsigned int)Set->Strings[i].Id);
            AppendScriptString(&Script, Set->Strings[i].Text, TRUE);
            AppendFormat(&Script, "\n");
        }
        AppendFormat(&Script, "END\n\n");
    }

    for (i = 0; i < Set->Count; i++)
    {
        PCRESOURCE Resource = &Set->Items[i];
        PSTR Path = SaveResourceData(Resource, Folder);

        AddString(&Files, Path);
        if (Resource->Name)
            AppendFormat(&Script, "%s", Resource->Name);
        else
            AppendFormat(&Script, "%u", (unsigned int)Resource->NameId);
        AppendFormat(&Script, " %s \"%s\"\n", Resource->TypeName ? Resource->TypeName : "BITMAP", Path);
    }
    SaveFile(FormatString("%s/%s.rc", Folder, Name), &Script);
    WriteCMakeLists(Folder, Name, &Files);
}
