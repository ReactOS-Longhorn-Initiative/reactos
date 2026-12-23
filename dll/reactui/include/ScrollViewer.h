/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scroll viewer with standard scroll bars
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ScrollViewer
    : public BaseScrollViewer
{
public:
    ScrollViewer(_In_ const ScrollViewer& Other);
    ScrollViewer();
    virtual ~ScrollViewer();
    ScrollViewer& operator=(_In_ const ScrollViewer& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnListenedPropertyChanged(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                           _In_ int IndexKind, _In_ Value* OldValue,
                                           _In_ Value* NewValue);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);

protected:
    virtual HRESULT CreateScrollBars();
    virtual HRESULT AddChildren();
    virtual BaseScrollBar* GetHScroll();
    virtual BaseScrollBar* GetVScroll();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
