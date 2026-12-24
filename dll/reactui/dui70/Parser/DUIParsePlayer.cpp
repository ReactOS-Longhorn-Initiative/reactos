/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Replays recorded DUIXML byte code into an element tree
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "DUIParseRecorder.h"
#include "DUIParsePlayer.h"

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

DUIParsePlayer::DUIParsePlayer(
    _In_ DUIXmlParser* Parser) :
    m_Parser(Parser),
    m_ComputedValue(NULL),
    m_Substitute(NULL),
    m_CreatedElement(NULL)
{
}

HRESULT
DUIParsePlayer::Create(
    _In_ DUIXmlParser* Parser,
    _Outptr_ DUIParsePlayer** Result)
{
    *Result = new DUIParsePlayer(Parser);
    if (!*Result)
        return E_OUTOFMEMORY;

    return S_OK;
}

HRESULT
DUIParsePlayer::CreateElement(
    _In_ DUIParseRecorder* Recorder,
    _In_ const wchar_t* ResId,
    _In_opt_ Element* Substitute,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    ByteCode* Code = NULL;
    HRESULT hr = Recorder->GetByteCode(ResId, &Code);
    if (FAILED(hr))
    {
        m_Parser->SendParseError(L"Cannot find the element with resid", ResId, -1, -1, hr);
        return hr;
    }

    CritSecLock Lock(Element::GetFactoryLock());
    m_Substitute = Substitute;

    for (ByteCodeData* Entry : Code->m_Entries)
    {
        ByteCodeBase* Record = Entry->Record;

        switch (Record->Type)
        {
            case ByteCodeType_CreateElement:
            {
                ByteCodeCreateElement* CreateRecord =
                    reinterpret_cast<ByteCodeCreateElement*>(Record);
                const wchar_t* TypeName =
                    reinterpret_cast<const wchar_t*>(CreateRecord->ElementType);
                IClassInfo* Class = NULL;

                DPRINT("Create element %ws\n", TypeName);
                hr = m_Parser->LookupElement(CreateRecord->DefinedAt, TypeName,
                                             m_Parser->GetResourceHInstance(), &Class);
                if (FAILED(hr))
                {
                    /* Unknown types continue with the UnknownElement class LookupElement gave */
                    if (!Class)
                        break;

                    hr = S_OK;
                }

                Element* InstanceParent = m_Frames.empty() ? Substitute
                                                           : GetCurrentFrame()->Instance;
                unsigned long* InstanceCookie = m_Frames.empty() ? DeferCookie : NULL;
                hr = _InstantiateElement(CreateRecord->DefinedAt, InstanceParent, InstanceCookie,
                                         Class);

                /* Keep the markup type name so painting still works under UnknownElement */
                if (SUCCEEDED(hr) && !m_Frames.empty() && GetCurrentFrame()->Instance)
                {
                    Element* Instance = GetCurrentFrame()->Instance;
                    delete[] Instance->m_TypeName;
                    Instance->m_TypeName = NULL;
                    hr = HStrDup(TypeName, &Instance->m_TypeName);
                }
                break;
            }

            case ByteCodeType_PopToArgs:
                hr = _PopToArgs(reinterpret_cast<ByteCodePopToArgs*>(Record)->DefinedAt);
                break;

            case ByteCodeType_AddArgs:
                hr = _AddArgs(reinterpret_cast<ByteCodeAddArgs*>(Record)->DefinedAt);
                break;

            case ByteCodeType_SetValue:
            {
                ByteCodeSetValue* SetRecord = reinterpret_cast<ByteCodeSetValue*>(Record);

                if (!SetRecord->ResolvedValue || !SetRecord->Property)
                {
                    if (SetRecord->ResolvedValue)
                    {
                        SetRecord->ResolvedValue->Release();
                        SetRecord->ResolvedValue = NULL;
                    }

                    /* The element's own class info also covers subclass properties */
                    IClassInfo* Class = GetCurrentFrame()->Instance->GetClassInfoW();
                    Value* Resolved = NULL;

                    hr = m_Parser->GetPropValPairInfo(
                        SetRecord->DefinedAt, Class, SetRecord->AttributeName,
                        SetRecord->AttributeValue,
                        const_cast<const PropertyInfo**>(&SetRecord->Property), &Resolved);
                    SetRecord->ResolvedValue = Resolved;

                    if (FAILED(hr))
                        break;
                }

                hr = _SetValue(SetRecord->DefinedAt, SetRecord->Property, SetRecord->ResolvedValue);
                break;
            }

            case ByteCodeType_CreateLayout:
                hr = _CreateLayout(reinterpret_cast<ByteCodeCreateLayout*>(Record));
                break;

            case ByteCodeType_SetComputedValue:
            {
                ByteCodeComputedValue* ComputedRecord =
                    reinterpret_cast<ByteCodeComputedValue*>(Record);
                hr = _SetComputedValue(ComputedRecord->DefinedAt, ComputedRecord->Property);
                break;
            }

            default:
                DPRINT1("Not implemented %d\n", Record->Type);
                hr = E_NOTIMPL;
                break;
        }

        if (FAILED(hr))
            break;
    }

    if (FAILED(hr))
    {
        while (!m_Frames.empty())
        {
            ReplayStackFrame* Frame = GetCurrentFrame();
            _PopStackFrame();
            if (Frame->Children)
            {
                for (Element* Child : *Frame->Children)
                    Child->Destroy(false);
                delete Frame->Children;
            }
            if (Frame->Instance && Frame->Instance != Substitute)
                Frame->Instance->Destroy(false);
            delete Frame;
        }
        DPRINT1("Failed to create element with resid %ws\n", ResId);
        return hr;
    }

    *Result = m_CreatedElement;
    m_CreatedElement = NULL;
    return hr;
}

