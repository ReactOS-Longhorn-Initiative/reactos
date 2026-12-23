/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     XHost declarations
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API XHost
{
public:
    XHost();
    ~XHost();
    XHost& operator=(_In_ const XHost& Other);

    static long WINAPI Create(_In_ class IXElementCP* ElementCP, _Outptr_ XHost** Result);
    void Destroy();
    void DestroyWindow();

    class Element* GetElement();
    HWND GetHWND();

    void HideWindow();
    void Host(_In_ class Element* Root);
    long Initialize(_In_ class IXElementCP* ElementCP);
    void ShowWindow(_In_ int ShowCommand);

    static LRESULT WINAPI WndProc(_In_ HWND Window, _In_ UINT Message, _In_ WPARAM WParam,
                                  _In_ LPARAM LParam);
};

} // namespace DirectUI
