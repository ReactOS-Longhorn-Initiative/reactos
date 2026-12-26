/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     Selection and property queries for a hosted shell folder
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shlwapi_undoc.h>
#include <ntquery.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include "frame.h"
#include "browser.h"
#include <objects.h>
#include <folderselection.h>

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

STDMETHODIMP
CBrowser::GetViewFrame(
    _COM_Outptr_ IViewFrame **Frame)
{
    if (!Frame)
        return E_POINTER;
    *Frame = m_Frame;
    if (!*Frame)
        return E_FAIL;
    (*Frame)->AddRef();
    return S_OK;
}

STDMETHODIMP
CBrowser::QueryService(
    _In_ REFGUID Service,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Object)
{
    if (!Object)
        return E_POINTER;
    *Object = NULL;
    if (IsEqualGUID(Service, SID_ExplorerPaneVisibility) && Iid == IID_IPropertyBag && m_PaneSettings)
        return m_PaneSettings->QueryInterface(Iid, Object);
    if (IsEqualGUID(Service, SID_ExplorerPaneVisibility))
        return static_cast<IExplorerPaneVisibility *>(this)->QueryInterface(Iid, Object);
    if (IsEqualGUID(Service, IID_ILayoutModifier))
        return static_cast<ILayoutModifier *>(this)->QueryInterface(Iid, Object);
    if (IsEqualGUID(Service, IID_IFrameManager) && m_Frame)
        return m_Frame->QueryInterface(Iid, Object);
    return E_NOINTERFACE;
}

STDMETHODIMP
CBrowser::GetPaneState(
    _In_ REFEXPLORERPANE Pane,
    _Out_ EXPLORERPANESTATE *State)
{
    if (!Pane || !State)
        return E_POINTER;
    *State = EPS_DONTCARE;
    if (m_ExternalPane && IsEqualGUID(*Pane, EP_DetailsPane))
        *State = static_cast<EXPLORERPANESTATE>(EPS_DEFAULT_OFF | EPS_FORCE);
    return S_OK;
}

HRESULT
CBrowser::SetExternalPane(
    _In_ bool External)
{
    if (m_ExternalPane == External)
        return S_OK;
    m_ExternalPane = External;
    HRESULT hr = RefreshViewFrame();
    if (FAILED(hr))
        m_ExternalPane = !External;
    return hr;
}

HRESULT
CBrowser::SetFilePreview(
    _In_ bool Show)
{
    if (!m_Frame)
        return E_UNEXPECTED;
    CComPtr<IOleCommandTarget> Target;
    HRESULT hr = m_Frame->QueryInterface(IID_IOleCommandTarget, reinterpret_cast<void **>(&Target));
    if (FAILED(hr))
        return hr;
    OLECMD Status = { FRAMECMD_PREVIEW, 0 };
    hr = Target->QueryStatus(&IID_IViewFrame, 1, &Status, NULL);
    if (FAILED(hr) || !!(Status.cmdf & OLECMDF_LATCHED) == Show)
        return hr;
    return Target->Exec(&IID_IViewFrame, Status.cmdID, OLECMDEXECOPT_DODEFAULT, NULL, NULL);
}

void CBrowser::UpdatePreview()
{
    CComPtr<ISelectionStateCallback> Callback;
    if (m_Frame && SUCCEEDED(m_Frame->QueryInterface(IID_ISelectionStateCallback,
                                                       reinterpret_cast<void **>(&Callback))))
        Callback->OnSelectionChanged(SELECTIONTYPE_NOTIFICATION);
}

STDMETHODIMP
CBrowser::AdjustLayout(
    _In_ IUnknown *Folder,
    _COM_Outptr_ IUnknown **Result)
{
    if (!Result)
        return E_POINTER;
    *Result = NULL;
    if (!m_Modifier)
        return E_UNEXPECTED;
    if (!m_Markup)
        return m_Modifier->AdjustLayout(Folder, Result);

    int Type = LAYOUTTYPE_NORMAL;
    CComPtr<ILayoutType> Info;
    if (SUCCEEDED(Folder->QueryInterface(IID_ILayoutType, reinterpret_cast<void **>(&Info))))
        Info->GetLayoutType(&Type);
    CComPtr<IUnknown> Stream;
    HRESULT hr = CreateLayoutStream(Type, m_Markup, &Stream);
    if (FAILED(hr))
        return hr;
    return m_Modifier->AdjustLayout(Stream, Result);
}

