/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Edit the selected items' text properties
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <atlbase.h>
#include <atlcom.h>
#include <propsys.h>
#include <strsafe.h>
#include "../shresdef.h"
#define DIRECTUI_DELAYLOAD
#include <DirectUI.h>
#include "preview.h"
#include "details.h"

static HRESULT
WriteProperty(
    _In_ IShellItemArray *Items,
    _In_ REFPROPERTYKEY Key,
    _In_ PWSTR Text)
{
    DWORD Count;
    HRESULT hr = Items->GetCount(&Count);
    if (FAILED(hr) || !Count)
        return FAILED(hr) ? hr : E_INVALIDARG;

    CAtlArray<CComPtr<IPropertyStore>> Stores;
    if (!Stores.SetCount(Count))
        return E_OUTOFMEMORY;

    // Open all stores before making changes to a selection.
    for (DWORD i = 0; i < Count; ++i)
    {
        CComPtr<IShellItem> Item;
        CComPtr<IShellItem2> Extended;
        hr = Items->GetItemAt(i, &Item);
        if (SUCCEEDED(hr))
            hr = Item->QueryInterface(IID_IShellItem2, reinterpret_cast<void **>(&Extended));
        if (SUCCEEDED(hr))
            hr = Extended->GetPropertyStore(GPS_READWRITE, IID_IPropertyStore,
                                            reinterpret_cast<void **>(&Stores[i]));
        if (FAILED(hr))
            return hr;

        CComPtr<IPropertyStoreCapabilities> Caps;
        hr = Stores[i]->QueryInterface(IID_IPropertyStoreCapabilities, reinterpret_cast<void **>(&Caps));
        if (FAILED(hr) || Caps->IsPropertyWritable(Key) != S_OK)
            return STG_E_ACCESSDENIED;
    }

    PROPVARIANT Value = {};
    if (*Text)
    {
        Value.vt = VT_LPWSTR;
        Value.pwszVal = Text;
    }
    for (DWORD i = 0; i < Count; ++i)
    {
        hr = Stores[i]->SetValue(Key, Value);
        if (FAILED(hr))
            return hr;
    }
    for (DWORD i = 0; i < Count; ++i)
    {
        hr = Stores[i]->Commit();
        if (FAILED(hr))
            return hr;
    }
    return S_OK;
}

bool
CDetailsEditor::Translate(
    _Inout_ MSG *Message)
{
    if (!m_Dialog || Message->message != WM_KEYDOWN ||
        Message->hwnd != GetDlgItem(m_Dialog, IDC_PREVIEW_VALUE))
        return false;

    if (Message->wParam == VK_RETURN)
        Save();
    else if (Message->wParam == VK_ESCAPE)
        SelectField();
    else
        return false;
    return true;
}

bool
CDetailsEditor::IsEditing(
    _In_opt_ IShellItemArray *Items)
{
    DWORD Current, Previous;
    if (!m_Changed || !Items || !m_Items || FAILED(Items->GetCount(&Current)) ||
        FAILED(m_Items->GetCount(&Previous)) || Current != Previous)
        return false;

    for (DWORD i = 0; i < Current; ++i)
    {
        CComPtr<IShellItem> First, Second;
        int Order;
        if (FAILED(Items->GetItemAt(i, &First)) || FAILED(m_Items->GetItemAt(i, &Second)) ||
            FAILED(First->Compare(Second, SICHINT_CANONICAL, &Order)) || Order)
            return false;
    }
    return true;
}

void
CDetailsEditor::SetChanged(
    _In_ bool Changed)
{
    static const int Buttons[] = { IDOK, IDCANCEL };

    m_Changed = Changed;
    EnableWindow(GetDlgItem(m_Dialog, IDC_PREVIEW_PROPERTY), !Changed);
    for (int Id : Buttons)
    {
        HWND Button = GetDlgItem(m_Dialog, Id);
        EnableWindow(Button, Changed);
        ShowWindow(Button, Changed ? SW_SHOWNA : SW_HIDE);
    }
}

