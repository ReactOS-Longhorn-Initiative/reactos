/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Core interfaces shared by elements, providers and style sheets
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

struct IElementListener
{
public:
    virtual void OnListenerAttach(_In_ class Element* Source) = 0;
    virtual void OnListenerDetach(_In_ class Element* Source) = 0;

    /* Returns false to cancel the change */
    virtual bool OnListenedPropertyChanging(_In_ class Element* Source,
                                            _In_ const struct PropertyInfo* Property,
                                            _In_ int Store, _In_ class Value* OldValue,
                                            _In_ class Value* NewValue) = 0;
    virtual void OnListenedPropertyChanged(_In_ class Element* Source,
                                           _In_ const struct PropertyInfo* Property,
                                           _In_ int Store, _In_ class Value* OldValue,
                                           _In_ class Value* NewValue) = 0;
    virtual void OnListenedInput(_In_ class Element* Source, _Inout_ struct InputEvent* Input) = 0;
    virtual void OnListenedEvent(_In_ class Element* Source, _In_ struct Event* EventToHandle) = 0;
};

struct UILIB_API IClassInfo
{
    IClassInfo& operator=(_In_ const IClassInfo& Other) = delete;

    virtual void AddRef() = 0;
    virtual int Release() = 0;
    virtual HRESULT CreateInstance(_In_opt_ Element* Parent, _Inout_opt_ ULONG* DeferCookie,
                                   _Outptr_ Element** Result) = 0;
    virtual const PropertyInfo* EnumPropertyInfo(_In_ UINT Index) = 0;
    virtual const PropertyInfo* GetByClassIndex(_In_ UINT Index) = 0;
    virtual unsigned int GetPICount() const = 0;
    virtual unsigned int GetGlobalIndex() const = 0;
    virtual IClassInfo* GetBaseClass() const = 0;
    virtual const wchar_t* GetName() const = 0;
    virtual bool IsValidProperty(_In_ const struct PropertyInfo* Property) const = 0;
    virtual bool IsSubclassOf(_In_ IClassInfo* BaseClass) const = 0;
    virtual void Destroy() = 0;
    virtual HINSTANCE GetModule() const = 0;
    virtual bool IsGlobal() const = 0;
    virtual void AddChild() = 0;
    virtual void RemoveChild() = 0;
    virtual int GetChildren() const = 0;
    virtual void AssertPIZeroRef() const = 0;
};

struct UILIB_API IDataEntry
{
public:
    IDataEntry(_In_ const IDataEntry& Other);
    IDataEntry();
    virtual ~IDataEntry();

    IDataEntry& operator=(_In_ const IDataEntry& Other);
};

class DECLSPEC_NOVTABLE IProxy
{
public:
    virtual long DoMethod(_In_ int MethodId, _In_ char* Arguments) = 0;

protected:
    virtual void Init(_In_ class Element* Target) = 0;
};

class UILIB_API Proxy
{
public:
    Proxy(_In_ const Proxy& Other);
    Proxy();
    virtual ~Proxy();
    Proxy& operator=(_In_ const Proxy& Other);

    static long __stdcall SyncCallback(_In_ HGADGET Gadget, _In_opt_ void* Context,
                                       _In_ EventMsg* Message);

protected:
    void Invoke(_In_ unsigned int Type, _In_opt_ void* Data);
    virtual void OnInvoke(_In_ unsigned int Type, _In_opt_ void* Data);
};

class UILIB_API ProviderProxy : public IProxy
{
public:
    ProviderProxy(_In_ const ProviderProxy& Other);
    ProviderProxy& operator=(_In_ const ProviderProxy& Other);

protected:
    ProviderProxy();
    virtual void Init(_In_ class Element* Target);

    class Element* _pe;
};

class UILIB_API IProvider
{
public:
    IProvider(_In_ const IProvider& Other);
    IProvider();
    IProvider& operator=(_In_ const IProvider& Other);

    virtual ProviderProxyCall GetProxyCreator() = 0;
};

class UILIB_API RefcountBase
{
public:
    RefcountBase();
    RefcountBase(_In_ const RefcountBase& Other) = delete;
    RefcountBase& operator=(_In_ const RefcountBase& Other) = delete;

    virtual ~RefcountBase();

    long AddRef();
    long Release();

protected:
    volatile LONG _refCount;
};

/* Owns one reference on T and releases it when it goes away */
template <class T>
class AutoReleasePointer
{
public:
    AutoReleasePointer()
        : _pt(NULL)
    {
    }

    ~AutoReleasePointer()
    {
        if (_pt)
            _pt->Release();
    }

    T* operator->() const
    {
        return _pt;
    }

