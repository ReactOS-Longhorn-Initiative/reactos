/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shell item and selection properties
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "prop.h"
#include "CShellItemProperties.h"
#include <propvarutil.h>

static const PROPERTYKEY PKEY_DateCreated = { PSGUID_STORAGE, PID_STG_CREATETIME };
static const PROPERTYKEY PKEY_DateAccessed = { PSGUID_STORAGE, PID_STG_ACCESSTIME };
static const PROPERTYKEY PKEY_ItemFolderNameDisplay = { PSGUID_STORAGE, 2 };
static const PROPERTYKEY PKEY_ItemNameDisplayWithoutExtension = { PSGUID_STORAGE, 24 };
static const PROPERTYKEY PKEY_FileName =
    { { 0x41cf5ae0, 0xf75a, 0x4806, { 0xbd, 0x87, 0x59, 0xc7, 0xd9, 0x24, 0x8e, 0xb9 } }, 100 };
static const PROPERTYKEY PKEY_FileExtension =
    { { 0xe4f10a3c, 0x49e6, 0x405d, { 0x82, 0x88, 0xa2, 0x3b, 0xd4, 0xee, 0xaa, 0x6c } }, 100 };
static const GUID ItemFormat =
    { 0x28636aa6, 0x953d, 0x11d2, { 0xb5, 0xd6, 0x00, 0xc0, 0x4f, 0xd9, 0x18, 0xd0 } };
static const GUID PathFormat =
    { 0xe3e0584c, 0xb788, 0x4a5a, { 0xbb, 0x20, 0x7f, 0x5a, 0x44, 0xc9, 0xac, 0xdd } };
static const GUID VolumeFormat =
    { 0x9b174b35, 0x40ff, 0x11d2, { 0xa2, 0x7e, 0x00, 0xc0, 0x4f, 0xc3, 0x08, 0x71 } };
static const PROPERTYKEY PKEY_ItemType = { ItemFormat, 11 };
static const PROPERTYKEY PKEY_PerceivedType = { ItemFormat, 9 };
static const PROPERTYKEY PKEY_ParsingName = { ItemFormat, 24 };
static const PROPERTYKEY PKEY_ParsingPath = { ItemFormat, 30 };
static const PROPERTYKEY PKEY_ItemFolderPathDisplay = { PathFormat, 6 };
static const PROPERTYKEY PKEY_ItemPathDisplay = { PathFormat, 7 };
static const PROPERTYKEY PKEY_FreeSpace = { VolumeFormat, 2 };
static const PROPERTYKEY PKEY_Capacity = { VolumeFormat, 3 };
static const PROPERTYKEY PKEY_Volume_FileSystem = { VolumeFormat, 4 };
static const PROPERTYKEY PKEY_PercentFull = { VolumeFormat, 5 };
static const PROPERTYKEY PKEY_Volume_IsRoot = { VolumeFormat, 10 };

class CItemProperties
{
    PCIDLIST_ABSOLUTE m_Pidl;
    WCHAR m_Path[MAX_PATH];
    CComPtr<IShellFolder2> m_Folder;
    WIN32_FILE_ATTRIBUTE_DATA m_Data = {};
    bool m_HaveData = false;
    bool m_TriedData = false;
    bool m_Fast;

public:
    CItemProperties(
        _In_ PCIDLIST_ABSOLUTE Pidl,
        _In_opt_ IShellFolder *Folder,
        _In_ GETPROPERTYSTOREFLAGS Flags) :
        m_Pidl(Pidl), m_Fast((Flags & GPS_FASTPROPERTIESONLY) != 0)
    {
        if (!SHGetPathFromIDListW(Pidl, m_Path))
            m_Path[0] = UNICODE_NULL;
        if (Folder)
            Folder->QueryInterface(IID_PPV_ARG(IShellFolder2, &m_Folder));
    }

    HRESULT Read(
        _In_ REFPROPERTYKEY Key,
        _Out_ PROPVARIANT *Value);

