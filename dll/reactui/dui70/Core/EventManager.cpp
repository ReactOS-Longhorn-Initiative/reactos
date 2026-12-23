/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation event dispatch (not implemented yet)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

UiaArray<int>* EventManager::g_pArrayPropertyEvent;
bool EventManager::g_fWantAnyEvent;
unsigned int* __ptr32 EventManager::g_eventRegisteredMap;
CRITICAL_SECTION EventManager::g_cs;
int const EventManager::cChangeBulk = 0;

EventManager&
EventManager::operator=(
    _In_ const EventManager& Other)
{
    return *this;
}

long
WINAPI
EventManager::AddRectangleChange(
    _In_ Element* Target,
    _In_ bool WantsRect,
    _In_ bool WantsOffScreen)
{
    return S_OK;
}

long
WINAPI
EventManager::AdviseEventAdded(
    _In_ int EventId,
    _In_opt_ SAFEARRAY* PropertyIds)
{
    return S_OK;
}

long
WINAPI
EventManager::AdviseEventRemoved(
    _In_ int EventId,
    _In_opt_ SAFEARRAY* PropertyIds)
{
    return S_OK;
}

void
WINAPI
EventManager::Close()
{
}

void
WINAPI
EventManager::DestroyListener(
    _In_ Element* Target)
{
}

long
WINAPI
EventManager::EndDefer(
    _In_ Element* Target)
{
    return S_OK;
}

long
WINAPI
EventManager::EventListener(
    _In_ Element* Target,
    _In_ Event* EventToHandle)
{
    return S_OK;
}

bool
WINAPI
EventManager::FWantAnyEvent(
    _In_ Element* Target)
{
    return false;
}

long
WINAPI
EventManager::FireStructureChangedEvent(
    _In_ Element* Target,
    _In_ StructureChangeType ChangeType)
{
    return S_OK;
}

long
WINAPI
EventManager::GetBool(
    _Out_ VARIANT* Result,
    _In_ Value* Source)
{
    return S_OK;
}

void
WINAPI
EventManager::GetExpandCollapseState(
    _Inout_ VARIANT* Result)
{
}

long
WINAPI
EventManager::GetInt(
    _Out_ VARIANT* Result,
    _In_ Value* Source)
{
    return S_OK;
}

long
WINAPI
EventManager::GetString(
    _Out_ VARIANT* Result,
    _In_ Value* Source)
{
    return S_OK;
}

void
WINAPI
EventManager::GetToggleState(
    _Inout_ VARIANT* Result)
{
}

long
WINAPI
EventManager::HandleAccChange(
    _In_ Element* Target,
    _In_ IRawElementProviderSimple* Provider,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleAccDesc(
    _In_ Element* Target,
    _In_ IRawElementProviderSimple* Provider,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleAccPatternChange(
    _In_ Element* Target,
    _In_ IRawElementProviderSimple* Provider,
    _In_ unsigned int ChangedStates,
    _In_ unsigned int State,
    _In_ int PropertyId,
    _Inout_ VARIANT* OldValue,
    _Inout_ VARIANT* NewValue,
    _In_ void(__stdcall* Convert)(VARIANT*))
{
    return S_OK;
}

long
WINAPI
EventManager::HandleAccRoleEvent(
    _In_ IRawElementProviderSimple* Provider,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleAccStateChange(
    _In_ IRawElementProviderSimple* Provider,
    _In_ unsigned int ChangedStates,
    _In_ unsigned int State,
    _In_ int PropertyId,
    _Inout_ VARIANT* OldValue,
    _Inout_ VARIANT* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleBoolProp(
    _In_ Element* Target,
    _In_ bool(__stdcall* Getter)(Element*),
    _In_ IRawElementProviderSimple* Provider,
    _In_ int PropertyId,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleChildrenEvent(
    _In_ Element* Target,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleRangeValue(
    _In_ Element* Target,
    _In_ IRawElementProviderSimple* Provider,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleScrollPos(
    _In_ Element* ScrollBar,
    _In_ IRawElementProviderSimple* Provider,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleSelectedChange(
    _In_ IRawElementProviderSimple* Provider,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleStringProp(
    _In_ IRawElementProviderSimple* Provider,
    _In_ int PropertyId,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::HandleVisibilityChange(
    _In_ Element* Target,
    _In_ unsigned int ChangedStates)
{
    return S_OK;
}

long
WINAPI
EventManager::Init()
{
    return S_OK;
}

long
WINAPI
EventManager::OnToolTip(
    _In_ Element* Target,
    _In_ unsigned long Flags)
{
    return S_OK;
}

long
WINAPI
EventManager::PropertyChangingListener(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _Out_ bool* Handled)
{
    return S_OK;
}

long
WINAPI
EventManager::PropertyListener(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
WINAPI
EventManager::RaiseChildRemovedEvent(
    _In_ const ElementRuntimeId& RuntimeId,
    _In_ Element* Parent)
{
    return S_OK;
}

long
WINAPI
EventManager::RaiseGeometryEventWorker(
    _In_ RectangleChange* Change,
    _In_ bool WantsRect,
    _In_ bool WantsHorizontal,
    _In_ bool WantsVertical,
    _In_ bool WantsOffScreen)
{
    return S_OK;
}

long
WINAPI
EventManager::RaiseGeometryEvents()
{
    return S_OK;
}

long
WINAPI
EventManager::RaiseStructureChangedEvent(
    _In_ Element* Target,
    _In_ StructureChangeType ChangeType)
{
    return S_OK;
}

long
WINAPI
EventManager::RaiseStructureEvents()
{
    return S_OK;
}

long
WINAPI
EventManager::RaiseVisibilityEvents()
{
    return S_OK;
}

bool
WINAPI
EventManager::WantEvent(
    _In_ Schema::Event EventKind)
{
    return false;
}

bool
WINAPI
EventManager::WantEvent(
    _In_ Schema::Event EventKind,
    _In_ int PropertyId)
{
    return false;
}

bool
WINAPI
EventManager::WantPropertyEvent(
    _In_ int PropertyId)
{
    return false;
}

} // namespace DirectUI