HRESULT
CBrowser::LoadLayout(
    _In_opt_ PCWSTR Path)
{
    CComHeapPtr<WCHAR> Markup;
    if (Path)
    {
        HRESULT hr = ReadXmlFile(Path, &Markup);
        if (FAILED(hr))
            return hr;
    }

    CComHeapPtr<WCHAR> Previous(m_Markup.Detach());
    m_Markup.Attach(Markup.Detach());
    HRESULT hr = RefreshViewFrame();
    if (FAILED(hr))
    {
        m_Markup.Free();
        m_Markup.Attach(Previous.Detach());
    }
    return hr;
}

STDMETHODIMP CBrowser::RefreshViewFrame()
{
    if (!m_Frame || !m_Layout)
        return E_UNEXPECTED;
    CComPtr<IFrameLayoutDefinition> Layout;
    HRESULT hr = m_Layout->QueryInterface(IID_IFrameLayoutDefinition, reinterpret_cast<void **>(&Layout));
    if (SUCCEEDED(hr))
        hr = m_Frame->SetLayoutDefinition(Layout);
    return hr;
}

HRESULT
CBrowser::Initialize(
    _In_ HWND Parent,
    _In_ const RECT *Bounds,
    _In_ BOOL Registered)
{
    m_Parent = Parent;
    void **Frame = reinterpret_cast<void **>(&m_Frame);
    void **Layout = reinterpret_cast<void **>(&m_Layout);
    CComPtr<ICommonLayoutModifier> Common;
    void **Modifier = reinterpret_cast<void **>(&Common);
    HRESULT hr;
    if (Registered)
    {
        m_BagFlags = SHGVSPB_FOLDER;
        HMODULE Shell = GetModuleHandleW(L"shell32.dll");
        m_GetProfile = reinterpret_cast<decltype(m_GetProfile)>(GetProcAddress(Shell, MAKEINTRESOURCEA(823)));
        m_GetType = reinterpret_cast<decltype(m_GetType)>(GetProcAddress(Shell, MAKEINTRESOURCEA(824)));
        m_GetView = reinterpret_cast<decltype(m_GetView)>(GetProcAddress(Shell, MAKEINTRESOURCEA(851)));
        if (!m_GetProfile || !m_GetType)
            return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

        hr = SHCoCreateInstance(NULL, &CLSID_DUIShellViewFrame, NULL, IID_IViewFrame, Frame);
        if (SUCCEEDED(hr))
            hr = SHCoCreateInstance(NULL, &CLSID_CommonLayoutDefinition, NULL, IID_ICommonLayoutDefinition, Layout);
        if (SUCCEEDED(hr))
            hr = SHCoCreateInstance(NULL, &CLSID_CommonLayoutModifier, NULL, IID_ICommonLayoutModifier, Modifier);
    }
    else
    {
        hr = CFolderFrame::_CreatorClass::CreateInstance(NULL, IID_IViewFrame, Frame);
        if (SUCCEEDED(hr))
            hr = CFolderLayout::_CreatorClass::CreateInstance(NULL, IID_ICommonLayoutDefinition, Layout);
        if (SUCCEEDED(hr))
            hr = CBrowserLayout::_CreatorClass::CreateInstance(NULL, IID_ICommonLayoutModifier, Modifier);
    }
    if (SUCCEEDED(hr))
        hr = Common->ChooseBrowserLayout(BROWSERLAYOUTTYPE_NORMAL);
    if (SUCCEEDED(hr))
        hr = Common->QueryInterface(IID_ILayoutModifier, reinterpret_cast<void **>(&m_Modifier));
    if (SUCCEEDED(hr))
        hr = m_Layout->ChooseLayout(LAYOUTTYPE_NORMAL);
    if (SUCCEEDED(hr))
        hr = SHCreatePropertyBagOnMemory(STGM_READWRITE, IID_IPropertyBag,
                                         reinterpret_cast<void **>(&m_PaneSettings));
    if (SUCCEEDED(hr))
        hr = SHPropertyBag_WriteInt(m_PaneSettings, L"PreviewPaneSizer_Visible", -1);
    if (SUCCEEDED(hr))
        hr = SHPropertyBag_WriteInt(m_PaneSettings, L"ReadingPaneSizer_Visible", -1);
    if (SUCCEEDED(hr))
        hr = SHPropertyBag_WriteInt(m_PaneSettings, L"PreviewPaneSizer_Size", 0);
    if (SUCCEEDED(hr))
        hr = SHPropertyBag_WriteInt(m_PaneSettings, L"ReadingPaneSizer_Size", 0);
    if (SUCCEEDED(hr))
        hr = m_Frame->CreateFrameWindow(this, Bounds, &m_FrameWindow);
    LogEvent(L"%s frame  0x%08lX", Registered ? L"Registered Shell32" : L"Portable", hr);
    if (SUCCEEDED(hr))
        ShowWindow(m_FrameWindow, SW_SHOW);
    return hr;
}

