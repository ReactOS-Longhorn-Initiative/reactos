/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: command line of the visual style compiler
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

#ifdef _WIN32
#include <locale.h>
#include <wchar.h>
#endif

typedef struct _OPTIONS
{
    PCSTR Output;
    PCSTR Machine;
    PCSTR DependencyFile;
    PCSTR Mui[2];
    LOAD_OPTIONS Load;
    PCSTR Inputs[2];
    ULONG InputCount;
} OPTIONS, *POPTIONS;

typedef
int
COMMAND_HANDLER(
    _In_ const OPTIONS *Options);

static
int
PrintUsage(VOID)
{
    fputs("vthemec: compiler for visual styles (.msstyles)\n"
          "\n"
          "vthemec compile <project> -o <style>      builds a style\n"
          "vthemec rc <project> -o <folder>          writes a resource script and CMakeLists.txt instead\n"
          "vthemec decompile <style> -o <folder>     turns a style into an XML project\n"
          "vthemec check <style>                     looks for what uxtheme would reject\n"
          "vthemec compare <style> <style>           lists the differences of two styles\n"
          "\n"
          "-t <target>      xp, win2003, vista, win7, win8, win81, win10 or a number like 0x601\n"
          "-m <machine>     i386, amd64, arm or arm64\n"
          "-D <name=value>  sets a variable of the project\n"
          "-d <file>        writes the files the output depends on as a make rule\n"
          "-mui <file>      strings of the style, -mui2 for the second one of compare\n", stderr);
    return 2;
}

static
PSTYLE
LoadProjectFile(
    _In_ const OPTIONS *Options)
{
    PCSTR Path = Options->Inputs[0];
    BUFFER File;
    PSTYLE Style;

    if (!ReadWholeFile(Path, &File))
        Fail(NULL, "cannot read %s", Path);
    if (File.Size >= 2 && !memcmp(File.Data, "MZ", 2))
        Fail(NULL, "%s is a compiled style, decompile it first", Path);
    Style = LoadProject(Path, &Options->Load);
    if (!Style->ClassCount)
        Fail(NULL, "%s has no classes", Path);
    return Style;
}

static
PSTYLE
CompileInput(
    _In_ const OPTIONS *Options,
    _Out_ PRESOURCE_SET Resources)
{
    PSTYLE Style = LoadProjectFile(Options);

    if (Style->Target < TARGET_VISTA)
    {
        CompileXpStyle(Style, Resources);
    }
    else
    {
        BuildAtlases(Style);
        CompileStyle(Style, Resources);
    }
    return Style;
}

static
int
RunCompile(
    _In_ const OPTIONS *Options)
{
    RESOURCE_SET Resources;
    PSTYLE Style = CompileInput(Options, &Resources);
    PCSTR MachineName = Options->Machine ? Options->Machine : Style->Machine ? Style->Machine : DEFAULT_MACHINE;
    USHORT Machine;

    if (!FindMachine(MachineName, &Machine))
        Fail(NULL, "unknown machine %s", MachineName);
    BuildStringTable(&Resources);
    if (Resources.Version)
    {
        BUFFER Version;

        BuildVersionResource(Resources.Version, &Version);
        AddResource(&Resources, NULL, RESOURCE_VERSION, NULL, 1)->Data = Version;
    }
    SaveModule(&Resources, Machine, Style->Target, Options->Output);
    if (Options->DependencyFile)
        SaveDependencies(Options->DependencyFile, Options->Output);
    return 0;
}

static
int
RunResourceScript(
    _In_ const OPTIONS *Options)
{
    RESOURCE_SET Resources;
    PSTR Name, Dot;

    CompileInput(Options, &Resources);
    Name = CopyString(GetFileName(GetFullPath(Options->Output)));
    Dot = strchr(Name, '.');
    if (Dot)
        *Dot = ANSI_NULL;
    SaveResourceScript(&Resources, Options->Output, Name);
    if (Options->DependencyFile)
        SaveDependencies(Options->DependencyFile, FormatString("%s/%s.rc", Options->Output, Name));
    return 0;
}

static
int
RunDecompile(
    _In_ const OPTIONS *Options)
{
    PSTYLE Style = DecompileStyle(OpenCompiledStyle(Options->Inputs[0], Options->Mui[0]));

    SaveProject(Style, FormatString("%s/theme.xml", Options->Output));
    return 0;
}

