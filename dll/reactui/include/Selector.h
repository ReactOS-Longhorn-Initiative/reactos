/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that tracks one selected child
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Selector : public Element
{
public:
    Selector(_In_ const Selector& Other);
    Selector();
    virtual ~Selector();
    Selector& operator=(_In_ const Selector& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static HRESULT WINAPI Register();
    static UID WINAPI SelectionChange();
    static const PropertyInfo* WINAPI SelectionProp();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* WINAPI GetClassInfoPtr();

    Element* GetSelection();
    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual Element* GetAdjacent(_In_opt_ Element* From, _In_ int Direction,
                                 _In_opt_ const NavReference* Reference, _In_ DWORD Flags);
    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventData);
    virtual void OnInput(_In_ InputEvent* Input);
    virtual void OnKeyFocusMoved(_In_opt_ Element* From, _In_opt_ Element* To);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);

    virtual HRESULT SetSelection(_In_opt_ Element* Selection);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
