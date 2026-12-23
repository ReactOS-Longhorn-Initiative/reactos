/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     MSAA accessibility objects for elements and hosted windows
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API DuiAccessible
    : public IAccessible
    , public IEnumVARIANT
    , public IOleWindow
    , public IAccIdentity
    , public IServiceProvider
{
public:
    DuiAccessible();
    DuiAccessible(_In_ const DuiAccessible& Other) = delete;
    DuiAccessible& operator=(_In_ const DuiAccessible& Other) = delete;

    virtual ~DuiAccessible();

    void Initialize(_In_ Element* Target);
    static HRESULT WINAPI Create(_In_ Element* Target, _Outptr_ DuiAccessible** Accessible);
    static Element* WINAPI GetAccessibleParent(_In_ Element* Target);
    static HRESULT WINAPI AccNavigate(_In_ Element* Start, _In_ long Direction,
                                      _Outptr_result_maybenull_ Element** Found);

    virtual HRESULT Disconnect();

    /* IUnknown */
    virtual HRESULT WINAPI QueryInterface(_In_ REFIID Riid, _Outptr_ void** Object);
    virtual ULONG WINAPI AddRef();
    virtual ULONG WINAPI Release();

    /* IDispatch */
    virtual HRESULT WINAPI GetTypeInfoCount(_Out_ UINT* Count);
    virtual HRESULT WINAPI GetTypeInfo(_In_ UINT Index, _In_ LCID Locale,
                                       _Outptr_ ITypeInfo** TypeInfo);
    virtual HRESULT WINAPI GetIDsOfNames(_In_ REFIID Riid, _In_reads_(NameCount) LPOLESTR* Names,
                                         _In_ UINT NameCount, _In_ LCID Locale,
                                         _Out_writes_(NameCount) DISPID* DispIds);
    virtual HRESULT WINAPI Invoke(_In_ DISPID DispId, _In_ REFIID Riid, _In_ LCID Locale,
                                  _In_ WORD Flags, _In_ DISPPARAMS* Params,
                                  _Out_opt_ VARIANT* Result, _Out_opt_ EXCEPINFO* ExceptionInfo,
                                  _Out_opt_ UINT* ArgumentError);

    /* IAccIdentity */
    virtual HRESULT WINAPI GetIdentityString(_In_ DWORD ChildId, _Outptr_ BYTE** IdentityString,
                                             _Out_ DWORD* IdentityLength);

    /* IAccessible */
    virtual HRESULT WINAPI get_accParent(_Outptr_result_maybenull_ IDispatch** Parent);
    virtual HRESULT WINAPI get_accChildCount(_Out_ long* Count);
    virtual HRESULT WINAPI get_accChild(_In_ VARIANT Child,
                                        _Outptr_result_maybenull_ IDispatch** Dispatch);
    virtual HRESULT WINAPI get_accName(_In_ VARIANT Child, _Out_ BSTR* Name);
    virtual HRESULT WINAPI get_accValue(_In_ VARIANT Child, _Out_ BSTR* ValueText);
    virtual HRESULT WINAPI get_accDescription(_In_ VARIANT Child, _Out_ BSTR* Description);
    virtual HRESULT WINAPI get_accRole(_In_ VARIANT Child, _Out_ VARIANT* Role);
    virtual HRESULT WINAPI get_accState(_In_ VARIANT Child, _Out_ VARIANT* State);
    virtual HRESULT WINAPI get_accHelp(_In_ VARIANT Child, _Out_ BSTR* Help);
    virtual HRESULT WINAPI get_accHelpTopic(_Out_ BSTR* HelpFile, _In_ VARIANT Child,
                                            _Out_ long* TopicId);
    virtual HRESULT WINAPI get_accKeyboardShortcut(_In_ VARIANT Child, _Out_ BSTR* Shortcut);
    virtual HRESULT WINAPI get_accFocus(_Out_ VARIANT* Child);
    virtual HRESULT WINAPI get_accSelection(_Out_ VARIANT* Children);
    virtual HRESULT WINAPI get_accDefaultAction(_In_ VARIANT Child, _Out_ BSTR* Action);

    virtual HRESULT WINAPI accSelect(_In_ long SelectFlags, _In_ VARIANT Child);
    virtual HRESULT WINAPI accLocation(_Out_ long* Left, _Out_ long* Top, _Out_ long* Width,
                                       _Out_ long* Height, _In_ VARIANT Child);
    virtual HRESULT WINAPI accNavigate(_In_ long Direction, _In_ VARIANT Start,
                                       _Out_ VARIANT* End);
    virtual HRESULT WINAPI accHitTest(_In_ long X, _In_ long Y, _Out_ VARIANT* Child);
    virtual HRESULT WINAPI accDoDefaultAction(_In_ VARIANT Child);

    virtual HRESULT WINAPI put_accName(_In_ VARIANT Child, _In_ BSTR Name);
    virtual HRESULT WINAPI put_accValue(_In_ VARIANT Child, _In_ BSTR ValueText);

    /* IEnumVARIANT */
    virtual HRESULT WINAPI Clone(_Outptr_ IEnumVARIANT** Enum);
    virtual HRESULT WINAPI Next(_In_ unsigned long Count, _Out_writes_(Count) VARIANT* Items,
                                _Out_opt_ unsigned long* Fetched);
    virtual HRESULT WINAPI Reset();
    virtual HRESULT WINAPI Skip(_In_ unsigned long Count);

    /* IOleWindow */
    virtual HRESULT WINAPI GetWindow(_Out_ HWND* Window);
    virtual HRESULT WINAPI ContextSensitiveHelp(_In_ BOOL EnterMode);

    /* IServiceProvider */
    virtual HRESULT WINAPI QueryService(_In_ REFGUID Service, _In_ REFIID Riid,
                                        _Outptr_ void** Object);

protected:
    long GetAccName(_In_ VARIANT Child, _In_ int AllowContent, _Outptr_ unsigned short** Name);
    long GetAccNameFromContent(_Outptr_ unsigned short** Name);
    long GetDispatchFromElement(_In_ Element* Target, _Outptr_ IDispatch** Dispatch);
};

