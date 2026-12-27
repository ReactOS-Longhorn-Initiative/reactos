/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests finding where a folder item leads (ordinal 134)
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

typedef HRESULT (WINAPI *PFN_NAVIGATE_TARGET)(IShellFolder *, PCUITEMID_CHILD, PIDLIST_ABSOLUTE *,
                                              DWORD *);

static
void
CheckTarget(
    _In_ PFN_NAVIGATE_TARGET NavigateTarget,
    _In_z_ PCWSTR Path,
    _In_z_ PCWSTR ExpectedPath)
{
    PIDLIST_ABSOLUTE Item = NULL, Target = NULL;
    PCUITEMID_CHILD Child;
    IShellFolder *Folder = NULL;
    DWORD Attributes = SFGAO_FOLDER;
    WCHAR Found[MAX_PATH] = L"";

    ok_hr(SHParseDisplayName(Path, NULL, &Item, 0, NULL), S_OK);
    ok_hr(SHBindToParent(Item, EF_ARGS(IShellFolder, &Folder), &Child), S_OK);
    if (!Folder)
        return;

    ok_hr(NavigateTarget(Folder, Child, &Target, &Attributes), S_OK);
    ok(SHGetPathFromIDListW(Target, Found) && !_wcsicmp(Found, ExpectedPath),
       "%S leads to %S\n", Path, Found);
    ok(Attributes & SFGAO_FILESYSTEM, "Attributes are 0x%lx\n", Attributes);
    ILFree(Target);

    Target = NULL;
    ok_hr(NavigateTarget(Folder, Child, &Target, NULL), S_OK);
    ILFree(Target);
    Folder->Release();
    ILFree(Item);
}

START_TEST(NavigateTarget)
{
    WCHAR Windows[MAX_PATH], Link[MAX_PATH];
    PFN_NAVIGATE_TARGET NavigateTarget;
    IShellLinkW *ShellLink = NULL;
    IPersistFile *File = NULL;

    if (!EfStart())
        return;

    /* Another module can have something else at this ordinal */
    IUnknown *Factory = NULL;
    ok_hr(EfGetClassObject(EfClasses[EfDockPropertyBag].Clsid, IID_IUnknown, (void **)&Factory),
          S_OK);
    if (!Factory)
        return;
    Factory->Release();

    NavigateTarget = (PFN_NAVIGATE_TARGET)GetProcAddress(EfModule, MAKEINTRESOURCEA(134));
    ok(NavigateTarget != NULL, "Ordinal 134 is missing\n");
    if (!NavigateTarget)
        return;

    GetWindowsDirectoryW(Windows, ARRAYSIZE(Windows));
    CheckTarget(NavigateTarget, Windows, Windows);

    /* A shortcut leads to its target and not to itself */
    GetTempPathW(ARRAYSIZE(Link), Link);
    GetLongPathNameW(Link, Link, ARRAYSIZE(Link));
    PathAppendW(Link, L"explorerframe_apitest.lnk");
    ok_hr(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                           EF_ARGS(IShellLinkW, &ShellLink)), S_OK);
    if (!ShellLink)
        return;

    ok_hr(ShellLink->SetPath(Windows), S_OK);
    ok_hr(ShellLink->QueryInterface(EF_ARGS(IPersistFile, &File)), S_OK);
    ok_hr(File->Save(Link, TRUE), S_OK);
    File->Release();
    ShellLink->Release();

    CheckTarget(NavigateTarget, Link, Windows);
    DeleteFileW(Link);
}
