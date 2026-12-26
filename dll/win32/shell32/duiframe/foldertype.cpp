/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Registry based folder types and view selection
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "foldertype_p.h"

HRESULT
ReadFolderString(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _Outptr_ PWSTR *Value)
{
    *Value = NULL;
    DWORD Bytes = 0, Type;
    LONG Error = RegQueryValueExW(Key, Name, NULL, &Type, NULL, &Bytes);
    if (Error)
        return HRESULT_FROM_WIN32(Error);
    if (Type != REG_SZ || Bytes % sizeof(WCHAR) || Bytes > MAXDWORD - sizeof(WCHAR))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    CComHeapPtr<WCHAR> Buffer;
    if (!Buffer.Allocate(Bytes / sizeof(WCHAR) + 1))
        return E_OUTOFMEMORY;

    Error = RegQueryValueExW(Key, Name, NULL, &Type, reinterpret_cast<BYTE *>(static_cast<PWSTR>(Buffer)), &Bytes);
    if (Error)
        return HRESULT_FROM_WIN32(Error);
    if (Type != REG_SZ || Bytes % sizeof(WCHAR))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    Buffer[Bytes / sizeof(WCHAR)] = UNICODE_NULL;
    *Value = Buffer.Detach();
    return S_OK;
}

DWORD
ReadFolderNumber(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _In_ DWORD Default)
{
    DWORD Value, Type, Bytes = sizeof(Value);
    if (RegQueryValueExW(Key, Name, NULL, &Type, reinterpret_cast<BYTE *>(&Value), &Bytes) ||
        Type != REG_DWORD || Bytes != sizeof(Value))
        return Default;
    return Value;
}

HRESULT
ReadFolderGuid(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _Out_ GUID *Value)
{
    CComHeapPtr<WCHAR> Text;
    HRESULT hr = ReadFolderString(Key, Name, &Text);
    if (FAILED(hr))
        return hr;

    GUID Id;
    if (FAILED(IIDFromString(Text, &Id)))
        return E_INVALIDARG;
    *Value = Id;
    return S_OK;
}

HRESULT
WriteFolderGuid(
    _In_ HKEY Key,
    _In_ PCWSTR Name,
    _In_ REFGUID Value)
{
    WCHAR Text[39];
    StringFromGUID2(Value, Text, _countof(Text));
    return HRESULT_FROM_WIN32(RegSetValueExW(Key, Name, 0, REG_SZ,
                                            reinterpret_cast<const BYTE *>(Text), sizeof(Text)));
}

static HRESULT
FindFolderType(
    _In_ HKEY Types,
    _In_ PCWSTR Name,
    _Out_ GUID *Type)
{
    WCHAR Subkey[39];
    for (DWORD Index = 0; ; ++Index)
    {
        LONG Error = RegEnumKeyW(Types, Index, Subkey, _countof(Subkey));
        if (Error == ERROR_MORE_DATA)
            continue;
        if (Error)
            return Error == ERROR_NO_MORE_ITEMS ? E_FAIL : HRESULT_FROM_WIN32(Error);

        CRegKey Key;
        GUID Id;
        if (FAILED(IIDFromString(Subkey, &Id)) || Key.Open(Types, Subkey, KEY_READ))
            continue;
        CComHeapPtr<WCHAR> Canonical;
        if (SUCCEEDED(ReadFolderString(Key, L"CanonicalName", &Canonical)) && !StrCmpIW(Name, Canonical))
        {
            *Type = Id;
            return S_OK;
        }
    }
}

