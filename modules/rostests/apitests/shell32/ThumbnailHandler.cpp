/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Thumbnail handler binding and initialization
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <thumbcache.h>
#include <strsafe.h>

static const CLSID CLSID_TestThumbnail =
    { 0x45eab72b, 0x8dd7, 0x42cf, { 0xbe, 0xd0, 0x6a, 0x6c, 0xa0, 0x3d, 0xcc, 0xa3 } };

enum Initializer
{
    None,
    Stream,
    Item,
    File,
    Legacy,
    LegacyStream,
    ParentItem,
    Denied
};

static WCHAR TestFile[MAX_PATH];
static Initializer Requested, Used;

class CThumbnail :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IThumbnailProvider,
    public IInitializeWithStream,
    public IInitializeWithItem,
    public IInitializeWithFile
{
public:
    BEGIN_COM_MAP(CThumbnail)
        COM_INTERFACE_ENTRY_IID(IID_IThumbnailProvider, IThumbnailProvider)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithStream, IInitializeWithStream)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithItem, IInitializeWithItem)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithFile, IInitializeWithFile)
    END_COM_MAP()

    STDMETHODIMP
    Initialize(
        _In_ IStream *Input,
        _In_ DWORD Mode) override
    {
        ok_int(Mode, STGM_READ);
        ok_int(Used, None);
        Used = Stream;
        BYTE Byte = 0;
        ULONG Read = 0;
        ok_hr(Input->Read(&Byte, 1, &Read), S_OK);
        ok_int(Read, 1);
        ok_int(Byte, 42);
        if (Requested == Denied)
            return E_ACCESSDENIED;
        return Requested == Stream ? S_OK : E_NOTIMPL;
    }

    STDMETHODIMP
    Initialize(
        _In_ IShellItem *ShellItem,
        _In_ DWORD Mode) override
    {
        ok_int(Mode, STGM_READ);
        ok_int(Used, Stream);
        Used = Item;
        CComHeapPtr<WCHAR> Path;
        HRESULT hr = ShellItem->GetDisplayName(SIGDN_FILESYSPATH, &Path);
        ok_hr(hr, S_OK);
        if (SUCCEEDED(hr))
            ok_wstr(static_cast<PCWSTR>(Path), TestFile);
        return Requested == Item ? S_OK : E_NOTIMPL;
    }

    STDMETHODIMP
    Initialize(
        _In_ PCWSTR Path,
        _In_ DWORD Mode) override
    {
        ok_int(Mode, STGM_READ);
        ok_int(Used, Item);
        ok_wstr(Path, TestFile);
        Used = File;
        return S_OK;
    }

    STDMETHODIMP
    GetThumbnail(
        _In_ UINT Edge,
        _Out_ HBITMAP *Bitmap,
        _Out_ WTS_ALPHATYPE *Alpha) override
    {
        return E_NOTIMPL;
    }
};

class CExtractor :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IThumbnailProvider,
    public IPersistStream,
    public IExtractImage2,
    public IParentAndItem,
    public IPersistFile
{
public:
    BEGIN_COM_MAP(CExtractor)
        COM_INTERFACE_ENTRY_IID(IID_IThumbnailProvider, IThumbnailProvider)
        COM_INTERFACE_ENTRY_IID(IID_IPersistStream, IPersistStream)
        COM_INTERFACE_ENTRY_IID(IID_IExtractImage, IExtractImage)
        COM_INTERFACE_ENTRY_IID(IID_IExtractImage2, IExtractImage2)
        COM_INTERFACE_ENTRY_IID(IID_IParentAndItem, IParentAndItem)
        COM_INTERFACE_ENTRY_IID(IID_IPersistFile, IPersistFile)
    END_COM_MAP()

    STDMETHODIMP
    Load(
        _In_ IStream *Input) override
    {
        if (Requested != LegacyStream)
            return E_NOTIMPL;

        Used = LegacyStream;
        BYTE Byte = 0;
        ULONG Read = 0;
        ok_hr(Input->Read(&Byte, 1, &Read), S_OK);
        ok_int(Read, 1);
        ok_int(Byte, 42);
        return S_OK;
    }

    STDMETHODIMP GetSizeMax(_Out_ ULARGE_INTEGER *Size) override { return E_NOTIMPL; }
    STDMETHODIMP Save(_In_ IStream *Stream, _In_ BOOL ClearDirty) override { return E_NOTIMPL; }

    STDMETHODIMP
    GetThumbnail(
        _In_ UINT Edge,
        _Out_ HBITMAP *Bitmap,
        _Out_ WTS_ALPHATYPE *Alpha) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    SetParentAndItem(
        _In_opt_ PCIDLIST_ABSOLUTE Parent,
        _In_opt_ IShellFolder *Folder,
        _In_ PCUITEMID_CHILD Child) override
    {
        if (Requested != ParentItem)
            return E_NOTIMPL;

        Used = ParentItem;
        ok(!Parent && Folder && Child, "Unexpected parent and child\n");
        if (Folder && Child)
        {
            STRRET Name;
            WCHAR Path[MAX_PATH];
            HRESULT hr = Folder->GetDisplayNameOf(Child, SHGDN_FORPARSING, &Name);
            if (SUCCEEDED(hr))
                hr = StrRetToBufW(&Name, Child, Path, _countof(Path));
            ok_hr(hr, S_OK);
            if (SUCCEEDED(hr))
                ok_wstr(Path, TestFile);
        }
        return S_OK;
    }

    STDMETHODIMP
    GetParentAndItem(
        _Outptr_ PIDLIST_ABSOLUTE *Parent,
        _COM_Outptr_ IShellFolder **Folder,
        _Outptr_ PITEMID_CHILD *Child) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    Load(
        _In_ PCWSTR Path,
        _In_ DWORD Mode) override
    {
        ok_int(Mode, STGM_READ);
        ok_wstr(Path, TestFile);
        Used = Legacy;
        return S_OK;
    }

    STDMETHODIMP GetClassID(_Out_ CLSID *Class) override { return E_NOTIMPL; }
    STDMETHODIMP IsDirty() override { return E_NOTIMPL; }
    STDMETHODIMP Save(_In_ PCWSTR Path, _In_ BOOL Remember) override { return E_NOTIMPL; }
    STDMETHODIMP SaveCompleted(_In_ PCWSTR Path) override { return E_NOTIMPL; }
    STDMETHODIMP GetCurFile(_Out_ PWSTR *Path) override { return E_NOTIMPL; }
    STDMETHODIMP GetDateStamp(_Out_ FILETIME *Stamp) override { return E_NOTIMPL; }
    STDMETHODIMP Extract(_Out_ HBITMAP *Bitmap) override { return E_NOTIMPL; }

    STDMETHODIMP
    GetLocation(
        _Out_writes_(Length) PWSTR Path,
        _In_ DWORD Length,
        _Inout_opt_ DWORD *Priority,
        _In_ const SIZE *Size,
        _In_ DWORD Depth,
        _Inout_ DWORD *Flags) override
    {
        return E_NOTIMPL;
    }
};

