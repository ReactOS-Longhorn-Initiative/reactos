/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Plain text preview handler
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "../shresdef.h"

EXTERN_C const CLSID DECLSPEC_SELECTANY CLSID_TextPreviewHandler =
    { 0x1531d583, 0x8375, 0x4d3f, { 0xb5, 0xfb, 0xd2, 0x3b, 0xbd, 0x16, 0x9f, 0x22 } };

class CTextPreviewHandler :
    public CComCoClass<CTextPreviewHandler, &CLSID_TextPreviewHandler>,
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IPreviewHandler,
    public IPreviewHandlerVisuals,
    public IObjectWithSite,
    public IInitializeWithStream
{
    CComPtr<IUnknown> m_Site;
    CComHeapPtr<WCHAR> m_Text;
    HWND m_Parent = NULL;
    HWND m_Edit = NULL;
    HMODULE m_Module = NULL;
    HFONT m_Font = NULL;
    COLORREF m_Background = GetSysColor(COLOR_WINDOW);
    COLORREF m_Foreground = GetSysColor(COLOR_WINDOWTEXT);
    RECT m_Rect = {};

public:
    DECLARE_REGISTRY_RESOURCEID(IDR_TEXTPREVIEW)
    DECLARE_NOT_AGGREGATABLE(CTextPreviewHandler)

    BEGIN_COM_MAP(CTextPreviewHandler)
        COM_INTERFACE_ENTRY_IID(IID_IPreviewHandler, IPreviewHandler)
        COM_INTERFACE_ENTRY_IID(IID_IPreviewHandlerVisuals, IPreviewHandlerVisuals)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithStream, IInitializeWithStream)
        COM_INTERFACE_ENTRY_IID(IID_IObjectWithSite, IObjectWithSite)
    END_COM_MAP()

    void FinalRelease();
    STDMETHOD(Initialize)(_In_ IStream *Stream, _In_ DWORD Mode) override;
    STDMETHOD(SetWindow)(_In_ HWND Parent, _In_ const RECT *Bounds) override;
    STDMETHOD(SetRect)(_In_ const RECT *Bounds) override;
    STDMETHOD(DoPreview)() override;
    STDMETHOD(Unload)() override;
    STDMETHOD(SetFocus)() override;
    STDMETHOD(QueryFocus)(_Out_ HWND *Window) override;
    STDMETHOD(TranslateAccelerator)(_Inout_ MSG *Message) override;
    STDMETHOD(SetSite)(_In_opt_ IUnknown *Site) override;
    STDMETHOD(GetSite)(_In_ REFIID Iid, _COM_Outptr_ void **Object) override;
    STDMETHOD(SetBackgroundColor)(_In_ COLORREF Color) override;
    STDMETHOD(SetTextColor)(_In_ COLORREF Color) override;
    STDMETHOD(SetFont)(_In_ const LOGFONTW *Font) override;
};