    HRESULT ReadColumn(
        _In_ REFPROPERTYKEY Key,
        _Out_ PROPVARIANT *Value);

private:
    HRESULT ReadVolume(
        _In_ REFPROPERTYKEY Key,
        _Out_ PROPVARIANT *Value);

    bool GetFileData()
    {
        if (!m_TriedData)
        {
            m_TriedData = true;
            m_HaveData = *m_Path && !m_Fast && GetFileAttributesExW(m_Path, GetFileExInfoStandard, &m_Data);
        }
        return m_HaveData;
    }
};

HRESULT
CItemProperties::ReadColumn(
    _In_ REFPROPERTYKEY Key,
    _Out_ PROPVARIANT *Value)
{
    if (!m_Folder)
        return S_FALSE;

    VARIANT Data;
    VariantInit(&Data);
    HRESULT hr = m_Folder->GetDetailsEx(ILFindLastID(m_Pidl), reinterpret_cast<const SHCOLUMNID *>(&Key), &Data);
    if (SUCCEEDED(hr))
    {
        if (V_VT(&Data) == VT_BSTR && V_BSTR(&Data))
            hr = InitPropVariantFromString(V_BSTR(&Data), Value);
        else if (V_VT(&Data) == VT_DATE)
        {
            FILETIME Local;
            if (VariantTimeToFileTime(V_DATE(&Data), &Local) && LocalFileTimeToFileTime(&Local, &Value->filetime))
                Value->vt = VT_FILETIME;
            else
                hr = E_FAIL;
        }
        else if (Key == PKEY_Size && V_VT(&Data) == VT_UI4)
            hr = InitPropVariantFromUInt64(V_UI4(&Data), Value);
        else
            hr = SHELL_VariantToPropVariant(&Data, Value);
    }
    VariantClear(&Data);
    return hr;
}

HRESULT
CItemProperties::ReadVolume(
    _In_ REFPROPERTYKEY Key,
    _Out_ PROPVARIANT *Value)
{
    if (!*m_Path || !PathIsRootW(m_Path))
        return S_FALSE;
    if (Key == PKEY_Volume_IsRoot)
        return InitPropVariantFromBoolean(TRUE, Value);
    if (m_Fast)
        return S_FALSE;

    if (Key == PKEY_Volume_FileSystem)
    {
        WCHAR Name[MAX_PATH];
        if (!GetVolumeInformationW(m_Path, NULL, 0, NULL, NULL, NULL, Name, _countof(Name)))
            return HRESULT_FROM_WIN32(GetLastError());
        return InitPropVariantFromString(Name, Value);
    }

    ULARGE_INTEGER Capacity, Free;
    if (!GetDiskFreeSpaceExW(m_Path, &Free, &Capacity, NULL))
        return HRESULT_FROM_WIN32(GetLastError());
    if (Key == PKEY_Capacity)
        return InitPropVariantFromUInt64(Capacity.QuadPart, Value);
    if (Key == PKEY_FreeSpace)
        return InitPropVariantFromUInt64(Free.QuadPart, Value);
    if (Key == PKEY_PercentFull && Capacity.QuadPart)
        return InitPropVariantFromUInt32(100 - (ULONG)(100.0 * Free.QuadPart / Capacity.QuadPart), Value);
    return S_FALSE;
}

