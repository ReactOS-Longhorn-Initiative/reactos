/*
 * PROJECT:     ReactOS Shell
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     Shell view frame and layout class factories
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include "tasks.h"
#include "../shresdef.h"
#include <shlwapi.h>
#include <strsafe.h>

class CFolderLayout :
    public CComCoClass<CFolderLayout, &CLSID_CommonLayoutDefinition>,
    public CComObjectRootEx<CComSingleThreadModel>,
    public ICommonLayoutDefinition,
    public IFrameLayoutDefinition
{
    int m_Type = LAYOUTTYPE_LEGACYSHELLVIEW;

public:
    DECLARE_REGISTRY_RESOURCEID(IDR_COMMONLAYOUT)
    DECLARE_NOT_AGGREGATABLE(CFolderLayout)

    BEGIN_COM_MAP(CFolderLayout)
        COM_INTERFACE_ENTRY_IID(IID_ICommonLayoutDefinition, ICommonLayoutDefinition)
        COM_INTERFACE_ENTRY_IID(IID_IFrameLayoutDefinition, IFrameLayoutDefinition)
    END_COM_MAP()

    STDMETHOD(ChooseLayout)(_In_ int Type) override;
    STDMETHOD(GetLayoutDefinition)(_COM_Outptr_ IUnknown **Definition) override;
    STDMETHOD(GetPossibleRedirectTarget)(
        _In_ REFGUID Target,
        _Out_ int *Redirect,
        _Outptr_result_maybenull_ PIDLIST_ABSOLUTE *Pidl) override;
};

class CBrowserLayout :
    public CComCoClass<CBrowserLayout, &CLSID_CommonLayoutModifier>,
    public CComObjectRootEx<CComSingleThreadModel>,
    public ICommonLayoutModifier,
    public ILayoutModifier
{
    int m_Type = BROWSERLAYOUTTYPE_NONE;

public:
    DECLARE_REGISTRY_RESOURCEID(IDR_BROWSERLAYOUT)
    DECLARE_NOT_AGGREGATABLE(CBrowserLayout)

    BEGIN_COM_MAP(CBrowserLayout)
        COM_INTERFACE_ENTRY_IID(IID_ICommonLayoutModifier, ICommonLayoutModifier)
        COM_INTERFACE_ENTRY_IID(IID_ILayoutModifier, ILayoutModifier)
    END_COM_MAP()

    STDMETHOD(ChooseBrowserLayout)(_In_ int Type) override;
    STDMETHOD(AdjustLayout)(_In_ IUnknown *Folder, _COM_Outptr_ IUnknown **Result) override;
};

HRESULT
CreateLayoutStream(
    _In_ int Type,
    _In_ PCWSTR Markup,
    _COM_Outptr_ IUnknown **Definition);

HRESULT
ReadLayoutStream(
    _In_ IUnknown *Data,
    _Out_ int *Type,
    _Outptr_ PWSTR *Markup);

class CFrameContent;

struct FramePane
{
    PCWSTR VisibleKey;
    PCWSTR SizeKey;
    bool Visible;
    bool Enabled;
    int Size;
    HWND Grip;

    int Saved;
    bool Modified;

    void Resolve(_In_ EXPLORERPANESTATE Policy, _In_ bool Default);
    int Extent(_In_ int Available, _In_ int Default) const;
};

class CFolderFrame :
    public CComCoClass<CFolderFrame, &CLSID_DUIShellViewFrame>,
    public CComObjectRootEx<CComSingleThreadModel>,
    public IViewFrame,
    public IOleCommandTarget,
    public IFrameManager,
    public ISelectionStateCallback,
    public IObjectProvider,
    public IObjectWithSite
{
    CComPtr<IViewFrameHost> m_Host;
    CComPtr<CFrameTasks> m_Tasks;
    CComPtr<IShellView> m_View;
    CComPtr<IUnknown> m_Site;
    CComPtr<IPropertyBag> m_Settings;
    FramePane m_Details = { L"PreviewPaneSizer_Visible", L"PreviewPaneSizer_Size" };
    FramePane m_Preview = { L"ReadingPaneSizer_Visible", L"ReadingPaneSizer_Size" };
    HWND m_Window = NULL;
    HWND m_ViewWindow = NULL;
    HWND m_ViewParent = NULL;
    CFrameContent *m_Content = NULL;
    CComHeapPtr<WCHAR> m_Markup;
    int m_Type = LAYOUTTYPE_LEGACYSHELLVIEW;
    int m_Mode = VFM_NORMAL;
    UINT m_Activation = SVUIA_DEACTIVATE;
    bool m_Pending = false;
    bool m_Changing = false;

    static LRESULT CALLBACK WindowProc(
        _In_ HWND Window, _In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam);
    static LRESULT CALLBACK GripProc(
        _In_ HWND Window, _In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam);
    void PositionGrip(_Inout_ FramePane &Pane, _In_ const RECT &Bounds);
    int ReadPreference(_In_ PCWSTR Name, _In_ int Default);
    void WritePreference(_In_ PCWSTR Name, _In_ int Value);
    void LoadPanes();
    void UpdatePanes();
    FramePane *FindPane(_In_ DWORD Command);
    void Resize();
    void DetachView();
    void ClearLayout();
    HRESULT ResolveLayout(_In_ IFrameLayoutDefinition *Layout, _COM_Outptr_ IUnknown **Result);
    HRESULT ApplyLayout(_In_ IFrameLayoutDefinition *Layout);

public:
    DECLARE_REGISTRY_RESOURCEID(IDR_SHELLVIEWFRAME)
    DECLARE_NOT_AGGREGATABLE(CFolderFrame)

    BEGIN_COM_MAP(CFolderFrame)
        COM_INTERFACE_ENTRY_IID(IID_IViewFrame, IViewFrame)
        COM_INTERFACE_ENTRY_IID(IID_IOleCommandTarget, IOleCommandTarget)
        COM_INTERFACE_ENTRY_IID(IID_IFrameManager, IFrameManager)
        COM_INTERFACE_ENTRY_IID(IID_ISelectionStateCallback, ISelectionStateCallback)
        COM_INTERFACE_ENTRY_IID(IID_IObjectProvider, IObjectProvider)
        COM_INTERFACE_ENTRY_IID(IID_IObjectWithSite, IObjectWithSite)
    END_COM_MAP()

    void FinalRelease();

    STDMETHOD(QueryObject)(
        _In_ REFGUID ObjectId,
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override;
    STDMETHOD(QueryStatus)(
        _In_opt_ const GUID *Group,
        _In_ ULONG Count,
        _Inout_updates_(Count) OLECMD *Commands,
        _Inout_opt_ OLECMDTEXT *Text) override;
    STDMETHOD(Exec)(
        _In_opt_ const GUID *Group,
        _In_ DWORD Command,
        _In_ DWORD Options,
        _In_opt_ VARIANT *Input,
        _Out_opt_ VARIANT *Output) override;

    STDMETHOD(IsLayoutSupported)(_In_ IFrameLayoutDefinition *Layout) override;
    STDMETHOD(SetLayoutDefinition)(_In_opt_ IFrameLayoutDefinition *Layout) override;
    STDMETHOD(CreateFrameWindow)(
        _In_ IViewFrameHost *Host,
        _In_ const RECT *Bounds,
        _Out_ HWND *Window) override;
    STDMETHOD(DestroyFrameWindow)() override;
    STDMETHOD(SetShellView)(
        _In_opt_ IShellView *View,
        _In_opt_ HWND Window,
        _In_opt_ IUnknown *Site,
        _In_ DWORD Flags) override;
    STDMETHOD(UIActivateVF)(_In_ UINT State, _In_ int Reason) override;
    STDMETHOD(TranslateAcceleratorVF)(_Inout_ MSG *Message) override;
    STDMETHOD(TranslateAcceleratorGlobalVF)(_Inout_ MSG *Message) override;
    STDMETHOD(SetMode)(_In_ int Mode) override;
    STDMETHOD(GetLayoutType)(_Out_ int *Type) override;
    STDMETHOD(OnSelectionChanged)(_In_ int Type) override;
    STDMETHOD(GetShellView)(_COM_Outptr_ IShellView **View) override;
    /* Inline because shell32 and this library mangle WCHAR differently with MSVC */
    STDMETHOD(GetPersistStream)(
        _In_ int Scope,
        _In_ PCWSTR Module,
        _In_opt_ PCWSTR Name,
        _In_ DWORD Mode,
        _COM_Outptr_ IStream **Stream) override
    {
        if (!Stream)
            return E_POINTER;
        *Stream = NULL;
        if (!Module)
            return E_INVALIDARG;

        static const WCHAR Base[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Modules";
        WCHAR Key[MAX_PATH];
        HRESULT hr;
        if (Scope == 1)
            hr = StringCchPrintfW(Key, _countof(Key), L"%s\\PerExplorerSettings\\%d\\%s", Base, m_Type, Module);
        else if (Scope == 2)
            hr = StringCchPrintfW(Key, _countof(Key), L"%s\\GlobalSettings\\%s", Base, Module);
        else
            return E_FAIL;
        if (FAILED(hr))
            return hr;

        *Stream = SHOpenRegStream2W(HKEY_CURRENT_USER, Key, Name, Mode);
        return *Stream ? S_OK : E_FAIL;
    }
    STDMETHOD(SetSite)(_In_opt_ IUnknown *Site) override;
    STDMETHOD(GetSite)(_In_ REFIID Iid, _COM_Outptr_ void **Object) override;
};
