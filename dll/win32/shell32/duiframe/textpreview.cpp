/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Read plain text from a shell stream for a read-only preview
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <richedit.h>
#include <shlobj.h>
#include <atlbase.h>
#include <atlcom.h>
#include "textpreview.h"

STDMETHODIMP
CTextPreviewHandler::Initialize(
    _In_ IStream *Stream,
    _In_ DWORD Mode)
{
    if (!Stream)
        return E_INVALIDARG;
    if (m_Text)
        return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED);

    // Bound the preview even when the stream has no known size.
    const ULONG Limit = 1024 * 1024;
    CComHeapPtr<BYTE> Data;
    if (!Data.Allocate(Limit))
        return E_OUTOFMEMORY;

    ULONG Size = 0;
    while (Size < Limit)
    {
        ULONG Read = 0;
        HRESULT hr = Stream->Read(Data + Size, Limit - Size, &Read);
        if (FAILED(hr))
            return hr;
        if (!Read)
            break;
        Size += Read;
    }

    if (Size >= 2 && Data[0] == 0xfe && Data[1] == 0xff)
        return E_INVALIDARG;

    if (Size >= 2 && Data[0] == 0xff && Data[1] == 0xfe)
    {
        ULONG Count = Size / sizeof(WCHAR) - 1;
        if (!m_Text.Allocate(Count + 1))
            return E_OUTOFMEMORY;
        CopyMemory(m_Text, Data + 2, Count * sizeof(WCHAR));
        m_Text[Count] = UNICODE_NULL;
        return S_OK;
    }

    ULONG Start = Size >= 3 && !memcmp(Data, "\xef\xbb\xbf", 3) ? 3 : 0;
    PCSTR Bytes = reinterpret_cast<PCSTR>(Data + Start);
    Size -= Start;
    UINT Page = CP_UTF8;
    int Count = MultiByteToWideChar(Page, MB_ERR_INVALID_CHARS, Bytes, Size, NULL, 0);
    if (!Count && Size)
    {
        Page = CP_ACP;
        Count = MultiByteToWideChar(Page, 0, Bytes, Size, NULL, 0);
        if (!Count)
            return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!m_Text.Allocate(Count + 1))
        return E_OUTOFMEMORY;
    if (Size && !MultiByteToWideChar(Page, 0, Bytes, Size, m_Text, Count))
    {
        m_Text.Free();
        return HRESULT_FROM_WIN32(GetLastError());
    }
    m_Text[Count] = UNICODE_NULL;
    return S_OK;
}

STDMETHODIMP
CTextPreviewHandler::SetWindow(
    _In_ HWND Parent,
    _In_ const RECT *Bounds)
{
    if (!IsWindow(Parent) || !Bounds)
        return E_INVALIDARG;
    if (m_Edit && m_Parent != Parent && !SetParent(m_Edit, Parent))
        return HRESULT_FROM_WIN32(GetLastError());
    m_Parent = Parent;
    return SetRect(Bounds);
}

STDMETHODIMP
CTextPreviewHandler::SetRect(
    _In_ const RECT *Bounds)
{
    if (!Bounds)
        return E_INVALIDARG;

    m_Rect = *Bounds;
    if (m_Edit)
        SetWindowPos(m_Edit, NULL, Bounds->left, Bounds->top, Bounds->right - Bounds->left,
                     Bounds->bottom - Bounds->top, SWP_NOACTIVATE | SWP_NOZORDER);
    return S_OK;
}

