/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests a real explorer window through the public browser interfaces
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#define FRAME_TIMEOUT 15000
#define MAX_FRAMES 64

static HWND OldFrames[MAX_FRAMES];
static UINT OldFrameCount;

static
BOOL
CALLBACK
RememberFrame(
    _In_ HWND Window,
    _In_ LPARAM Parameter)
{
    if (EfHasClass(Window, L"CabinetWClass") && OldFrameCount < MAX_FRAMES)
        OldFrames[OldFrameCount++] = Window;

    return TRUE;
}

static
BOOL
WINAPI
IsOldFrame(
    _In_ HWND Window)
{
    for (UINT i = 0; i < OldFrameCount; i++)
    {
        if (OldFrames[i] == Window)
            return TRUE;
    }

    return FALSE;
}

typedef struct
{
    PCWSTR ClassName;
    HWND Found;
} CHILD_SEARCH;

static
BOOL
CALLBACK
MatchChild(
    _In_ HWND Window,
    _In_ LPARAM Parameter)
{
    CHILD_SEARCH *Search = (CHILD_SEARCH *)Parameter;

    if (!EfHasClass(Window, Search->ClassName))
        return TRUE;

    Search->Found = Window;
    return FALSE;
}

static
HWND
WINAPI
FindDescendant(
    _In_ HWND Window,
    _In_z_ PCWSTR ClassName)
{
    CHILD_SEARCH Search = { ClassName, NULL };

    EnumChildWindows(Window, MatchChild, (LPARAM)&Search);
    return Search.Found;
}

static
BOOL
WINAPI
IsAt(
    _In_ IWebBrowser2 *Browser,
    _In_z_ PCWSTR Path)
{
    WCHAR Found[MAX_PATH];
    DWORD Length = ARRAYSIZE(Found);
    BSTR Url = NULL;
    BOOL Same = FALSE;

    if (SUCCEEDED(Browser->get_LocationURL(&Url)) && Url &&
        SUCCEEDED(PathCreateFromUrlW(Url, Found, &Length, 0)))
    {
        Same = !_wcsicmp(Found, Path);
    }

    SysFreeString(Url);
    return Same;
}

static
IWebBrowser2 *
WINAPI
FindBrowser(
    _In_ IShellWindows *Windows,
    _In_z_ PCWSTR Path)
{
    IWebBrowser2 *Browser;
    IDispatch *Object;
    long Count = 0;
    VARIANT Index;

    Windows->get_Count(&Count);
    V_VT(&Index) = VT_I4;
    for (V_I4(&Index) = 0; V_I4(&Index) < Count; V_I4(&Index)++)
    {
        Object = NULL;
        if (Windows->Item(Index, &Object) != S_OK || !Object)
            continue;

        HRESULT Result = Object->QueryInterface(EF_ARGS(IWebBrowser2, &Browser));
        Object->Release();
        if (FAILED(Result))
            continue;

        if (IsAt(Browser, Path))
            return Browser;
        Browser->Release();
    }

    return NULL;
}

static
void
Test_Windows(
    _In_ HWND Frame)
{
    static const PCWSTR Win7Windows[] =
    {
        L"ReBarWindow32", L"TravelBand", L"Address Band Root", L"Breadcrumb Parent",
        L"UniversalSearchBand", L"Search Box", L"NamespaceTreeControl"
    };

    ok(EfHasClass(Frame, L"CabinetWClass"), "The frame has another class\n");
    ok(FindDescendant(Frame, L"ShellTabWindowClass") != NULL, "There is no browser window\n");
    ok(FindDescendant(Frame, L"DirectUIHWND") != NULL, "There is no view frame\n");
    ok(FindDescendant(Frame, L"SHELLDLL_DefView") != NULL, "There is no folder view\n");

    if (EfLater)
        return;

    for (UINT i = 0; i < ARRAYSIZE(Win7Windows); i++)
        ok(FindDescendant(Frame, Win7Windows[i]) != NULL, "There is no %S\n", Win7Windows[i]);
}

static
void
Test_Properties(
    _In_ IWebBrowser2 *Browser,
    _In_z_ PCWSTR Path)
{
    VARIANT_BOOL Flag = VARIANT_FALSE;
    READYSTATE Ready = READYSTATE_UNINITIALIZED;
    IDispatch *Document = NULL;
    BSTR Text = NULL;

    ok_hr(Browser->get_LocationName(&Text), S_OK);
    ok(Text && !_wcsicmp(Text, PathFindFileNameW(Path)), "The location is %S\n", Text);
    SysFreeString(Text);

    Text = NULL;
    ok_hr(Browser->get_FullName(&Text), S_OK);
    ok(Text && !_wcsicmp(PathFindFileNameW(Text), L"explorer.exe"), "The program is %S\n",
       Text);
    SysFreeString(Text);

    ok_hr(Browser->get_Visible(&Flag), S_OK);
    ok_int(Flag, VARIANT_TRUE);
    ok_hr(Browser->get_ReadyState(&Ready), S_OK);
    ok_int(Ready, READYSTATE_COMPLETE);
    ok_hr(Browser->get_Document(&Document), S_OK);
    ok(Document != NULL, "There is no document\n");
    EfRelease(Document);
}

