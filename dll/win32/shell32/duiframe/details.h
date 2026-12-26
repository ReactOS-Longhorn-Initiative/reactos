/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Text properties in the folder details pane
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <atlcoll.h>

struct DetailField
{
    PROPERTYKEY Key;
    CComHeapPtr<WCHAR> Name;
    CComHeapPtr<WCHAR> Text;
    bool Mixed = false;
};

class CDetailsEditor
{
    HWND m_Dialog = NULL;
    CComPtr<IShellItemArray> m_Items;
    CAtlArray<DetailField> m_Fields;
    bool m_Loading = false;
    bool m_Changed = false;

    static INT_PTR CALLBACK DialogProc(
        _In_ HWND Window,
        _In_ UINT Message,
        _In_ WPARAM WParam,
        _In_ LPARAM LParam);

    void SelectField();
    void SetChanged(_In_ bool Changed);
    void Save();

public:
    bool Translate(_Inout_ MSG *Message);
    bool IsEditing(_In_opt_ IShellItemArray *Items);
    void Clear(_In_ DirectUI::HWNDElement *Root);
    void Arrange(_In_ DirectUI::HWNDElement *Root);
    void Show(
        _In_ DirectUI::HWNDElement *Root,
        _In_ IShellItemArray *Items,
        _Inout_ CAtlArray<DetailField> &Fields);
};
