/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     UI Automation selection proxy for Browser
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API BrowserSelectionProxy : public IProxy
{
public:
    BrowserSelectionProxy(_In_ const BrowserSelectionProxy& Other);
    BrowserSelectionProxy();
    BrowserSelectionProxy& operator=(_In_ const BrowserSelectionProxy& Other);
    virtual HRESULT DoMethod(_In_ int MethodId, _In_ va_list Args);

protected:
    virtual void Init(_In_ Element* Target);

private:
    HRESULT GetIsSelectionRequired(_Out_ int* IsSelectionRequired);
    HRESULT GetSelection(_Outptr_result_maybenull_ SAFEARRAY** Selection);
};

} // namespace DirectUI
