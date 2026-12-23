/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Top level window that hosts a root element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/* Options for NativeHWNDHost::Create and Initialize */
#define ROSUI_NHHO_NO_QUIT_ON_DESTROY 0x2
#define ROSUI_NHHO_HOST_CONTROLS_SIZE 0x4

namespace DirectUI
{

class UILIB_API NativeHWNDHost
{
public:
    NativeHWNDHost(_In_ const NativeHWNDHost& Other);
    NativeHWNDHost();
    virtual ~NativeHWNDHost();

    static LRESULT WINAPI WndProc(_In_ HWND Window, _In_ UINT Message, _In_ WPARAM WParam,
                                  _In_ LPARAM LParam);
    NativeHWNDHost& operator=(_In_ const NativeHWNDHost& Other);
    static UINT WINAPI AsyncDestroyMsg();

    static HRESULT WINAPI Create(_In_opt_ const wchar_t* ClassName, _In_opt_ const wchar_t* Title,
                                 _In_opt_ HWND Parent, _In_opt_ HICON Icon, _In_ int X, _In_ int Y,
                                 _In_ int Width, _In_ int Height, _In_ int ExStyle,
                                 _In_ int Style, _In_opt_ HINSTANCE Instance, _In_ UINT Options,
                                 _Outptr_result_maybenull_ NativeHWNDHost** Result);
    static HRESULT WINAPI Create(_In_opt_ const wchar_t* Title, _In_opt_ HWND Parent,
                                 _In_opt_ HICON Icon, _In_ int X, _In_ int Y, _In_ int Width,
                                 _In_ int Height, _In_ int ExStyle, _In_ int Style,
                                 _In_ unsigned int Options,
                                 _Outptr_result_maybenull_ NativeHWNDHost** Result);

    void Destroy();
    void DestroyWindow();

    class Element* GetElement();
    HWND GetHWND();

    void HideWindow();
    void Host(_In_ class Element* Root);

    HRESULT Initialize(_In_opt_ const wchar_t* ClassName, _In_opt_ const wchar_t* Title,
                       _In_opt_ HWND Parent, _In_opt_ HICON Icon, _In_ int X, _In_ int Y,
                       _In_ int Width, _In_ int Height, _In_ int ExStyle, _In_ int Style,
                       _In_opt_ HINSTANCE Instance, _In_ UINT Options);
    HRESULT Initialize(_In_opt_ const wchar_t* Title, _In_opt_ HWND Parent, _In_opt_ HICON Icon,
                       _In_ int X, _In_ int Y, _In_ int Width, _In_ int Height,
                       _In_ int ExStyle, _In_ int Style, _In_ UINT Options);

    virtual HRESULT OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                              _Out_ LRESULT* Result);

    int RestoreFocus();
    void SaveFocus();
    void SetDefaultFocusID(_In_opt_ const wchar_t* FocusId);
    void ShowWindow(_In_ int ShowCommand);

private:
    HWND m_Window;
    Element* m_RootElement;
    UINT m_Options;
    HWND m_FocusWindow;
};

} // namespace DirectUI