class UILIB_API HWNDHostAccessible : public DuiAccessible
{
public:
    HWNDHostAccessible();
    virtual ~HWNDHostAccessible();

    long Initialize(_In_ Element* Target, _In_ IAccessible* Inner);
    static HRESULT WINAPI Create(_In_ Element* Target, _In_ IAccessible* Inner,
                                 _Outptr_ DuiAccessible** Accessible);

    /* IAccIdentity */
    virtual HRESULT WINAPI GetIdentityString(_In_ unsigned long ChildId,
                                             _Outptr_ unsigned char** IdentityString,
                                             _Out_ unsigned long* IdentityLength);

    virtual HRESULT WINAPI Clone(_Outptr_ IEnumVARIANT** Enum);
    virtual HRESULT WINAPI ContextSensitiveHelp(_In_ int EnterMode);
    virtual HRESULT Disconnect();
    virtual HRESULT WINAPI GetWindow(_Out_ HWND* Window);
    virtual HRESULT WINAPI Next(_In_ unsigned long Count, _Out_writes_(Count) VARIANT* Items,
                                _Out_opt_ unsigned long* Fetched);
    virtual HRESULT WINAPI QueryInterface(_In_ const IID& Riid, _Outptr_ void** Object);
    virtual HRESULT WINAPI QueryService(_In_ const IID& Service, _In_ const IID& Riid,
                                        _Outptr_ void** Object);
    virtual HRESULT WINAPI Reset();
    virtual HRESULT WINAPI Skip(_In_ unsigned long Count);
    virtual HRESULT WINAPI accDoDefaultAction(_In_ VARIANT Child);
    virtual HRESULT WINAPI accHitTest(_In_ long X, _In_ long Y, _Out_ VARIANT* Child);
    virtual HRESULT WINAPI accLocation(_Out_ long* Left, _Out_ long* Top, _Out_ long* Width,
                                       _Out_ long* Height, _In_ VARIANT Child);
    virtual HRESULT WINAPI accNavigate(_In_ long Direction, _In_ VARIANT Start,
                                       _Out_ VARIANT* End);
    virtual HRESULT WINAPI accSelect(_In_ long SelectFlags, _In_ VARIANT Child);

