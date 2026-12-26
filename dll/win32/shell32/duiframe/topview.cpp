/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Folder view defaults and per-user settings
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "foldertype_p.h"

class CViewProfile :
    public CComObjectRootEx<CComMultiThreadModel>,
    public ITopViewDescription
{
    SHELLVIEWKEY m_Key;
    GUID m_Owner;
    WCHAR m_Path[MAX_PATH];
    CRegKey m_Defaults;

    DWORD Number(_In_ PCWSTR Name, _In_ DWORD Default = 0);
    HRESULT Text(_In_ PCWSTR Name, _Outptr_ PWSTR *Value);
    HRESULT Property(_In_ PCWSTR Name, _Out_ PROPERTYKEY *Key);
    HRESULT WriteNumber(_In_ PCWSTR Name, _In_ DWORD Value);
    HRESULT WriteText(_In_ PCWSTR Name, _In_ PCWSTR Value);
    HRESULT WriteProperty(_In_ PCWSTR Name, _In_ REFPROPERTYKEY Key);
    HRESULT WriteList(
        _In_ PCWSTR Name,
        _In_opt_ IPropertyDescriptionList *List,
        _In_reads_opt_(Count) const SORTCOLUMN *Columns,
        _In_ UINT Count);

public:
    BEGIN_COM_MAP(CViewProfile)
        COM_INTERFACE_ENTRY_IID(IID_ITopViewDescription, ITopViewDescription)
        COM_INTERFACE_ENTRY_IID(IID_IFolderViewSettings, IFolderViewSettings)
    END_COM_MAP()

    HRESULT Initialize(_In_ const SHELLVIEWKEY &Key, _In_ REFGUID Owner);

    STDMETHOD(GetColumnPropertyList)(_In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetGroupByProperty)(_Out_ PROPERTYKEY *Key, _Out_ BOOL *Ascending) override;
    STDMETHOD(GetViewMode)(_Out_ int *Mode) override;
    STDMETHOD(GetIconSize)(_Out_ UINT *Size) override;
    STDMETHOD(GetFolderFlags)(_Out_ FOLDERFLAGS *Mask, _Out_ FOLDERFLAGS *Flags) override;
    STDMETHOD(GetSortColumns)(
        _Out_writes_to_(Capacity, *Count) SORTCOLUMN *Columns,
        _In_ UINT Capacity,
        _Out_ UINT *Count) override;
    STDMETHOD(GetGroupSubsetCount)(_Out_ UINT *Count) override;
    STDMETHOD(GetTopViewName)(_Outptr_ PWSTR *Name) override;
    STDMETHOD(GetTopViewID)(_Out_ GUID *Id) override;
    STDMETHOD(GetFolderType)(_Out_ GUID *Type) override;
    STDMETHOD(GetPersistenceBagName)(_Outptr_ PWSTR *Name) override;
    STDMETHOD(GetTopViewState)(_Out_ int *State) override;
    STDMETHOD(GetQueryType)(_Out_ int *Type) override;
    STDMETHOD(GetFilterConditions)(_In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetScope)(_In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetChildTopViewID)(_Out_ GUID *Id) override;
    STDMETHOD(GetStackByProperty)(_Out_ PROPERTYKEY *Key) override;
    STDMETHOD(SetStackByProperty)(_In_ REFPROPERTYKEY Key) override;
    STDMETHOD(GetCategorizerData)(_In_ REFIID Iid, _COM_Outptr_ void **Result) override;
    STDMETHOD(GetTopViewVersion)(_Out_ UINT *Version) override;
    STDMETHOD(SetTopViewVersion)(_In_ UINT Version) override;
    STDMETHOD(GetPrimaryProperty)(_Out_ PROPERTYKEY *Key) override;
    STDMETHOD(GetPrimarySettings)(_Out_ int *Settings) override;
    STDMETHOD(SetColumnPropertyList)(_In_opt_ IPropertyDescriptionList *List) override;
    STDMETHOD(SetGroupByProperty)(_In_ REFPROPERTYKEY Key, _In_ BOOL Ascending) override;
    STDMETHOD(SetViewMode)(_In_ int Mode) override;
    STDMETHOD(SetIconSize)(_In_ UINT Size) override;
    STDMETHOD(SetFolderFlags)(_In_ FOLDERFLAGS Mask, _In_ FOLDERFLAGS Flags) override;
    STDMETHOD(SetSortColumns)(_In_reads_(Count) const SORTCOLUMN *Columns, _In_ UINT Count) override;
    STDMETHOD(SetGroupSubsetCount)(_In_ UINT Count) override;
};

