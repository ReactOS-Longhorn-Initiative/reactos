/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation event dispatch
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API EventManager
{
public:
    EventManager& operator=(_In_ const EventManager& Other);

    static long __stdcall AdviseEventAdded(_In_ int EventId, _In_opt_ SAFEARRAY* PropertyIds);
    static long __stdcall AdviseEventRemoved(_In_ int EventId, _In_opt_ SAFEARRAY* PropertyIds);
    static void __stdcall Close();
    static void __stdcall DestroyListener(_In_ Element* Target);
    static long __stdcall EndDefer(_In_ Element* Target);
    static long __stdcall EventListener(_In_ Element* Target, _In_ Event* EventToHandle);
    static bool __stdcall FWantAnyEvent(_In_ Element* Target);
    static long __stdcall FireStructureChangedEvent(_In_ Element* Target,
                                                    _In_ StructureChangeType ChangeType);

    static long __stdcall Init();
    static long __stdcall OnToolTip(_In_ Element* Target, _In_ unsigned long Flags);
    static long __stdcall PropertyChangingListener(_In_ Element* Target,
                                                   _In_ const PropertyInfo* Property,
                                                   _Out_ bool* Handled);
    static long __stdcall PropertyListener(_In_ Element* Target, _In_ const PropertyInfo* Property,
                                           _In_ int Store, _In_opt_ Value* OldValue,
                                           _In_opt_ Value* NewValue);
    static bool __stdcall WantEvent(_In_ Schema::Event EventKind);
    static bool __stdcall WantPropertyEvent(_In_ int PropertyId);

private:
    static long __stdcall GetBool(_Out_ VARIANT* Result, _In_ Value* Source);
    static void __stdcall GetExpandCollapseState(_Inout_ VARIANT* Result);
    static long __stdcall GetInt(_Out_ VARIANT* Result, _In_ Value* Source);
    static long __stdcall GetString(_Out_ VARIANT* Result, _In_ Value* Source);
    static void __stdcall GetToggleState(_Inout_ VARIANT* Result);
    static long __stdcall HandleAccChange(_In_ Element* Target,
                                          _In_ IRawElementProviderSimple* Provider,
                                          _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    static long __stdcall HandleAccDesc(_In_ Element* Target,
                                        _In_ IRawElementProviderSimple* Provider,
                                        _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    static long __stdcall HandleAccPatternChange(_In_ Element* Target,
                                                 _In_ IRawElementProviderSimple* Provider,
                                                 _In_ unsigned int ChangedStates,
                                                 _In_ unsigned int State, _In_ int PropertyId,
                                                 _Inout_ VARIANT* OldValue,
                                                 _Inout_ VARIANT* NewValue,
                                                 _In_ void(__stdcall* Convert)(VARIANT*));
    static long __stdcall HandleAccRoleEvent(_In_ IRawElementProviderSimple* Provider,
                                             _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    static long __stdcall HandleAccStateChange(_In_ IRawElementProviderSimple* Provider,
                                               _In_ unsigned int ChangedStates,
                                               _In_ unsigned int State, _In_ int PropertyId,
                                               _Inout_ VARIANT* OldValue,
                                               _Inout_ VARIANT* NewValue);
    static long __stdcall HandleBoolProp(_In_ Element* Target,
                                         _In_ bool(__stdcall* Getter)(Element*),
                                         _In_ IRawElementProviderSimple* Provider,
                                         _In_ int PropertyId, _In_opt_ Value* OldValue,
                                         _In_opt_ Value* NewValue);
    static long __stdcall HandleChildrenEvent(_In_ Element* Target, _In_opt_ Value* OldValue,
                                              _In_opt_ Value* NewValue);
    static long __stdcall HandleRangeValue(_In_ Element* Target,
                                           _In_ IRawElementProviderSimple* Provider,
                                           _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    static long __stdcall HandleScrollPos(_In_ Element* ScrollBar,
                                          _In_ IRawElementProviderSimple* Provider,
                                          _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    static long __stdcall HandleSelectedChange(_In_ IRawElementProviderSimple* Provider,
                                               _In_opt_ Value* NewValue);
    static long __stdcall HandleStringProp(_In_ IRawElementProviderSimple* Provider,
                                           _In_ int PropertyId, _In_opt_ Value* OldValue,
                                           _In_opt_ Value* NewValue);
    static long __stdcall HandleVisibilityChange(_In_ Element* Target,
                                                 _In_ unsigned int ChangedStates);

    static long __stdcall AddRectangleChange(_In_ Element* Target, _In_ bool WantsRect,
                                             _In_ bool WantsOffScreen);
    static bool __stdcall WantEvent(_In_ Schema::Event EventKind, _In_ int PropertyId);
    static long __stdcall RaiseVisibilityEvents();
    static long __stdcall RaiseStructureEvents();
    static long __stdcall RaiseStructureChangedEvent(_In_ Element* Target,
                                                     _In_ StructureChangeType ChangeType);
    static long __stdcall RaiseChildRemovedEvent(_In_ const ElementRuntimeId& RuntimeId,
                                                 _In_ Element* Parent);
    static long __stdcall RaiseGeometryEventWorker(_In_ RectangleChange* Change,
                                                   _In_ bool WantsRect,
                                                   _In_ bool WantsHorizontal,
                                                   _In_ bool WantsVertical,
                                                   _In_ bool WantsOffScreen);
    static long __stdcall RaiseGeometryEvents();

    static UiaArray<int>* g_pArrayPropertyEvent;
    static bool g_fWantAnyEvent;
    static unsigned int* __ptr32 g_eventRegisteredMap;
    static CRITICAL_SECTION g_cs;
    static int const cChangeBulk;
};

} // namespace DirectUI