static
void
Test_Travel(
    _In_ IWebBrowser2 *Browser,
    _In_z_ PCWSTR Path,
    _In_z_ PCWSTR ChildPath)
{
    VARIANT Target, Empty;

    ok(FAILED(Browser->GoForward()), "There is a way forward in a new window\n");

    VariantInit(&Empty);
    V_VT(&Target) = VT_BSTR;
    V_BSTR(&Target) = SysAllocString(ChildPath);
    ok_hr(Browser->Navigate2(&Target, &Empty, &Empty, &Empty, &Empty), S_OK);
    VariantClear(&Target);
    EF_WAIT(IsAt(Browser, ChildPath), FRAME_TIMEOUT);
    ok(IsAt(Browser, ChildPath), "The window did not go to the child\n");

    ok_hr(Browser->GoBack(), S_OK);
    EF_WAIT(IsAt(Browser, Path), FRAME_TIMEOUT);
    ok(IsAt(Browser, Path), "The window did not go back\n");

    ok_hr(Browser->GoForward(), S_OK);
    EF_WAIT(IsAt(Browser, ChildPath), FRAME_TIMEOUT);
    ok(IsAt(Browser, ChildPath), "The window did not go forward\n");
}

static
void
Test_Frame(
    _In_z_ PCWSTR Path,
    _In_z_ PCWSTR ChildPath)
{
    IShellWindows *Windows = NULL;
    IWebBrowser2 *Browser = NULL;
    SHANDLE_PTR Handle = 0;
    HWND Frame;

    ok_hr(CoCreateInstance(CLSID_ShellWindows, NULL, CLSCTX_ALL, EF_ARGS(IShellWindows, &Windows)),
          S_OK);
    if (!Windows)
        return;

    EnumWindows(RememberFrame, 0);
    INT_PTR Launched = (INT_PTR)ShellExecuteW(NULL, L"explore", Path, NULL, NULL,
                                               SW_SHOWNOACTIVATE);
    ok(Launched > 32, "Opening the folder gave %Id\n", Launched);
    EF_WAIT((Browser = FindBrowser(Windows, Path)) != NULL, FRAME_TIMEOUT);
    ok(Browser != NULL, "The window is not in the list of shell windows\n");
    if (!Browser)
    {
        Windows->Release();
        return;
    }

    ok_hr(Browser->get_HWND(&Handle), S_OK);
    Frame = (HWND)Handle;

    /* A tab in a window that was there before belongs to somebody else */
    if (!Frame || IsOldFrame(Frame))
    {
        skip("The folder did not get its own window, please close the tab for %S\n", Path);
        Browser->Release();
        Windows->Release();
        return;
    }

    EF_WAIT(FindDescendant(Frame, L"SHELLDLL_DefView") != NULL, FRAME_TIMEOUT);
    EfPump(500);
    Test_Windows(Frame);
    Test_Properties(Browser, Path);
    Test_Travel(Browser, Path, ChildPath);

    ok_hr(Browser->Quit(), S_OK);
    Browser->Release();
    EF_WAIT(!IsWindow(Frame), FRAME_TIMEOUT);
    ok(!IsWindow(Frame), "The window is still open\n");
    Browser = FindBrowser(Windows, ChildPath);
    ok(Browser == NULL, "The window is still in the list\n");
    EfRelease(Browser);
    Windows->Release();
}

START_TEST(FrameWindow)
{
    WCHAR Path[MAX_PATH], ChildPath[MAX_PATH];

    if (!EfStart())
        return;

    if (!EfIsSystemDll)
    {
        skip("Explorer windows only use the system DLL\n");
        return;
    }

    if (!FindWindowW(L"Shell_TrayWnd", NULL))
    {
        skip("The shell is not running\n");
        return;
    }

    GetTempPathW(ARRAYSIZE(ChildPath), ChildPath);
    GetLongPathNameW(ChildPath, ChildPath, ARRAYSIZE(ChildPath));
    wsprintfW(Path, L"%sef_frame_%lu", ChildPath, GetCurrentProcessId());
    PathCombineW(ChildPath, Path, L"Child");
    CreateDirectoryW(Path, NULL);
    CreateDirectoryW(ChildPath, NULL);

    Test_Frame(Path, ChildPath);

    /* The closed window can hold the folder a little longer */
    EF_WAIT(RemoveDirectoryW(ChildPath) || GetLastError() == ERROR_FILE_NOT_FOUND, 5000);
    EF_WAIT(RemoveDirectoryW(Path), 5000);
    ok(!PathFileExistsW(Path), "Cannot remove %S\n", Path);
}
