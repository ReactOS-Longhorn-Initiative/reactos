/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     TextGraphic bound to a data entry
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API PText : public TextGraphic
{
public:
    PText(_In_ const PText& Other);
    PText();
    virtual ~PText();
    PText& operator=(_In_ const PText& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    void SetDataEntry(_In_opt_ IDataEntry* DataEntry);

    virtual IClassInfo* GetClassInfoW();
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int IndexKind,
                                    _In_ Value* OldValue, _In_ Value* NewValue);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
