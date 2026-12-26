/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Selection details and thumbnails in folder layouts
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <strsafe.h>
#include <propsys.h>
#include <initguid.h>
#include <propkey.h>
#include "../shresdef.h"
#define DIRECTUI_DELAYLOAD
#include <DirectUI.h>
#include "viewframe.h"
#include "preview.h"
#include "details.h"
#include "thumbnail.h"

class CPreviewWork :
    public CComObjectRootEx<CComMultiThreadModelNoCS>,
    public IFrameWorkItem
{
    CComHeapPtr<PCIDLIST_ABSOLUTE> m_Pidls;
    DWORD m_Count = 0;
    HWND m_Window = NULL;
    UINT m_Edge = 0;
    bool m_Selected = false;
    LONG m_Ready = -1;
    HBITMAP m_Bitmap = NULL;
    HICON m_Icon = NULL;
    CComHeapPtr<WCHAR> m_Type;
    WCHAR m_Details[1024] = {};
    CAtlArray<DetailField> m_Fields;
    CDetailsEditor *m_Editor = NULL;

    bool Cancelled()
    {
        return InterlockedCompareExchange(&m_Ready, -1, -1) == FALSE;
    }

    bool CanEditSelection()
    {
        for (DWORD i = 0; i < m_Count; ++i)
        {
            WCHAR Path[MAX_PATH];
            if (Cancelled() || !SHGetPathFromIDListW(m_Pidls[i], Path) || PathIsNetworkPathW(Path))
                return false;

            // The view's PIDLs may predate a change to the read-only attribute.
            DWORD Attributes = GetFileAttributesW(Path);
            if (Attributes == INVALID_FILE_ATTRIBUTES ||
                (Attributes & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_DIRECTORY)))
                return false;
        }
        return true;
    }

    void
    ReadMetadata(
        _In_ IShellItemArray *Items,
        _In_ const SIZE &Dimensions,
        _Out_writes_(Capacity) PWSTR Text,
        _In_ UINT Capacity);

    void
    ReadImage(
        _In_ IShellItem *Item,
        _Out_ SIZE *Dimensions)
    {
        m_Bitmap = ReadPreviewBitmap(Item, m_Edge, this, Dimensions);

        SHFILEINFOW Info = {};
        if (!m_Bitmap && !Cancelled() &&
            SHGetFileInfoW(reinterpret_cast<PCWSTR>(m_Pidls[0]), 0, &Info, sizeof(Info), SHGFI_ICON | SHGFI_PIDL))
        {
            m_Icon = Info.hIcon;
        }
    }