static BOOL
ReadSavedView(
    _In_opt_ IPropertyBag *Bag,
    _Inout_ SHELLVIEWKEY *Key)
{
    WCHAR Text[39];
    GUID Folder;
    return SUCCEEDED(ReadViewValue(Bag, L"TV_FolderType", Text, _countof(Text))) &&
           SUCCEEDED(IIDFromString(Text, &Folder)) && IsEqualGUID(Folder, Key->Folder) &&
           SUCCEEDED(ReadViewValue(Bag, L"TV_TopViewID", Text, _countof(Text))) &&
           SUCCEEDED(IIDFromString(Text, &Key->View));
}

int
CBrowser::GetSettings(
    _In_ PCWSTR Path,
    _In_ PCIDLIST_ABSOLUTE Pidl,
    _Inout_ FOLDERSETTINGS *Settings,
    _COM_Outptr_result_maybenull_ IFolderViewSettings **View)
{
    *View = NULL;
    CComPtr<IPropertyBag> Bag;
    SHGetViewStatePropertyBag(Pidl, L"Shell", m_BagFlags, IID_IPropertyBag,
                              reinterpret_cast<void **>(&Bag));

    SHELLVIEWKEY Key = { ResolveFolderType(Path, Bag, m_GetType), GUID_NULL };
    CComPtr<IFolderTypeDescription> Profile;
    if (FAILED(m_GetProfile(Key.Folder, IID_IFolderTypeDescription, reinterpret_cast<void **>(&Profile))))
        return LAYOUTTYPE_NORMAL;

    int Layout;
    if (FAILED(Profile->GetLayout(&Layout)))
        Layout = LAYOUTTYPE_NORMAL;
    void **Result = reinterpret_cast<void **>(View);
    if (!m_GetView || !ReadSavedView(Bag, &Key) || FAILED(m_GetView(&Key, IID_IFolderViewSettings, Result)))
        Profile->GetDefaultTopView(IID_IFolderViewSettings, Result);

    if (*View)
    {
        int Mode;
        if (SUCCEEDED((*View)->GetViewMode(&Mode)))
        {
            switch (Mode)
            {
                case FLVM_DETAILS: Settings->ViewMode = FVM_DETAILS; break;
                case FLVM_TILES:   Settings->ViewMode = FVM_TILE;    break;
                case FLVM_ICONS:   Settings->ViewMode = FVM_ICON;    break;
                case FLVM_LIST:    Settings->ViewMode = FVM_LIST;    break;
                case FLVM_CONTENT: Settings->ViewMode = FVM_CONTENT; break;
            }
        }
        FOLDERFLAGS Mask, Flags;
        if (SUCCEEDED((*View)->GetFolderFlags(&Mask, &Flags)))
            Settings->fFlags = (Settings->fFlags & ~Mask) | (Flags & Mask);
    }

    CComHeapPtr<WCHAR> Name;
    if (SUCCEEDED(Profile->GetCanonicalName(&Name)))
        LogEvent(L"Folder type %s  layout %d  view mode %u", static_cast<PCWSTR>(Name), Layout, Settings->ViewMode);
    return Layout;
}

