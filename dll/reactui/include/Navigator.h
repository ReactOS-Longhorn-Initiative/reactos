/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Push button that navigates a Browser to another page
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API Navigator : public PushButton
{
public:
    Navigator(_In_ const Navigator& Other);
    Navigator();
    virtual ~Navigator();
    Navigator& operator=(_In_ const Navigator& Other);

    static UID WINAPI ActionInitiated();
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI TargetPageProp();

    Browser* GetBrowser();
    LPCWSTR GetTargetPage(_Outptr_ Value** ValueOut);
    HRESULT Initialize(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);
    HRESULT SetTargetPage(_In_z_ LPCWSTR TargetPage);

    virtual IClassInfo* GetClassInfoW();
    virtual void OnEvent(_In_ Event* EventData);

private:
    static IClassInfo* s_pClassInfo;
    void FireNavigationEvent();
};

class UILIB_API NavigatorSelectionItemProxy : public IProxy
{
public:
    NavigatorSelectionItemProxy(_In_ const NavigatorSelectionItemProxy& Other);
    NavigatorSelectionItemProxy();
    NavigatorSelectionItemProxy& operator=(_In_ const NavigatorSelectionItemProxy& Other);
    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT AddToSelection(_In_ Browser* Owner);
    HRESULT GetIsSelected(_In_ Browser* Owner, _Out_ int* IsSelected);
};

} // namespace DirectUI