public:
    BEGIN_COM_MAP(CPreviewWork)
        COM_INTERFACE_ENTRY_IID(IID_IFrameWorkItem, IFrameWorkItem)
    END_COM_MAP()

    ~CPreviewWork()
    {
        for (DWORD i = 0; i < m_Count; ++i)
            CoTaskMemFree(const_cast<PIDLIST_ABSOLUTE>(m_Pidls[i]));
        if (m_Bitmap)
            DeleteObject(m_Bitmap);
        if (m_Icon)
            DestroyIcon(m_Icon);
    }

    HRESULT
    Initialize(
        _In_ HWND Window,
        _In_ IShellItemArray *Items,
        _In_ bool Selected,
        _In_ DirectUI::Element *Thumbnail,
        _In_opt_ CDetailsEditor *Editor)
    {
        m_Editor = Editor;
        m_Window = Window;
        m_Selected = Selected;
        RECT Bounds;
        if (SUCCEEDED(Thumbnail->GetRootRelativeBounds(&Bounds)) && !IsRectEmpty(&Bounds))
        {
            UINT Width = Bounds.right - Bounds.left;
            UINT Height = Bounds.bottom - Bounds.top;
            m_Edge = Width < Height ? Width : Height;
            if (m_Edge > 256)
                m_Edge = 256;
        }

        // Recreate shell items in the worker apartment from absolute PIDLs.
        DWORD Count;
        HRESULT hr = Items->GetCount(&Count);
        if (FAILED(hr) || !Count)
            return FAILED(hr) ? hr : E_INVALIDARG;
        if (!m_Pidls.Allocate(Count))
            return E_OUTOFMEMORY;
        while (m_Count < Count)
        {
            CComPtr<IShellItem> Item;
            PIDLIST_ABSOLUTE Pidl;
            hr = Items->GetItemAt(m_Count, &Item);
            if (SUCCEEDED(hr))
                hr = SHGetIDListFromObject(Item, &Pidl);
            if (FAILED(hr))
                return hr;

            m_Pidls[m_Count++] = Pidl;
        }
        return S_OK;
    }

    STDMETHODIMP DoWork() override
    {
        if (Cancelled())
            return E_ABORT;

        CComPtr<IShellItemArray> Items;
        HRESULT hr = SHCreateShellItemArrayFromIDLists(m_Count, m_Pidls, &Items);
        if (FAILED(hr))
            return hr;

        SIZE Dimensions = {};
        if (m_Count == 1)
        {
            CComPtr<IShellItem> Item;
            hr = Items->GetItemAt(0, &Item);
            if (FAILED(hr))
                return hr;

            if (Cancelled())
                return E_ABORT;
            ReadImage(Item, &Dimensions);
            if (Cancelled())
                return E_ABORT;
            CComPtr<IShellItem2> Extended;
            if (SUCCEEDED(Item->QueryInterface(IID_IShellItem2, reinterpret_cast<void **>(&Extended))))
                Extended->GetString(PKEY_ItemTypeText, &m_Type);
        }
        if (m_Selected && !Cancelled())
            ReadMetadata(Items, Dimensions, m_Details, _countof(m_Details));
        return Cancelled() ? E_ABORT : S_OK;
    }

    STDMETHODIMP
    SetDispatchable(
        _In_ BOOL Dispatchable) override
    {
        InterlockedCompareExchange(&m_Ready, !!Dispatchable, -1);
        return S_OK;
    }

    STDMETHODIMP
    GetDispatchable(
        _Out_ BOOL *Dispatchable) override
    {
        if (!Dispatchable)
            return E_POINTER;
        LONG Ready = InterlockedCompareExchange(&m_Ready, -1, -1);
        if (Ready < 0)
            return E_FAIL;

        *Dispatchable = Ready;
        return S_OK;
    }

    STDMETHODIMP Dispatch() override
    {
        DirectUI::HWNDElement *Root = DirectUI::HWNDElement::FromHWND(m_Window);
        DirectUI::Element *Pane = Root ? FindLayoutElement(Root, L"PreviewContainer") : NULL;
        if (!Pane || !Pane->GetVisible())
            return S_FALSE;

        DirectUI::Element *Thumbnail = FindLayoutElement(Pane, L"PreviewThumbnail");
        DirectUI::Element *Details = FindLayoutElement(Pane, L"Details");
        DirectUI::Element *Type = FindLayoutElement(Pane, L"Type");
        if (!Details || !Thumbnail)
            return S_FALSE;

        if (m_Selected)
            Details->SetContentString(m_Details);
        if (Type && m_Type)
            Type->SetContentString(m_Type);

        DirectUI::Value *Image = NULL;
        if (m_Bitmap)
            Image = DirectUI::Value::CreateGraphic(m_Bitmap, 0, 255, false, false, true);
        else if (m_Icon)
        {
            Image = DirectUI::Value::CreateGraphic(m_Icon, false, false, false);
            if (Image)
                m_Icon = NULL;
        }
        if (Image)
        {
            Thumbnail->SetValue(DirectUI::Element::ContentProp, ROSUI_PROPERTY_VALUE_LOCAL, Image);
            Image->Release();
        }
        if (m_Fields.GetCount())
        {
            CComPtr<IShellItemArray> Items;
            if (SUCCEEDED(SHCreateShellItemArrayFromIDLists(m_Count, m_Pidls, &Items)))
                m_Editor->Show(Root, Items, m_Fields);
        }
        InvalidateRect(m_Window, NULL, FALSE);
        return S_OK;
    }
};