HRESULT
CViewProfile::Initialize(
    _In_ const SHELLVIEWKEY &Key,
    _In_ REFGUID Owner)
{
    m_Key = Key;
    m_Owner = Owner;
    WCHAR Folder[39], View[39];
    StringFromGUID2(Owner, Folder, _countof(Folder));
    StringFromGUID2(Key.View, View, _countof(View));
    HRESULT hr = StringCchPrintfW(m_Path, _countof(m_Path), L"%s\\%s\\TopViews\\%s",
                                  FolderTypesPath, Folder, View);
    if (FAILED(hr))
        return hr;
    return HRESULT_FROM_WIN32(m_Defaults.Open(HKEY_LOCAL_MACHINE, m_Path, KEY_READ));
}

HRESULT
CreateTopView(
    _In_ const SHELLVIEWKEY &Key,
    _In_ REFGUID Owner,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    *Result = NULL;
    CComObject<CViewProfile> *View;
    HRESULT hr = CComObject<CViewProfile>::CreateInstance(&View);
    if (FAILED(hr))
        return hr;
    View->AddRef();
    hr = View->Initialize(Key, Owner);
    if (SUCCEEDED(hr))
        hr = View->QueryInterface(Iid, Result);
    View->Release();
    return hr;
}

DWORD
CViewProfile::Number(
    _In_ PCWSTR Name,
    _In_ DWORD Default)
{
    CRegKey User;
    DWORD Value;
    if (!User.Open(HKEY_CURRENT_USER, m_Path, KEY_QUERY_VALUE) && !User.QueryDWORDValue(Name, Value))
        return Value;
    return ReadFolderNumber(m_Defaults, Name, Default);
}

