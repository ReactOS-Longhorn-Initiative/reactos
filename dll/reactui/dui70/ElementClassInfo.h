/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Class information object for the base Element class
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class ElementClassInfo final : public IClassInfo
{
public:
    static HRESULT Register(_In_reads_opt_(PropertyCount) const PropertyInfo** Properties,
                            _In_ unsigned int PropertyCount);

    virtual void AddRef(void);
    virtual int Release(void);
    virtual HRESULT CreateInstance(_In_opt_ Element* Parent, _Inout_opt_ ULONG* DeferCookie,
                                   _Outptr_ Element** Result);
    virtual const PropertyInfo* EnumPropertyInfo(_In_ UINT Index);
    virtual const PropertyInfo* GetByClassIndex(_In_ UINT Index);

    virtual unsigned int GetPICount(void) const
    {
        return m_PropertyCount;
    }

    virtual unsigned int GetGlobalIndex(void) const
    {
        return 0;
    }

    virtual IClassInfo* GetBaseClass(void) const
    {
        return NULL;
    }

    virtual const wchar_t* GetName() const
    {
        return L"Element";
    }

    virtual bool IsValidProperty(_In_ PropertyInfo const* Property) const
    {
        return Property->Data && this == Property->Data->Owner;
    }

    virtual bool IsSubclassOf(_In_opt_ IClassInfo* ClassInfo) const
    {
        return this == ClassInfo;
    }

    virtual void Destroy(void);

    virtual HINSTANCE GetModule(void) const
    {
        return ROSUI_GLOBAL_CLASS;
    }

    virtual bool IsGlobal(void) const
    {
        return true;
    }

    virtual void AddChild(void);
    virtual void RemoveChild(void);

    virtual int GetChildren(void) const
    {
        return m_ChildrenCount;
    }

    virtual void AssertPIZeroRef(void) const
    {
    }

private:
    static HRESULT Create(_In_reads_opt_(PropertyCount) const PropertyInfo** Properties,
                          _In_ unsigned int PropertyCount, _Outptr_ IClassInfo** Result);

    const PropertyInfo** m_PropertyInfo;
    unsigned int m_PropertyCount;
    DWORD m_RefCount;
    DWORD m_ChildrenCount;
};

} // namespace DirectUI
