/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scroll bar element and its range value proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ScrollBar
    : public Element
    , public BaseScrollBar
{
public:
    ScrollBar(_In_ const ScrollBar& Other);
    ScrollBar();
    virtual ~ScrollBar();
    ScrollBar& operator=(_In_ const ScrollBar& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_ bool BuildSubTree, _In_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI LineProp();
    static const PropertyInfo* WINAPI MaximumProp();
    static const PropertyInfo* WINAPI MinimumProp();
    static const PropertyInfo* WINAPI OrderProp();
    static const PropertyInfo* WINAPI PageProp();
    static const PropertyInfo* WINAPI PositionProp();
    static const PropertyInfo* WINAPI ProportionalProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI VerticalProp();

    int GetOrder();
    bool GetVertical();
    HRESULT Initialize(_In_ bool BuildSubTree, _In_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);
    HRESULT SetOrder(_In_ int Order);
    HRESULT SetProportional(_In_ bool Proportional);
    HRESULT SetVertical(_In_ bool Vertical);

    virtual IClassInfo* GetClassInfoW();
    virtual Element* GetElement();
    virtual int GetLine();
    virtual int GetMaximum();
    virtual int GetMinimum();
    virtual int GetPage();
    virtual int GetPosition();
    virtual bool GetProportional();
    virtual void OnEvent(_In_ Event* EventData);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                    _In_ Value* OldValue, _In_ Value* NewValue);
    virtual HRESULT SetLine(_In_ int Line);
    virtual HRESULT SetMaximum(_In_ int Maximum);
    virtual HRESULT SetMinimum(_In_ int Minimum);
    virtual HRESULT SetPage(_In_ int PageSize);
    virtual HRESULT SetPosition(_In_ int Position);
    virtual void _SelfLayoutDoLayout(_In_ int Width, _In_ int Height);
    virtual SIZE _SelfLayoutUpdateDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                              _In_opt_ Surface* TargetSurface);

protected:
    virtual HRESULT CreateButtons();

private:
    static IClassInfo* s_pClassInfo;
};

class UILIB_API ScrollBarRangeValueProxy : public IProxy
{
public:
    ScrollBarRangeValueProxy(_In_ const ScrollBarRangeValueProxy& Other);
    ScrollBarRangeValueProxy();
    ScrollBarRangeValueProxy& operator=(_In_ const ScrollBarRangeValueProxy& Other);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI
