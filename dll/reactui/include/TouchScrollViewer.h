/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Touch scroll container element
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Only the surface DirectDesktop links against. TODO: scrolling; content fills the viewer. */
class UILIB_API TouchScrollViewer : public Element
{
public:
    TouchScrollViewer();
    virtual ~TouchScrollViewer();

    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    HRESULT Initialize(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    HRESULT GetVScrollbar(_Outptr_result_maybenull_ Element** ScrollBar);
    HRESULT GetHScrollbar(_Outptr_result_maybenull_ Element** ScrollBar);
    HRESULT SetInteractionMode(_In_ int Mode);
    int GetInteractionMode();
    void GetVisibleRect(_Out_opt_ RECT* VisibleRect);

    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    DEFINE_PROPERTY(InteractionMode, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(XScrollable, 0, ValueType::Bool, Value::GetBoolTrue, 0x26, 0);
    DEFINE_PROPERTY(YScrollable, 0, ValueType::Bool, Value::GetBoolTrue, 0x26, 0);
    DEFINE_PROPERTY(XBarVisibility, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);
    DEFINE_PROPERTY(YBarVisibility, 0, ValueType::Int, Value::GetIntZero, 0x26, 0);

    static IClassInfo* s_pClassInfo;
    const static PropertyInfo* properties[5];
};

} // namespace DirectUI
