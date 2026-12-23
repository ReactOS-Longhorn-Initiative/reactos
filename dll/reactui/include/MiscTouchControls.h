/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Placeholder touch controls that third-party markup instantiates
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/*
 * An unknown element type is a fatal parse error, so these classes must exist and instantiate.
 * TODO: rendering and behavior beyond the base classes.
 */

namespace DirectUI
{

class UILIB_API ModernProgressRing : public Element
{
public:
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();
    static IClassInfo* s_pClassInfo;
};

class UILIB_API InternalRichText : public RichText
{
public:
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();
    static IClassInfo* s_pClassInfo;
};

class UILIB_API TouchScrollBar : public Element
{
public:
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    DEFINE_PROPERTY(Vertical, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);
    DEFINE_PROPERTY(Proportional, 0, ValueType::Bool, Value::GetBoolFalse, 0x26, 0);

    static IClassInfo* s_pClassInfo;
    const static PropertyInfo* properties[2];
};

class UILIB_API TouchCarouselScrollBar : public TouchScrollBar
{
public:
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();
    static IClassInfo* s_pClassInfo;
};

class UILIB_API TouchRepeatButton : public TouchButton
{
public:
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();
    static IClassInfo* s_pClassInfo;
};

class UILIB_API TouchEditInner : public Element
{
public:
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
