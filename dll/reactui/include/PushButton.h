/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Push button element
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API PushButton : public AutoButton
{
public:
    PushButton(_In_ const PushButton& Other);
    PushButton();
    virtual ~PushButton();
    PushButton& operator=(_In_ const PushButton& Other);

    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* WINAPI EnforceSizeProp();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static UID WINAPI Hosted();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    bool GetEnforceSize();
    HRESULT SetEnforceSize(_In_ bool EnforceSize);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual void OnHosted(_In_ Element* NewRoot);
    virtual void OnUnHosted(_In_ Element* OldRoot);

private:
    static IClassInfo* s_pClassInfo;
    void FireHostEvent(_In_ Element* Root, _In_ bool IsHosted);
};

} // namespace DirectUI
