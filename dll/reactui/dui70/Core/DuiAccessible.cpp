/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     MSAA object exposed for an element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

DuiAccessible::DuiAccessible()
{
}

DuiAccessible::~DuiAccessible()
{
}

void
DuiAccessible::Initialize(
    _In_ Element* Target)
{
}

HRESULT
WINAPI
DuiAccessible::Create(
    _In_ Element* Target,
    _Outptr_ DuiAccessible** Accessible)
{
    return E_NOTIMPL;
}

Element*
WINAPI
DuiAccessible::GetAccessibleParent(
    _In_ Element* Target)
{
    return NULL;
}

HRESULT
WINAPI
DuiAccessible::AccNavigate(
    _In_ Element* Start,
    _In_ long Direction,
    _Outptr_result_maybenull_ Element** Found)
{
    return E_NOTIMPL;
}

HRESULT
DuiAccessible::Disconnect()
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::QueryInterface(
    _In_ REFIID Riid,
    _Outptr_ void** Object)
{
    return E_NOTIMPL;
}

ULONG
WINAPI
DuiAccessible::AddRef()
{
    return 0;
}

ULONG
WINAPI
DuiAccessible::Release()
{
    return 0;
}

HRESULT
WINAPI
DuiAccessible::GetTypeInfoCount(
    _Out_ UINT* Count)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::GetTypeInfo(
    _In_ UINT Index,
    _In_ LCID Locale,
    _Outptr_ ITypeInfo** TypeInfo)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::GetIDsOfNames(
    _In_ REFIID Riid,
    _In_reads_(NameCount) LPOLESTR* Names,
    _In_ UINT NameCount,
    _In_ LCID Locale,
    _Out_writes_(NameCount) DISPID* DispIds)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::Invoke(
    _In_ DISPID DispId,
    _In_ REFIID Riid,
    _In_ LCID Locale,
    _In_ WORD Flags,
    _In_ DISPPARAMS* Params,
    _Out_opt_ VARIANT* Result,
    _Out_opt_ EXCEPINFO* ExceptionInfo,
    _Out_opt_ UINT* ArgumentError)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::GetIdentityString(
    _In_ DWORD ChildId,
    _Outptr_ BYTE** IdentityString,
    _Out_ DWORD* IdentityLength)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accParent(
    _Outptr_result_maybenull_ IDispatch** Parent)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accChildCount(
    _Out_ long* Count)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accChild(
    _In_ VARIANT Child,
    _Outptr_result_maybenull_ IDispatch** Dispatch)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accName(
    _In_ VARIANT Child,
    _Out_ BSTR* Name)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accValue(
    _In_ VARIANT Child,
    _Out_ BSTR* ValueText)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accDescription(
    _In_ VARIANT Child,
    _Out_ BSTR* Description)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accRole(
    _In_ VARIANT Child,
    _Out_ VARIANT* Role)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accState(
    _In_ VARIANT Child,
    _Out_ VARIANT* State)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accHelp(
    _In_ VARIANT Child,
    _Out_ BSTR* Help)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accHelpTopic(
    _Out_ BSTR* HelpFile,
    _In_ VARIANT Child,
    _Out_ long* TopicId)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accKeyboardShortcut(
    _In_ VARIANT Child,
    _Out_ BSTR* Shortcut)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accFocus(
    _Out_ VARIANT* Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accSelection(
    _Out_ VARIANT* Children)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::get_accDefaultAction(
    _In_ VARIANT Child,
    _Out_ BSTR* Action)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::accSelect(
    _In_ long SelectFlags,
    _In_ VARIANT Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::accLocation(
    _Out_ long* Left,
    _Out_ long* Top,
    _Out_ long* Width,
    _Out_ long* Height,
    _In_ VARIANT Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::accNavigate(
    _In_ long Direction,
    _In_ VARIANT Start,
    _Out_ VARIANT* End)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::accHitTest(
    _In_ long X,
    _In_ long Y,
    _Out_ VARIANT* Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::accDoDefaultAction(
    _In_ VARIANT Child)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::put_accName(
    _In_ VARIANT Child,
    _In_ BSTR Name)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::put_accValue(
    _In_ VARIANT Child,
    _In_ BSTR ValueText)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::Clone(
    _Outptr_ IEnumVARIANT** Enum)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::Next(
    _In_ unsigned long Count,
    _Out_writes_(Count) VARIANT* Items,
    _Out_opt_ unsigned long* Fetched)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::Reset()
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::Skip(
    _In_ unsigned long Count)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::GetWindow(
    _Out_ HWND* Window)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::ContextSensitiveHelp(
    _In_ BOOL EnterMode)
{
    return E_NOTIMPL;
}

HRESULT
WINAPI
DuiAccessible::QueryService(
    _In_ REFGUID Service,
    _In_ REFIID Riid,
    _Outptr_ void** Object)
{
    return E_NOTIMPL;
}

long
DuiAccessible::GetAccName(
    _In_ VARIANT Child,
    _In_ int AllowContent,
    _Outptr_ unsigned short** Name)
{
    return S_OK;
}

long
DuiAccessible::GetAccNameFromContent(
    _Outptr_ unsigned short** Name)
{
    return S_OK;
}

long
DuiAccessible::GetDispatchFromElement(
    _In_ Element* Target,
    _Outptr_ IDispatch** Dispatch)
{
    return S_OK;
}

} // namespace DirectUI