HRESULT
CItemProperties::Read(
    _In_ REFPROPERTYKEY Key,
    _Out_ PROPVARIANT *Value)
{
    PropVariantInit(Value);
    if (SHELL_IsPropertyListKey(Key))
    {
        HRESULT hr = ReadColumn(Key, Value);
        if (Value->vt != VT_EMPTY || hr == E_OUTOFMEMORY)
            return hr;
        return SHELL_ReadPropertyList(m_Pidl, Key, Value);
    }
    if (Key.fmtid == VolumeFormat)
        return ReadVolume(Key, Value);

    if (Key == PKEYSHELL32_Name || Key == PKEY_ParsingName || Key == PKEY_ParsingPath ||
        Key == PKEY_ItemPathDisplay)
    {
        SIGDN Kind = SIGDN_NORMALDISPLAY;
        if (Key == PKEY_ParsingName)
            Kind = SIGDN_PARENTRELATIVEPARSING;
        else if (Key == PKEY_ParsingPath || Key == PKEY_ItemPathDisplay)
            Kind = SIGDN_DESKTOPABSOLUTEPARSING;
        HRESULT hr = SHGetNameFromIDList(m_Pidl, Kind, &Value->pwszVal);
        if (SUCCEEDED(hr))
            Value->vt = VT_LPWSTR;
        return hr;
    }

    if (Key == PKEY_ItemFolderNameDisplay || Key == PKEY_ItemFolderPathDisplay)
    {
        CComHeapPtr<ITEMIDLIST> Parent(ILClone(m_Pidl));
        if (!Parent)
            return E_OUTOFMEMORY;
        if (!ILRemoveLastID(Parent))
            return S_FALSE;
        SIGDN Kind = Key == PKEY_ItemFolderNameDisplay ? SIGDN_NORMALDISPLAY : SIGDN_DESKTOPABSOLUTEPARSING;
        HRESULT hr = SHGetNameFromIDList(Parent, Kind, &Value->pwszVal);
        if (SUCCEEDED(hr))
            Value->vt = VT_LPWSTR;
        return hr;
    }

    if (*m_Path)
    {
        PCWSTR Name = PathFindFileNameW(m_Path);
        PCWSTR Extension = PathFindExtensionW(Name);
        if (Key == PKEY_FileName)
            return InitPropVariantFromString(Name, Value);
        if (Key == PKEY_FileExtension)
            return InitPropVariantFromString(Extension, Value);
        if (Key == PKEY_ItemNameDisplayWithoutExtension)
        {
            HRESULT hr = InitPropVariantFromString(Name, Value);
            if (SUCCEEDED(hr))
                PathRemoveExtensionW(Value->pwszVal);
            return hr;
        }
        if (Key == PKEY_PerceivedType)
        {
            PERCEIVED Type;
            INT Flags;
            if (SUCCEEDED(AssocGetPerceivedType(Extension, &Type, &Flags, NULL)))
                return InitPropVariantFromInt32(Type, Value);
            return S_FALSE;
        }
        if (GetFileData())
        {
            bool Folder = (m_Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (Key == PKEY_ItemType)
                return InitPropVariantFromString(Folder ? L"Directory" : Extension, Value);
            if (Key == PKEY_FileAttributes)
                return InitPropVariantFromUInt32(m_Data.dwFileAttributes, Value);
            if (Key == PKEY_Size)
            {
                if (Folder)
                    return S_FALSE;
                ULARGE_INTEGER Size;
                Size.LowPart = m_Data.nFileSizeLow;
                Size.HighPart = m_Data.nFileSizeHigh;
                return InitPropVariantFromUInt64(Size.QuadPart, Value);
            }
            if (Key == PKEY_DateCreated || Key == PKEY_DateAccessed || Key == PKEY_DateModified)
            {
                Value->vt = VT_FILETIME;
                Value->filetime = Key == PKEY_DateCreated ? m_Data.ftCreationTime :
                                  Key == PKEY_DateAccessed ? m_Data.ftLastAccessTime : m_Data.ftLastWriteTime;
                return S_OK;
            }
        }
    }
    return ReadColumn(Key, Value);
}

class CItemPropertyStore :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IPropertyStore,
    public IPropertyStoreCapabilities
{
    CComPtr<IPropertyStore> m_Values;
    CComHeapPtr<ITEMIDLIST> m_Child;
    CAtlArray<CComPtr<IPropertyStore>> m_Sources;
    CComPtr<IStorage> m_Document;
    CComPtr<IPropertyStorage> m_Summary;
    bool m_Write = false;
    bool m_Editable = false;

    HRESULT OpenDocument(
        _In_ PCIDLIST_ABSOLUTE Pidl,
        _In_ GETPROPERTYSTOREFLAGS Flags,
        _In_reads_opt_(Count) const PROPERTYKEY *Keys,
        _In_ UINT Count);

public:
    BEGIN_COM_MAP(CItemPropertyStore)
        COM_INTERFACE_ENTRY_IID(IID_IPropertyStore, IPropertyStore)
        COM_INTERFACE_ENTRY_IID(IID_IPropertyStoreCapabilities, IPropertyStoreCapabilities)
    END_COM_MAP()

    HRESULT Initialize(
        _In_ PCIDLIST_ABSOLUTE Pidl,
        _In_opt_ IShellFolder *Folder,
        _In_ GETPROPERTYSTOREFLAGS Flags,
        _In_reads_opt_(Count) const PROPERTYKEY *Keys,
        _In_ UINT Count);

    HRESULT Initialize(
        _In_ IShellItemArray *Items,
        _In_ GETPROPERTYSTOREFLAGS Flags,
        _In_ DWORD Count);

    STDMETHODIMP GetCount(_Out_ DWORD *Count) override
    {
        return m_Values->GetCount(Count);
    }

    STDMETHODIMP GetAt(_In_ DWORD Index, _Out_ PROPERTYKEY *Key) override
    {
        return m_Values->GetAt(Index, Key);
    }

    STDMETHODIMP GetValue(_In_ REFPROPERTYKEY Key, _Out_ PROPVARIANT *Value) override;

    STDMETHODIMP SetValue(_In_ REFPROPERTYKEY Key, _In_ REFPROPVARIANT Value) override;
    STDMETHODIMP Commit() override;
    STDMETHODIMP IsPropertyWritable(_In_ REFPROPERTYKEY Key) override;
};

static bool
IsDocumentText(
    _In_ REFPROPERTYKEY Key)
{
    return Key.fmtid == FMTID_SummaryInformation &&
           (Key.pid == PIDSI_TITLE || Key.pid == PIDSI_SUBJECT || Key.pid == PIDSI_COMMENTS);
}

HRESULT
CItemPropertyStore::OpenDocument(
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_reads_opt_(Count) const PROPERTYKEY *Keys,
    _In_ UINT Count)
{
    if (Flags & GPS_FASTPROPERTIESONLY)
        return S_FALSE;

    if (Keys)
    {
        UINT i = 0;
        while (i < Count && !IsDocumentText(Keys[i]))
            ++i;
        if (i == Count)
            return S_FALSE;
    }

    WCHAR Path[MAX_PATH];
    if (!SHGetPathFromIDListW(Pidl, Path) || !PathMatchSpecW(Path, L"*.doc;*.xls;*.ppt") ||
        PathIsNetworkPathW(Path))
        return S_FALSE;

    DWORD Attributes = GetFileAttributesW(Path);
    if (Attributes == INVALID_FILE_ATTRIBUTES ||
        (Attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE)))
        return S_FALSE;
    if (m_Write && (Attributes & FILE_ATTRIBUTE_READONLY))
        return STG_E_ACCESSDENIED;

    // The document transaction keeps pending edits private until Commit.
    DWORD Mode = m_Write ? STGM_READWRITE | STGM_TRANSACTED : STGM_READ;
    CComPtr<IStorage> Document;
    HRESULT hr = StgOpenStorage(Path, NULL, Mode | STGM_SHARE_DENY_WRITE, NULL, 0, &Document);
    if (FAILED(hr))
        return hr;

    CComPtr<IPropertySetStorage> Sets;
    hr = Document->QueryInterface(IID_PPV_ARG(IPropertySetStorage, &Sets));
    if (FAILED(hr))
        return hr;

    CComPtr<IPropertyStorage> Summary;
    Mode = STGM_SHARE_EXCLUSIVE | (m_Write ? STGM_READWRITE : STGM_READ);
    hr = Sets->Open(FMTID_SummaryInformation, Mode, &Summary);
    if (FAILED(hr) && hr != STG_E_FILENOTFOUND)
        return hr;

    if (Summary)
    {
        const PROPID Ids[] = { PIDSI_TITLE, PIDSI_SUBJECT, PIDSI_COMMENTS };
        for (PROPID Id : Ids)
        {
            PROPERTYKEY Key = { FMTID_SummaryInformation, Id };
            if (Keys)
            {
                UINT i = 0;
                while (i < Count && Keys[i] != Key)
                    ++i;
                if (i == Count)
                    continue;
            }

            PROPSPEC Spec = {};
            Spec.ulKind = PRSPEC_PROPID;
            Spec.propid = Id;
            PROPVARIANT Value = {};
            hr = Summary->ReadMultiple(1, &Spec, &Value);
            if (SUCCEEDED(hr) && Value.vt == VT_LPSTR)
            {
                PWSTR Text;
                hr = PropVariantToStringAlloc(Value, &Text);
                PropVariantClear(&Value);
                if (SUCCEEDED(hr))
                {
                    Value.vt = VT_LPWSTR;
                    Value.pwszVal = Text;
                }
            }
            if (SUCCEEDED(hr) && Value.vt == VT_LPWSTR)
                hr = m_Values->SetValue(Key, Value);
            PropVariantClear(&Value);
            if (FAILED(hr))
                return hr;
        }
    }

    m_Editable = !(Attributes & FILE_ATTRIBUTE_READONLY);
    if (m_Write)
    {
        m_Document = Document;
        m_Summary = Summary;
    }
    return S_OK;
}

