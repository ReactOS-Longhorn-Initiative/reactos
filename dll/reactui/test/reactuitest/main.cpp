/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     ReactUI test application hosting dui.xml
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#include <DirectUI.h>
#include <stdio.h>

#include "resource.h"

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000
#endif

using namespace DirectUI;

/* The markup is authored in 96 DPI relative pixels */
#define BASE_DPI                    96
#define WINDOW_X                    600
#define WINDOW_Y                    400
#define WINDOW_WIDTH                800
#define WINDOW_HEIGHT               600

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

HINSTANCE hInstance;

void
WINAPI
HandleParseError(
    _In_ const wchar_t* Description,
    _In_ const wchar_t* Context,
    _In_ int ErrorCode,
    _In_opt_ void* Data)
{
}

int
main()
{
    NativeHWNDHost* Host = NULL;
    DUIXmlParser* Parser = NULL;
    HWNDElement* HwndElement = NULL;
    Element* WizardMain = NULL;
    DWORD DeferCookie;
    int ExStyle = WS_EX_WINDOWEDGE;
    int SystemDpi;
    HDC ScreenDC;

    /* https://devblogs.microsoft.com/oldnewthing/20041025-00/?p=37483 */
    hInstance = (HINSTANCE)&__ImageBase;

    /* Unbuffered so crash logs are not lost */
    setvbuf(stdout, NULL, _IONBF, 0);

    CoInitializeEx(NULL, 0);
    SetProcessDPIAware();

    if (FAILED(InitProcessPriv(ROSUI_VERSION_WIN10_2022, NULL, FALSE, FALSE)))
        MessageBox(NULL, TEXT("InitProcessPriv fail"), NULL, 0);

    /* Calls InitGadgets and sets up the thread state */
    InitThread(NULL);
    RegisterAllControls();

    /* Scale the host window the same way the original target app does */
    ScreenDC = GetDC(NULL);
    SystemDpi = ScreenDC ? GetDeviceCaps(ScreenDC, LOGPIXELSY) : BASE_DPI;
    if (ScreenDC)
        ReleaseDC(NULL, ScreenDC);

    /* DUI_TEST_DCOMP=1 exercises the DirectComposition presentation path */
    if (GetEnvironmentVariableW(L"DUI_TEST_DCOMP", NULL, 0))
        ExStyle |= WS_EX_NOREDIRECTIONBITMAP;

    NativeHWNDHost::Create(L"ReactUI Test", NULL, NULL, WINDOW_X, WINDOW_Y,
                           MulDiv(WINDOW_WIDTH, SystemDpi, BASE_DPI),
                           MulDiv(WINDOW_HEIGHT, SystemDpi, BASE_DPI),
                           ExStyle, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, &Host);

    DUIXmlParser::Create(&Parser, NULL, NULL, HandleParseError, NULL);
    Parser->SetXMLFromResource(IDR_UIFILE1, hInstance, hInstance);

    HWNDElement::Create(Host->GetHWND(), true, 0, NULL, &DeferCookie,
                        (Element**)&HwndElement);
    Parser->CreateElement(L"WizardMain", HwndElement, NULL, NULL, &WizardMain);

    if (WizardMain)
    {
        WizardMain->SetVisible(true);
        WizardMain->EndDefer(DeferCookie);
        Host->Host(WizardMain);
    }
    else
    {
        MessageBox(NULL, TEXT("Failed to create WizardMain"), NULL, 0);
    }
    Host->ShowWindow(SW_SHOW);

    StartMessagePump();

    UnInitProcessPriv(NULL);
    return 0;
}