EXTERN_C
HRESULT
WINAPI
SHGetFolderTypeFromCanonicalName(
    _In_ PCWSTR Name,
    _Out_ GUID *Type)
{
    if (!Type)
        return E_POINTER;
    *Type = FOLDERTYPEID_Invalid;
    if (!Name)
        return E_INVALIDARG;

    CRegKey Types;
    if (Types.Open(HKEY_LOCAL_MACHINE, FolderTypesPath, KEY_READ))
        return E_FAIL;

    HRESULT hr = FindFolderType(Types, Name, Type);
    if (hr != E_FAIL)
        return hr;
    if (!StrCmpIW(Name, L"NotSpecified"))
        return FindFolderType(Types, L"Generic", Type);
    if (!StrCmpIW(Name, L"MusicArtist") || !StrCmpIW(Name, L"MusicAlbum") || !StrCmpIW(Name, L"MusicIcons"))
        return FindFolderType(Types, L"Music", Type);
    return E_FAIL;
}

class CFolderProfile :
    public CComObjectRootEx<CComMultiThreadModel>,
    public IFolderTypeDescription
{
    struct Source
    {
        GUID Id;
        HKEY Key;
    };

    struct View
    {
        GUID Id;
        GUID Owner;
        DWORD Order;
    };

    CSimpleArray<Source> m_Sources;
    CSimpleArray<View> m_Views;
    GUID m_Parent = GUID_NULL;

    HRESULT LoadSources(_In_ REFGUID Type);
    HRESULT LoadViews(_In_ const Source &Folder);
    DWORD Number(_In_ PCWSTR Name, _In_ DWORD Default = 0);
    HRESULT String(_In_ PCWSTR Name, _Outptr_ PWSTR *Result);
    HRESULT OpenUserKey(_Out_ CRegKey &Key, _In_ bool Create);

public:
    BEGIN_COM_MAP(CFolderProfile)
        COM_INTERFACE_ENTRY_IID(IID_IFolderTypeDescription, IFolderTypeDescription)
    END_COM_MAP()

    ~CFolderProfile();
    HRESULT Initialize(_In_ REFGUID Type);

    STDMETHOD(GetParentFolderType)(_Out_ GUID *Parent) override;
    STDMETHOD(GetModifiedFolderType)(_In_ PCWSTR Modifier, _Out_ GUID *Type) override;
    STDMETHOD(GetExplorerCommandProvider)(_COM_Outptr_ IExplorerCommandProvider **Provider) override;
    STDMETHOD(GetCanonicalName)(_Outptr_ PWSTR *Name) override;
    STDMETHOD(GetPerceivedType)(_Out_ PERCEIVED *Type) override;
    STDMETHOD(GetTheme)(_Outptr_ PWSTR *Theme) override;
    STDMETHOD(GetLayout)(_Out_ int *Layout) override;
    STDMETHOD(GetClass)(_Outptr_ PWSTR *Name) override;
    STDMETHOD(GetHelpTopic)(_Outptr_ PWSTR *Topic) override;
    STDMETHOD(GetTopViewPersistence)(_Out_ int *Persistence) override;
    STDMETHOD(GetViewSettingsPersistence)(_Out_ int *Persistence) override;
    STDMETHOD(GetFolderTypeMode)(_Out_ int *Mode) override;
    STDMETHOD(GetMostRelevantPropertyList)(_In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetTopViewCount)(_Out_ UINT *Count) override;
    STDMETHOD(GetTopViewAt)(_In_ UINT Index, _In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetTopViewByID)(_In_ REFGUID Id, _In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetDefaultTopView)(_In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetDefaultTopViewID)(_Out_ GUID *Id) override;
    STDMETHOD(SetDefaultTopViewID)(_In_ REFGUID Id) override;
};

CFolderProfile::~CFolderProfile()
{
    for (int i = 0; i < m_Sources.GetSize(); ++i)
        RegCloseKey(m_Sources[i].Key);
}