STDMETHODIMP
CItemPropertyStore::IsPropertyWritable(
    _In_ REFPROPERTYKEY Key)
{
    if (!m_Sources.GetCount())
        return m_Editable && IsDocumentText(Key) ? S_OK : S_FALSE;

    for (SIZE_T i = 0; i < m_Sources.GetCount(); ++i)
    {
        CComPtr<IPropertyStoreCapabilities> Caps;
        if (FAILED(m_Sources[i]->QueryInterface(IID_PPV_ARG(IPropertyStoreCapabilities, &Caps))) ||
            Caps->IsPropertyWritable(Key) != S_OK)
            return S_FALSE;
    }
    return S_OK;
}

STDMETHODIMP
CItemPropertyStore::SetValue(
    _In_ REFPROPERTYKEY Key,
    _In_ REFPROPVARIANT Value)
{
    if (!m_Document || IsPropertyWritable(Key) != S_OK)
        return STG_E_ACCESSDENIED;

    if (Value.vt != VT_EMPTY && (Value.vt != VT_LPWSTR || !Value.pwszVal))
        return E_INVALIDARG;

    HRESULT hr;
    if (!m_Summary)
    {
        CComPtr<IPropertySetStorage> Sets;
        hr = m_Document->QueryInterface(IID_PPV_ARG(IPropertySetStorage, &Sets));
        if (FAILED(hr))
            return hr;
        hr = Sets->Create(FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT,
                          STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, &m_Summary);
        if (FAILED(hr))
            return hr;
    }

    PROPSPEC Spec = {};
    Spec.ulKind = PRSPEC_PROPID;
    Spec.propid = Key.pid;
    if (Value.vt == VT_EMPTY)
        hr = m_Summary->DeleteMultiple(1, &Spec);
    else
        hr = m_Summary->WriteMultiple(1, &Spec, &Value, PID_FIRST_USABLE);
    if (FAILED(hr))
        return hr;
    return m_Values->SetValue(Key, Value);
}

