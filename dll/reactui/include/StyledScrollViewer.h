/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Scroll viewer with styled scroll bars
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API StyledScrollViewer
    : public BaseScrollViewer
{
public:
    StyledScrollViewer(_In_ const StyledScrollViewer& Other);
    StyledScrollViewer();
    virtual ~StyledScrollViewer();
    StyledScrollViewer& operator=(_In_ const StyledScrollViewer& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnListenedPropertyChanged(_In_ Element* Source, _In_ const PropertyInfo* Property,
                                           _In_ int IndexKind, _In_ Value* OldValue,
                                           _In_ Value* NewValue);

protected:
    virtual HRESULT AddChildren();
    virtual HRESULT CreateScrollBars();
    virtual BaseScrollBar* GetHScroll();
    virtual BaseScrollBar* GetVScroll();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
