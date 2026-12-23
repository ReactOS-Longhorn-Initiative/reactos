/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that binds a property to another element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Bind : public Element
{
public:
    Bind(_In_ const Bind& Other);
    Bind();
    Bind& operator=(_In_ const Bind& Other);
    virtual ~Bind();

    static const PropertyInfo* __stdcall ConnectProp();
    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* __stdcall GetClassInfoPtr();
    static const PropertyInfo* __stdcall PropertyProp();
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    virtual IClassInfo* GetClassInfoW();

    const wchar_t* GetConnect(_Outptr_ Value** ValueHolder);
    const wchar_t* GetProperty(_Outptr_ Value** ValueHolder);
    long Initialize(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie);
    long SetConnect(_In_z_ const wchar_t* Connect);
    long SetProperty(_In_z_ const wchar_t* Property);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