STDMETHODIMP CItemPropertyStore::Commit()
{
    if (!m_Write)
        return S_OK;

    if (m_Sources.GetCount())
        return STG_E_ACCESSDENIED;

    if (!m_Summary)
        return S_OK;

    HRESULT hr = m_Summary->Commit(STGC_DEFAULT);
    if (SUCCEEDED(hr))
        hr = m_Document->Commit(STGC_ONLYIFCURRENT);
    return hr;
}

HRESULT
CItemPropertyStore::Initialize(
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_opt_ IShellFolder *Folder,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_reads_opt_(Count) const PROPERTYKEY *Keys,
    _In_ UINT Count)
{
    static const PROPERTYKEY DefaultKeys[] =
    {
        PKEYSHELL32_Name, PKEY_ItemTypeText, PKEY_Size, PKEY_FileAttributes, PKEY_DateModified,
        PKEY_DateCreated, PKEY_DateAccessed, PKEY_FileName, PKEY_FileExtension, PKEY_ItemType,
        PKEY_ItemNameDisplayWithoutExtension, PKEY_ItemPathDisplay, PKEY_ItemFolderNameDisplay,
        PKEY_ItemFolderPathDisplay, PKEY_ParsingName, PKEY_ParsingPath, PKEY_PerceivedType,
        PKEY_Volume_IsRoot, PKEY_Capacity, PKEY_FreeSpace, PKEY_Volume_FileSystem, PKEY_PercentFull
    };

    HRESULT hr = PSCreateMemoryPropertyStore(IID_PPV_ARG(IPropertyStore, &m_Values));
    if (FAILED(hr))
        return hr;

    m_Write = (Flags & GPS_READWRITE) != 0;
    hr = OpenDocument(Pidl, Flags, Keys, Count);
    bool Document = hr == S_OK;
    if (m_Write && hr != S_OK)
        return FAILED(hr) ? hr : STG_E_ACCESSDENIED;
    if (hr == E_OUTOFMEMORY)
        return hr;
    if (Flags & GPS_HANDLERPROPERTIESONLY)
        return S_OK;

    CItemProperties Properties(Pidl, Folder, Flags);
    if (!Keys)
    {
        // List strings are available on demand but are not enumerated as file metadata.
        m_Child.Attach(ILClone(ILFindLastID(Pidl)));
        if (!m_Child)
            return E_OUTOFMEMORY;
        Keys = DefaultKeys;
        Count = _countof(DefaultKeys);
    }
    for (UINT i = 0; i < Count; ++i)
    {
        if (Document && IsDocumentText(Keys[i]))
            continue;
        PROPVARIANT Value;
        hr = Properties.Read(Keys[i], &Value);
        if (SUCCEEDED(hr) && Value.vt != VT_EMPTY)
        {
            hr = m_Values->SetValue(Keys[i], Value);
            PropVariantClear(&Value);
            if (FAILED(hr))
                return hr;
        }
        else if (hr == E_OUTOFMEMORY)
            return hr;
    }
    return S_OK;
}

