/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shell folder type lookup, view selection and persistence
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <foldertype.h>
#include <strsafe.h>
#include <initguid.h>
#include <propkey.h>

static decltype(&SHGetFolderTypeFromCanonicalName) GetType;
static decltype(&SHGetFolderTypeDescription) GetProfile;
static decltype(&SHGetTopViewDescription) GetView;

static void TestNames()
{
    static const struct
    {
        PCWSTR Name;
        const GUID *Type;
        int Layout;
    } Cases[] =
    {
        { L"Generic", &FOLDERTYPEID_Generic, 1 },
        { L"NotSpecified", &FOLDERTYPEID_Generic, 1 },
        { L"Documents", &FOLDERTYPEID_Documents, 7 },
        { L"pIcTuReS", &FOLDERTYPEID_Pictures, 5 },
        { L"Music", &FOLDERTYPEID_Music, 6 },
        { L"MusicAlbum", &FOLDERTYPEID_Music, 6 },
        { L"MusicArtist", &FOLDERTYPEID_Music, 6 },
        { L"MusicIcons", &FOLDERTYPEID_Music, 6 },
        { L"Videos", &FOLDERTYPEID_Videos, 5 },
        { L"Generic.SearchResults", &FOLDERTYPEID_GenericSearchResults, 1 },
        { L"Generic.Library", &FOLDERTYPEID_GenericLibrary, 1 }
    };

    GUID Type;
    for (const auto &Entry : Cases)
    {
        HRESULT hr = GetType(Entry.Name, &Type);
        ok_hr(hr, S_OK);
        ok(IsEqualGUID(Type, *Entry.Type), "Wrong type for %ls\n", Entry.Name);
        CComPtr<IFolderTypeDescription> Profile;
        hr = GetProfile(*Entry.Type, IID_IFolderTypeDescription, reinterpret_cast<void **>(&Profile));
        ok_hr(hr, S_OK);
        if (FAILED(hr))
            continue;

        int Layout = 0;
        ok_hr(Profile->GetLayout(&Layout), S_OK);
        ok_int(Layout, Entry.Layout);
        CComHeapPtr<WCHAR> Name;
        hr = Profile->GetCanonicalName(&Name);
        ok_hr(hr, S_OK);
        if (SUCCEEDED(hr))
        {
            ok_hr(GetType(Name, &Type), S_OK);
            ok(IsEqualGUID(Type, *Entry.Type), "Canonical name did not round trip\n");
        }
        CComPtr<IFolderViewSettings> Settings;
        ok_hr(Profile->GetDefaultTopView(IID_IFolderViewSettings, reinterpret_cast<void **>(&Settings)), S_OK);
        if (IsEqualGUID(Type, FOLDERTYPEID_Generic))
        {
            GUID Search;
            ok_hr(Profile->GetModifiedFolderType(L"SearchResults", &Search), S_OK);
            ok(IsEqualGUID(Search, FOLDERTYPEID_GenericSearchResults), "Wrong search results type\n");
        }
        if (IsEqualGUID(Type, FOLDERTYPEID_GenericLibrary))
        {
            GUID Parent;
            ok_hr(Profile->GetParentFolderType(&Parent), S_OK);
            ok(IsEqualGUID(Parent, FOLDERTYPEID_Generic), "Wrong parent type\n");
        }
    }

    ok_hr(GetType(L"ReactOS.MissingFolderType", &Type), E_FAIL);
    ok(IsEqualGUID(Type, FOLDERTYPEID_Invalid), "Expected an invalid type\n");
    void *Object = reinterpret_cast<void *>(1);
    ok_hr(GetProfile(FOLDERTYPEID_Generic, IID_IStream, &Object), E_NOINTERFACE);
    ok(!Object, "Unexpected object %p\n", Object);
}

