/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Property sheet page hosting ReactUI content
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/* HPROPSHEETPAGE points to this; declared globally as in the Windows SDK */
struct _PSP;

namespace DirectUI
{

/* FIXME: vtable order of GetPageRCID through OnWizNext is not confirmed */
class UILIB_API TaskPage
    : public IElementListener
    , public IXProviderCP
{
public:
    TaskPage(_In_ const TaskPage& Other);
    TaskPage();
    virtual ~TaskPage();
    TaskPage& operator=(_In_ const TaskPage& Other);
    operator struct _PSP*();

    HRESULT DUICreatePropertySheetPage(_In_ HINSTANCE Instance);
    HWND GetParentHWND();

protected:
    Element* GetElement();
    LRESULT PropSheet_SendMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam);

    /* IElementListener */
    virtual void OnListenerAttach(_In_ Element* Source);
    virtual void OnListenerDetach(_In_ Element* Source);
    virtual bool OnListenedPropertyChanging(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                            _In_ int IndexKind, _In_ Value* OldValue,
                                            _In_ Value* NewValue);
    virtual void OnListenedPropertyChanged(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                           _In_ int IndexKind, _In_ Value* OldValue,
                                           _In_ Value* NewValue);
    virtual void OnListenedEvent(_In_ Element* Source, _In_ Event* EventData);
    virtual void OnListenedInput(_In_ Element* Source, _In_ InputEvent* Input);

    virtual HRESULT LoadParser(_Outptr_ DUIXmlParser** Parser);
    virtual HRESULT LoadPage(_In_ HWNDElement* HostElement, _In_ HINSTANCE Instance,
                             _Outptr_ Element** Result, _Outptr_opt_ DUIXmlParser** Parser);
    virtual UINT GetPageRCID();
    virtual LPCWSTR GetPageResID();
    virtual void InitPropSheetPage(_Inout_ PROPSHEETPAGEW* SheetPage);

    virtual LRESULT OnKillActive();
    virtual LRESULT OnQueryCancel();
    virtual Element* OnQueryInitialFocus();
    virtual LRESULT OnReset();
    virtual LRESULT OnSetActive();
    virtual LRESULT OnWizBack();
    virtual LRESULT OnWizFinish();
    virtual LRESULT OnWizNext();
    virtual bool OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                           _Out_ LRESULT* Result);

private:
    static LRESULT WINAPI StaticXHostSubclassProc(_In_ HWND Window, _In_ UINT Message,
                                                  _In_ WPARAM WParam, _In_ LPARAM LParam);
    static void WINAPI StaticXmlParserError(_In_z_ LPCWSTR Error, _In_opt_z_ LPCWSTR Token,
                                            _In_ int Line, _In_opt_ void* Context);

    void FreeComCtl32();
    int OnWndMsg(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam, _Out_ LRESULT* Result);
    HRESULT LoadComCtl32();
    HRESULT LoadPage(_Outptr_ Element** Result, _In_ Element* Parent,
                     _Outptr_opt_ DUIXmlParser** Parser);

    /* IXProviderCP */
    virtual HRESULT CreateDUICP(_In_ HWNDElement* HostElement, _In_ HWND ParentWindow,
                                _In_ HWND HostWindow, _Outptr_ Element** Result,
                                _Outptr_opt_ DUIXmlParser** Parser);
    virtual HRESULT CreateParserCP(_Outptr_ DUIXmlParser** Parser);
    virtual void DestroyCP();
};

} // namespace DirectUI