class CThumbnailFactory :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IClassFactory
{
public:
    BEGIN_COM_MAP(CThumbnailFactory)
        COM_INTERFACE_ENTRY_IID(IID_IClassFactory, IClassFactory)
    END_COM_MAP()

    STDMETHODIMP
    CreateInstance(
        _In_opt_ IUnknown *Outer,
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override
    {
        if (Requested == Legacy || Requested == LegacyStream || Requested == ParentItem)
            return CComCreator<CComObjectNoLock<CExtractor>>::CreateInstance(Outer, Iid, Object);
        return CComCreator<CComObjectNoLock<CThumbnail>>::CreateInstance(Outer, Iid, Object);
    }

    STDMETHODIMP LockServer(_In_ BOOL Lock) override { return S_OK; }
};

static void
CheckHandler(
    _In_ IShellItem *ShellItem,
    _In_ Initializer Init,
    _In_ REFIID Iid = IID_IThumbnailProvider)
{
    Used = None;
    Requested = Init;
    CComPtr<IUnknown> Handler;
    HRESULT hr = ShellItem->BindToHandler(NULL, BHID_ThumbnailHandler, Iid, reinterpret_cast<void **>(&Handler));
    if (Init == Denied)
    {
        ok_hr(hr, E_ACCESSDENIED);
        ok_int(Used, Stream);
        ok(!Handler, "Failed initialization returned a handler\n");
    }
    else
    {
        ok_hr(hr, S_OK);
        ok_int(Used, Init);
        ok(Handler != NULL, "No handler for initializer %d\n", Init);
    }
}

static void
TestHandlers(
    _In_ IShellItem *ShellItem,
    _In_ HKEY Classes)
{
    WCHAR Class[40], Key[MAX_PATH];
    StringFromGUID2(CLSID_TestThumbnail, Class, _countof(Class));
    StringCchPrintfW(Key, _countof(Key), L"CLSID\\%s\\InprocServer32", Class);
    WCHAR Module[MAX_PATH];
    DWORD Length = GetModuleFileNameW(NULL, Module, _countof(Module));
    if (!Length || Length >= _countof(Module) || RegSetString(Classes, Key, NULL, Module) ||
        RegSetString(Classes, Key, L"ThreadingModel", L"Both") ||
        RegSetString(Classes, L".tmp", NULL, L"Test.Thumbnail") ||
        RegSetString(Classes, L".tmp\\ShellEx\\{e357fccd-a995-4576-b01f-234630154e96}", NULL, Class) ||
        RegSetString(Classes, L".tmp\\ShellEx\\{bb2e617c-0920-11d1-9a0b-00c04fc2d6c1}", NULL,
                     L"{00000000-0000-0000-0000-000000000000}") ||
        RegSetString(Classes, L"Test.Thumbnail\\ShellEx\\{bb2e617c-0920-11d1-9a0b-00c04fc2d6c1}", NULL, Class))
    {
        ok(FALSE, "Cannot create thumbnail associations\n");
        return;
    }

    DWORD Cookie;
    CComPtr<IClassFactory> Factory = new CComObjectNoLock<CThumbnailFactory>;
    HRESULT hr = CoRegisterClassObject(CLSID_TestThumbnail, Factory, CLSCTX_INPROC_SERVER,
                                       REGCLS_MULTIPLEUSE, &Cookie);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    if (RegOverridePredefKey(HKEY_CLASSES_ROOT, Classes) == ERROR_SUCCESS)
    {
        CheckHandler(ShellItem, Stream);
        CheckHandler(ShellItem, Item);
        CheckHandler(ShellItem, File);
        CheckHandler(ShellItem, Denied);
        CheckHandler(ShellItem, ParentItem);
        CheckHandler(ShellItem, LegacyStream, IID_IExtractImage);
        CheckHandler(ShellItem, Legacy, IID_IExtractImage);

        // Modern providers cannot use the legacy persistence interfaces.
        Used = None;
        Requested = LegacyStream;
        CComPtr<IThumbnailProvider> Provider;
        hr = ShellItem->BindToHandler(NULL, BHID_ThumbnailHandler, IID_IThumbnailProvider,
                                      reinterpret_cast<void **>(&Provider));
        ok_hr(hr, E_NOINTERFACE);
        ok_int(Used, None);
        ok(!Provider, "Bound a provider through a persistence interface\n");
        Requested = Legacy;

        CComPtr<IExtractImage2> Result;
        Used = None;
        hr = ShellItem->BindToHandler(NULL, BHID_ThumbnailHandler, IID_IExtractImage2,
                                      reinterpret_cast<void **>(&Result));
        ok_hr(hr, E_NOTIMPL);
        ok_int(Used, None);
        ok(!Result, "An IExtractImage registration satisfied IExtractImage2\n");

        PCWSTR Key2 = L"SystemFileAssociations\\.tmp\\ShellEx\\{953bb1ee-93b4-11d1-98a3-00c04fb687da}";
        ok_int(RegSetString(Classes, Key2, NULL, Class), ERROR_SUCCESS);
        hr = ShellItem->BindToHandler(NULL, BHID_ThumbnailHandler, IID_IExtractImage2,
                                      reinterpret_cast<void **>(&Result));
        ok_hr(hr, S_OK);
        ok_int(Used, Legacy);
        ok(Result != NULL, "No handler from SystemFileAssociations\n");
        ok_int(RegOverridePredefKey(HKEY_CLASSES_ROOT, NULL), ERROR_SUCCESS);
    }
    else
        skip("Cannot redirect the class registry\n");
    CoRevokeClassObject(Cookie);
}

static void TestThumbnailBinding()
{
    WCHAR Temp[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Temp), Temp);
    if (!Length || Length >= _countof(Temp) || !GetTempFileNameW(Temp, L"thm", 0, TestFile))
    {
        skip("Cannot create the thumbnail input\n");
        return;
    }

