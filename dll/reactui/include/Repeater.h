/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Macro that builds one child per data entry
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Repeater : public Macro
{
public:
    Repeater(_In_ const Repeater& Other);
    Repeater();
    virtual ~Repeater();
    Repeater& operator=(_In_ const Repeater& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    void SetDataEngine(_In_opt_ IDataEngine* DataEngine);

    virtual IClassInfo* GetClassInfoW();

protected:
    virtual HRESULT BuildElement();

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