    /* IAccessible */
    virtual HRESULT WINAPI get_accChild(_In_ VARIANT Child,
                                        _Outptr_result_maybenull_ IDispatch** Dispatch);
    virtual HRESULT WINAPI get_accChildCount(_Out_ long* Count);
    virtual HRESULT WINAPI get_accDefaultAction(_In_ VARIANT Child, _Out_ BSTR* Action);
    virtual HRESULT WINAPI get_accDescription(_In_ VARIANT Child, _Out_ BSTR* Description);
    virtual HRESULT WINAPI get_accFocus(_Out_ VARIANT* Child);
    virtual HRESULT WINAPI get_accHelp(_In_ VARIANT Child, _Out_ BSTR* Help);
    virtual HRESULT WINAPI get_accHelpTopic(_Out_ BSTR* HelpFile, _In_ VARIANT Child,
                                            _Out_ long* TopicId);
    virtual HRESULT WINAPI get_accKeyboardShortcut(_In_ VARIANT Child, _Out_ BSTR* Shortcut);
    virtual HRESULT WINAPI get_accName(_In_ VARIANT Child, _Out_ BSTR* Name);
    virtual HRESULT WINAPI get_accParent(_Outptr_result_maybenull_ IDispatch** Parent);
    virtual HRESULT WINAPI get_accRole(_In_ VARIANT Child, _Out_ VARIANT* Role);
    virtual HRESULT WINAPI get_accSelection(_Out_ VARIANT* Children);
    virtual HRESULT WINAPI get_accState(_In_ VARIANT Child, _Out_ VARIANT* State);
    virtual HRESULT WINAPI get_accValue(_In_ VARIANT Child, _Out_ BSTR* ValueText);
    virtual HRESULT WINAPI put_accName(_In_ VARIANT Child, _In_ BSTR Name);
    virtual HRESULT WINAPI put_accValue(_In_ VARIANT Child, _In_ BSTR ValueText);
};

class UILIB_API HWNDHostClientAccessible : public HWNDHostAccessible
{
public:
    HWNDHostClientAccessible();
    HWNDHostClientAccessible(_In_ const HWNDHostClientAccessible& Other) = delete;
    HWNDHostClientAccessible& operator=(_In_ const HWNDHostClientAccessible& Other) = delete;

    virtual ~HWNDHostClientAccessible();

    static HRESULT WINAPI Create(_In_ Element* Target, _In_ IAccessible* Inner,
                                 _Outptr_ DuiAccessible** Accessible);
    virtual HRESULT WINAPI accNavigate(_In_ long Direction, _In_ VARIANT Start,
                                       _Out_ LPVARIANT End);
    virtual HRESULT WINAPI get_accParent(_Outptr_result_maybenull_ IDispatch** Parent);
    virtual HRESULT WINAPI get_accRole(_In_ VARIANT Child, _Out_ VARIANT* Role);
};

class UILIB_API HWNDElementAccessible : DuiAccessible
{
public:
    HWNDElementAccessible();
    virtual ~HWNDElementAccessible();

    long Initialize(_In_ class HWNDElement* Target);
    static HRESULT WINAPI Create(_In_ class HWNDElement* Target,
                                 _Outptr_ class DuiAccessible** Accessible);

    virtual HRESULT Disconnect();
    virtual HRESULT WINAPI get_accParent(_Outptr_result_maybenull_ IDispatch** Parent);
};

} // namespace DirectUI