    HANDLE Output = CreateFileW(TestFile, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD Written;
    if (Output == INVALID_HANDLE_VALUE || !WriteFile(Output, "*", 1, &Written, NULL) || Written != 1)
    {
        skip("Cannot write the thumbnail input\n");
        if (Output != INVALID_HANDLE_VALUE)
            CloseHandle(Output);
        DeleteFileW(TestFile);
        return;
    }
    CloseHandle(Output);

    CComHeapPtr<ITEMIDLIST> Pidl;
    CComPtr<IShellItem> ShellItem;
    HRESULT hr = SHParseDisplayName(TestFile, NULL, &Pidl, 0, NULL);
    if (SUCCEEDED(hr))
        hr = SHCreateShellItem(NULL, NULL, Pidl, &ShellItem);
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        WCHAR Name[100];
        StringCchPrintfW(Name, _countof(Name), L"Software\\ThumbnailTest%lu", GetCurrentProcessId());
        HKEY Classes;
        DWORD Disposition;
        if (!RegCreateKeyExW(HKEY_CURRENT_USER, Name, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &Classes, &Disposition))
        {
            if (Disposition == REG_CREATED_NEW_KEY)
                TestHandlers(ShellItem, Classes);
            else
                skip("Temporary class registry already exists\n");
            // Restoring HKCR also closes the override handle on ReactOS.
            DWORD Flags;
            if (GetHandleInformation(Classes, &Flags))
                RegCloseKey(Classes);
            if (Disposition == REG_CREATED_NEW_KEY)
                ok_int(SHDeleteKeyW(HKEY_CURRENT_USER, Name), ERROR_SUCCESS);
        }
        else
            skip("Cannot create a temporary class registry\n");
    }
    ok(DeleteFileW(TestFile), "Test file still open, error %lu\n", GetLastError());
}

START_TEST(ThumbnailHandler)
{
    HRESULT hr = CoInitialize(NULL);
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        TestThumbnailBinding();
        CoUninitialize();
    }
}
