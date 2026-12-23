/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Flat progress bar with a determinate fill and an indeterminate mode
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API ModernProgressBar : public Element
{
public:
    ModernProgressBar();
    virtual ~ModernProgressBar();

    static HRESULT WINAPI Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    long Initialize(_In_ unsigned int Flags, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);

    virtual IClassInfo* GetClassInfoW();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static HRESULT WINAPI Register();

    int GetPosition();
    HRESULT SetPosition(_In_ int Position);
    int GetMinimum();
    HRESULT SetMinimum(_In_ int Minimum);
    int GetMaximum();
    HRESULT SetMaximum(_In_ int Maximum);
    int GetState();
    HRESULT SetState(_In_ int State);
    bool IsDeterminate();
    HRESULT SetDeterminate(_In_ bool Determinate);
    bool IsAutoHeight();
    HRESULT SetAutoHeight(_In_ bool AutoHeight);
    bool IsActivityOccuring();
    HRESULT SetActivityOccuring(_In_ bool ActivityOccuring);
    bool IsSmoothFillAnimation();
    HRESULT SetSmoothFillAnimation(_In_ bool SmoothFill);
    bool IsIndependentAnimations();
    HRESULT SetIndependentAnimations(_In_ bool Independent);
    bool IsAddLayeredRef();
    HRESULT SetAddLayeredRef(_In_ bool AddLayeredRef);

    DEFINE_PROPERTY(Position, 0, ValueType::Int, Value::GetIntZero, 2, 0x20000);
    DEFINE_PROPERTY(Minimum, 0, ValueType::Int, Value::GetIntZero, 2, 0x20000);
    static const PropertyInfo* WINAPI MaximumProp();
    DEFINE_PROPERTY(State, 0, ValueType::Int, Value::GetIntZero, 2, 0x20000);
    DEFINE_PROPERTY(Determinate, 0, ValueType::Bool, Value::GetBoolFalse, 2, 0x20000);
    DEFINE_PROPERTY(AutoHeight, 0, ValueType::Bool, Value::GetBoolTrue, 2, 0x20000);
    DEFINE_PROPERTY(ActivityOccuring, 0, ValueType::Bool, Value::GetBoolTrue, 2, 0x20000);
    DEFINE_PROPERTY(SmoothFillAnimation, 0, ValueType::Bool, Value::GetBoolTrue, 2, 0x20000);
    DEFINE_PROPERTY(IndependentAnimations, 0, ValueType::Bool, Value::GetBoolFalse, 6, 0x20000);
    DEFINE_PROPERTY(AddLayeredRef, 0, ValueType::Bool, Value::GetBoolFalse, 6, 0x20000);

    static IClassInfo* s_pClassInfo;

protected:
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void OnDestroy();
    virtual void OnHosted(_In_ Element* NewRoot);
    virtual void OnUnHosted(_In_ Element* OldRoot);
    virtual void Paint(_In_ HDC Dc, _In_ RECT const* Bounds, _In_opt_ RECT const* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);

private:
    void _InitBarState();
    void _SetHeight();
    void _SetAccValue();

    static const PropertyInfo* properties[10];

    int m_Minimum;
    int m_Maximum;
    int m_Position;
    bool m_IsDeterminate;
    bool m_IsAutoHeight;
    COLORREF m_TrackColor;
};

} // namespace DirectUI