void CDetailsEditor::SelectField()
{
    UINT Index = SendDlgItemMessageW(m_Dialog, IDC_PREVIEW_PROPERTY, CB_GETCURSEL, 0, 0);
    if (Index >= m_Fields.GetCount())
        return;

    DetailField &Field = m_Fields[Index];
    m_Loading = true;
    HWND Edit = GetDlgItem(m_Dialog, IDC_PREVIEW_VALUE);
    SetWindowTextW(Edit, Field.Text ? static_cast<PCWSTR>(Field.Text) : L"");
    m_Loading = false;
    SetChanged(false);
}

void CDetailsEditor::Save()
{
    UINT Index = SendDlgItemMessageW(m_Dialog, IDC_PREVIEW_PROPERTY, CB_GETCURSEL, 0, 0);
    if (!m_Changed || Index >= m_Fields.GetCount())
        return;

    HWND Edit = GetDlgItem(m_Dialog, IDC_PREVIEW_VALUE);
    UINT Length = GetWindowTextLengthW(Edit) + 1;
    CComHeapPtr<WCHAR> Text;
    if (!Text.Allocate(Length))
        return;

    if (!GetWindowTextW(Edit, Text, Length) && Length != 1)
        return;
    CComPtr<IShellItemArray> Items = m_Items;
    PROPERTYKEY Key = m_Fields[Index].Key;
    HWND Dialog = m_Dialog;
    HRESULT hr = WriteProperty(Items, Key, Text);
    if (!IsWindow(Dialog) || reinterpret_cast<CDetailsEditor *>(GetWindowLongPtrW(Dialog, DWLP_USER)) != this ||
        Items != m_Items)
        return;

    if (FAILED(hr))
    {
        WCHAR Error[200] = {};
        LoadStringW(_AtlBaseModule.GetModuleInstance(), IDS_PREVIEW_SAVE_FAILED, Error, _countof(Error));
        MessageBoxW(m_Dialog, Error, m_Fields[Index].Name, MB_OK | MB_ICONERROR);
        return;
    }

    m_Fields[Index].Text.Free();
    m_Fields[Index].Text.Attach(Text.Detach());
    if (m_Fields[Index].Mixed)
    {
        m_Fields[Index].Mixed = false;
        HWND List = GetDlgItem(m_Dialog, IDC_PREVIEW_PROPERTY);
        SendMessageW(List, CB_DELETESTRING, Index, 0);
        SendMessageW(List, CB_INSERTSTRING, Index, reinterpret_cast<LPARAM>(static_cast<PWSTR>(m_Fields[Index].Name)));
        SendMessageW(List, CB_SETCURSEL, Index, 0);
    }
    SelectField();
    SetFocus(Edit);
}

