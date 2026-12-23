/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Progress bar element and its range value proxy
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Progress : public Element
{
public:
    Progress(_In_ const Progress& Other);
    Progress();
    virtual ~Progress();
    Progress& operator=(_In_ const Progress& Other);

    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI PositionProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI MaximumProp();
    static const PropertyInfo* WINAPI MinimumProp();

    int GetMaximum();
    int GetMinimum();
    int GetPosition();
    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    HRESULT SetMaximum(_In_ int Maximum);
    HRESULT SetMinimum(_In_ int Minimum);
    HRESULT SetPosition(_In_ int Position);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual void Paint(_In_ HDC DeviceContext, _In_ const RECT* Bounds,
                       _In_opt_ const RECT* Invalid, _Out_opt_ RECT* SkipBorder,
                       _Out_opt_ RECT* SkipContent);

private:
    static IClassInfo* s_pClassInfo;
};

class UILIB_API ProgressRangeValueProxy : public IProxy
{
public:
    ProgressRangeValueProxy(_In_ const ProgressRangeValueProxy& Other);
    ProgressRangeValueProxy();
    ProgressRangeValueProxy& operator=(_In_ const ProgressRangeValueProxy& Other);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);
};

} // namespace DirectUI
