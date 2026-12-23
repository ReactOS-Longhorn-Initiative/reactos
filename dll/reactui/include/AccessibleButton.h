/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Button element with an accessibility role
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API AccessibleButton : public Button
{
public:
    AccessibleButton(_In_ const AccessibleButton& Other);
    AccessibleButton();

    virtual ~AccessibleButton();
    AccessibleButton& operator=(_In_ const AccessibleButton& Other);

    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();

    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual IClassInfo* GetClassInfoW();

    HRESULT Initialize(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie);

    void Recalc();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    /* Role table entry, see the System.Windows.Forms.AccessibleRole documentation */
    struct UILIB_API ACCESSIBLEROLE
    {
        ACCESSIBLEROLE() = delete;
        ACCESSIBLEROLE(_In_ const ACCESSIBLEROLE& Other) = delete;
        ~ACCESSIBLEROLE() = delete;

        ACCESSIBLEROLE& operator=(_In_ const ACCESSIBLEROLE& Other);
    };

private:
    static const ACCESSIBLEROLE* WINAPI FindAccessibleRole(_In_ int Role);

    static const ACCESSIBLEROLE* __ptr32 c_rgar;
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
