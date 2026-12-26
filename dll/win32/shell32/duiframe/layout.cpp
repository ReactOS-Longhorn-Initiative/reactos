/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Common folder layouts and typed layout streams
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include "objects.h"
#include <strsafe.h>

static const WCHAR FolderMarkup[] =
    L"<duixml><element resid=\"FolderLayout\" layout=\"BorderLayout()\">"
    L"<element id=\"Atom(FilePreview)\" layoutpos=\"none\" visible=\"false\"/>"
    L"<element id=\"Atom(clientviewhost)\" layoutpos=\"client\"/>"
    L"</element></duixml>";

static const WCHAR PreviewMarkup[] =
    L"<duixml><element resid=\"FolderLayout\" layout=\"BorderLayout()\">"
    L"<element id=\"Atom(PreviewContainer)\" layoutpos=\"bottom\" layout=\"BorderLayout()\" "
    L"height=\"%urp\" padding=\"rect(10rp,8rp,8rp,8rp)\" fontface=\"Segoe UI\" "
    L"foreground=\"rgb(30,59,87)\" background=\"rgb(235,244,252)\">"
    L"<element id=\"Atom(PreviewThumbnail)\" layoutpos=\"left\" width=\"%urp\" contentalign=\"middlecenter\"/>"
    L"<element id=\"Atom(PropertyEditor)\" layoutpos=\"none\" visible=\"false\"/>"
    L"<element id=\"Atom(PreviewMetadata)\" layoutpos=\"client\" layout=\"BorderLayout()\" "
    L"padding=\"rect(10rp,0rp,0rp,0rp)\">"
    L"<element id=\"Atom(Title)\" layoutpos=\"top\" height=\"%urp\" fontsize=\"%upt\" "
    L"contentalign=\"middleleft | endellipsis\"/>"
    L"%s"
    L"<element id=\"Atom(Details)\" layoutpos=\"client\" foreground=\"rgb(53,84,110)\" "
    L"contentalign=\"middleleft | endellipsis\"/>"
    L"</element></element>"
    L"<element id=\"Atom(FilePreview)\" layoutpos=\"none\" visible=\"false\"/>"
    L"<element id=\"Atom(ViewHostContainer)\" layoutpos=\"client\" layout=\"BorderLayout()\">"
    L"<element id=\"Atom(clientviewhost)\" layoutpos=\"client\"/>"
    L"</element></element></duixml>";

static const WCHAR DocumentType[] =
    L"<element id=\"Atom(Type)\" layoutpos=\"top\" height=\"21rp\" contentalign=\"middleleft | endellipsis\"/>";

static const WCHAR BrowserMarkup[] =
    L"<HWNDElement resid=\"main\" layout=\"BorderLayout()\">"
    L"<element id=\"Atom(FolderLayoutContainer)\" layoutpos=\"client\"/>"
    L"</HWNDElement>";

class CLayoutData :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IStream,
    public ILayoutType
{
public:
    CComPtr<IStream> m_Stream;
    int m_Type;

    BEGIN_COM_MAP(CLayoutData)
        COM_INTERFACE_ENTRY_IID(IID_IStream, IStream)
        COM_INTERFACE_ENTRY_IID(IID_ISequentialStream, ISequentialStream)
        COM_INTERFACE_ENTRY_IID(IID_ILayoutType, ILayoutType)
    END_COM_MAP()

    STDMETHOD(GetLayoutType)(_Out_ int *Type) override
    {
        if (!Type)
            return E_POINTER;
        *Type = m_Type;
        return S_OK;
    }

    STDMETHOD(Read)(_Out_writes_bytes_(Size) void *Buffer, _In_ ULONG Size, _Out_opt_ ULONG *Read) override
    {
        return m_Stream->Read(Buffer, Size, Read);
    }

    STDMETHOD(Write)(_In_reads_bytes_(Size) const void *Buffer, _In_ ULONG Size, _Out_opt_ ULONG *Written) override
    {
        return m_Stream->Write(Buffer, Size, Written);
    }

    STDMETHOD(Seek)(_In_ LARGE_INTEGER Move, _In_ DWORD Origin, _Out_opt_ ULARGE_INTEGER *Position) override
    {
        return m_Stream->Seek(Move, Origin, Position);
    }

    STDMETHOD(SetSize)(_In_ ULARGE_INTEGER Size) override
    {
        return m_Stream->SetSize(Size);
    }

    STDMETHOD(CopyTo)(
        _In_ IStream *Target,
        _In_ ULARGE_INTEGER Size,
        _Out_opt_ ULARGE_INTEGER *Read,
        _Out_opt_ ULARGE_INTEGER *Written) override
    {
        return m_Stream->CopyTo(Target, Size, Read, Written);
    }

    STDMETHOD(Commit)(_In_ DWORD Flags) override
    {
        return m_Stream->Commit(Flags);
    }

    STDMETHOD(Revert)() override
    {
        return m_Stream->Revert();
    }

    STDMETHOD(LockRegion)(_In_ ULARGE_INTEGER Start, _In_ ULARGE_INTEGER Size, _In_ DWORD Type) override
    {
        return m_Stream->LockRegion(Start, Size, Type);
    }

    STDMETHOD(UnlockRegion)(_In_ ULARGE_INTEGER Start, _In_ ULARGE_INTEGER Size, _In_ DWORD Type) override
    {
        return m_Stream->UnlockRegion(Start, Size, Type);
    }

    STDMETHOD(Stat)(_Out_ STATSTG *Info, _In_ DWORD Flags) override
    {
        return m_Stream->Stat(Info, Flags);
    }

    STDMETHOD(Clone)(_COM_Outptr_ IStream **Stream) override
    {
        return m_Stream->Clone(Stream);
    }
};

