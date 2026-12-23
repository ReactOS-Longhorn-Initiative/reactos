/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation selection proxy for Selector
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API SelectorSelectionProxy : IProxy
{
public:
    SelectorSelectionProxy(_In_ const SelectorSelectionProxy& Other);
    SelectorSelectionProxy();
    SelectorSelectionProxy& operator=(_In_ const SelectorSelectionProxy& Other);

    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT GetIsSelectionRequired(_Out_ int* IsSelectionRequired);
};

} // namespace DirectUI