static void
TestSettings(
    _In_ const SHELLVIEWKEY &Key,
    _In_ ITopViewDescription *View)
{
    GUID Id;
    ok_hr(View->GetFolderType(&Id), S_OK);
    ok(IsEqualGUID(Key.Folder, Id), "Unexpected folder type\n");
    ok_hr(View->GetTopViewID(&Id), S_OK);
    ok(IsEqualGUID(Key.View, Id), "Unexpected view ID\n");

    WCHAR Folder[39], Name[39], Expected[78];
    StringFromGUID2(Key.Folder, Folder, _countof(Folder));
    StringFromGUID2(Key.View, Name, _countof(Name));
    StringCchPrintfW(Expected, _countof(Expected), L"%s\\%s", Folder, Name);
    CComHeapPtr<WCHAR> Bag;
    ok_hr(View->GetPersistenceBagName(&Bag), S_OK);
    ok(Bag && !StrCmpIW(Expected, Bag), "Unexpected persistence bag\n");

    CComPtr<IPropertyDescriptionList> Properties;
    ok_hr(View->GetColumnPropertyList(IID_IPropertyDescriptionList, reinterpret_cast<void **>(&Properties)), S_OK);
    UINT Count = 0;
    if (Properties)
    {
        ok_hr(Properties->GetCount(&Count), S_OK);
        ok_int(Count, 2);
        ok_hr(View->SetColumnPropertyList(Properties), S_OK);
    }

    SORTCOLUMN Sort[2] = {};
    ok_hr(View->GetSortColumns(Sort, 1, &Count), S_OK);
    ok_int(Count, 1);
    ok(IsEqualPropertyKey(Sort[0].propkey, PKEY_Size), "Expected file size\n");
    ok_int(Sort[0].direction, SORT_DESCENDING);
    int Mode = 0;
    ok_hr(View->GetViewMode(&Mode), S_OK);
    ok_int(Mode, FLVM_DETAILS);
    UINT Size = 0;
    ok_hr(View->GetIconSize(&Size), E_FAIL);
    ok_int(Size, UINT_MAX);

    const SORTCOLUMN Columns[] = { { PKEY_DateModified, SORT_DESCENDING }, { PKEY_Size, SORT_ASCENDING } };
    ok_hr(View->SetSortColumns(Columns, _countof(Columns)), S_OK);
    ok_hr(View->SetGroupByProperty(PKEY_Size, FALSE), S_OK);
    ok_hr(View->SetGroupSubsetCount(12), S_OK);
    ok_hr(View->SetViewMode(FLVM_ICONS), S_OK);
    ok_hr(View->SetIconSize(72), S_OK);
    ok_hr(View->SetFolderFlags(FWF_HIDEFILENAMES, FWF_HIDEFILENAMES), S_OK);
    ok_hr(View->SetTopViewVersion(42), S_OK);

    CComPtr<ITopViewDescription> Saved;
    HRESULT hr = GetView(&Key, IID_ITopViewDescription, reinterpret_cast<void **>(&Saved));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    ok_hr(Saved->GetViewMode(&Mode), S_OK);
    ok_int(Mode, FLVM_ICONS);
    ok_hr(Saved->GetIconSize(&Size), S_OK);
    ok_int(Size, 72);
    ok_hr(Saved->GetSortColumns(Sort, _countof(Sort), &Count), S_OK);
    ok_int(Count, 2);
    for (UINT i = 0; i < _countof(Sort); ++i)
    {
        ok(IsEqualPropertyKey(Sort[i].propkey, Columns[i].propkey), "Wrong sort column %u\n", i);
        ok_int(Sort[i].direction, Columns[i].direction);
    }
    BOOL Ascending = TRUE;
    PROPERTYKEY Group = {};
    ok_hr(Saved->GetGroupByProperty(&Group, &Ascending), S_OK);
    ok(IsEqualPropertyKey(Group, PKEY_Size) && !Ascending, "Wrong grouping\n");
    ok_hr(Saved->GetGroupSubsetCount(&Count), S_OK);
    ok_int(Count, 12);
    FOLDERFLAGS Mask = {}, Flags = {};
    ok_hr(Saved->GetFolderFlags(&Mask, &Flags), S_OK);
    ok_int(Mask & Flags, FWF_HIDEFILENAMES);
    ok_hr(Saved->GetTopViewVersion(&Count), S_OK);
    ok_int(Count, 42);

    Properties.Release();
    ok_hr(Saved->GetColumnPropertyList(IID_IPropertyDescriptionList, reinterpret_cast<void **>(&Properties)), S_OK);
    if (Properties)
    {
        ok_hr(Properties->GetCount(&Count), S_OK);
        ok_int(Count, 2);
        CComPtr<IPropertyDescription> First;
        ok_hr(Properties->GetAt(0, IID_IPropertyDescription, reinterpret_cast<void **>(&First)), S_OK);
        if (First)
        {
            PROPDESC_VIEW_FLAGS Flags = {};
            const DWORD Mask = PDVF_SHOWBYDEFAULT | PDVF_SHOWONLYIFPRESENT | PDVF_HIDELABEL;
            ok_hr(First->GetViewFlags(&Flags), S_OK);
            ok_int(Flags & Mask, Mask);
            UINT Width = 0;
            ok_hr(First->GetDefaultColumnWidth(&Width), S_OK);
            ok_int(Width, 25);
        }
    }
}

