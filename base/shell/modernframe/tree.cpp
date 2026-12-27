/*
 * PROJECT:     ReactOS Modern Frame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shows the namespace tree control in a plain window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "modernframe.h"

#define TREE_WINDOW_CLASS L"ModernFrameTree"

static
LRESULT
CALLBACK
TreeWindowProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    HWND Child = GetWindow(Window, GW_CHILD);

    switch (Message)
    {
        case WM_SIZE:
            if (Child)
                MoveWindow(Child, 0, 0, LOWORD(LParam), HIWORD(LParam), TRUE);
            return 0;

        case WM_SETFOCUS:
            if (Child)
                SetFocus(Child);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(Window, Message, WParam, LParam);
}

static
HWND
WINAPI
CreateTreeWindow(VOID)
{
    WNDCLASSW Class = {};
    WCHAR Title[64];

    Class.lpfnWndProc = TreeWindowProc;
    Class.hInstance = GetModuleHandleW(NULL);
    Class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    Class.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    Class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    Class.lpszClassName = TREE_WINDOW_CLASS;
    if (!RegisterClassW(&Class))
        return NULL;

    LoadStringW(Class.hInstance, IDS_TITLE, Title, ARRAYSIZE(Title));
    return CreateWindowExW(0, TREE_WINDOW_CLASS, Title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                           CW_USEDEFAULT, CW_USEDEFAULT, 360, 600, NULL, NULL, Class.hInstance,
                           NULL);
}

static
HRESULT
WINAPI
FillTree(
    _In_ INameSpaceTreeControl *Tree,
    _In_ HWND Window,
    _In_ PCIDLIST_ABSOLUTE Folder)
{
    IShellItem *Root;
    HRESULT Result;
    RECT Bounds;

    GetClientRect(Window, &Bounds);
    Result = Tree->Initialize(Window, &Bounds,
                              NSTCS_HASEXPANDOS | NSTCS_ROOTHASEXPANDO | NSTCS_FULLROWSELECT |
                              NSTCS_SHOWSELECTIONALWAYS | NSTCS_TABSTOP);
    if (FAILED(Result))
        return Result;

    Result = SHCreateShellItem(NULL, NULL, Folder, &Root);
    if (FAILED(Result))
        return Result;

    Result = Tree->AppendRoot(Root, SHCONTF_FOLDERS, NSTCRS_EXPANDED, NULL);
    Root->Release();
    return Result;
}

HRESULT
WINAPI
RunTree(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ int ShowCommand)
{
    INameSpaceTreeControl *Tree;
    HRESULT Result;
    HWND Window;
    MSG Message;

    Result = CreateFrameObject(CLSID_NamespaceTreeControl,
                               IID_INameSpaceTreeControl, (void **)&Tree);
    if (FAILED(Result))
        return Result;

    Window = CreateTreeWindow();
    if (!Window)
    {
        Result = HRESULT_FROM_WIN32(GetLastError());
        Tree->Release();
        return Result;
    }

    Result = FillTree(Tree, Window, Folder);
    if (SUCCEEDED(Result))
        ShowWindow(Window, ShowCommand);
    else
        DestroyWindow(Window);

    while (GetMessageW(&Message, NULL, 0, 0) > 0)
    {
        TranslateMessage(&Message);
        DispatchMessageW(&Message);
    }

    Tree->Release();
    return Result;
}