STDMETHODIMP CTextPreviewHandler::DoPreview()
{
    if (!m_Text || !IsWindow(m_Parent) || m_Edit)
        return E_FAIL;

    if (!m_Module)
        m_Module = LoadLibraryW(L"riched20.dll");
    if (!m_Module)
        return HRESULT_FROM_WIN32(GetLastError());

    m_Edit = CreateWindowExW(0, RICHEDIT_CLASS20W, NULL, WS_CHILD | WS_TABSTOP | WS_VSCROLL |
                             ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_NOHIDESEL,
                             0, 0, 0, 0, m_Parent, NULL, _AtlBaseModule.GetModuleInstance(), NULL);
    if (!m_Edit)
        return HRESULT_FROM_WIN32(GetLastError());

    SetRect(&m_Rect);
    SendMessageW(m_Edit, EM_SETTEXTMODE, TM_PLAINTEXT, 0);
    SendMessageW(m_Edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(4, 4));
    if (m_Font)
        SendMessageW(m_Edit, WM_SETFONT, reinterpret_cast<WPARAM>(m_Font), FALSE);
    SetBackgroundColor(m_Background);
    SetTextColor(m_Foreground);
    if (!SetWindowTextW(m_Edit, m_Text))
        return E_FAIL;
    ShowWindow(m_Edit, SW_SHOWNA);
    return S_OK;
}

STDMETHODIMP CTextPreviewHandler::Unload()
{
    if (m_Edit)
        DestroyWindow(m_Edit);
    m_Edit = NULL;
    m_Parent = NULL;
    m_Text.Free();
    if (m_Font)
        DeleteObject(m_Font);
    m_Font = NULL;
    return S_OK;
}

void CTextPreviewHandler::FinalRelease()
{
    Unload();
    if (m_Module)
        FreeLibrary(m_Module);
}

STDMETHODIMP CTextPreviewHandler::SetFocus()
{
    if (!m_Edit)
        return S_FALSE;
    ::SetFocus(m_Edit);
    return S_OK;
}

STDMETHODIMP
CTextPreviewHandler::QueryFocus(
    _Out_ HWND *Window)
{
    if (!Window)
        return E_POINTER;
    *Window = GetFocus();
    return S_OK;
}

STDMETHODIMP
CTextPreviewHandler::TranslateAccelerator(
    _Inout_ MSG *Message)
{
    if (!Message)
        return E_POINTER;
    CComPtr<IPreviewHandlerFrame> Frame;
    if (FAILED(GetSite(IID_IPreviewHandlerFrame, reinterpret_cast<void **>(&Frame))))
        return S_FALSE;
    return Frame->TranslateAccelerator(Message);
}

STDMETHODIMP
CTextPreviewHandler::SetSite(
    _In_opt_ IUnknown *Site)
{
    m_Site = Site;
    return S_OK;
}

STDMETHODIMP
CTextPreviewHandler::GetSite(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!Object)
        return E_POINTER;
    *Object = NULL;
    return m_Site ? m_Site->QueryInterface(Iid, Object) : E_FAIL;
}

STDMETHODIMP
CTextPreviewHandler::SetBackgroundColor(
    _In_ COLORREF Color)
{
    m_Background = Color;
    if (m_Edit)
        SendMessageW(m_Edit, EM_SETBKGNDCOLOR, 0, Color);
    return S_OK;
}

STDMETHODIMP
CTextPreviewHandler::SetTextColor(
    _In_ COLORREF Color)
{
    m_Foreground = Color;
    if (m_Edit)
    {
        CHARFORMATW Format = {};
        Format.cbSize = sizeof(Format);
        Format.dwMask = CFM_COLOR;
        Format.crTextColor = Color;
        SendMessageW(m_Edit, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&Format));
    }
    return S_OK;
}

STDMETHODIMP
CTextPreviewHandler::SetFont(
    _In_ const LOGFONTW *Font)
{
    if (!Font)
        return E_INVALIDARG;
    HFONT NewFont = CreateFontIndirectW(Font);
    if (!NewFont)
        return E_FAIL;
    if (m_Edit)
        SendMessageW(m_Edit, WM_SETFONT, reinterpret_cast<WPARAM>(NewFont), TRUE);
    if (m_Font)
        DeleteObject(m_Font);
    m_Font = NewFont;
    return S_OK;
}