void
CPreviewWork::ReadMetadata(
    _In_ IShellItemArray *Items,
    _In_ const SIZE &Dimensions,
    _Out_writes_(Capacity) PWSTR Text,
    _In_ UINT Capacity)
{
    Text[0] = UNICODE_NULL;
    if (Dimensions.cx && Dimensions.cy)
        StringCchPrintfW(Text, Capacity, L"%ld \x00d7 %ld", Dimensions.cx, Dimensions.cy);

    CComPtr<IPropertyStore> Store;
    CComPtr<IPropertyDescriptionList> List;
    UINT Count;
    if (FAILED(Items->GetPropertyStore(GPS_BESTEFFORT, IID_IPropertyStore, reinterpret_cast<void **>(&Store))) ||
        FAILED(Items->GetPropertyDescriptionList(PKEY_PropList_PreviewDetails, IID_IPropertyDescriptionList,
                                                  reinterpret_cast<void **>(&List))) ||
        FAILED(List->GetCount(&Count)))
        return;

    CComPtr<IPropertyStoreCapabilities> Caps;
    if (m_Editor)
        Store->QueryInterface(IID_IPropertyStoreCapabilities, reinterpret_cast<void **>(&Caps));
    UINT Shown = *Text ? 1 : 0;
    for (UINT i = 0; i < Count && !Cancelled(); ++i)
    {
        CComPtr<IPropertyDescription> Property;
        PROPERTYKEY Key;
        if (FAILED(List->GetAt(i, IID_IPropertyDescription, reinterpret_cast<void **>(&Property))) ||
            FAILED(Property->GetPropertyKey(&Key)) || IsEqualPropertyKey(Key, PKEY_ItemNameDisplay) ||
            IsEqualPropertyKey(Key, PKEY_ItemTypeText) ||
            (Dimensions.cx && IsEqualPropertyKey(Key, PKEY_Image_Dimensions)))
            continue;

        VARTYPE Type;
        bool Editable = Caps && SUCCEEDED(Property->GetPropertyType(&Type)) && Type == VT_LPWSTR &&
                        Caps->IsPropertyWritable(Key) == S_OK;
        if (Editable && !m_Fields.GetCount() && !CanEditSelection())
        {
            Caps.Release();
            Editable = false;
        }
        if (!Editable && Shown >= 3)
            continue;

        PROPVARIANT Value = {};
        HRESULT hr = Store->GetValue(Key, &Value);
        bool Mixed = Value.vt == VT_ERROR && Value.scode == DISP_E_NOTACOLLECTION;
        CComHeapPtr<WCHAR> Label;
        Property->GetDisplayName(&Label);
        if (SUCCEEDED(hr) && Editable && Label && *Label &&
            (Mixed || Value.vt == VT_EMPTY || Value.vt == VT_LPWSTR) &&
            m_Fields.SetCount(m_Fields.GetCount() + 1))
        {
            DetailField &Field = m_Fields[m_Fields.GetCount() - 1];
            Field.Key = Key;
            Field.Name.Attach(Label.Detach());
            Field.Mixed = Mixed;
            if (Value.vt == VT_LPWSTR)
            {
                Field.Text.Attach(Value.pwszVal);
                PropVariantInit(&Value);
            }
        }
        else if (SUCCEEDED(hr) && Shown < 3 && Value.vt != VT_EMPTY && Value.vt != VT_NULL)
        {
            CComHeapPtr<WCHAR> Display;
            WCHAR Multiple[80] = {};
            if (Mixed)
                LoadStringW(_AtlBaseModule.GetModuleInstance(), IDS_PREVIEW_MULTIPLE, Multiple, _countof(Multiple));
            else
                Property->FormatForDisplay(Value, PDFF_DEFAULT, &Display);

            PCWSTR Formatted = Mixed ? Multiple : static_cast<PCWSTR>(Display);
            if (Formatted && *Formatted)
            {
                if (Shown)
                    StringCchCatW(Text, Capacity, L"     ");
                if (Label && *Label)
                {
                    StringCchCatW(Text, Capacity, Label);
                    StringCchCatW(Text, Capacity, L"  ");
                }
                StringCchCatW(Text, Capacity, Formatted);
                ++Shown;
            }
        }
        PropVariantClear(&Value);
    }
}

void
UpdateFolderPreview(
    _In_ DirectUI::Element *Pane,
    _In_opt_ IShellView *View,
    _In_ HWND Window,
    _In_ IFrameTaskManager *Tasks,
    _In_ CDetailsEditor *Editor)
{
    DirectUI::Element *Title = FindLayoutElement(Pane, L"Title");
    DirectUI::Element *Details = FindLayoutElement(Pane, L"Details");
    DirectUI::Element *Type = FindLayoutElement(Pane, L"Type");
    DirectUI::Element *Thumbnail = FindLayoutElement(Pane, L"PreviewThumbnail");
    if (!Title || !Details || !Thumbnail)
        return;

    CComPtr<IFolderView2> Folder;
    CComPtr<IShellItemArray> Items;
    CComPtr<IShellItem> Item;
    int Selected = 0, Total = 0;
    if (View && SUCCEEDED(View->QueryInterface(IID_IFolderView2, reinterpret_cast<void **>(&Folder))))
    {
        Folder->ItemCount(SVGIO_SELECTION, &Selected);
        Folder->ItemCount(SVGIO_ALLVIEW, &Total);
        if (SUCCEEDED(Folder->GetSelection(TRUE, &Items)) && Items && Selected <= 1)
            Items->GetItemAt(0, &Item);
    }

    if (Selected && Editor->IsEditing(Items))
        return;
    Editor->Clear(DirectUI::HWNDElement::FromHWND(Window));

    WCHAR Count[100] = {}, Format[80];
    CComHeapPtr<WCHAR> Name;
    if (Item)
        Item->GetDisplayName(SIGDN_NORMALDISPLAY, &Name);
    if (Selected != 1 && View)
    {
        UINT Id = Selected ? IDS_OBJECTS_SELECTED : IDS_OBJECTS;
        if (LoadStringW(_AtlBaseModule.GetModuleInstance(), Id, Format, _countof(Format)))
            StringCchPrintfW(Count, _countof(Count), Format, Selected ? Selected : Total);
    }

    Title->SetContentString(Name ? static_cast<PCWSTR>(Name) : Count);
    Details->SetContentString(Selected || !Name ? L"" : Count);
    Thumbnail->SetContentString(L"");
    if (Type)
        Type->SetContentString(L"");
    if (!Items)
        return;

    CComObject<CPreviewWork> *Work;
    if (FAILED(CComObject<CPreviewWork>::CreateInstance(&Work)))
        return;
    Work->AddRef();
    if (!FindLayoutElement(Pane, L"PropertyEditor"))
        Editor = NULL;
    if (SUCCEEDED(Work->Initialize(Window, Items, Selected != 0, Thumbnail, Editor)))
        Tasks->StartWorkItem(Work, PreviewTaskId, FRAME_WORK_REPLACE);
    Work->Release();
}
