/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Resource based XML provider
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API XResourceProvider : IXProviderCP
{
public:
    XResourceProvider();
    XResourceProvider(_In_ const XResourceProvider& Other);
    XResourceProvider& operator=(_In_ const XResourceProvider& Other);

    virtual HRESULT CreateDUICP(_In_ HWNDElement* HostElement, _In_ HWND ParentWindow,
                                _In_ HWND HostWindow, _Outptr_ Element** Result,
                                _Outptr_opt_ DUIXmlParser** Parser);
    virtual HRESULT CreateParserCP(_Outptr_ DUIXmlParser** Parser);
    virtual void DestroyCP();

    static HRESULT WINAPI Create(_Outptr_ XResourceProvider** Result);
    static HRESULT WINAPI Create(_In_opt_ HINSTANCE Resource, _In_opt_z_ LPCWSTR ResourceName,
                                 _In_opt_z_ LPCWSTR ResourceId, _In_opt_z_ LPCWSTR FileName,
                                 _Outptr_ XResourceProvider** Result);

    HRESULT Initialize(_In_opt_ HINSTANCE Resource, _In_opt_z_ LPCWSTR ResourceName,
                       _In_opt_z_ LPCWSTR ResourceId, _In_opt_z_ LPCWSTR FileName);
};

} // namespace DirectUI
