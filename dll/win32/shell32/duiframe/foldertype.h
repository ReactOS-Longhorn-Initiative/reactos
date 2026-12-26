/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Folder type and view settings interfaces for the shell browser
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <propsys.h>

EXTERN_C const GUID DECLSPEC_SELECTANY IID_IFolderTypeDescription =
    { 0xe2ba9629, 0xb18f, 0x4e3a, { 0xab, 0xa5, 0x42, 0xd8, 0x79, 0xe7, 0x9c, 0x80 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IFolderViewSettings =
    { 0xae8c987d, 0x8797, 0x4ed3, { 0xbe, 0x72, 0x2a, 0x47, 0xdd, 0x93, 0x8d, 0xb0 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_ITopViewDescription =
    { 0xfe812157, 0x522c, 0x46cb, { 0x8d, 0x53, 0x6e, 0xfe, 0x3d, 0xce, 0x2c, 0x46 } };

struct SHELLVIEWKEY
{
    GUID Folder;
    GUID View;
};

enum
{
    FLVM_UNSPECIFIED = -1,
    FLVM_DETAILS = 1,
    FLVM_TILES,
    FLVM_ICONS,
    FLVM_LIST,
    FLVM_CONTENT
};

struct IFolderTypeDescription : IUnknown
{
    STDMETHOD(GetParentFolderType)(_Out_ GUID *Parent) PURE;
    STDMETHOD(GetModifiedFolderType)(_In_ PCWSTR Modifier, _Out_ GUID *Type) PURE;
    STDMETHOD(GetExplorerCommandProvider)(_COM_Outptr_ IExplorerCommandProvider **Provider) PURE;
    STDMETHOD(GetCanonicalName)(_Outptr_ PWSTR *Name) PURE;
    STDMETHOD(GetPerceivedType)(_Out_ PERCEIVED *Type) PURE;
    STDMETHOD(GetTheme)(_Outptr_ PWSTR *Theme) PURE;
    STDMETHOD(GetLayout)(_Out_ int *Layout) PURE;
    STDMETHOD(GetClass)(_Outptr_ PWSTR *Name) PURE;
    STDMETHOD(GetHelpTopic)(_Outptr_ PWSTR *Topic) PURE;
    STDMETHOD(GetTopViewPersistence)(_Out_ int *Persistence) PURE;
    STDMETHOD(GetViewSettingsPersistence)(_Out_ int *Persistence) PURE;
    STDMETHOD(GetFolderTypeMode)(_Out_ int *Mode) PURE;
    STDMETHOD(GetMostRelevantPropertyList)(_In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetTopViewCount)(_Out_ UINT *Count) PURE;
    STDMETHOD(GetTopViewAt)(_In_ UINT Index, _In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetTopViewByID)(_In_ REFGUID Id, _In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetDefaultTopView)(_In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetDefaultTopViewID)(_Out_ GUID *Id) PURE;
    STDMETHOD(SetDefaultTopViewID)(_In_ REFGUID Id) PURE;
};

struct IFolderViewSettings : IUnknown
{
    STDMETHOD(GetColumnPropertyList)(_In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetGroupByProperty)(_Out_ PROPERTYKEY *Key, _Out_ BOOL *Ascending) PURE;
    STDMETHOD(GetViewMode)(_Out_ int *Mode) PURE;
    STDMETHOD(GetIconSize)(_Out_ UINT *Size) PURE;
    STDMETHOD(GetFolderFlags)(_Out_ FOLDERFLAGS *Mask, _Out_ FOLDERFLAGS *Flags) PURE;
    STDMETHOD(GetSortColumns)(
        _Out_writes_to_(Capacity, *Count) SORTCOLUMN *Columns,
        _In_ UINT Capacity,
        _Out_ UINT *Count) PURE;
    STDMETHOD(GetGroupSubsetCount)(_Out_ UINT *Count) PURE;
};

struct ITopViewDescription : IFolderViewSettings
{
    STDMETHOD(GetTopViewName)(_Outptr_ PWSTR *Name) PURE;
    STDMETHOD(GetTopViewID)(_Out_ GUID *Id) PURE;
    STDMETHOD(GetFolderType)(_Out_ GUID *Type) PURE;
    STDMETHOD(GetPersistenceBagName)(_Outptr_ PWSTR *Name) PURE;
    STDMETHOD(GetTopViewState)(_Out_ int *State) PURE;
    STDMETHOD(GetQueryType)(_Out_ int *Type) PURE;
    STDMETHOD(GetFilterConditions)(_In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetScope)(_In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetChildTopViewID)(_Out_ GUID *Id) PURE;
    STDMETHOD(GetStackByProperty)(_Out_ PROPERTYKEY *Key) PURE;
    STDMETHOD(SetStackByProperty)(_In_ REFPROPERTYKEY Key) PURE;
    STDMETHOD(GetCategorizerData)(_In_ REFIID Iid, _COM_Outptr_ void **Result) PURE;
    STDMETHOD(GetTopViewVersion)(_Out_ UINT *Version) PURE;
    STDMETHOD(SetTopViewVersion)(_In_ UINT Version) PURE;
    STDMETHOD(GetPrimaryProperty)(_Out_ PROPERTYKEY *Key) PURE;
    STDMETHOD(GetPrimarySettings)(_Out_ int *Settings) PURE;
    STDMETHOD(SetColumnPropertyList)(_In_opt_ IPropertyDescriptionList *List) PURE;
    STDMETHOD(SetGroupByProperty)(_In_ REFPROPERTYKEY Key, _In_ BOOL Ascending) PURE;
    STDMETHOD(SetViewMode)(_In_ int Mode) PURE;
    STDMETHOD(SetIconSize)(_In_ UINT Size) PURE;
    STDMETHOD(SetFolderFlags)(_In_ FOLDERFLAGS Mask, _In_ FOLDERFLAGS Flags) PURE;
    STDMETHOD(SetSortColumns)(_In_reads_(Count) const SORTCOLUMN *Columns, _In_ UINT Count) PURE;
    STDMETHOD(SetGroupSubsetCount)(_In_ UINT Count) PURE;
};

EXTERN_C HRESULT WINAPI
SHGetFolderTypeFromCanonicalName(
    _In_ PCWSTR Name,
    _Out_ GUID *Type);

EXTERN_C HRESULT WINAPI
SHGetFolderTypeDescription(
    _In_ REFGUID Type,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result);

EXTERN_C HRESULT WINAPI
SHGetTopViewDescription(
    _In_ const SHELLVIEWKEY *Key,
    _In_ REFIID Iid,
    _COM_Outptr_ void **Result);
