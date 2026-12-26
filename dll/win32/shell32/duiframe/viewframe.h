/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     View frame interfaces used by the shell browser
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

EXTERN_C const GUID DECLSPEC_SELECTANY CLSID_DUIShellViewFrame =
    { 0xbde9ee7c, 0x329f, 0x4fcf, { 0xba, 0x7a, 0xf8, 0xc6, 0xe9, 0xb4, 0x57, 0x9d } };
EXTERN_C const GUID DECLSPEC_SELECTANY CLSID_CommonLayoutDefinition =
    { 0xc206f324, 0xbb45, 0x4765, { 0x93, 0xff, 0x3b, 0xca, 0x73, 0x06, 0xff, 0x2e } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_ICommonLayoutDefinition =
    { 0xd72ff553, 0xae8f, 0x4dae, { 0x9e, 0xe8, 0x83, 0x3a, 0x9e, 0x02, 0x5c, 0xb0 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IFrameLayoutDefinition =
    { 0x176c11b1, 0x4302, 0x4164, { 0x84, 0x30, 0xd5, 0xa9, 0xf0, 0xee, 0xac, 0xdb } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_ILayoutType =
    { 0x50f4aa22, 0x3684, 0x4837, { 0xab, 0x29, 0x94, 0x85, 0xf6, 0x97, 0xa0, 0xd1 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IFrameManager =
    { 0x31e4fa78, 0x02b4, 0x419f, { 0x94, 0x30, 0x7b, 0x75, 0x85, 0x23, 0x7c, 0x77 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IViewFrameHost =
    { 0xd3b1caf5, 0xec4f, 0x4b2e, { 0xbc, 0xb0, 0x60, 0xd7, 0x15, 0xc9, 0x3c, 0xb2 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IViewFrame =
    { 0x12e418eb, 0x5c72, 0x4b3e, { 0xbf, 0x6b, 0x7c, 0xf6, 0xae, 0xe4, 0xa1, 0xe5 } };

EXTERN_C const GUID DECLSPEC_SELECTANY CLSID_CommonLayoutModifier =
    { 0x08d5bfbf, 0xfbca, 0x4322, { 0x9f, 0x70, 0xca, 0x9f, 0x66, 0xf8, 0xed, 0x6a } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_ICommonLayoutModifier =
    { 0xd783f427, 0x3c66, 0x4cff, { 0x87, 0xb6, 0xb0, 0xdb, 0x23, 0x05, 0x73, 0x6c } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_ILayoutModifier =
    { 0x90b4135a, 0x95ba, 0x46ea, { 0x8c, 0xaa, 0xe0, 0x5b, 0x45, 0xcd, 0x80, 0x1e } };

enum
{
    BROWSERLAYOUTTYPE_NONE = 0,
    BROWSERLAYOUTTYPE_NORMAL = 1
};

enum
{
    LAYOUTTYPE_LEGACYSHELLVIEW = 0,
    LAYOUTTYPE_NORMAL = 1,
    LAYOUTTYPE_SEARCHPAGE = 2,
    LAYOUTTYPE_PHOTO = 5,
    LAYOUTTYPE_MUSIC = 6,
    LAYOUTTYPE_DOCUMENTS = 7,
    LAYOUTTYPE_NOPREVIEW = 9,
    LAYOUTTYPE_COMPUTER = 11
};

enum
{
    SVF_NORMAL = 0,
    SVF_SKIPLAYOUTUPDATE = 1
};

enum
{
    FRAMECMD_DETAILS = 1,
    FRAMECMD_PREVIEW
};

enum
{
    VFM_NORMAL = 0,
    VFM_SUPPRESSTEMPLATECHANGES = 1,
    VFM_HOSTEDINDIALOG = 2
};

struct ICommonLayoutDefinition : IUnknown
{
    STDMETHOD(ChooseLayout)(_In_ int Type) PURE;
};

struct IFrameLayoutDefinition : IUnknown
{
    STDMETHOD(GetLayoutDefinition)(_COM_Outptr_ IUnknown **Definition) PURE;
    STDMETHOD(GetPossibleRedirectTarget)(
        _In_ REFGUID Target,
        _Out_ int *Redirect,
        _Outptr_result_maybenull_ PIDLIST_ABSOLUTE *Pidl) PURE;
};

struct ICommonLayoutModifier : IUnknown
{
    STDMETHOD(ChooseBrowserLayout)(_In_ int Type) PURE;
};

struct ILayoutModifier : IUnknown
{
    STDMETHOD(AdjustLayout)(_In_ IUnknown *Folder, _COM_Outptr_ IUnknown **Result) PURE;
};

struct ILayoutType : IUnknown
{
    STDMETHOD(GetLayoutType)(_Out_ int *Type) PURE;
};

EXTERN_C const GUID DECLSPEC_SELECTANY IID_IObjectProvider =
    { 0xa6087428, 0x3be3, 0x4d73, { 0xb3, 0x08, 0x7c, 0x04, 0xa5, 0x40, 0xbf, 0x1a } };
EXTERN_C const GUID DECLSPEC_SELECTANY OID_FrameTaskManager =
    { 0xd7128ebe, 0xee7d, 0x4cbc, { 0x88, 0x6d, 0x66, 0x96, 0x53, 0x25, 0x05, 0x4c } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IFrameTaskManager =
    { 0x35bd3360, 0x1b35, 0x4927, { 0xba, 0xe4, 0xb1, 0x0e, 0x70, 0xd9, 0x9e, 0xff } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_IFrameWorkItem =
    { 0x7c32fa17, 0x30a4, 0x42d5, { 0xb7, 0xda, 0xff, 0xe8, 0xfc, 0xfc, 0xce, 0x45 } };

struct IObjectProvider : IUnknown
{
    STDMETHOD(QueryObject)(
        _In_ REFGUID ObjectId,
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) PURE;
};

struct IFrameWorkItem : IUnknown
{
    STDMETHOD(DoWork)() PURE;
    STDMETHOD(SetDispatchable)(_In_ BOOL Dispatchable) PURE;
    STDMETHOD(GetDispatchable)(_Out_ BOOL *Dispatchable) PURE;
    STDMETHOD(Dispatch)() PURE;
};

enum
{
    FRAME_WORK_REPLACE = 1
};

struct IFrameTaskManager : IUnknown
{
    STDMETHOD(StartWorkItem)(
        _In_ IFrameWorkItem *Item,
        _In_ REFCLSID TaskId,
        _In_ int Flags) PURE;
    STDMETHOD(DispatchCompletedWorkItems)() PURE;
    STDMETHOD(CancelAllWorkItems)() PURE;
};

struct IFrameManager : ILayoutType
{
    STDMETHOD(GetShellView)(_COM_Outptr_ IShellView **View) PURE;
    STDMETHOD(GetPersistStream)(
        _In_ int Scope,
        _In_ PCWSTR Module,
        _In_opt_ PCWSTR Name,
        _In_ DWORD Mode,
        _COM_Outptr_ IStream **Stream) PURE;
};

EXTERN_C const GUID DECLSPEC_SELECTANY IID_ISelectionStateCallback =
    { 0xd63e7c88, 0xbeda, 0x4ae7, { 0xaa, 0xf0, 0x54, 0x1a, 0x33, 0xcb, 0x13, 0x43 } };

enum { SELECTIONTYPE_NOTIFICATION = 9 };

struct ISelectionStateCallback : IUnknown
{
    STDMETHOD(OnSelectionChanged)(_In_ int Type) PURE;
};

struct IViewFrame;

struct IViewFrameHost : IOleWindow
{
    STDMETHOD(GetViewFrame)(_COM_Outptr_ IViewFrame **Frame) PURE;
    STDMETHOD(RefreshViewFrame)() PURE;
};

struct IViewFrame : IUnknown
{
    STDMETHOD(IsLayoutSupported)(_In_ IFrameLayoutDefinition *Layout) PURE;
    STDMETHOD(SetLayoutDefinition)(_In_opt_ IFrameLayoutDefinition *Layout) PURE;
    STDMETHOD(CreateFrameWindow)(
        _In_ IViewFrameHost *Host,
        _In_ const RECT *Bounds,
        _Out_ HWND *Window) PURE;
    STDMETHOD(DestroyFrameWindow)() PURE;
    STDMETHOD(SetShellView)(
        _In_opt_ IShellView *View,
        _In_opt_ HWND Window,
        _In_opt_ IUnknown *Site,
        _In_ DWORD Flags) PURE;
    STDMETHOD(UIActivateVF)(_In_ UINT State, _In_ int Reason) PURE;
    STDMETHOD(TranslateAcceleratorVF)(_Inout_ MSG *Message) PURE;
    STDMETHOD(TranslateAcceleratorGlobalVF)(_Inout_ MSG *Message) PURE;
    STDMETHOD(SetMode)(_In_ int Mode) PURE;
};