static void
TestViews(
    _In_ HKEY Root,
    _In_ REFGUID Type,
    _In_ PCWSTR Name)
{
    SHELLVIEWKEY Key = { Type, GUID_NULL };
    if (FAILED(CoCreateGuid(&Key.View)))
        return;

    WCHAR Id[39], Path[64];
    StringFromGUID2(Key.View, Id, _countof(Id));
    StringCchPrintfW(Path, _countof(Path), L"TopViews\\%s", Id);
    CRegKey First, Second;
    LONG Error = First.Create(Root, L"TopViews\\{00000000-0000-0000-0000-000000000000}");
    if (!Error)
        Error = Second.Create(Root, Path);
    ok_long(Error, ERROR_SUCCESS);
    if (Error)
        return;

    ok_long(RegSetString(Root, NULL, L"CanonicalName", Name), ERROR_SUCCESS);
    ok_long(First.SetStringValue(L"Name", L"Default"), ERROR_SUCCESS);
    ok_long(First.SetDWORDValue(L"Order", 1), ERROR_SUCCESS);
    ok_long(Second.SetStringValue(L"Name", L"Alternate"), ERROR_SUCCESS);
    ok_long(Second.SetDWORDValue(L"Order", 2), ERROR_SUCCESS);
    ok_long(Second.SetDWORDValue(L"LogicalViewMode", FLVM_DETAILS), ERROR_SUCCESS);
    ok_long(Second.SetStringValue(L"ColumnList", L"prop:0*~(25)System.Size;1System.DateModified"), ERROR_SUCCESS);
    ok_long(Second.SetStringValue(L"SortByList", L"prop:-System.Size;System.DateModified"), ERROR_SUCCESS);

    CComPtr<IFolderTypeDescription> Profile;
    HRESULT hr = GetProfile(Type, IID_IFolderTypeDescription, reinterpret_cast<void **>(&Profile));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    UINT Count = 0;
    ok_hr(Profile->GetTopViewCount(&Count), S_OK);
    ok_int(Count, 2);
    CComPtr<ITopViewDescription> View;
    void **Result = reinterpret_cast<void **>(&View);
    ok_hr(Profile->GetTopViewAt(2, IID_ITopViewDescription, Result), E_FAIL);
    ok(!View, "Unexpected view at invalid index\n");
    ok_hr(Profile->GetTopViewByID(Type, IID_ITopViewDescription, Result), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND));
    ok(!View, "Unexpected view for missing ID\n");
    GUID Selected;
    ok_hr(Profile->GetDefaultTopViewID(&Selected), S_OK);
    ok(IsEqualGUID(Selected, GUID_NULL), "Wrong initial default\n");
    ok_hr(Profile->GetTopViewAt(0, IID_ITopViewDescription, Result), S_OK);
    if (View)
    {
        ok_hr(View->GetChildTopViewID(&Selected), E_FAIL);
        ok_hr(View->SetStackByProperty(PKEY_Size), S_OK);
        ok_hr(View->GetChildTopViewID(&Selected), S_OK);
        ok(IsEqualGUID(Selected, Key.View), "Wrong child view for stacked items\\n");
        View.Release();
    }
    ok_hr(Profile->GetTopViewAt(1, IID_ITopViewDescription, Result), S_OK);
    if (View)
    {
        CComHeapPtr<WCHAR> Label;
        ok_hr(View->GetTopViewName(&Label), S_OK);
        ok(Label && !lstrcmpW(Label, L"Alternate"), "Wrong view order\n");
        TestSettings(Key, View);
    }
    ok_hr(Profile->SetDefaultTopViewID(Key.View), S_OK);
    Profile.Release();
    ok_hr(GetProfile(Type, IID_IFolderTypeDescription, reinterpret_cast<void **>(&Profile)), S_OK);
    if (Profile)
    {
        ok_hr(Profile->GetDefaultTopViewID(&Selected), S_OK);
        ok(IsEqualGUID(Selected, Key.View), "Default view did not persist\n");
    }
    DWORD Mode = 0;
    ok_long(Second.QueryDWORDValue(L"LogicalViewMode", Mode), ERROR_SUCCESS);
    ok_int(Mode, FLVM_DETAILS);
    ok_long(Second.QueryDWORDValue(L"IconSize", Mode), ERROR_FILE_NOT_FOUND);
}