HRESULT
CItemPropertyStore::Initialize(
    _In_ IShellItemArray *Items,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_ DWORD Count)
{
    m_Write = (Flags & GPS_READWRITE) != 0;
    // Selection stores aggregate values. Edits go to the underlying items.
    Flags = static_cast<GETPROPERTYSTOREFLAGS>(Flags & ~GPS_READWRITE);
    if (!m_Sources.SetCount(Count))
        return E_OUTOFMEMORY;

    for (DWORD i = 0; i < Count; ++i)
    {
        CComPtr<IShellItem> Item;
        HRESULT hr = Items->GetItemAt(i, &Item);
        if (FAILED(hr))
            return hr;
        CComPtr<IShellItem2> Item2;
        hr = Item->QueryInterface(IID_PPV_ARG(IShellItem2, &Item2));
        if (FAILED(hr))
            return hr;
        hr = Item2->GetPropertyStore(Flags, IID_PPV_ARG(IPropertyStore, &m_Sources[i]));
        if (FAILED(hr))
            return hr;
    }
    m_Values = m_Sources[0];
    return S_OK;
}

STDMETHODIMP
CItemPropertyStore::GetValue(
    _In_ REFPROPERTYKEY Key,
    _Out_ PROPVARIANT *Value)
{
    if (!Value)
        return E_POINTER;

    PropVariantInit(Value);
    if (m_Child && SHELL_IsPropertyListKey(Key))
        return SHELL_ReadPropertyList(m_Child, Key, Value);

    HRESULT hr = m_Values->GetValue(Key, Value);
    if (FAILED(hr))
        return hr;

    for (SIZE_T i = 1; i < m_Sources.GetCount(); ++i)
    {
        PROPVARIANT Next = {};
        hr = m_Sources[i]->GetValue(Key, &Next);
        if (SUCCEEDED(hr))
        {
            if (Key == PKEY_Size && Next.vt == VT_UI8 && Value->vt == VT_UI8)
            {
                if (Next.uhVal.QuadPart > MAXULONGLONG - Value->uhVal.QuadPart)
                    hr = HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
                else
                    Value->uhVal.QuadPart += Next.uhVal.QuadPart;
            }
            else if (Next.vt != Value->vt || PropVariantCompareEx(*Value, Next, PVCU_DEFAULT, PVCF_DEFAULT))
            {
                PropVariantClear(Value);
                PropVariantClear(&Next);
                Value->vt = VT_ERROR;
                Value->scode = DISP_E_NOTACOLLECTION;
                return S_OK;
            }
        }
        PropVariantClear(&Next);
        if (FAILED(hr))
        {
            PropVariantClear(Value);
            return hr;
        }
    }
    return S_OK;
}