static void
ApplySettings(
    _In_ IFolderView2 *Folder,
    _In_ UINT Mode,
    _In_ IFolderViewSettings *View)
{
    UINT Size;
    if (SUCCEEDED(View->GetIconSize(&Size)))
        Folder->SetViewModeAndIconSize(static_cast<FOLDERVIEWMODE>(Mode), Size);
    SORTCOLUMN Sort[4];
    UINT Count;
    if (SUCCEEDED(View->GetSortColumns(Sort, _countof(Sort), &Count)) && Count)
        Folder->SetSortColumns(Sort, Count);
    PROPERTYKEY Group;
    BOOL Ascending;
    if (SUCCEEDED(View->GetGroupByProperty(&Group, &Ascending)))
        Folder->SetGroupBy(Group, Ascending);
}

HRESULT
CBrowser::Open(
    _In_ PCWSTR Path)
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
    hr = Folder->CreateViewObject(m_Parent, IID_IShellView, reinterpret_cast<void **>(&View));
    if (SUCCEEDED(hr))
        hr = View->QueryInterface(IID_IFolderView2, reinterpret_cast<void **>(&FolderView));
    if (FAILED(hr))
        return hr;

    FOLDERSETTINGS Settings = { FVM_DETAILS, FWF_NOBROWSERVIEWSTATE | FWF_FULLROWSELECT };
    CComPtr<IFolderViewSettings> Options;
    int Layout = GetSettings(Path, Pidl, &Settings, &Options);
    RECT Rect;
    GetClientRect(m_FrameWindow, &Rect);
    HWND Window;
    hr = View->CreateViewWindow(NULL, &Settings, this, &Rect, &Window);
    if (FAILED(hr))
        return hr;
    if (Options)
        ApplySettings(FolderView, Settings.ViewMode, Options);

    IShellBrowser *Site = this;
    hr = m_Layout->ChooseLayout(Layout);
    if (SUCCEEDED(hr))
        hr = m_Frame->SetShellView(View, Window, Site, SVF_SKIPLAYOUTUPDATE);
    if (SUCCEEDED(hr))
        hr = RefreshViewFrame();
    if (FAILED(hr))
    {
        m_Layout->ChooseLayout(m_LayoutType);
        m_Frame->SetShellView(m_View, m_Window, Site, SVF_NORMAL);
        View->DestroyViewWindow();
        return hr;
    }

    if (m_View)
    {
        m_View->UIActivate(SVUIA_DEACTIVATE);
        m_View->DestroyViewWindow();
    }
    m_LayoutType = Layout;
    m_ViewMode = Settings.ViewMode;
    m_View = View;
    m_FolderView = FolderView;
    m_Window = Window;
    m_Frame->UIActivateVF(SVUIA_ACTIVATE_NOFOCUS, 0);
    return S_OK;
}

void CBrowser::Close()
{
    if (m_Frame && m_View)
        m_Frame->UIActivateVF(SVUIA_DEACTIVATE, 0);
    if (m_Frame)
        m_Frame->DestroyFrameWindow();
    m_FrameWindow = NULL;
    m_Layout.Release();
    m_Modifier.Release();
    m_Frame.Release();
    m_Parent = NULL;
    m_Window = NULL;
    m_FolderView.Release();
    if (m_View)
        m_View->DestroyViewWindow();
    m_View.Release();
}

void
CBrowser::Resize(
    _In_ const RECT *Bounds)
{
    if (m_FrameWindow)
        MoveWindow(m_FrameWindow, Bounds->left, Bounds->top, Bounds->right - Bounds->left,
                   Bounds->bottom - Bounds->top, TRUE);
}

BOOL
CBrowser::Translate(
    _Inout_ MSG *Message)
{
    return m_FrameWindow && IsChild(m_FrameWindow, Message->hwnd) &&
           m_Frame->TranslateAcceleratorVF(Message) == S_OK;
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

    HRESULT hr = SelectIndex(0);
    for (int i = 1; SUCCEEDED(hr) && i < Count; ++i)
        hr = m_FolderView->SelectItem(i, SVSI_SELECT);
    return hr;
}

