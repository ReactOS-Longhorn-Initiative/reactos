/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Text element with a side graphic
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API TextGraphic : public Element
{
public:
    TextGraphic(_In_ const TextGraphic& Other);
    TextGraphic();
    virtual ~TextGraphic();
    TextGraphic& operator=(_In_ const TextGraphic& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI SideGraphicProp();

    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    virtual LPCWSTR GetContentStringAsDisplayed(_Outptr_ Value** ValueOut);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                   _In_ Value* OldValue, _In_ Value* NewValue);
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                    _In_ Value* OldValue, _In_ Value* NewValue);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