HRESULT
SHELL_OpenItemStore(
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _In_opt_ IShellFolder *Parent,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_opt_ IUnknown *CreateObject,
    _In_reads_opt_(Count) const PROPERTYKEY *Keys,
    _In_ UINT Count,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result)
{
    CComPtr<IShellFolder> Folder = Parent;
    PCUITEMID_CHILD Child = ILFindLastID(Pidl);
    if (!Folder)
        SHBindToParent(Pidl, IID_PPV_ARG(IShellFolder, &Folder), &Child);
    if (Folder && Child && Child->mkid.cb)
    {
        CComPtr<IPropertyStoreFactory> Factory;
        HRESULT hr = Folder->GetUIObjectOf(NULL, 1, &Child, IID_IPropertyStoreFactory, NULL, (void **)&Factory);
        if (SUCCEEDED(hr) && Factory)
        {
            if (Keys)
                hr = Factory->GetPropertyStoreForKeys(Keys, Count, Flags, riid, Result);
            else
                hr = Factory->GetPropertyStore(Flags, CreateObject, riid, Result);
            if (SUCCEEDED(hr) || !(Flags & GPS_BESTEFFORT))
                return hr;
        }
    }
    return ShellObjectCreatorInit<CItemPropertyStore>(Pidl, Folder.p, Flags, Keys, Count, riid, Result);
}

HRESULT
SHELL_OpenArrayStore(
    _In_ IShellItemArray *Items,
    _In_ GETPROPERTYSTOREFLAGS Flags,
    _In_ REFIID riid,
    _COM_Outptr_ void **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (Flags & (GPS_TEMPORARY | ~GPS_MASK_VALID))
        return E_INVALIDARG;

    DWORD Count;
    HRESULT hr = Items->GetCount(&Count);
    if (FAILED(hr))
        return hr;
    if (!Count)
        return E_FAIL;
    if (Count == 1)
    {
        CComPtr<IShellItem> Item;
        hr = Items->GetItemAt(0, &Item);
        if (FAILED(hr))
            return hr;
        CComPtr<IShellItem2> Item2;
        hr = Item->QueryInterface(IID_PPV_ARG(IShellItem2, &Item2));
        return SUCCEEDED(hr) ? Item2->GetPropertyStore(Flags, riid, Result) : hr;
    }
    return ShellObjectCreatorInit<CItemPropertyStore>(Items, Flags, Count, riid, Result);
}