HRESULT
DUIParsePlayer::_InstantiateElement(
    _In_ LINEINFO LineInfo,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _In_ IClassInfo* ClassInfo)
{
    ReplayStackFrame* Frame = new ReplayStackFrame();
    m_Frames.push_back(Frame);

    /* The substitute element stands in for the root instead of a new instance */
    if (m_Substitute)
    {
        Frame->Instance = m_Substitute;
        m_Substitute = NULL;

        if (DeferCookie)
            Frame->Instance->StartDefer(DeferCookie);

        return S_OK;
    }

    HRESULT hr = ClassInfo->CreateInstance(NULL, DeferCookie, &Frame->Instance);
    if (SUCCEEDED(hr) && !Frame->Instance)
        hr = E_UNEXPECTED;
    if (FAILED(hr))
    {
        if (Frame->Instance)
        {
            Frame->Instance->DestroyAll(false);
            Frame->Instance->Destroy(false);
            Frame->Instance = NULL;
        }

        _PopStackFrame();
        delete Frame;
        m_Parser->SendParseError(L"Failed to create element", ClassInfo->GetName(),
                                 LineInfo.LineNumber, LineInfo.LinePosition, hr);
        return hr;
    }

    /* TODO: repeater handling */
    return hr;
}

HRESULT
DUIParsePlayer::_PopToArgs(
    _In_ LINEINFO LineInfo)
{
    Element* Child = GetCurrentFrame()->Instance;
    delete GetCurrentFrame();
    _PopStackFrame();

    /* Popping the root ends the tree */
    if (m_Frames.empty())
    {
        m_CreatedElement = Child;
        return S_OK;
    }

    /* Children accumulate until the parent's AddArgs inserts them all */
    ReplayStackFrame* ParentFrame = GetCurrentFrame();
    if (!ParentFrame->Children)
        ParentFrame->Children = new std::list<Element*>();

    ParentFrame->Children->push_back(Child);
    return S_OK;
}

HRESULT
DUIParsePlayer::_AddArgs(
    _In_ LINEINFO LineInfo)
{
    HRESULT hr = S_OK;
    ReplayStackFrame* Frame = GetCurrentFrame();

    int ChildCount = static_cast<int>(Frame->Children->size());
    Element** Children = new Element*[ChildCount];

    int i = 0;
    for (Element* Child : *Frame->Children)
        Children[i++] = Child;

    hr = Frame->Instance->Insert(Children, ChildCount, 0);
    delete[] Children;
    if (FAILED(hr))
    {
        m_Parser->SendParseError(L"Failed to add elements to parent", L"", LineInfo.LineNumber,
                                 LineInfo.LinePosition, hr);
    }

    delete Frame->Children;
    Frame->Children = NULL;

    return hr;
}

HRESULT
DUIParsePlayer::_SetValue(
    _In_ LINEINFO LineInfo,
    _In_opt_ PropertyInfo* Property,
    _In_opt_ Value* NewValue)
{
    /* Unknown attributes and unparsed values are recorded as NULL and skipped */
    if (!Property || !NewValue)
        return S_OK;

    ReplayStackFrame* Frame = GetCurrentFrame();
    HRESULT hr = Frame->Instance->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, NewValue);
    if (FAILED(hr))
    {
        m_Parser->SendParseError(L"Failed to set value on element of class",
                                 Property->Name ? Property->Name : L"",
                                 LineInfo.LineNumber, LineInfo.LinePosition, hr);
    }

    return hr;
}

/* Each replayed element gets its own layout object, the next computed value sets it */
HRESULT
DUIParsePlayer::_CreateLayout(
    _In_ ByteCodeCreateLayout* Record)
{
    HRESULT hr;

    if (m_ComputedValue)
    {
        m_ComputedValue->Release();
        m_ComputedValue = NULL;
    }

    hr = Record->Creator(Record->ParamCount, Record->ParamCount ? Record->Params : NULL,
                         &m_ComputedValue);
    if (FAILED(hr))
    {
        m_ComputedValue = NULL;
        m_Parser->SendParseError(L"Failed to create layout", L"", Record->DefinedAt.LineNumber,
                                 Record->DefinedAt.LinePosition, hr);
    }

    /* A layout that cannot be made leaves the element without one, like an unparsed value */
    return S_OK;
}

HRESULT
DUIParsePlayer::_SetComputedValue(
    _In_ LINEINFO LineInfo,
    _In_ const PropertyInfo* Property)
{
    /* A computed value that did not convert is skipped like any other unparsed value */
    if (!Property || !m_ComputedValue)
        return S_OK;

    ReplayStackFrame* Frame = GetCurrentFrame();
    HRESULT hr = Frame->Instance->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, m_ComputedValue);
    if (FAILED(hr))
    {
        m_Parser->SendParseError(L"Failed to set value on element of class",
                                 Property->Name ? Property->Name : L"",
                                 LineInfo.LineNumber, LineInfo.LinePosition, hr);
    }

    if (m_ComputedValue)
    {
        m_ComputedValue->Release();
        m_ComputedValue = NULL;
    }

    return hr;
}

} // namespace DirectUI
