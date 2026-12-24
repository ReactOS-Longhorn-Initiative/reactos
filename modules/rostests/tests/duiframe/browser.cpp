/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Selection and property queries for a hosted shell folder
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <ntquery.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include "frame.h"
#include "browser.h"

STDMETHODIMP
CBrowser::GetWindow(
    _Out_ HWND *Window)
{
    if (!Window)
        return E_POINTER;
    *Window = m_Parent;
    return m_Parent ? S_OK : E_FAIL;
}

STDMETHODIMP
CBrowser::QueryActiveShellView(
    _COM_Outptr_ IShellView **View)
{
    if (!View)
        return E_POINTER;
    *View = m_View;
    if (!*View)
        return E_FAIL;
    (*View)->AddRef();
    return S_OK;
}

STDMETHODIMP
CBrowser::OnStateChange(
    _In_ IShellView *View,
    _In_ ULONG Change)
{
    if (m_Parent && (Change == CDBOSC_SELCHANGE || Change == CDBOSC_RENAME))
        PostMessageW(m_Parent, WM_UPDATE_SELECTION, 0, 0);
    return S_OK;
}

STDMETHODIMP
CBrowser::OnDefaultCommand(
    _In_ IShellView *View)
{
    if (m_Parent)
        PostMessageW(m_Parent, WM_OPEN_FOLDER, 0, 0);
    return S_OK;
}

HRESULT
CBrowser::Open(
    _In_ HWND Parent,
    _In_ PCWSTR Path,
    _In_ const RECT *Bounds)
{
    CComPtr<IShellFolder> Desktop, Folder;
    CComHeapPtr<ITEMIDLIST> Pidl;
    HRESULT hr = SHParseDisplayName(Path, NULL, &Pidl, 0, NULL);
    if (SUCCEEDED(hr))
        hr = SHGetDesktopFolder(&Desktop);
    if (SUCCEEDED(hr))
        hr = Desktop->BindToObject(Pidl, NULL, IID_IShellFolder, reinterpret_cast<void **>(&Folder));
    if (FAILED(hr))
        return hr;

    CComPtr<IShellView> View;
    CComPtr<IFolderView2> FolderView;
    hr = Folder->CreateViewObject(Parent, IID_IShellView, reinterpret_cast<void **>(&View));
    if (SUCCEEDED(hr))
        hr = View->QueryInterface(IID_IFolderView2, reinterpret_cast<void **>(&FolderView));
    if (FAILED(hr))
        return hr;

    m_Parent = Parent;
    FOLDERSETTINGS Settings = { FVM_DETAILS, FWF_NOBROWSERVIEWSTATE | FWF_FULLROWSELECT };
    RECT Rect = *Bounds;
    HWND Window;
    hr = View->CreateViewWindow(NULL, &Settings, this, &Rect, &Window);
    if (FAILED(hr))
        return hr;
    if (m_View)
    {
        m_View->UIActivate(SVUIA_DEACTIVATE);
        m_View->DestroyViewWindow();
    }
    m_View = View;
    m_FolderView = FolderView;
    m_Window = Window;
    Resize(Bounds);
    m_View->UIActivate(SVUIA_ACTIVATE_NOFOCUS);
    ShowWindow(Window, SW_SHOW);
    return S_OK;
}

void CBrowser::Close()
{
    m_Parent = NULL;
    m_Window = NULL;
    m_FolderView.Release();
    if (m_View)
    {
        m_View->UIActivate(SVUIA_DEACTIVATE);
        m_View->DestroyViewWindow();
    }
    m_View.Release();
}

void
CBrowser::Resize(
    _In_ const RECT *Bounds)
{
    if (m_Window)
        MoveWindow(m_Window, Bounds->left, Bounds->top, Bounds->right - Bounds->left,
                   Bounds->bottom - Bounds->top, TRUE);
}

BOOL
CBrowser::Translate(
    _Inout_ MSG *Message)
{
    return m_Window && (Message->hwnd == m_Window || IsChild(m_Window, Message->hwnd)) &&
           m_View->TranslateAccelerator(Message) == S_OK;
}

int CBrowser::Count()
{
    int Total = 0;
    if (m_FolderView)
        m_FolderView->ItemCount(SVGIO_ALLVIEW, &Total);
    return Total;
}

HRESULT
CBrowser::Select(
    _In_ int Count)
{
    if (!m_FolderView || Count > this->Count())
        return E_INVALIDARG;

    if (!Count)
        return this->Count() ? m_FolderView->SelectItem(0, SVSI_DESELECTOTHERS) : S_OK;

    HRESULT hr = m_FolderView->SelectItem(0, SVSI_SELECT | SVSI_DESELECTOTHERS |
                                             SVSI_FOCUSED | SVSI_ENSUREVISIBLE);
    for (int i = 1; SUCCEEDED(hr) && i < Count; ++i)
        hr = m_FolderView->SelectItem(i, SVSI_SELECT);
    return hr;
}

