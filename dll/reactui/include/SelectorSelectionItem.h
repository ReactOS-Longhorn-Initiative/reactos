/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation selection item proxy for Selector children
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API SelectorSelectionItemProxy : public IProxy
{
public:
    SelectorSelectionItemProxy(_In_ const SelectorSelectionItemProxy& Other);
    SelectorSelectionItemProxy();
    SelectorSelectionItemProxy& operator=(_In_ const SelectorSelectionItemProxy& Other);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT AddToSelection();
    HRESULT GetSelectionContainer(_Outptr_result_maybenull_ IRawElementProviderSimple** Container);
    HRESULT Select();
};

} // namespace DirectUI