HRESULT
CViewProfile::Text(
    _In_ PCWSTR Name,
    _Outptr_ PWSTR *Value)
{
    CRegKey User;
    if (!User.Open(HKEY_CURRENT_USER, m_Path, KEY_QUERY_VALUE))
    {
        HRESULT hr = ReadFolderString(User, Name, Value);
        if (hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
            return hr;
    }
    return ReadFolderString(m_Defaults, Name, Value);
}

HRESULT
CViewProfile::Property(
    _In_ PCWSTR Name,
    _Out_ PROPERTYKEY *Key)
{
    if (!Key)
        return E_POINTER;
    ZeroMemory(Key, sizeof(*Key));
    CComHeapPtr<WCHAR> Canonical;
    HRESULT hr = Text(Name, &Canonical);
    if (FAILED(hr) || !*Canonical)
        return E_FAIL;
    return PSGetPropertyKeyFromName(Canonical, Key);
}

HRESULT
CViewProfile::WriteNumber(
    _In_ PCWSTR Name,
    _In_ DWORD Value)
{
    CRegKey User;
    LONG Error = User.Create(HKEY_CURRENT_USER, m_Path, NULL, 0, KEY_SET_VALUE);
    if (!Error)
        Error = User.SetDWORDValue(Name, Value);
    return HRESULT_FROM_WIN32(Error);
}

HRESULT
CViewProfile::WriteText(
    _In_ PCWSTR Name,
    _In_ PCWSTR Value)
{
    CRegKey User;
    LONG Error = User.Create(HKEY_CURRENT_USER, m_Path, NULL, 0, KEY_SET_VALUE);
    if (!Error)
        Error = User.SetStringValue(Name, Value);
    return HRESULT_FROM_WIN32(Error);
}

HRESULT
CViewProfile::WriteProperty(
    _In_ PCWSTR Name,
    _In_ REFPROPERTYKEY Key)
{
    if (IsEqualGUID(Key.fmtid, GUID_NULL) && !Key.pid)
        return WriteText(Name, L"");
    CComHeapPtr<WCHAR> Canonical;
    HRESULT hr = PSGetNameFromPropertyKey(Key, &Canonical);
    if (FAILED(hr))
        return hr;
    return WriteText(Name, Canonical);
}

static HRESULT
ColumnText(
    _In_ IPropertyDescriptionList *List,
    _In_ UINT Index,
    _Outptr_ PWSTR *Canonical,
    _Out_writes_(Capacity) PWSTR Prefix,
    _In_ UINT Capacity)
{
    CComPtr<IPropertyDescription> Property;
    HRESULT hr = List->GetAt(Index, IID_IPropertyDescription, reinterpret_cast<void **>(&Property));
    if (FAILED(hr))
        return hr;

    PROPDESC_VIEW_FLAGS Flags = {};
    UINT Width = 0;
    Property->GetViewFlags(&Flags);
    Property->GetDefaultColumnWidth(&Width);
    static const struct
    {
        PROPDESC_VIEW_FLAGS Flag;
        WCHAR Token;
    } Tokens[] =
    {
        { PDVF_SHOWONLYIFPRESENT, L'*' },
        { PDVF_BEGINNEWGROUP, L'^' },
        { PDVF_RIGHTALIGN, L'/' },
        { PDVF_CENTERALIGN, L'|' },
        { PDVF_HIDELABEL, L'~' },
        { PDVF_FILLAREA, L'#' },
        { PDVF_HIDDEN, L'3' },
        { PDVF_CANWRAP, L'!' }
    };

    WCHAR Options[_countof(Tokens) + 3];
    UINT Length = 0;
    if (Flags & PDVF_SHOWBYDEFAULT)
        Options[Length++] = L'0';
    else if (Flags & PDVF_SHOWINPRIMARYLIST)
        Options[Length++] = L'1';
    else if (Flags & PDVF_SHOWINSECONDARYLIST)
        Options[Length++] = L'2';
    Options[Length++] = (Flags & PDVF_SORTDESCENDING) ? L'-' : L'+';
    for (const auto &Item : Tokens)
    {
        if (Flags & Item.Flag)
            Options[Length++] = Item.Token;
    }
    Options[Length] = UNICODE_NULL;
    if (Width)
        hr = StringCchPrintfW(Prefix, Capacity, L"%s(%u)", Options, Width);
    else
        hr = StringCchCopyW(Prefix, Capacity, Options);
    if (FAILED(hr))
        return hr;
    return Property->GetCanonicalName(Canonical);
}

HRESULT
CViewProfile::WriteList(
    _In_ PCWSTR Name,
    _In_opt_ IPropertyDescriptionList *List,
    _In_reads_opt_(Count) const SORTCOLUMN *Columns,
    _In_ UINT Count)
{
    CComHeapPtr<WCHAR> Buffer;
    if (!Buffer.Allocate(6))
        return E_OUTOFMEMORY;
    StringCchCopyW(Buffer, 6, L"prop:");
    size_t Length = 5;
    for (UINT i = 0; i < Count; ++i)
    {
        WCHAR Prefix[24];
        CComHeapPtr<WCHAR> Canonical;
        HRESULT hr;
        if (List)
            hr = ColumnText(List, i, &Canonical, Prefix, _countof(Prefix));
        else
        {
            Prefix[0] = (Columns[i].direction == SORT_DESCENDING) ? L'-' : L'+';
            Prefix[1] = UNICODE_NULL;
            hr = PSGetNameFromPropertyKey(Columns[i].propkey, &Canonical);
        }
        if (FAILED(hr))
            return hr;

        size_t Added = lstrlenW(Canonical) + lstrlenW(Prefix) + (i != 0);
        if (Added >= MAXDWORD / sizeof(WCHAR) - Length || !Buffer.Reallocate(Length + Added + 1))
            return E_OUTOFMEMORY;
        hr = StringCchPrintfW(Buffer + Length, Added + 1, L"%s%s%s", i ? L";" : L"",
                              Prefix, static_cast<PCWSTR>(Canonical));
        if (FAILED(hr))
            return hr;
        Length += Added;
    }
    return WriteText(Name, Buffer);
}

STDMETHODIMP
CViewProfile::GetColumnPropertyList(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    CComHeapPtr<WCHAR> List;
    HRESULT hr = Text(L"ColumnList", &List);
    if (FAILED(hr))
        return E_FAIL;
    return PSGetPropertyDescriptionListFromString(List, Iid, Result);
}

STDMETHODIMP
CViewProfile::GetGroupByProperty(
    _Out_ PROPERTYKEY *Key,
    _Out_ BOOL *Ascending)
{
    if (!Key || !Ascending)
        return E_POINTER;
    *Ascending = Number(L"GroupAscending", TRUE) != 0;
    return Property(L"GroupBy", Key);
}

STDMETHODIMP
CViewProfile::GetViewMode(
    _Out_ int *Mode)
{
    if (!Mode)
        return E_POINTER;
    *Mode = Number(L"LogicalViewMode", FLVM_UNSPECIFIED);
    return *Mode != FLVM_UNSPECIFIED ? S_OK : E_FAIL;
}

STDMETHODIMP
CViewProfile::GetIconSize(
    _Out_ UINT *Size)
{
    if (!Size)
        return E_POINTER;
    *Size = Number(L"IconSize", UINT_MAX);
    return *Size != UINT_MAX ? S_OK : E_FAIL;
}

STDMETHODIMP
CViewProfile::GetFolderFlags(
    _Out_ FOLDERFLAGS *Mask,
    _Out_ FOLDERFLAGS *Flags)
{
    if (!Mask || !Flags)
        return E_POINTER;
    *Mask = FWF_HIDEFILENAMES;
    *Flags = static_cast<FOLDERFLAGS>(Number(L"HideFileNames") ? FWF_HIDEFILENAMES : 0);
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetSortColumns(
    _Out_writes_to_(Capacity, *Count) SORTCOLUMN *Columns,
    _In_ UINT Capacity,
    _Out_ UINT *Count)
{
    if (!Count)
        return E_POINTER;
    *Count = 0;
    if (!Columns && Capacity)
        return E_POINTER;

    CComHeapPtr<WCHAR> Names;
    if (FAILED(Text(L"SortByList", &Names)))
        return E_FAIL;
    CComPtr<IPropertyDescriptionList> List;
    HRESULT hr = PSGetPropertyDescriptionListFromString(Names, IID_IPropertyDescriptionList,
                                                       reinterpret_cast<void **>(&List));
    if (FAILED(hr))
        return hr;

    UINT Total;
    hr = List->GetCount(&Total);
    if (FAILED(hr) || !Total)
        return FAILED(hr) ? hr : E_FAIL;
    for (UINT i = 0; i < min(Capacity, Total); ++i)
    {
        CComPtr<IPropertyDescription> Item;
        hr = List->GetAt(i, IID_IPropertyDescription, reinterpret_cast<void **>(&Item));
        if (FAILED(hr))
            return hr;
        hr = Item->GetPropertyKey(&Columns[i].propkey);
        if (FAILED(hr))
            return hr;
        PROPDESC_VIEW_FLAGS Flags = {};
        Item->GetViewFlags(&Flags);
        Columns[i].direction = (Flags & PDVF_SORTDESCENDING) ? SORT_DESCENDING : SORT_ASCENDING;
        ++*Count;
    }
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetGroupSubsetCount(
    _Out_ UINT *Count)
{
    if (!Count)
        return E_POINTER;
    *Count = Number(L"GroupSubsetCount");
    return *Count ? S_OK : E_FAIL;
}

STDMETHODIMP
CViewProfile::GetTopViewName(
    _Outptr_ PWSTR *Name)
{
    if (!Name)
        return E_POINTER;
    *Name = NULL;
    CComHeapPtr<WCHAR> Raw;
    HRESULT hr = Text(L"Name", &Raw);
    if (FAILED(hr))
        return hr;

    WCHAR Label[MAX_PATH];
    if (*Raw == L'@' && SUCCEEDED(SHLoadIndirectString(Raw, Label, _countof(Label), NULL)))
        return SHStrDupW(Label, Name);
    *Name = Raw.Detach();
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetTopViewID(
    _Out_ GUID *Id)
{
    if (!Id)
        return E_POINTER;
    *Id = m_Key.View;
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetFolderType(
    _Out_ GUID *Type)
{
    if (!Type)
        return E_POINTER;
    *Type = m_Key.Folder;
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetPersistenceBagName(
    _Outptr_ PWSTR *Name)
{
    if (!Name)
        return E_POINTER;
    *Name = NULL;
    WCHAR Folder[39], View[39], Bag[78];
    StringFromGUID2(m_Owner, Folder, _countof(Folder));
    StringFromGUID2(m_Key.View, View, _countof(View));
    HRESULT hr = StringCchPrintfW(Bag, _countof(Bag), L"%s\\%s", Folder, View);
    if (FAILED(hr))
        return hr;
    return SHStrDupW(Bag, Name);
}

STDMETHODIMP
CViewProfile::GetTopViewState(
    _Out_ int *State)
{
    if (!State)
        return E_POINTER;
    CRegKey User;
    *State = !User.Open(HKEY_CURRENT_USER, m_Path, KEY_QUERY_VALUE);
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetQueryType(
    _Out_ int *Type)
{
    if (!Type)
        return E_POINTER;
    *Type = Number(L"QueryType");
    return S_OK;
}

STDMETHODIMP
CViewProfile::GetFilterConditions(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    return E_NOTIMPL;
}

STDMETHODIMP
CViewProfile::GetScope(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    return E_NOTIMPL;
}

STDMETHODIMP
CViewProfile::GetChildTopViewID(
    _Out_ GUID *Id)
{
    if (!Id)
        return E_POINTER;
    *Id = GUID_NULL;
    CComHeapPtr<WCHAR> TextId;
    if (SUCCEEDED(Text(L"ChildViewID", &TextId)))
        IIDFromString(TextId, Id);
    if (!IsEqualGUID(*Id, GUID_NULL))
        return S_OK;

    PROPERTYKEY Stack;
    if (FAILED(GetStackByProperty(&Stack)))
        return E_FAIL;
    CComPtr<IFolderTypeDescription> Profile;
    HRESULT hr = SHGetFolderTypeDescription(m_Key.Folder, IID_IFolderTypeDescription,
                                             reinterpret_cast<void **>(&Profile));
    if (FAILED(hr))
        return E_FAIL;

    UINT Count;
    if (FAILED(Profile->GetTopViewCount(&Count)))
        return E_FAIL;
    for (UINT i = 0; i <= Count; ++i)
    {
        CComPtr<ITopViewDescription> View;
        void **Result = reinterpret_cast<void **>(&View);
        if (!i)
            hr = Profile->GetDefaultTopView(IID_ITopViewDescription, Result);
        else
            hr = Profile->GetTopViewAt(i - 1, IID_ITopViewDescription, Result);
        if (FAILED(hr))
            continue;

        PROPERTYKEY Other;
        if (SUCCEEDED(View->GetStackByProperty(&Other)) && IsEqualPropertyKey(Stack, Other))
            continue;
        if (SUCCEEDED(View->GetTopViewID(Id)) && !IsEqualGUID(*Id, GUID_NULL))
            return S_OK;
    }
    return E_FAIL;
}

STDMETHODIMP
CViewProfile::GetStackByProperty(
    _Out_ PROPERTYKEY *Key)
{
    return Property(L"StackBy", Key);
}

STDMETHODIMP
CViewProfile::SetStackByProperty(
    _In_ REFPROPERTYKEY Key)
{
    return WriteProperty(L"StackBy", Key);
}

STDMETHODIMP
CViewProfile::GetCategorizerData(
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    return E_FAIL;
}

STDMETHODIMP
CViewProfile::GetTopViewVersion(
    _Out_ UINT *Version)
{
    if (!Version)
        return E_POINTER;
    *Version = Number(L"Version");
    return S_OK;
}

STDMETHODIMP
CViewProfile::SetTopViewVersion(
    _In_ UINT Version)
{
    return WriteNumber(L"Version", Version);
}

STDMETHODIMP
CViewProfile::GetPrimaryProperty(
    _Out_ PROPERTYKEY *Key)
{
    return Property(L"PrimaryProperty", Key);
}

STDMETHODIMP
CViewProfile::GetPrimarySettings(
    _Out_ int *Settings)
{
    if (!Settings)
        return E_POINTER;
    *Settings = Number(L"PrimarySettings");
    return S_OK;
}

STDMETHODIMP
CViewProfile::SetColumnPropertyList(
    _In_opt_ IPropertyDescriptionList *List)
{
    UINT Count = 0;
    if (List)
    {
        HRESULT hr = List->GetCount(&Count);
        if (FAILED(hr))
            return hr;
    }
    return WriteList(L"ColumnList", List, NULL, Count);
}

STDMETHODIMP
CViewProfile::SetGroupByProperty(
    _In_ REFPROPERTYKEY Key,
    _In_ BOOL Ascending)
{
    HRESULT hr = WriteProperty(L"GroupBy", Key);
    if (FAILED(hr))
        return hr;
    return WriteNumber(L"GroupAscending", !!Ascending);
}

STDMETHODIMP
CViewProfile::SetViewMode(
    _In_ int Mode)
{
    return WriteNumber(L"LogicalViewMode", Mode);
}

STDMETHODIMP
CViewProfile::SetIconSize(
    _In_ UINT Size)
{
    return WriteNumber(L"IconSize", Size);
}

STDMETHODIMP
CViewProfile::SetFolderFlags(
    _In_ FOLDERFLAGS Mask,
    _In_ FOLDERFLAGS Flags)
{
    if (!(Mask & FWF_HIDEFILENAMES))
        return S_OK;
    return WriteNumber(L"HideFileNames", !!(Flags & FWF_HIDEFILENAMES));
}

STDMETHODIMP
CViewProfile::SetSortColumns(
    _In_reads_(Count) const SORTCOLUMN *Columns,
    _In_ UINT Count)
{
    if (Count && !Columns)
        return E_INVALIDARG;
    return WriteList(L"SortByList", NULL, Columns, Count);
}

STDMETHODIMP
CViewProfile::SetGroupSubsetCount(
    _In_ UINT Count)
{
    return WriteNumber(L"GroupSubsetCount", Count);
}