HRESULT
CBrowser::SelectIndex(
    _In_ int Index)
{
    if (!m_FolderView)
        return E_UNEXPECTED;
    return m_FolderView->SelectItem(Index, SVSI_SELECT | SVSI_DESELECTOTHERS |
                                           SVSI_FOCUSED | SVSI_ENSUREVISIBLE);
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
    _Out_ DETAILS *Details,
    _In_ BOOL ReadStore)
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

    if (!ReadStore)
        return S_OK;

    CComPtr<IPropertyStore> Store;
    hr = Items->GetPropertyStore(GPS_BESTEFFORT, IID_IPropertyStore, reinterpret_cast<void **>(&Store));
    if (SUCCEEDED(hr))
        ReadProperties(Store, Details);
    return hr;
}

static BOOL
ViewFillsFrame(
    _In_ HWND Frame,
    _In_ HWND View)
{
    RECT Client, Bounds;
    if (GetParent(View) != Frame || !GetClientRect(Frame, &Client) || !GetWindowRect(View, &Bounds))
        return FALSE;
    MapWindowPoints(NULL, Frame, reinterpret_cast<POINT *>(&Bounds), 2);
    return EqualRect(&Client, &Bounds) && !IsRectEmpty(&Bounds);
}

BOOL
CBrowser::CheckLayout(
    _In_ int Expected)
{
    int Type = 0;
    CComPtr<IFrameManager> Manager;
    BOOL Pass = SUCCEEDED(m_Frame->QueryInterface(IID_IFrameManager, reinterpret_cast<void **>(&Manager))) &&
                SUCCEEDED(Manager->GetLayoutType(&Type)) && Type == Expected;
    if (m_Markup)
        Pass = Pass && CheckInset();
    else if (!m_ExternalPane && (Type == LAYOUTTYPE_PHOTO || Type == LAYOUTTYPE_DOCUMENTS))
        Pass = Pass && CheckPreviewBounds(m_FrameWindow, m_Window, Type == LAYOUTTYPE_PHOTO);
    else
        Pass = Pass && ViewFillsFrame(m_FrameWindow, m_Window);
    if (m_ExternalPane && !m_Markup)
    {
        CComPtr<IOleCommandTarget> Target;
        OLECMD Command = { FRAMECMD_DETAILS, 0 };
        BOOL Forced = SUCCEEDED(m_Frame->QueryInterface(IID_IOleCommandTarget,
                                                       reinterpret_cast<void **>(&Target))) &&
                      SUCCEEDED(Target->QueryStatus(&IID_IViewFrame, 1, &Command, NULL)) &&
                      Command.cmdf == OLECMDF_SUPPORTED &&
                      Target->Exec(&IID_IViewFrame, FRAMECMD_DETAILS, 0, NULL, NULL) == OLECMDERR_E_DISABLED &&
                      ViewFillsFrame(m_FrameWindow, m_Window);
        LogEvent(L"Host hides the details pane  %s", Forced ? L"PASS" : L"FAIL");
        Pass = Pass && Forced;
    }
    UINT Mode = 0;
    Pass = Pass && SUCCEEDED(m_FolderView->GetCurrentViewMode(&Mode)) && Mode == m_ViewMode;
    LogEvent(L"Automatic layout %d  expected %d  active view %u  %s", Type, Expected, Mode,
             Pass ? L"PASS" : L"FAIL");
    return Pass;
}