HRESULT
CFolderProfile::LoadSources(
    _In_ REFGUID Type)
{
    CRegKey Types;
    if (Types.Open(HKEY_LOCAL_MACHINE, FolderTypesPath, KEY_READ))
        return E_FAIL;

    GUID Current = Type;
    for (;;)
    {
        for (int i = 0; i < m_Sources.GetSize(); ++i)
        {
            if (IsEqualGUID(Current, m_Sources[i].Id))
                return HRESULT_FROM_WIN32(ERROR_CIRCULAR_DEPENDENCY);
        }

        WCHAR Subkey[39];
        StringFromGUID2(Current, Subkey, _countof(Subkey));
        CRegKey Key;
        if (Key.Open(Types, Subkey, KEY_READ))
            return m_Sources.GetSize() ? S_OK : E_FAIL;

        Source Item = { Current, Key };
        if (!m_Sources.Add(Item))
            return E_OUTOFMEMORY;
        Key.Detach();

        if (FAILED(ReadFolderGuid(Item.Key, L"Parent", &Current)) || IsEqualGUID(Current, GUID_NULL))
            return S_OK;
        if (m_Sources.GetSize() == 1)
            m_Parent = Current;
    }
}

HRESULT
CFolderProfile::LoadViews(
    _In_ const Source &Folder)
{
    CRegKey Views;
    if (Views.Open(Folder.Key, L"TopViews", KEY_READ))
        return S_OK;

    bool Override = ReadFolderNumber(Views, L"OverrideParentTopViews", 0) != 0;
    WCHAR Name[39];
    for (DWORD Index = 0; ; ++Index)
    {
        LONG Error = RegEnumKeyW(Views, Index, Name, _countof(Name));
        if (Error == ERROR_MORE_DATA)
            continue;
        if (Error)
            return Error == ERROR_NO_MORE_ITEMS ? S_OK : HRESULT_FROM_WIN32(Error);

        View Entry;
        CRegKey Key;
        if (FAILED(IIDFromString(Name, &Entry.Id)) || Key.Open(Views, Name, KEY_READ))
            continue;

        CComHeapPtr<WCHAR> Label;
        if (FAILED(ReadFolderString(Key, L"Name", &Label)))
            continue;
        Entry.Owner = Folder.Id;
        Entry.Order = ReadFolderNumber(Key, L"Order", 0);
        int Match = 0;
        while (Match < m_Views.GetSize() && !IsEqualGUID(m_Views[Match].Id, Entry.Id))
            ++Match;
        if (Match < m_Views.GetSize())
        {
            if (Override)
                m_Views[Match].Owner = Entry.Owner;
            continue;
        }

        if (!m_Views.Add(Entry))
            return E_OUTOFMEMORY;
        int Position = m_Views.GetSize() - 1;
        while (Position && m_Views[Position - 1].Order >= Entry.Order)
        {
            m_Views[Position] = m_Views[Position - 1];
            Position -= 1;
        }
        m_Views[Position] = Entry;
    }
}

HRESULT
CFolderProfile::Initialize(
    _In_ REFGUID Type)
{
    HRESULT hr = LoadSources(Type);
    for (int i = m_Sources.GetSize(); i > 0 && SUCCEEDED(hr); i -= 1)
        hr = LoadViews(m_Sources[i - 1]);
    return hr;
}

DWORD
CFolderProfile::Number(
    _In_ PCWSTR Name,
    _In_ DWORD Default)
{
    for (int i = m_Sources.GetSize(); i > 0; i -= 1)
        Default = ReadFolderNumber(m_Sources[i - 1].Key, Name, Default);
    return Default;
}

