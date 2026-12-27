/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the taskbar list object
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static
void
Test_Tabs(
    _In_ ITaskbarList4 *List,
    _In_ HWND Window)
{
    ok_hr(List->AddTab(Window), S_OK);
    ok_hr(List->ActivateTab(Window), S_OK);
    ok_hr(List->SetActiveAlt(Window), S_OK);
    ok_hr(List->SetActiveAlt(NULL), S_OK);
    ok_hr(List->MarkFullscreenWindow(Window, FALSE), S_OK);
    ok_hr(List->DeleteTab(Window), S_OK);
    ok_hr(List->DeleteTab(Window), S_OK);
    ok_hr(List->AddTab(NULL), S_OK);
    ok_hr(List->DeleteTab(NULL), S_OK);
}

static
void
Test_Progress(
    _In_ ITaskbarList4 *List,
    _In_ HWND Window)
{
    static const TBPFLAG States[] =
        { TBPF_INDETERMINATE, TBPF_NORMAL, TBPF_ERROR, TBPF_PAUSED, TBPF_NOPROGRESS };

    ok_hr(List->SetProgressValue(Window, 0, 0), S_OK);
    ok_hr(List->SetProgressValue(Window, 50, 100), S_OK);
    ok_hr(List->SetProgressValue(Window, 100, 100), S_OK);
    ok_hr(List->SetProgressValue(Window, 200, 100), S_OK);
    ok_hr(List->SetProgressValue(Window, 1ULL << 40, 1ULL << 41), S_OK);

    for (UINT i = 0; i < ARRAYSIZE(States); i++)
        ok_hr(List->SetProgressState(Window, States[i]), S_OK);
}

static
void
Test_GroupedTabs(
    _In_ ITaskbarList4 *List,
    _In_ HWND Window)
{
    HWND First = EfCreateHost();
    HWND Second = EfCreateHost();

    ok_hr(List->RegisterTab(NULL, Window), E_FAIL);
    ok_hr(List->RegisterTab(First, NULL), E_FAIL);
    ok_hr(List->SetTabOrder(First, NULL), E_FAIL);
    ok_hr(List->SetTabProperties(First, STPF_NONE), E_FAIL);

    ok_hr(List->RegisterTab(First, Window), S_OK);
    ok_hr(List->RegisterTab(First, Window), E_FAIL);
    ok_hr(List->RegisterTab(Second, Window), S_OK);

    ok_hr(List->SetTabOrder(NULL, NULL), E_FAIL);
    ok_hr(List->SetTabOrder(First, NULL), S_OK);
    ok_hr(List->SetTabOrder(Second, First), S_OK);

    ok_hr(List->SetTabActive(First, Window, 0), S_OK);
    ok_hr(List->SetTabActive(NULL, Window, 0), S_OK);
    ok_hr(List->SetTabActive(First, Window, 1), E_FAIL);
    ok_hr(List->SetTabActive(First, NULL, 0), E_FAIL);
    ok_hr(List->SetTabActive(First, Second, 0), E_FAIL);

    ok_hr(List->SetTabProperties(First, STPF_USEAPPTHUMBNAILALWAYS), S_OK);
    ok_hr(List->SetTabProperties(First, STPF_USEAPPPEEKWHENACTIVE), S_OK);
    ok_hr(List->SetTabProperties(First, (STPFLAG)(STPF_USEAPPTHUMBNAILALWAYS |
                                                  STPF_USEAPPTHUMBNAILWHENACTIVE)), E_INVALIDARG);
    ok_hr(List->SetTabProperties(NULL, (STPFLAG)(STPF_USEAPPPEEKALWAYS |
                                                 STPF_USEAPPPEEKWHENACTIVE)), E_INVALIDARG);
    ok_hr(List->SetTabProperties(First, STPF_NONE), S_OK);

    ok_hr(List->UnregisterTab(Second), S_OK);
    ok_hr(List->SetTabOrder(Second, NULL), E_FAIL);
    ok_hr(List->UnregisterTab(First), S_OK);
    ok_hr(List->UnregisterTab(First), S_OK);
    ok_hr(List->UnregisterTab(NULL), S_OK);

    DestroyWindow(Second);
    DestroyWindow(First);
}