STDMETHODIMP
CFolderLayout::ChooseLayout(
    _In_ int Type)
{
    m_Type = Type;
    return S_OK;
}

HRESULT
CreateLayoutStream(
    _In_ int Type,
    _In_ PCWSTR Markup,
    _COM_Outptr_ IUnknown **Definition)
{
    if (!Definition)
        return E_POINTER;
    *Definition = NULL;

    CComObject<CLayoutData> *Data;
    HRESULT hr = CComObject<CLayoutData>::CreateInstance(&Data);
    if (FAILED(hr))
        return hr;

    Data->AddRef();
    Data->m_Type = Type;
    UINT Size = (lstrlenW(Markup) + 1) * sizeof(*Markup);
    Data->m_Stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE *>(Markup), Size));
    if (!Data->m_Stream)
    {
        Data->Release();
        return E_OUTOFMEMORY;
    }
    *Definition = static_cast<IStream *>(Data);
    return S_OK;
}

STDMETHODIMP
CFolderLayout::GetLayoutDefinition(
    _COM_Outptr_ IUnknown **Definition)
{
    if (m_Type == LAYOUTTYPE_NOPREVIEW || m_Type == LAYOUTTYPE_LEGACYSHELLVIEW)
        return CreateLayoutStream(m_Type, FolderMarkup, Definition);

    bool Photo = m_Type == LAYOUTTYPE_PHOTO;
    WCHAR Markup[_countof(PreviewMarkup) + _countof(DocumentType)];
    HRESULT hr = StringCchPrintfW(Markup, _countof(Markup), PreviewMarkup,
                                  Photo ? 53 : 90, Photo ? 37 : 74, Photo ? 19 : 26,
                                  Photo ? 10 : 12, Photo ? L"" : DocumentType);
    if (FAILED(hr))
        return hr;
    return CreateLayoutStream(m_Type, Markup, Definition);
}

STDMETHODIMP
CFolderLayout::GetPossibleRedirectTarget(
    _In_ REFGUID Target,
    _Out_ int *Redirect,
    _Outptr_result_maybenull_ PIDLIST_ABSOLUTE *Pidl)
{
    if (!Redirect || !Pidl)
        return E_POINTER;
    *Redirect = 0;
    *Pidl = NULL;
    return S_OK;
}

HRESULT
ReadLayoutStream(
    _In_ IUnknown *Data,
    _Out_ int *Type,
    _Outptr_ PWSTR *Markup)
{
    *Markup = NULL;
    *Type = LAYOUTTYPE_NORMAL;
    if (!Data)
        return E_INVALIDARG;

    CComPtr<ILayoutType> Info;
    if (SUCCEEDED(Data->QueryInterface(IID_ILayoutType, reinterpret_cast<void **>(&Info))))
        Info->GetLayoutType(Type);

    CComPtr<IStream> Stream;
    HRESULT hr = Data->QueryInterface(IID_IStream, reinterpret_cast<void **>(&Stream));
    if (FAILED(hr))
        return hr;

    STATSTG Stat;
    hr = Stream->Stat(&Stat, STATFLAG_NONAME);
    if (FAILED(hr))
        return hr;
    if (!Stat.cbSize.QuadPart || Stat.cbSize.QuadPart > 4 * 1024 * 1024 ||
        Stat.cbSize.LowPart % sizeof(WCHAR))
        return E_INVALIDARG;

    ULONG Size = Stat.cbSize.LowPart, Read = 0;
    PWSTR Text = static_cast<PWSTR>(CoTaskMemAlloc(Size + sizeof(*Text)));
    if (!Text)
        return E_OUTOFMEMORY;
    hr = Stream->Read(Text, Size, &Read);
    if (FAILED(hr) || Read != Size)
    {
        CoTaskMemFree(Text);
        return FAILED(hr) ? hr : STG_E_READFAULT;
    }
    Text[Size / sizeof(*Text)] = UNICODE_NULL;
    *Markup = Text;
    return S_OK;
}

STDMETHODIMP
CBrowserLayout::ChooseBrowserLayout(
    _In_ int Type)
{
    m_Type = Type;
    return S_OK;
}

STDMETHODIMP
CBrowserLayout::AdjustLayout(
    _In_ IUnknown *Folder,
    _COM_Outptr_ IUnknown **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;

    int Type;
    CComHeapPtr<WCHAR> Markup;
    HRESULT hr = ReadLayoutStream(Folder, &Type, &Markup);
    if (FAILED(hr))
        return hr;

    PWSTR End = StrRStrIW(Markup, NULL, L"</duixml>");
    if (!End)
        return E_INVALIDARG;
    *End = UNICODE_NULL;

    size_t Count = lstrlenW(Markup) + _countof(BrowserMarkup) + _countof(L"</duixml>");
    CComHeapPtr<WCHAR> Complete;
    if (!Complete.Allocate(Count))
        return E_OUTOFMEMORY;
    hr = StringCchPrintfW(Complete, Count, L"%s%s</duixml>", static_cast<PCWSTR>(Markup), BrowserMarkup);
    if (FAILED(hr))
        return hr;
    return CreateLayoutStream(Type, Complete, Result);
}