INT_PTR
CALLBACK
CDetailsEditor::DialogProc(
    _In_ HWND Window,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam)
{
    if (Message == WM_CTLCOLORDLG)
    {
        SetDCBrushColor(reinterpret_cast<HDC>(WParam), RGB(235, 244, 252));
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    if (Message == WM_INITDIALOG)
    {
        SetWindowLongPtrW(Window, DWLP_USER, LParam);
        return FALSE;
    }

    CDetailsEditor *Editor = reinterpret_cast<CDetailsEditor *>(GetWindowLongPtrW(Window, DWLP_USER));
    if (!Editor || Message != WM_COMMAND)
        return FALSE;

    switch (LOWORD(WParam))
    {
        case IDC_PREVIEW_PROPERTY:
            if (HIWORD(WParam) == CBN_SELCHANGE)
                Editor->SelectField();
            break;
        case IDC_PREVIEW_VALUE:
            if (HIWORD(WParam) == EN_CHANGE && !Editor->m_Loading)
                Editor->SetChanged(true);
            break;
        case IDOK:
            Editor->Save();
            break;
        case IDCANCEL:
            Editor->SelectField();
            SetFocus(GetDlgItem(Window, IDC_PREVIEW_VALUE));
            break;
        default:
            return FALSE;
    }
    return TRUE;
}

void
CDetailsEditor::Clear(
    _In_ DirectUI::HWNDElement *Root)
{
    if (!m_Dialog)
        return;

    DestroyWindow(m_Dialog);
    m_Dialog = NULL;
    m_Items.Release();
    m_Changed = false;
    m_Fields.SetCount(0);
    DirectUI::Element *Slot = FindLayoutElement(Root, L"PropertyEditor");
    if (Slot)
    {
        Slot->SetVisible(false);
        Slot->SetLayoutPos(ROSUI_LP_NONE);
        RECT Bounds;
        GetClientRect(Root->GetHWND(), &Bounds);
        Root->PerformLayout(Bounds.right, Bounds.bottom);
    }
}

void
CDetailsEditor::Arrange(
    _In_ DirectUI::HWNDElement *Root)
{
    if (!m_Dialog)
        return;

    DirectUI::Element *Slot = FindLayoutElement(Root, L"PropertyEditor");
    RECT Area, Size;
    if (!Slot || FAILED(Slot->GetRootRelativeBounds(&Area)) || !GetWindowRect(m_Dialog, &Size))
        return;

    int Height = Size.bottom - Size.top;
    int Width = Size.right - Size.left;
    if (Area.right - Area.left < Width || Area.bottom - Area.top < Height)
    {
        ShowWindow(m_Dialog, SW_HIDE);
        return;
    }

    int Top = Area.top + (Area.bottom - Area.top - Height) / 2;
    SetWindowPos(m_Dialog, HWND_TOP, Area.left, Top, Width, Height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void
CDetailsEditor::Show(
    _In_ DirectUI::HWNDElement *Root,
    _In_ IShellItemArray *Items,
    _Inout_ CAtlArray<DetailField> &Fields)
{
    if (!Fields.GetCount())
        return;

    DirectUI::Element *Slot = FindLayoutElement(Root, L"PropertyEditor");
    if (!Slot || !m_Fields.SetCount(Fields.GetCount()))
        return;

    HWND Parent = Root->GetHWND();
    m_Dialog = CreateDialogParamW(_AtlBaseModule.GetModuleInstance(), MAKEINTRESOURCEW(IDD_PREVIEW_PROPERTIES),
                                  Parent, DialogProc, reinterpret_cast<LPARAM>(this));
    if (!m_Dialog)
    {
        m_Fields.SetCount(0);
        return;
    }

    m_Items = Items;
    for (UINT i = 0; i < Fields.GetCount(); ++i)
    {
        DetailField &Field = m_Fields[i];
        Field.Key = Fields[i].Key;
        Field.Mixed = Fields[i].Mixed;
        Field.Name.Attach(Fields[i].Name.Detach());
        Field.Text.Attach(Fields[i].Text.Detach());
        WCHAR Caption[260];
        PCWSTR Name = Field.Name;
        if (Field.Mixed)
        {
            WCHAR Multiple[80];
            if (LoadStringW(_AtlBaseModule.GetModuleInstance(), IDS_PREVIEW_MULTIPLE, Multiple, _countof(Multiple)) &&
                SUCCEEDED(StringCchPrintfW(Caption, _countof(Caption), L"%s (%s)", Name, Multiple)))
                Name = Caption;
        }
        SendDlgItemMessageW(m_Dialog, IDC_PREVIEW_PROPERTY, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Name));
    }
    SendDlgItemMessageW(m_Dialog, IDC_PREVIEW_PROPERTY, CB_SETCURSEL, 0, 0);
    SelectField();

    RECT Size;
    GetWindowRect(m_Dialog, &Size);
    Slot->SetWidth(Size.right - Size.left);
    Slot->SetLayoutPos(ROSUI_LP_RIGHT);
    Slot->SetVisible(true);
    GetClientRect(Parent, &Size);
    Root->PerformLayout(Size.right, Size.bottom);
    Arrange(Root);
}