static
int
RunCheck(
    _In_ const OPTIONS *Options)
{
    return CheckStyle(OpenCompiledStyle(Options->Inputs[0], Options->Mui[0])) ? 1 : 0;
}

static
int
RunCompare(
    _In_ const OPTIONS *Options)
{
    return CompareStyles(OpenCompiledStyle(Options->Inputs[0], Options->Mui[0]),
                         OpenCompiledStyle(Options->Inputs[1], Options->Mui[1])) ? 1 : 0;
}

static const struct
{
    PCSTR Name;
    ULONG InputCount;
    BOOLEAN NeedsOutput;
    COMMAND_HANDLER *Handler;
} Commands[] =
{
    { "compile", 1, TRUE, RunCompile },
    { "rc", 1, TRUE, RunResourceScript },
    { "decompile", 1, TRUE, RunDecompile },
    { "check", 1, FALSE, RunCheck },
    { "compare", 2, FALSE, RunCompare },
};

/** Reads the arguments after the command and returns FALSE when they make no sense. */
static
BOOLEAN
ParseArguments(
    _In_ int Count,
    _In_reads_(Count) PSTR *Arguments,
    _Out_ POPTIONS Options)
{
    int i;

    memset(Options, 0, sizeof(*Options));
    for (i = 0; i < Count; i++)
    {
        PCSTR Argument = Arguments[i];
        PCSTR Value;

        if (Argument[0] != '-')
        {
            if (Options->InputCount == ARRAYSIZE(Options->Inputs))
                return FALSE;
            Options->Inputs[Options->InputCount++] = Argument;
            continue;
        }
        if (Argument[1] == 'D' && Argument[2])
        {
            Value = Argument + 2;
        }
        else
        {
            if (++i == Count)
                Fail(NULL, "%s needs a value", Argument);
            Value = Arguments[i];
        }

        if (Argument[1] == 'D')
        {
            PCSTR Equals = strchr(Value, '=');

            if (Equals)
                SetVariable(&Options->Load.Definitions, CopyRange(Value, Equals - Value), Equals + 1, TRUE);
            else
                SetVariable(&Options->Load.Definitions, Value, "1", TRUE);
        }
        else if (!strcmp(Argument, "-o"))
        {
            Options->Output = Value;
        }
        else if (!strcmp(Argument, "-m"))
        {
            Options->Machine = Value;
        }
        else if (!strcmp(Argument, "-t"))
        {
            if (!ParseTarget(Value, &Options->Load.Target))
                Fail(NULL, "unknown target %s", Value);
        }
        else if (!strcmp(Argument, "-d"))
        {
            Options->DependencyFile = Value;
        }
        else if (!strcmp(Argument, "-mui"))
        {
            Options->Mui[0] = Value;
        }
        else if (!strcmp(Argument, "-mui2"))
        {
            Options->Mui[1] = Value;
        }
        else
        {
            Fail(NULL, "unknown option %s", Argument);
        }
    }
    return TRUE;
}

#ifdef _WIN32
/** Turns an argument in the ANSI code page into UTF-8. */
static
PSTR
ConvertArgument(
    _In_z_ PCSTR Argument)
{
    SIZE_T Length = strlen(Argument) + 1;
    wchar_t *Wide = Allocate(Length * sizeof(*Wide));

    if (mbstowcs(Wide, Argument, Length) == (size_t)-1)
        Fail(NULL, "cannot convert the argument %s", Argument);
    return CopyUtf16((const UCHAR *)Wide, wcslen(Wide));
}
#endif

int
main(
    int argc,
    char **argv)
{
    OPTIONS Options;
    ULONG i;

#ifdef _WIN32
    int Index;

    setlocale(LC_CTYPE, "");
    for (Index = 1; Index < argc; Index++)
        argv[Index] = ConvertArgument(argv[Index]);
    setlocale(LC_CTYPE, "C");
#endif

    if (argc < 2 || !ParseArguments(argc - 2, argv + 2, &Options))
        return PrintUsage();
    for (i = 0; i < ARRAYSIZE(Commands); i++)
    {
        if (strcmp(Commands[i].Name, argv[1]))
            continue;
        if (Options.InputCount != Commands[i].InputCount || (Options.Output != NULL) != Commands[i].NeedsOutput)
            return PrintUsage();
        return Commands[i].Handler(&Options);
    }
    return PrintUsage();
}
