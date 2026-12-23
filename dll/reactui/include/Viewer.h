/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scrollable viewport element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Viewer : public Element
{
public:
    Viewer(_In_ Viewer const& Other);
    Viewer();
    virtual ~Viewer();
    Viewer& operator=(_In_ Viewer const& Other);

    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static PropertyInfo const* __stdcall XOffsetProp();
    static PropertyInfo const* __stdcall XScrollableProp();
    static PropertyInfo const* __stdcall YOffsetProp();
    static PropertyInfo const* __stdcall YScrollableProp();
    static IClassInfo* __stdcall GetClassInfoPtr();

    int GetXOffset();
    bool GetXScrollable();
    int GetYOffset();
    bool GetYScrollable();
    long Initialize(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie);
    long SetXOffset(_In_ int Offset);
    long SetXScrollable(_In_ bool Scrollable);
    long SetYOffset(_In_ int Offset);
    long SetYScrollable(_In_ bool Scrollable);

    virtual bool EnsureVisible(_In_ int X, _In_ int Y, _In_ int Width, _In_ int Height);
    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventInfo);
    virtual void OnInput(_In_ InputEvent* Input);
    virtual void OnPropertyChanged(_In_ PropertyInfo const* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual bool OnPropertyChanging(_In_ PropertyInfo const* Property, _In_ int Index,
                                    _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void _SelfLayoutDoLayout(_In_ int Width, _In_ int Height);
    virtual SIZE _SelfLayoutUpdateDesiredSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                              _In_ Surface* RenderSurface);

private:
    static IClassInfo* s_pClassInfo;
    Element* GetContent();
    bool InternalEnsureVisible(_In_ int X, _In_ int Y, _In_ int Width, _In_ int Height);
};

} // namespace DirectUI
