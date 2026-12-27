/*
 * PROJECT:     ReactOS Modern Frame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Entry point and command line
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "modernframe.h"

typedef HRESULT (WINAPI *PFN_GET_CLASS_OBJECT)(
    _In_ REFCLSID Clsid,
    _In_ REFIID Iid,
    _Outptr_ void **Object);
typedef HRESULT (WINAPI *PFN_RUN_MODE)(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ int ShowCommand);

static const struct
{
    PCWSTR Name;
    PFN_RUN_MODE Run;
    UINT ErrorText;
} Modes[] =
{
    { L"frame", RunFrame, IDS_NO_FRAME },
    { L"tree", RunTree, IDS_NO_TREE },
};

static PFN_GET_CLASS_OBJECT GetClassObjectProc;

static
VOID
WINAPI
ShowText(
    _In_ UINT TextId,
    _In_ HRESULT Result)
{
    WCHAR Title[64], Text[512], Message[600];

    LoadStringW(GetModuleHandleW(NULL), IDS_TITLE, Title, ARRAYSIZE(Title));
    LoadStringW(GetModuleHandleW(NULL), TextId, Text, ARRAYSIZE(Text));

    if (FAILED(Result))
    {
        wnsprintfW(Message, ARRAYSIZE(Message), L"%s (0x%08lX)", Text, Result);
        MessageBoxW(NULL, Message, Title, MB_OK | MB_ICONERROR);
        return;
    }

    MessageBoxW(NULL, Text, Title, MB_OK | MB_ICONINFORMATION);
}

static
HRESULT
WINAPI
LoadFrameDll(
    _In_opt_z_ PCWSTR GivenPath)
{
    WCHAR Path[MAX_PATH];
    HMODULE Module;

    if (GivenPath)
    {
        DWORD Length = GetFullPathNameW(GivenPath, ARRAYSIZE(Path), Path, NULL);
        if (!Length)
            return HRESULT_FROM_WIN32(GetLastError());
        if (Length >= ARRAYSIZE(Path))
            return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);

        Module = LoadLibraryExW(Path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    }
    else
    {
        Module = LoadLibraryW(L"explorerframe.dll");
    }

    if (!Module)
        return HRESULT_FROM_WIN32(GetLastError());

    GetClassObjectProc = (PFN_GET_CLASS_OBJECT)GetProcAddress(Module, "DllGetClassObject");
    return GetClassObjectProc ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

HRESULT
WINAPI
CreateFrameObject(
    _In_ REFCLSID Clsid,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    IClassFactory *Factory;
    HRESULT Result;

    *Object = NULL;
    Result = GetClassObjectProc(Clsid, IID_IClassFactory, (void **)&Factory);
    if (FAILED(Result))
        return Result;

    Result = Factory->CreateInstance(NULL, Iid, Object);
    Factory->Release();
    return Result;
}

static
HRESULT
WINAPI
ParseFolder(
    _In_opt_z_ PCWSTR Name,
    _Outptr_ PIDLIST_ABSOLUTE *Folder)
{
    WCHAR Path[MAX_PATH];

    if (!Name)
        return SHGetFolderLocation(NULL, CSIDL_DRIVES, NULL, 0, Folder);

    /* Names like ::{CLSID} have to stay as they are */
    if (PathFileExistsW(Name))
    {
        DWORD Length = GetFullPathNameW(Name, ARRAYSIZE(Path), Path, NULL);
        if (Length && Length < ARRAYSIZE(Path))
            Name = Path;
    }

    return SHParseDisplayName(Name, NULL, Folder, 0, NULL);
}

static
int
WINAPI
RunCommandLine(
    _In_ int Count,
    _In_reads_(Count) PWSTR *Arguments,
    _In_ int ShowCommand)
{
    PIDLIST_ABSOLUTE Folder;
    HRESULT Result;
    UINT Mode = 0;

    if (Count > 1)
    {
        while (Mode < ARRAYSIZE(Modes) && _wcsicmp(Arguments[1], Modes[Mode].Name))
            Mode++;
    }

    if (Mode == ARRAYSIZE(Modes) || Count > 4)
    {
        ShowText(IDS_USAGE, S_OK);
        return 1;
    }

    Result = ParseFolder(Count > 2 ? Arguments[2] : NULL, &Folder);
    if (FAILED(Result))
    {
        ShowText(IDS_NO_FOLDER, Result);
        return 1;
    }

    Result = LoadFrameDll(Count > 3 ? Arguments[3] : NULL);
    if (FAILED(Result))
    {
        ShowText(IDS_NO_DLL, Result);
    }
    else
    {
        Result = Modes[Mode].Run(Folder, ShowCommand);
        if (FAILED(Result))
            ShowText(Modes[Mode].ErrorText, Result);
    }

    ILFree(Folder);
    return FAILED(Result);
}

int
WINAPI
wWinMain(
    _In_ HINSTANCE Instance,
    _In_opt_ HINSTANCE PreviousInstance,
    _In_ PWSTR CommandLine,
    _In_ int ShowCommand)
{
    PWSTR *Arguments;
    int Count, ExitCode;

    Arguments = CommandLineToArgvW(GetCommandLineW(), &Count);
    if (!Arguments)
        return 1;

    if (FAILED(OleInitialize(NULL)))
    {
        LocalFree(Arguments);
        return 1;
    }

    ExitCode = RunCommandLine(Count, Arguments, ShowCommand);
    OleUninitialize();
    LocalFree(Arguments);
    return ExitCode;
}
