/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Shared base for the scroll bar common control wrappers
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API CCBaseScrollBar : public CCBase, public BaseScrollBar
{
public:
    CCBaseScrollBar(_In_ const CCBaseScrollBar& Other);
    CCBaseScrollBar(_In_ DWORD ScrollBarStyle = 0);
    CCBaseScrollBar& operator=(_In_ const CCBaseScrollBar& Other);

    virtual ~CCBaseScrollBar();

    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI LineProp();
    static const PropertyInfo* WINAPI MaximumProp();
    static const PropertyInfo* WINAPI MinimumProp();
    static const PropertyInfo* WINAPI PageProp();
    static const PropertyInfo* WINAPI PositionProp();
    static HRESULT WINAPI Register();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static const PropertyInfo* WINAPI TrackingProp();

    bool GetTracking();
    HRESULT Initialize(_In_ UINT ActiveFlags, _In_opt_ Element* Parent,
                       _Inout_opt_ DWORD* DeferCookie);
    HRESULT SetTracking(_In_ bool Tracking);
    void SyncScrollBar();

    virtual HWND CreateHWND(_In_ HWND Parent);
    virtual IClassInfo* GetClassInfoW();
    virtual Element* GetElement();
    virtual int GetLine();
    virtual int GetMaximum();
    virtual int GetMinimum();
    virtual int GetPage();
    virtual int GetPosition();
    virtual bool GetProportional();
    virtual bool OnMessage(_In_ UINT Message, _In_ WPARAM WParam, _In_ LPARAM LParam,
                           _Out_ LRESULT* Result);
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual bool OnPropertyChanging(_In_ const PropertyInfo* Property, _In_ int Index,
                                    _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual HRESULT SetLine(_In_ int Line);
    virtual HRESULT SetMaximum(_In_ int Maximum);
    virtual HRESULT SetMinimum(_In_ int Minimum);
    virtual HRESULT SetPage(_In_ int Page);
    virtual HRESULT SetPosition(_In_ int Position);

private:
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