BOOL CBrowser::CheckFrame()
{
    int Type = 0;
    CComPtr<IFrameManager> Manager;
    CComPtr<IShellView> View;
    BOOL Pass = SUCCEEDED(m_Frame->QueryInterface(IID_IFrameManager, reinterpret_cast<void **>(&Manager))) &&
                SUCCEEDED(Manager->GetShellView(&View)) && View == m_View &&
                SUCCEEDED(Manager->GetLayoutType(&Type)) && Type == LAYOUTTYPE_NORMAL &&
                GetParent(m_FrameWindow) == m_Parent && ViewFillsFrame(m_FrameWindow, m_Window);
    LogEvent(L"Frame manager and folder view  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    CComPtr<IFrameLayoutDefinition> Layout;
    CComPtr<IUnknown> Data;
    CComPtr<ILayoutType> Info;
    CComPtr<IStream> Stream;
    WCHAR First;
    ULONG Read;
    Pass = SUCCEEDED(m_Layout->QueryInterface(IID_IFrameLayoutDefinition, reinterpret_cast<void **>(&Layout))) &&
           SUCCEEDED(m_Frame->IsLayoutSupported(Layout)) &&
           SUCCEEDED(Layout->GetLayoutDefinition(&Data)) &&
           SUCCEEDED(Data->QueryInterface(IID_IStream, reinterpret_cast<void **>(&Stream))) &&
           SUCCEEDED(Data->QueryInterface(IID_ILayoutType, reinterpret_cast<void **>(&Info))) &&
           Stream->Read(&First, sizeof(First), &Read) == S_OK && Read == sizeof(First) && First == L'<' &&
           SUCCEEDED(m_Layout->ChooseLayout(LAYOUTTYPE_NOPREVIEW)) &&
           SUCCEEDED(Info->GetLayoutType(&Type)) && Type == LAYOUTTYPE_NORMAL;
    LogEvent(L"Typed layout stream snapshot  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    RECT Bounds;
    GetWindowRect(m_FrameWindow, &Bounds);
    MapWindowPoints(NULL, m_Parent, reinterpret_cast<POINT *>(&Bounds), 2);
    RECT Small = Bounds;
    Small.right -= 50;
    Small.bottom -= 30;
    Resize(&Small);
    Pass = ViewFillsFrame(m_FrameWindow, m_Window);
    Resize(&Bounds);
    Pass = Pass && ViewFillsFrame(m_FrameWindow, m_Window) &&
           SUCCEEDED(m_Frame->SetMode(VFM_SUPPRESSTEMPLATECHANGES)) &&
           SUCCEEDED(RefreshViewFrame()) && SUCCEEDED(Manager->GetLayoutType(&Type)) &&
           Type == LAYOUTTYPE_NORMAL && SUCCEEDED(m_Frame->SetMode(VFM_NORMAL)) &&
           SUCCEEDED(RefreshViewFrame()) && SUCCEEDED(Manager->GetLayoutType(&Type)) &&
           Type == LAYOUTTYPE_NOPREVIEW && ViewFillsFrame(m_FrameWindow, m_Window) &&
           SUCCEEDED(m_Layout->ChooseLayout(LAYOUTTYPE_NORMAL)) && SUCCEEDED(RefreshViewFrame()) &&
           SUCCEEDED(Manager->GetLayoutType(&Type)) && Type == LAYOUTTYPE_NORMAL;
    LogEvent(L"Resize and switch layouts  %s", Pass ? L"PASS" : L"FAIL");
    if (!Pass)
        return FALSE;

    View.Release();
    Pass = SUCCEEDED(m_Frame->SetShellView(NULL, NULL, NULL, SVF_NORMAL)) &&
           GetParent(m_Window) == m_Parent && FAILED(Manager->GetShellView(&View)) && !View &&
           SUCCEEDED(m_Frame->SetShellView(m_View, m_Window, static_cast<IShellBrowser *>(this), SVF_NORMAL)) &&
           ViewFillsFrame(m_FrameWindow, m_Window);
    LogEvent(L"Detach and reuse the view  %s", Pass ? L"PASS" : L"FAIL");
    return Pass;
}

BOOL CBrowser::CheckInset()
{
    RECT Client, Bounds;
    if (!GetClientRect(m_FrameWindow, &Client) || !GetWindowRect(m_Window, &Bounds))
        return FALSE;
    MapWindowPoints(NULL, m_FrameWindow, reinterpret_cast<POINT *>(&Bounds), 2);
    return Bounds.left > 0 && Bounds.top > 0 && Bounds.right == Client.right &&
           Bounds.bottom == Client.bottom && !IsRectEmpty(&Bounds);
}