    operator T*() const
    {
        return _pt;
    }

    T* _pt;
};

/*
 * Base of the UI Automation pattern providers. ProviderClass derives from this and from
 * PatternInterface; the member bodies are in Element.h, after ElementProvider.
 */
template <class ProviderClass, class PatternInterface, int PatternIndex>
class PatternProvider : public RefcountBase, public IProvider
{
public:
    PatternProvider()
    {
    }

    PatternProvider(_In_ const PatternProvider& Other)
    {
    }

    PatternProvider& operator=(_In_ const PatternProvider& Other)
    {
        return *this;
    }

    virtual ~PatternProvider();

    static long WINAPI Create(_In_ class ElementProvider* Provider, _Outptr_ IUnknown** Result);

    virtual void Init(_In_ class ElementProvider* Provider);

    /* IProvider */
    virtual ProviderProxyCall GetProxyCreator()
    {
        return NULL;
    }

protected:
    long DoInvoke(_In_ int MethodId, ...);

    AutoReleasePointer<class ElementProvider> _pprv;
};

struct UILIB_API ISBLeak
{
public:
    ISBLeak(_In_ const ISBLeak& Other);
    ISBLeak();
    ISBLeak& operator=(_In_ const ISBLeak& Other);

    virtual void T1() = 0;
    virtual void T2() = 0;
    virtual void T3() = 0;
};

class UILIB_API IXProviderCP
{
public:
    IXProviderCP(_In_ const IXProviderCP& Other);
    IXProviderCP();
    IXProviderCP& operator=(_In_ const IXProviderCP& Other);

    virtual long CreateDUICP(_In_ class HWNDElement* Host, _In_opt_ HWND ParentWindow,
                             _In_opt_ HWND NotifyWindow, _Outptr_ class Element** Result,
                             _Outptr_opt_ class DUIXmlParser** Parser) = 0;
    virtual long CreateParserCP(_Outptr_ class DUIXmlParser** Parser) = 0;
    virtual void DestroyCP() = 0;
};

class UILIB_API IXElementCP
{
public:
    IXElementCP(_In_ const IXElementCP& Other);
    IXElementCP();
    IXElementCP& operator=(_In_ const IXElementCP& Other);

    virtual HWND GetNotificationSinkHWND() = 0;
};

struct UILIB_API IDataEngine
{
public:
    IDataEngine(_In_ const IDataEngine& Other);
    IDataEngine();
    IDataEngine& operator=(_In_ const IDataEngine& Other);

    virtual ~IDataEngine();

    virtual void T1() = 0;
    virtual void T2() = 0;
};

struct Cond;
struct Decl;
struct DepRecs;
struct DeferCycle;

class UILIB_API StyleSheet
{
public:
    StyleSheet(_In_ const StyleSheet& Other);
    StyleSheet();

    StyleSheet& operator=(_In_ const StyleSheet& Other);

    static long __stdcall Create(_Outptr_ StyleSheet** Result);

    virtual void Destroy() = 0;
    virtual HRESULT AddRule(_In_opt_ const wchar_t** ResourceId, _In_opt_ IClassInfo* ElementType,
                            _In_opt_ Cond** Conditions, _In_opt_ Decl** Declarations) = 0;
    virtual void MakeImmutable() = 0;
    virtual Value* GetSheetValue(_In_ Element* Target, _In_ const PropertyInfo* Property,
                                 _Inout_opt_ DepRecs* Dependencies, _Inout_opt_ DeferCycle* Cycle,
                                 _Out_opt_ long* Status) = 0;
    virtual void GetSheetDependencies(_In_ Element* Target, _In_ const PropertyInfo* Property,
                                      _Inout_opt_ DepRecs* Dependencies,
                                      _Inout_opt_ DeferCycle* Cycle, _Out_opt_ long* Status) = 0;
    virtual void GetSheetScope(_In_ Element* Target, _Inout_opt_ DepRecs* Dependencies,
                               _Inout_opt_ DeferCycle* Cycle, _Out_opt_ long* Status) = 0;
    virtual const wchar_t* GetSheetResid() = 0;
    virtual HRESULT SetSheetResid(_In_ const wchar_t* ResourceId) = 0;
};

/* Queried on an element subtree root to keep keyboard navigation from leaving the subtree */
struct DECLSPEC_UUID("5e9a30d7-41dc-4143-a9ea-ab51a828ce14") DECLSPEC_NOVTABLE IXElementSubTree
    : public IUnknown
{
    STDMETHOD_(BOOL, DontForwardKeyboardNavigate)() PURE;
};

} // namespace DirectUI

struct UILIB_API IDuiBehavior
{
};