/* Windows 7 refuses the windows of other processes, later versions pass them on */
static
void
Test_ThumbBar(
    _In_ ITaskbarList4 *List,
    _In_ HWND Window)
{
    THUMBBUTTON Buttons[8];

    ZeroMemory(Buttons, sizeof(Buttons));
    for (UINT i = 0; i < ARRAYSIZE(Buttons); i++)
    {
        Buttons[i].dwMask = (THUMBBUTTONMASK)(THB_FLAGS | THB_TOOLTIP | THB_ICON);
        Buttons[i].iId = i;
        Buttons[i].hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
        Buttons[i].dwFlags = THBF_ENABLED;
        wsprintfW(Buttons[i].szTip, L"Button %u", i);
    }

    ok_hr(List->ThumbBarAddButtons(Window, 0, Buttons), E_INVALIDARG);
    ok_hr(List->ThumbBarAddButtons(Window, 8, Buttons), E_INVALIDARG);
    ok_hr(List->ThumbBarUpdateButtons(Window, 8, Buttons), E_INVALIDARG);
    if (!EfLater)
    {
        ok_hr(List->ThumbBarAddButtons(GetDesktopWindow(), 1, Buttons), E_INVALIDARG);
        ok_hr(List->ThumbBarAddButtons(NULL, 1, Buttons), E_INVALIDARG);
    }

    ok_hr(List->ThumbBarAddButtons(Window, 7, Buttons), S_OK);
    Buttons[0].dwFlags = THBF_DISABLED;
    ok_hr(List->ThumbBarUpdateButtons(Window, 1, Buttons), S_OK);

    HIMAGELIST Images = ImageList_Create(16, 16, ILC_COLOR32, 1, 1);
    ImageList_ReplaceIcon(Images, -1, LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION));
    ok_hr(List->ThumbBarSetImageList(Window, Images), S_OK);
    if (!EfLater)
        ok_hr(List->ThumbBarSetImageList(GetDesktopWindow(), Images), E_FAIL);
    ImageList_Destroy(Images);
}

static
void
Test_Decorations(
    _In_ ITaskbarList4 *List,
    _In_ HWND Window)
{
    HICON Icon = LoadIconW(NULL, (LPCWSTR)IDI_WARNING);
    RECT Clip = { 10, 10, 50, 50 };

    ok_hr(List->SetOverlayIcon(Window, Icon, L"Overlay"), S_OK);
    ok_hr(List->SetOverlayIcon(Window, NULL, NULL), S_OK);
    if (!EfLater)
        ok_hr(List->SetOverlayIcon(GetDesktopWindow(), Icon, L"Overlay"), E_FAIL);

    ok_hr(List->SetThumbnailTooltip(Window, L"Tooltip"), S_OK);
    ok_hr(List->SetThumbnailTooltip(Window, NULL), S_OK);
    if (!EfLater)
        ok_hr(List->SetThumbnailTooltip(GetDesktopWindow(), L"Tooltip"), E_INVALIDARG);

    ok_hr(List->SetThumbnailClip(Window, &Clip), S_OK);
    ok_hr(List->SetThumbnailClip(Window, NULL), S_OK);
}

/* Deleted tabs and tab properties are left on the window for the taskbar to find */
static
void
Test_WindowProperties(
    _In_ ITaskbarList4 *List,
    _In_ HWND Window)
{
    static const WCHAR Deleted[] = L"ITaskList_Deleted";
    static const WCHAR Properties[] = L"ITaskList_TabProperties";
    HWND Tab = EfCreateHost();

    ok_ptr(GetPropW(Window, Deleted), NULL);
    ok_hr(List->DeleteTab(Window), S_OK);
    ok_ptr(GetPropW(Window, Deleted), (HANDLE)1);
    ok_hr(List->AddTab(Window), S_OK);
    ok_ptr(GetPropW(Window, Deleted), NULL);

    ok_hr(List->RegisterTab(Tab, Window), S_OK);
    ok_hr(List->SetTabOrder(Tab, NULL), S_OK);
    ok_hr(List->SetTabProperties(Tab, STPF_USEAPPPEEKALWAYS), S_OK);
    ok_ptr(GetPropW(Tab, Properties), (HANDLE)STPF_USEAPPPEEKALWAYS);

    /* A refused call changes nothing */
    ok_hr(List->SetTabProperties(Tab, (STPFLAG)(STPF_USEAPPPEEKALWAYS |
                                                STPF_USEAPPPEEKWHENACTIVE)), E_INVALIDARG);
    ok_ptr(GetPropW(Tab, Properties), (HANDLE)STPF_USEAPPPEEKALWAYS);
    ok_hr(List->UnregisterTab(Tab), S_OK);
    DestroyWindow(Tab);
}

START_TEST(TaskbarList)
{
    ITaskbarList4 *List;
    HRESULT Result;

    if (!EfStart() || !EfCreateChecked(EfTaskbarList, EF_ARGS(ITaskbarList4, &List)))
        return;

    /* The other calls look for the taskbar themselves and work before HrInit */
    HWND Early = EfCreateHost();
    ok_hr(List->SetProgressState(Early, TBPF_NOPROGRESS), S_OK);
    ok_hr(List->DeleteTab(Early), S_OK);
    DestroyWindow(Early);

    Result = List->HrInit();
    if (!FindWindowW(L"Shell_TrayWnd", NULL))
    {
        ok_hr(Result, E_NOTIMPL);
        skip("There is no taskbar\n");
        List->Release();
        return;
    }

    ok_hr(Result, S_OK);
    ok_hr(List->HrInit(), S_OK);

    HWND Window = EfCreateHost();
    Test_WindowProperties(List, Window);
    Test_Tabs(List, Window);
    Test_Progress(List, Window);
    Test_GroupedTabs(List, Window);
    Test_ThumbBar(List, Window);
    Test_Decorations(List, Window);
    DestroyWindow(Window);

    ok_int(List->Release(), 0);
}
