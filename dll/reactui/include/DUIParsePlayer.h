/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Replays recorded DUIXML byte code into an element tree
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#pragma once

#include <list>

namespace DirectUI
{

/* Element being built and the children collected for it so far */
struct ReplayStackFrame
{
    Element* Instance;
    std::list<Element*>* Children;
};

class DUIParseRecorder;
class DUIXmlParser;
struct LINEINFO;

class DUIParsePlayer
{
public:
    static HRESULT Create(_In_ DUIXmlParser* Parser, _Outptr_ DUIParsePlayer** Result);

    HRESULT CreateElement(_In_ DUIParseRecorder* Recorder, _In_ const wchar_t* ResId,
                          _In_opt_ Element* Substitute, _In_opt_ Element* Parent,
                          _Inout_opt_ unsigned long* DeferCookie, _Outptr_ Element** Result);

private:
    DUIParsePlayer(_In_ DUIXmlParser* Parser);

    HRESULT _InstantiateElement(_In_ LINEINFO LineInfo, _In_opt_ Element* Parent,
                                _Inout_opt_ unsigned long* DeferCookie,
                                _In_ IClassInfo* ClassInfo);
    HRESULT _PopToArgs(_In_ LINEINFO LineInfo);
    HRESULT _AddArgs(_In_ LINEINFO LineInfo);
    HRESULT _SetValue(_In_ LINEINFO LineInfo, _In_opt_ PropertyInfo* Property,
                      _In_opt_ Value* NewValue);
    HRESULT _CreateLayout(_In_ struct ByteCodeCreateLayout* Record);
    HRESULT _SetComputedValue(_In_ LINEINFO LineInfo, _In_ const PropertyInfo* Property);

    ReplayStackFrame* GetCurrentFrame()
    {
        return m_Frames.back();
    }

    void _PopStackFrame()
    {
        m_Frames.pop_back();
    }

    DUIXmlParser* m_Parser;
    Value* m_ComputedValue;

    /* Caller supplied element used in place of the root of the tree */
    Element* m_Substitute;
    Element* m_CreatedElement;
    std::list<ReplayStackFrame*> m_Frames;
};

} // namespace DirectUI