static void TestRegistration()
{
    GUID Id;
    if (FAILED(CoCreateGuid(&Id)))
        return;
    WCHAR Name[39], Path[MAX_PATH];
    StringFromGUID2(Id, Name, _countof(Name));
    StringCchPrintfW(Path, _countof(Path),
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FolderTypes\\%s", Name);
    CRegKey Root, User;
    DWORD Disposition;
    LONG Error = Root.Create(HKEY_LOCAL_MACHINE, Path, NULL, 0, KEY_ALL_ACCESS, NULL, &Disposition);
    if (Error || Disposition != REG_CREATED_NEW_KEY)
    {
        skip("Cannot register a test folder type, error %ld\n", Error);
        return;
    }
    Error = User.Create(HKEY_CURRENT_USER, Path, NULL, 0, KEY_ALL_ACCESS, NULL, &Disposition);
    if (!Error && Disposition == REG_CREATED_NEW_KEY)
    {
        TestViews(Root, Id, Name);
        User.Close();
        ok_long(SHDeleteKeyW(HKEY_CURRENT_USER, Path), ERROR_SUCCESS);
    }
    else
        skip("Cannot register test user settings, error %ld\n", Error);
    Root.Close();
    ok_long(SHDeleteKeyW(HKEY_LOCAL_MACHINE, Path), ERROR_SUCCESS);
}

START_TEST(FolderType)
{
    HMODULE Shell = GetModuleHandleW(L"shell32.dll");
    GetProfile = reinterpret_cast<decltype(GetProfile)>(GetProcAddress(Shell, MAKEINTRESOURCEA(823)));
    GetType = reinterpret_cast<decltype(GetType)>(GetProcAddress(Shell, MAKEINTRESOURCEA(824)));
    GetView = reinterpret_cast<decltype(GetView)>(GetProcAddress(Shell, MAKEINTRESOURCEA(851)));
    if (!GetProfile || !GetType || !GetView)
    {
        skip("Folder type and view descriptions are unavailable\n");
        return;
    }
    HRESULT hr = CoInitialize(NULL);
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        TestNames();
        TestRegistration();
        CoUninitialize();
    }
}