HRESULT
CBrowser::SelectedFolder(
    _Out_writes_(MAX_PATH) PWSTR Path)
{
    if (!m_FolderView)
        return E_FAIL;
    CComPtr<IShellItemArray> Items;
    HRESULT hr = m_FolderView->GetSelection(FALSE, &Items);
    DWORD Selected;
    if (FAILED(hr) || FAILED(Items->GetCount(&Selected)) || Selected != 1)
        return S_FALSE;

    CComPtr<IShellItem> Item;
    hr = Items->GetItemAt(0, &Item);
    if (FAILED(hr))
        return hr;
    SFGAOF Attributes;
    if (Item->GetAttributes(SFGAO_FOLDER | SFGAO_FILESYSTEM, &Attributes) != S_OK)
        return S_FALSE;

    CComHeapPtr<WCHAR> Name;
    hr = Item->GetDisplayName(SIGDN_FILESYSPATH, &Name);
    return FAILED(hr) ? hr : StringCchCopyW(Path, MAX_PATH, Name);
}

static void
ReadProperties(
    _In_ IPropertyStore *Store,
    _Inout_ DETAILS *Data)
{
    const PROPERTYKEY Size = { PSGUID_STORAGE, PID_STG_SIZE };
    const PROPERTYKEY Modified = { PSGUID_STORAGE, PID_STG_WRITETIME };
    const PROPERTYKEY Type = { PSGUID_STORAGE, PID_STG_STORAGETYPE };
    PROPVARIANT Value = {};
    if (SUCCEEDED(Store->GetValue(Size, &Value)) && Value.vt == VT_UI8)
    {
        Data->Bytes = Value.uhVal.QuadPart;
        WCHAR Text[48];
        if (StrFormatByteSizeW(Data->Bytes, Text, _countof(Text)))
            StringCchPrintfW(Data->Size, _countof(Data->Size), L"Size   %s", Text);
    }
    PropVariantClear(&Value);
    if (SUCCEEDED(Store->GetValue(Type, &Value)) && Value.vt == VT_LPWSTR)
        StringCchCopyW(Data->Type, _countof(Data->Type), Value.pwszVal);
    PropVariantClear(&Value);
    if (Data->Count != 1)
        return;

    if (SUCCEEDED(Store->GetValue(Modified, &Value)) && Value.vt == VT_FILETIME)
    {
        FILETIME Local;
        SYSTEMTIME Time;
        WCHAR Date[48], Clock[32];
        if (FileTimeToLocalFileTime(&Value.filetime, &Local) && FileTimeToSystemTime(&Local, &Time) &&
            GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &Time, NULL, Date, _countof(Date)) &&
            GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &Time, NULL, Clock, _countof(Clock)))
        {
            StringCchPrintfW(Data->Modified, _countof(Data->Modified), L"Modified   %s  %s", Date, Clock);
        }
    }
    PropVariantClear(&Value);
}

HRESULT
CBrowser::ReadSelection(
    _Out_ DETAILS *Details)
{
    ZeroMemory(Details, sizeof(*Details));
    if (!m_FolderView)
        return E_FAIL;
    int Selected;
    HRESULT hr = m_FolderView->ItemCount(SVGIO_SELECTION, &Selected);
    if (FAILED(hr))
        return hr;
    CComPtr<IShellItemArray> Items;
    hr = m_FolderView->GetSelection(TRUE, &Items);
    if (FAILED(hr))
        return hr;

    DWORD Count;
    hr = Items->GetCount(&Count);
    if (FAILED(hr) || !Count)
        return FAILED(hr) ? hr : E_FAIL;
    Details->Count = Selected ? Count : 0;
    if (!Selected)
    {
        int Total = this->Count();
        StringCchPrintfW(Details->Selection, _countof(Details->Selection),
                         Total == 1 ? L"1 item" : L"%d items", Total);
    }
    else if (Count == 1)
        StringCchCopyW(Details->Selection, _countof(Details->Selection), L"1 selected");
    else
        StringCchPrintfW(Details->Selection, _countof(Details->Selection), L"%d in folder", this->Count());

    if (Count == 1)
    {
        CComPtr<IShellItem> Item;
        hr = Items->GetItemAt(0, &Item);
        if (FAILED(hr))
            return hr;
        CComHeapPtr<WCHAR> Name;
        hr = Item->GetDisplayName(SIGDN_NORMALDISPLAY, &Name);
        if (FAILED(hr))
            return hr;
        StringCchCopyW(Details->Title, _countof(Details->Title), Name);
        CComHeapPtr<WCHAR> Path;
        if (SUCCEEDED(Item->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &Path)))
            StringCchCopyW(Details->Location, _countof(Details->Location), Path);
    }
    else
        StringCchPrintfW(Details->Title, _countof(Details->Title), L"%lu items selected", Count);

    CComPtr<IPropertyStore> Store;
    hr = Items->GetPropertyStore(GPS_BESTEFFORT, IID_IPropertyStore, reinterpret_cast<void **>(&Store));
    if (SUCCEEDED(hr))
        ReadProperties(Store, Details);
    return hr;
}
