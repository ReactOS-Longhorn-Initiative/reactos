/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tree view common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#ifndef TVN_ITEMCHANGINGW
/* Older commctrl.h headers lack this Vista structure; the tag name is part of exported names */
typedef struct tagTVITEMCHANGE
{
    NMHDR hdr;
    UINT uChanged;
    HTREEITEM hItem;
    UINT uStateNew;
    UINT uStateOld;
    LPARAM lParam;
} NMTVITEMCHANGE;
#endif

namespace DirectUI
{

class UILIB_API CCTreeView : public CCBase
{
public:
    CCTreeView(_In_ const CCTreeView& Other);
    CCTreeView(_In_ DWORD TreeStyle = 0);
    virtual ~CCTreeView();
    CCTreeView& operator=(_In_ const CCTreeView& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    /* Top-level const on the handles is part of the exported signatures */
    HTREEITEM InsertItem(_In_z_ LPWSTR Text, _In_ UINT State, _In_opt_ const HTREEITEM ParentItem,
                         _In_opt_ const HTREEITEM InsertAfter);
    HTREEITEM InsertItem(_In_ const TVINSERTSTRUCTW* InsertStruct);
    UINT GetItemState(_In_ const HTREEITEM Item);
    DWORD GetStyle();
    void SetItemState(_In_ HTREEITEM Item, _In_ UINT State);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual bool OnNotify(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                          _Out_ LRESULT* Result);
    DWORD SetStyle(_In_ DWORD Style);

protected:
    virtual HRESULT _OnGetInfoTip(_In_ const NMTVGETINFOTIPW* InfoTip);
    virtual HRESULT _OnItemChanged(_In_ const NMTVITEMCHANGE* ItemChange);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
