/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Track bar common control wrapper
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCTrackBar : public CCBase
{
public:
    CCTrackBar(_In_ const CCTrackBar& Other);
    CCTrackBar();
    virtual ~CCTrackBar();
    CCTrackBar& operator=(_In_ const CCTrackBar& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI LineSizeProp();
    static const PropertyInfo* WINAPI ThumbPositionProp();
    static const PropertyInfo* WINAPI RangeMaxProp();
    static const PropertyInfo* WINAPI RangeMinProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    int GetLineSize();
    int GetRangeMax();
    int GetRangeMin();
    int GetThumbPosition();
    HRESULT SetLineSize(_In_ int LineSize);
    HRESULT SetRangeMax(_In_ int RangeMax);
    HRESULT SetRangeMin(_In_ int RangeMin);
    HRESULT SetThumbPosition(_In_ int ThumbPosition);

    virtual IClassInfo* GetClassInfoW();
    virtual bool OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                           _Out_ LRESULT* Result);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int Index,
                                    _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);

protected:
    virtual void PostCreate(_In_ HWND Control);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
