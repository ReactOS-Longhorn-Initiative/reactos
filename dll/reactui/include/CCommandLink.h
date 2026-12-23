/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Command link common control wrapper
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCCommandLink : public CCPushButton
{
public:
    CCCommandLink(_In_ const CCCommandLink& Other);
    CCCommandLink(_In_ DWORD ButtonStyle = BS_COMMANDLINK);
    virtual ~CCCommandLink();
    CCCommandLink& operator=(_In_ const CCCommandLink& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI NoteProp();

    LPCWSTR GetNote(_Outptr_opt_ Value** NoteValue);
    HRESULT SetNote(_In_opt_z_ LPCWSTR Note);

    virtual IClassInfo* GetClassInfoW();
    virtual SIZE GetContentSize(_In_ int ConstraintWidth, _In_ int ConstraintHeight,
                                _In_opt_ Surface* TargetSurface);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnSelectedPropertyChanged();

protected:
    void SyncNoteAndGlyph(_In_ HWND Control);
    virtual void PostCreate(_In_ HWND Control);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