HRESULT
CFolderProfile::String(
    _In_ PCWSTR Name,
    _Outptr_ PWSTR *Result)
{
    if (!Result)
        return E_POINTER;
    for (int i = 0; i < m_Sources.GetSize(); ++i)
    {
        HRESULT hr = ReadFolderString(m_Sources[i].Key, Name, Result);
        if (hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
            return hr;
    }
    return E_NOTIMPL;
}

HRESULT
CFolderProfile::OpenUserKey(
    _Out_ CRegKey &Key,
    _In_ bool Create)
{
    WCHAR Id[39], Path[MAX_PATH];
    StringFromGUID2(m_Sources[0].Id, Id, _countof(Id));
    HRESULT hr = StringCchPrintfW(Path, _countof(Path), L"%s\\%s", FolderTypesPath, Id);
    if (FAILED(hr))
        return hr;
    if (Create)
        return HRESULT_FROM_WIN32(Key.Create(HKEY_CURRENT_USER, Path, NULL, 0, KEY_SET_VALUE));
    return HRESULT_FROM_WIN32(Key.Open(HKEY_CURRENT_USER, Path, KEY_QUERY_VALUE));
}

STDMETHODIMP
CFolderProfile::GetParentFolderType(
    _Out_ GUID *Parent)
{
    if (!Parent)
        return E_POINTER;
    *Parent = IsEqualGUID(m_Parent, GUID_NULL) ? FOLDERTYPEID_Invalid : m_Parent;
    return IsEqualGUID(m_Parent, GUID_NULL) ? E_FAIL : S_OK;
}

STDMETHODIMP
CFolderProfile::GetModifiedFolderType(
    _In_ PCWSTR Modifier,
    _Out_ GUID *Type)
{
    if (!Type)
        return E_POINTER;
    *Type = FOLDERTYPEID_Invalid;
    if (!Modifier)
        return E_INVALIDARG;
    CRegKey Key;
    if (Key.Open(m_Sources[0].Key, L"Modifiers", KEY_READ))
        return E_FAIL;
    return SUCCEEDED(ReadFolderGuid(Key, Modifier, Type)) ? S_OK : E_FAIL;
}

STDMETHODIMP
CFolderProfile::GetExplorerCommandProvider(
    _COM_Outptr_ IExplorerCommandProvider **Provider)
{
    if (!Provider)
        return E_POINTER;
    *Provider = NULL;
    return E_NOTIMPL;
}

STDMETHODIMP
CFolderProfile::GetCanonicalName(
    _Outptr_ PWSTR *Name)
{
    if (!Name)
        return E_POINTER;
    return ReadFolderString(m_Sources[0].Key, L"CanonicalName", Name);
}

STDMETHODIMP
CFolderProfile::GetPerceivedType(
    _Out_ PERCEIVED *Type)
{
    if (!Type)
        return E_POINTER;
    *Type = static_cast<PERCEIVED>(Number(L"PerceivedType"));
    return *Type ? S_OK : E_FAIL;
}

STDMETHODIMP
CFolderProfile::GetTheme(
    _Outptr_ PWSTR *Theme)
{
    HRESULT hr = String(L"Theme", Theme);
    return hr == E_NOTIMPL ? SHStrDupW(L"", Theme) : hr;
}

STDMETHODIMP
CFolderProfile::GetLayout(
    _Out_ int *Layout)
{
    if (!Layout)
        return E_POINTER;
    *Layout = Number(L"LayoutType");
    return *Layout ? S_OK : E_FAIL;
}

STDMETHODIMP
CFolderProfile::GetClass(
    _Outptr_ PWSTR *Name)
{
    return String(L"Class", Name);
}

STDMETHODIMP
CFolderProfile::GetHelpTopic(
    _Outptr_ PWSTR *Topic)
{
    return String(L"HelpTopic", Topic);
}

STDMETHODIMP
CFolderProfile::GetTopViewPersistence(
    _Out_ int *Persistence)
{
    if (!Persistence)
        return E_POINTER;
    *Persistence = Number(L"TopViewPersistence");
    return S_OK;
}

STDMETHODIMP
CFolderProfile::GetViewSettingsPersistence(
    _Out_ int *Persistence)
{
    if (!Persistence)
        return E_POINTER;
    *Persistence = Number(L"ViewSettingsPersistence", 1);
    return S_OK;
}

STDMETHODIMP
CFolderProfile::GetFolderTypeMode(
    _Out_ int *Mode)
{
    if (!Mode)
        return E_POINTER;
    *Mode = Number(L"Mode");
    return S_OK;
}

STDMETHODIMP
CFolderProfile::GetMostRelevantPropertyList(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    CComHeapPtr<WCHAR> List;
    HRESULT hr = String(L"MostRelevant", &List);
    if (FAILED(hr))
        return hr;
    return PSGetPropertyDescriptionListFromString(List, Iid, Result);
}

STDMETHODIMP
CFolderProfile::GetTopViewCount(
    _Out_ UINT *Count)
{
    if (!Count)
        return E_POINTER;
    *Count = m_Views.GetSize();
    return S_OK;
}

STDMETHODIMP
CFolderProfile::GetTopViewAt(
    _In_ UINT Index,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (Index >= static_cast<UINT>(m_Views.GetSize()))
        return E_FAIL;

    const View &Item = m_Views[Index];
    SHELLVIEWKEY Key = { m_Sources[0].Id, Item.Id };
    return CreateTopView(Key, Item.Owner, Iid, Result);
}

STDMETHODIMP
CFolderProfile::GetTopViewByID(
    _In_ REFGUID Id,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    for (int i = 0; i < m_Views.GetSize(); ++i)
    {
        if (IsEqualGUID(m_Views[i].Id, Id))
            return GetTopViewAt(i, Iid, Result);
    }
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

STDMETHODIMP
CFolderProfile::GetDefaultTopView(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    GUID Id = GUID_NULL;
    CRegKey User;
    if (FAILED(OpenUserKey(User, false)) || FAILED(ReadFolderGuid(User, L"DefaultView", &Id)))
    {
        for (int i = 0; i < m_Sources.GetSize(); ++i)
        {
            if (SUCCEEDED(ReadFolderGuid(m_Sources[i].Key, L"DefaultView", &Id)))
                break;
        }
    }
    if (IsEqualGUID(Id, GUID_NULL))
        return GetTopViewAt(0, Iid, Result);
    return GetTopViewByID(Id, Iid, Result);
}

STDMETHODIMP
CFolderProfile::GetDefaultTopViewID(
    _Out_ GUID *Id)
{
    if (!Id)
        return E_POINTER;
    *Id = GUID_NULL;
    CComPtr<ITopViewDescription> Item;
    HRESULT hr = GetDefaultTopView(IID_ITopViewDescription, reinterpret_cast<void **>(&Item));
    if (FAILED(hr))
        return hr;
    return Item->GetTopViewID(Id);
}

STDMETHODIMP
CFolderProfile::SetDefaultTopViewID(
    _In_ REFGUID Id)
{
    CRegKey User;
    HRESULT hr = OpenUserKey(User, true);
    if (FAILED(hr))
        return hr;
    return WriteFolderGuid(User, L"DefaultView", Id);
}

EXTERN_C
HRESULT
WINAPI
SHGetFolderTypeDescription(
    _In_ REFGUID Type,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;

    CComObject<CFolderProfile> *Profile;
    HRESULT hr = CComObject<CFolderProfile>::CreateInstance(&Profile);
    if (FAILED(hr))
        return hr;
    Profile->AddRef();
    hr = Profile->Initialize(Type);
    if (SUCCEEDED(hr))
        hr = Profile->QueryInterface(Iid, Result);
    Profile->Release();
    return hr;
}

EXTERN_C
HRESULT
WINAPI
SHGetTopViewDescription(
    _In_ const SHELLVIEWKEY *Key,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!Key)
        return E_INVALIDARG;

    CComPtr<IFolderTypeDescription> Profile;
    HRESULT hr = SHGetFolderTypeDescription(Key->Folder, IID_IFolderTypeDescription,
                                            reinterpret_cast<void **>(&Profile));
    if (FAILED(hr))
        return hr;
    return Profile->GetTopViewByID(Key->View, Iid, Result);
}
