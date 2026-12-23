/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Class information and scrolling base classes
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ClassInfoBase : public IClassInfo
{
public:
    ClassInfoBase(_In_ const ClassInfoBase& Other);
    ClassInfoBase();
    ClassInfoBase& operator=(_In_ const ClassInfoBase& Other);

    virtual void AddRef();
    virtual int Release();
    virtual HRESULT CreateInstance(_In_opt_ Element* Parent,
                                   _Inout_opt_ unsigned long* DeferCookie,
                                   _Outptr_ Element** Result) = 0;
    virtual const PropertyInfo* EnumPropertyInfo(_In_ unsigned int Index);
    virtual const PropertyInfo* GetByClassIndex(_In_ unsigned int Index);
    virtual unsigned int GetPICount() const;
    virtual unsigned int GetGlobalIndex() const;
    virtual IClassInfo* GetBaseClass() const = 0;
    virtual const wchar_t* GetName() const;
    virtual bool IsValidProperty(_In_ const PropertyInfo* Property) const;
    virtual bool IsSubclassOf(_In_ IClassInfo* BaseClass) const;
    virtual void Destroy();
    virtual HINSTANCE GetModule() const;
    virtual bool IsGlobal() const;
    virtual void AddChild();
    virtual void RemoveChild();
    virtual int GetChildren() const;
    virtual void AssertPIZeroRef() const;
    virtual ~ClassInfoBase();

    static bool WINAPI ClassExist(
        _Outptr_ IClassInfo** Result,
        _In_reads_opt_(PropertyCount) const PropertyInfo* const* Properties,
        _In_ unsigned int PropertyCount,
        _In_opt_ IClassInfo* BaseClass,
        _In_opt_ HINSTANCE Module,
        _In_ const wchar_t* Name,
        _In_ bool IsGlobal);
    long Initialize(_In_opt_ HINSTANCE Module, _In_ const wchar_t* Name, _In_ bool IsGlobal,
                    _In_reads_opt_(PropertyCount) const PropertyInfo* const* Properties,
                    _In_ unsigned int PropertyCount);
    long Register();

private:
    /*
     * ABI: the object must stay {vptr, one pointer}. Apps allocate ClassInfo subclasses
     * in their own modules from headers with exactly this layout, so state lives in m_Impl.
     */
    struct ClassInfoBaseImpl* m_Impl;
};

class UILIB_API BaseScrollBar
{
public:
    BaseScrollBar(_In_ const BaseScrollBar& Other);
    BaseScrollBar();
    BaseScrollBar& operator=(_In_ const BaseScrollBar& Other);

    virtual Element* GetElement() = 0;
    virtual int GetPosition() = 0;
    virtual int GetMaximum() = 0;
    virtual int GetMinimum() = 0;
    virtual int GetPage() = 0;
    virtual int GetLine() = 0;
    virtual long SetPosition(_In_ int Position) = 0;
    virtual long SetMaximum(_In_ int Maximum) = 0;
    virtual long SetMinimum(_In_ int Minimum) = 0;
    virtual long SetPage(_In_ int Page) = 0;
    virtual long SetLine(_In_ int Line) = 0;
    virtual bool GetProportional() = 0;
    virtual void LineUp(_In_ unsigned int Count);
    virtual void LineDown(_In_ unsigned int Count);
    virtual void PageUp(_In_ unsigned int Count);
    virtual void PageDown(_In_ unsigned int Count);
    virtual void End();
    virtual void Home();

    bool IsPinned();
    bool IsScrollable();
    void OnMaximumChanged(_In_ Value* NewValue);
    void OnMinimumChanged(_In_ Value* NewValue);
    void OnPageChanged(_In_ Value* NewValue);
    bool OnPageChanging(_In_ Value* NewValue);
    void OnPositionChanged(_In_ Value* NewValue);
    bool OnPositionChanging(_In_ Value* NewValue);
    static UID WINAPI Scroll();
    void SetPinned(_In_ bool IsPinned);

private:
    int GetPageInc();
};

class UILIB_API BaseScrollViewer : public Element, public IElementListener
{
public:
    BaseScrollViewer(_In_ const BaseScrollViewer& Other);
    BaseScrollViewer();
    virtual ~BaseScrollViewer();
    BaseScrollViewer& operator=(_In_ const BaseScrollViewer& Other);

    long Initialize(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie);

    virtual bool OnListenedPropertyChanging(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                            _In_ int Store, _In_ Value* OldValue,
                                            _In_ Value* NewValue);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Store,
                                   _In_ Value* OldValue, _In_ Value* NewValue);
    virtual void OnInput(_Inout_ InputEvent* Input);
    virtual void OnEvent(_In_ Event* EventToHandle);
    virtual long Add(_In_reads_(Count) Element** Children, _In_ unsigned int Count);
    virtual IClassInfo* GetClassInfoW();

    int GetPinning();
    int GetXBarVisibility();
    int GetXOffset();
    bool GetXScrollable();
    int GetYBarVisibility();
    int GetYOffset();
    bool GetYScrollable();

    /* IElementListener */
    virtual void OnListenerAttach(_In_ Element* Source);
    virtual void OnListenerDetach(_In_ Element* Source);
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int Store,
                                    _In_ Value* OldValue, _In_ Value* NewValue);
    virtual void OnListenedPropertyChanged(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                           _In_ int Store, _In_ Value* OldValue,
                                           _In_ Value* NewValue);
    virtual void OnListenedEvent(_In_ Element* Source, _In_ Event* EventToHandle);
    virtual void OnListenedInput(_In_ Element* Source, _Inout_ InputEvent* Input);

    long SetPinning(_In_ int Pinning);
    long SetXBarVisibility(_In_ int Visibility);
    long SetXOffset(_In_ int Offset);
    long SetXScrollable(_In_ bool IsScrollable);
    long SetYBarVisibility(_In_ int Visibility);
    long SetYOffset(_In_ int Offset);
    long SetYScrollable(_In_ bool IsScrollable);

    static IClassInfo* WINAPI GetClassInfoPtr();
    static long WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    static const PropertyInfo* WINAPI PinningProp();
    static const PropertyInfo* WINAPI XBarVisibilityProp();
    static const PropertyInfo* WINAPI XOffsetProp();
    static const PropertyInfo* WINAPI XScrollableProp();
    static const PropertyInfo* WINAPI YBarVisibilityProp();
    static const PropertyInfo* WINAPI YOffsetProp();
    static const PropertyInfo* WINAPI YScrollableProp();
    static IClassInfo* s_pClassInfo;

protected:
    void FireAnimationChangeEvent(_In_ bool IsStarting);

private:
    void CheckScroll(_In_ BaseScrollBar* ScrollBar, _In_ int IsScrollable, _In_ int Visibility,
                     _In_ int PreventLoop);
};

} // namespace DirectUI
