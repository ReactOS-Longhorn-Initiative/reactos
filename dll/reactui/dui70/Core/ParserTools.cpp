/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tokenizer and expression parser for DUIXML attribute values
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <strsafe.h>
#include <new>

#include "rosuidebug.h"

namespace DirectUI
{
namespace ParserTools
{

/* Consumes the character a PeekChar call returned */
static
void
SkipPeekedChar(
    _Inout_ wchar_t& SavedChar,
    _Inout_ wchar_t*& Cursor)
{
    if (SavedChar)
        SavedChar = L'\0';
    else
        Cursor++;
}

/* Tokenizer *****************************************************************/

TokenType
Tokenizer::Next()
{
    if (m_SavedChar)
        return TokenType_Invalid;

    SkipUntilNoWhitespace();
    m_TokenStart = m_Cursor;

    wchar_t First = *m_Cursor;
    if (IsLiteralChar(First))
    {
        while (IsLiteralChar(*m_Cursor))
            m_Cursor++;

        /* End the literal in place so its name can be used directly */
        m_SavedChar = *m_Cursor;
        *m_Cursor = L'\0';

        if (m_SavedChar)
            m_Cursor++;

        return TokenType_Literal;
    }

    if (First == L'\"' || First == L'\'')
        DPRINT1("TODO parse arguments\n");

    return TokenType_Invalid;
}

wchar_t
Tokenizer::PeekChar()
{
    if (m_SavedChar)
    {
        if (!IsWhiteSpace(m_SavedChar))
            return m_SavedChar;

        m_SavedChar = L'\0';
    }

    SkipUntilNoWhitespace();
    return *m_Cursor;
}

bool
Tokenizer::IsWhiteSpace(
    _In_ wchar_t Char)
{
    return Char == L'\t' || Char == L'\n' || Char == L'\r' || Char == L' ';
}

bool
Tokenizer::IsLiteralChar(
    _In_ wchar_t Char)
{
    if ((Char >= L'A' && Char <= L'Z') || (Char >= L'a' && Char <= L'z'))
        return true;

    if (Char >= L'0' && Char <= L'9')
        return true;

    return Char == L'-' || Char == L'.' || Char == L':' || Char == L';' || Char == L'_';
}

/* ValueParser ***************************************************************/

ValueParser::ValueParser()
{
    m_Nodes = NULL;
    m_PendingNodes = NULL;
    m_Buffer = NULL;
    memset(m_InlineBuffer, 0, sizeof(m_InlineBuffer));
}

ValueParser::~ValueParser()
{
    Destroy();
}

HRESULT
ValueParser::Create(
    _Outptr_ ValueParser** Result)
{
    ValueParser* Parser = new ValueParser();
    HRESULT hr = Parser->Initialize();

    if (FAILED(hr))
    {
        delete Parser;
        Parser = NULL;
    }

    *Result = Parser;
    return hr;
}

void
ValueParser::Destroy()
{
    delete m_Nodes;
    delete m_PendingNodes;
    ResetBuf();
}

HRESULT
ValueParser::Parse(
    _In_z_ const wchar_t* Text,
    _Outptr_ ExprNode** Root)
{
    ResetBuf();

    int Length = lstrlenW(Text) + 1;
    if (static_cast<SIZE_T>(Length) <= _countof(m_InlineBuffer))
        m_Buffer = m_InlineBuffer;
    else
        m_Buffer = new wchar_t[Length];

    HRESULT hr = StringCchCopyW(m_Buffer, Length, Text);
    if (FAILED(hr))
        return hr;

    m_Cursor = m_Buffer;
    m_SavedChar = L'\0';

    hr = ParseWorker();
    if (FAILED(hr))
        return hr;

    /* Anything left after the expression means the value is not one */
    if (PeekChar() != L'\0')
        return ROSUI_E_ENUM_NOT_FOUND;

    hr = TransferNodes(0);
    if (FAILED(hr))
        return hr;

    /* TODO: fix up the argument lists of complex nodes */
    if (m_Nodes->size())
        *Root = m_Nodes->back();

    return hr;
}

HRESULT
ValueParser::Initialize()
{
    /* The finished node list and the one nodes wait in while their parent is parsed */
    m_Nodes = new (std::nothrow) std::list<ExprNode*>();
    if (!m_Nodes)
        return E_OUTOFMEMORY;

    m_PendingNodes = new (std::nothrow) std::list<ExprNode*>();
    if (!m_PendingNodes)
        return E_OUTOFMEMORY;

    return S_OK;
}

HRESULT
ValueParser::ParseWorker()
{
    HRESULT hr;

    TokenType Token = Next();
    if (Token == TokenType_Literal)
    {
        if (PeekChar() == L'(')
        {
            SkipPeekedChar(m_SavedChar, m_Cursor);
            hr = ParseFuncall();
        }
        else
        {
            hr = AddExprNodeT(ExprNodeType_LITERAL);
        }
    }
    else if (Token == TokenType_String)
    {
        hr = AddExprNodeT(ExprNodeType_STRING);
    }
    else
    {
        return E_FAIL;
    }

    if (SUCCEEDED(hr) && PeekChar() == L'|')
    {
        SkipPeekedChar(m_SavedChar, m_Cursor);
        hr = ParseOr();
    }

    return hr;
}

HRESULT
ValueParser::ParseFuncall()
{
    HRESULT hr = AddExprNodeT(ExprNodeType_FUNCALL);

    if (PeekChar() == L')')
    {
        SkipPeekedChar(m_SavedChar, m_Cursor);
        return FinishComplexNodeT(static_cast<UINT>(m_PendingNodes->size() - 1));
    }

    while (SUCCEEDED(hr = ParseWorker()))
    {
        wchar_t Separator = PeekChar();
        if (Separator == L',')
        {
            SkipPeekedChar(m_SavedChar, m_Cursor);
            continue;
        }

        if (Separator != L')')
            return E_FAIL;

        SkipPeekedChar(m_SavedChar, m_Cursor);
        return FinishComplexNodeT(static_cast<UINT>(m_PendingNodes->size() - 1));
    }

    return hr;
}

HRESULT
ValueParser::ParseOr()
{
    HRESULT hr = InsertExprNodeT(ExprNodeType_OR, -1);
    if (FAILED(hr))
        return hr;

    while (SUCCEEDED(hr = ParseWorker()))
    {
        if (PeekChar() != L'|')
            return FinishComplexNodeT(static_cast<UINT>(m_PendingNodes->size() - 1));

        SkipPeekedChar(m_SavedChar, m_Cursor);
    }

    return hr;
}

HRESULT
ValueParser::FinishComplexNodeT(
    _In_ UINT FirstArg)
{
    ExprNode* Node = m_PendingNodes->back();
    Node->ArgCount = FirstArg;
    Node->Args = m_Nodes->size() ? m_Nodes->front() : NULL;

    return TransferNodes(FirstArg);
}

HRESULT
ValueParser::AddExprNodeT(
    _In_ ExprNodeType Type)
{
    return InsertExprNodeT(Type, 0);
}

HRESULT
ValueParser::InsertExprNodeT(
    _In_ ExprNodeType Type,
    _In_ int Delta)
{
    ExprNode* Node = new ExprNode();
    Node->Type = Type;
    Node->Name = m_TokenStart;
    Node->ArgCount = Delta;
    Node->Args = NULL;
    Node->ArgIndex = 0;

    m_PendingNodes->push_back(Node);
    return S_OK;
}

HRESULT
ValueParser::TransferNodes(
    _In_ UINT FirstPending)
{
    /* Append pending nodes from FirstPending on to the finished list, then drop them */
    UINT Index = 0;
    for (ExprNode* Node : *m_PendingNodes)
    {
        if (Index >= FirstPending)
            m_Nodes->push_back(Node);

        Index++;
    }

    while (m_PendingNodes->size() > FirstPending)
        m_PendingNodes->pop_back();

    return S_OK;
}

void
ValueParser::ResetBuf()
{
    if (m_Buffer != m_InlineBuffer)
        delete m_Buffer;

    m_Buffer = NULL;
}

} // namespace ParserTools
} // namespace DirectUI
