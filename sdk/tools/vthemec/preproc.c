/*
 * PROJECT:     ReactOS host tools
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     vthemec: project variables and the conditions of if elements
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "vthemec.h"

/** Reader of a condition. The grammar from the lowest to the highest priority: or, and, not, compare. */
typedef struct _CONDITION
{
    PCVARIABLE_LIST Variables;
    PCLOCATION Where;
    PCSTR Text;
    PCSTR Cursor;
    BOOLEAN IsUndefined;
} CONDITION, *PCONDITION;

/** Finds a variable. Names are case sensitive. */
static
PVARIABLE
FindVariable(
    _In_ PCVARIABLE_LIST List,
    _In_z_ PCSTR Name)
{
    ULONG i;

    for (i = 0; i < List->Count; i++)
    {
        if (List->Items[i].Value && !strcmp(List->Items[i].Name, Name))
            return &List->Items[i];
    }
    return NULL;
}

/**
 * Sets a variable.
 *
 * @param Value    New value, NULL to undefine the variable.
 * @param IsFixed  TRUE for the tool and the command line, whose values the project cannot change.
 */
VOID
SetVariable(
    _Inout_ PVARIABLE_LIST List,
    _In_z_ PCSTR Name,
    _In_opt_z_ PCSTR Value,
    _In_ BOOLEAN IsFixed)
{
    PVARIABLE Variable = FindVariable(List, Name);

    if (Variable && Variable->IsFixed && !IsFixed)
        return;
    if (!Variable)
    {
        List->Items = GrowArray(List->Items, List->Count, &List->Capacity, sizeof(*List->Items));
        Variable = &List->Items[List->Count++];
        Variable->Name = CopyString(Name);
    }
    Variable->Value = Value ? CopyString(Value) : NULL;
    Variable->IsFixed = IsFixed;
}

/**
 * Replaces every $(Name) in a text. $$ stands for one dollar sign.
 *
 * @param IsUndefined  Set to TRUE when a name is unknown; when NULL that is an error.
 */
PSTR
ExpandVariables(
    _In_ PCVARIABLE_LIST List,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _Out_opt_ PBOOLEAN IsUndefined)
{
    BUFFER Buffer = { 0 };

    if (IsUndefined)
        *IsUndefined = FALSE;
    while (*Text)
    {
        SIZE_T Length = strcspn(Text, "$");

        AppendBytes(&Buffer, Text, Length);
        Text += Length;
        if (Text[0] == '$' && Text[1] == '(')
        {
            PCSTR End = strchr(Text, ')');
            PVARIABLE Variable;
            PSTR Name;

            if (!End)
                Fail(Where, "$( is not closed");
            Name = CopyRange(Text + 2, End - Text - 2);
            Variable = FindVariable(List, Name);
            if (Variable)
                AppendBytes(&Buffer, Variable->Value, strlen(Variable->Value));
            else if (IsUndefined)
                *IsUndefined = TRUE;
            else
                Fail(Where, "variable %s is not defined", Name);
            Text = End + 1;
        }
        else if (*Text)
        {
            AppendBytes(&Buffer, "$", 1);
            Text += Text[1] == '$' ? 2 : 1;
        }
    }
    AppendBytes(&Buffer, NULL, 1);
    return (PSTR)Buffer.Data;
}

static
BOOLEAN
IsWordCharacter(
    _In_ CHAR Character)
{
    return (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') ||
           (Character >= '0' && Character <= '9') || Character == '_';
}

static
VOID
SkipConditionSpace(
    _Inout_ PCONDITION Condition)
{
    while (IsSpace(*Condition->Cursor))
        Condition->Cursor++;
}

/** Consumes an operator, given as a word or as a symbol. */
static
BOOLEAN
TakeOperator(
    _Inout_ PCONDITION Condition,
    _In_z_ PCSTR Operator)
{
    SIZE_T Length = strlen(Operator);

    SkipConditionSpace(Condition);
    if (strncmp(Condition->Cursor, Operator, Length))
        return FALSE;
    if (IsWordCharacter(*Operator) && IsWordCharacter(Condition->Cursor[Length]))
        return FALSE;
    Condition->Cursor += Length;
    return TRUE;
}

static
PSTR
TakeName(
    _Inout_ PCONDITION Condition)
{
    PCSTR Start;

    SkipConditionSpace(Condition);
    Start = Condition->Cursor;
    while (IsWordCharacter(*Condition->Cursor))
        Condition->Cursor++;
    if (Condition->Cursor == Start)
        Fail(Condition->Where, "expected a name or value at \"%s\" in \"%s\"", Start, Condition->Text);
    return CopyRange(Start, Condition->Cursor - Start);
}

/** Reads a quoted string, a number or the value of a variable. */
static
PSTR
TakeOperand(
    _Inout_ PCONDITION Condition)
{
    PVARIABLE Variable;
    LONGLONG Number;
    PSTR Name;

    SkipConditionSpace(Condition);
    if (*Condition->Cursor == '\'' || *Condition->Cursor == '"')
    {
        PCSTR Start = Condition->Cursor + 1;
        PCSTR End = strchr(Start, *Condition->Cursor);

        if (!End)
            Fail(Condition->Where, "a string is not closed in \"%s\"", Condition->Text);
        Condition->Cursor = End + 1;
        return CopyRange(Start, End - Start);
    }
    Name = TakeName(Condition);
    if (TryParseInteger(Name, &Number))
        return Name;
    Variable = FindVariable(Condition->Variables, Name);
    if (!Variable)
    {
        Condition->IsUndefined = TRUE;
        return Name;
    }
    return Variable->Value;
}

/** Compares as numbers when both sides are, and as text without case otherwise. */
static
int
CompareOperands(
    _In_z_ PCSTR Left,
    _In_z_ PCSTR Right)
{
    LONGLONG LeftNumber, RightNumber;

    if (TryParseInteger(Left, &LeftNumber) && TryParseInteger(Right, &RightNumber))
        return LeftNumber < RightNumber ? -1 : LeftNumber > RightNumber;
    return CompareNoCase(Left, Right);
}

static
BOOLEAN
EvaluateOr(
    _Inout_ PCONDITION Condition);

static
BOOLEAN
EvaluateTerm(
    _Inout_ PCONDITION Condition)
{
    PSTR Left;
    LONGLONG Number;

    if (TakeOperator(Condition, "not"))
        return !EvaluateTerm(Condition);
    SkipConditionSpace(Condition);
    if (Condition->Cursor[0] == '!' && Condition->Cursor[1] != '=')
    {
        Condition->Cursor++;
        return !EvaluateTerm(Condition);
    }
    if (TakeOperator(Condition, "("))
    {
        BOOLEAN Result = EvaluateOr(Condition);

        if (!TakeOperator(Condition, ")"))
            Fail(Condition->Where, "missing ) in \"%s\"", Condition->Text);
        return Result;
    }
    if (TakeOperator(Condition, "defined"))
    {
        PSTR Name;

        if (!TakeOperator(Condition, "("))
            Fail(Condition->Where, "defined needs a name in parentheses");
        Name = TakeName(Condition);
        if (!TakeOperator(Condition, ")"))
            Fail(Condition->Where, "missing ) in \"%s\"", Condition->Text);
        return FindVariable(Condition->Variables, Name) != NULL;
    }

    Left = TakeOperand(Condition);
    if (TakeOperator(Condition, "==") || TakeOperator(Condition, "eq"))
        return CompareOperands(Left, TakeOperand(Condition)) == 0;
    if (TakeOperator(Condition, "!=") || TakeOperator(Condition, "ne"))
        return CompareOperands(Left, TakeOperand(Condition)) != 0;
    if (TakeOperator(Condition, ">=") || TakeOperator(Condition, "ge"))
        return CompareOperands(Left, TakeOperand(Condition)) >= 0;
    if (TakeOperator(Condition, "<=") || TakeOperator(Condition, "le"))
        return CompareOperands(Left, TakeOperand(Condition)) <= 0;
    if (TakeOperator(Condition, ">") || TakeOperator(Condition, "gt"))
        return CompareOperands(Left, TakeOperand(Condition)) > 0;
    if (TakeOperator(Condition, "<") || TakeOperator(Condition, "lt"))
        return CompareOperands(Left, TakeOperand(Condition)) < 0;

    /* A value on its own is true unless it is empty, 0 or false */
    if (TryParseInteger(Left, &Number))
        return Number != 0;
    return *Left && CompareNoCase(Left, "false");
}

static
BOOLEAN
EvaluateAnd(
    _Inout_ PCONDITION Condition)
{
    BOOLEAN Result = EvaluateTerm(Condition);

    while (TakeOperator(Condition, "and") || TakeOperator(Condition, "&&"))
    {
        BOOLEAN WasUndefined = Condition->IsUndefined;
        BOOLEAN Right = EvaluateTerm(Condition);

        /* defined(Name) and Name == 1 may use a missing name once the left side is false */
        if (!Result)
            Condition->IsUndefined = WasUndefined;
        Result = Result && Right;
    }
    return Result;
}

static
BOOLEAN
EvaluateOr(
    _Inout_ PCONDITION Condition)
{
    BOOLEAN Result = EvaluateAnd(Condition);

    while (TakeOperator(Condition, "or") || TakeOperator(Condition, "||"))
    {
        BOOLEAN WasUndefined = Condition->IsUndefined;
        BOOLEAN Right = EvaluateAnd(Condition);

        if (Result)
            Condition->IsUndefined = WasUndefined;
        Result = Result || Right;
    }
    return Result;
}

/**
 * Evaluates the test of an if element.
 *
 * @param IsUndefined  Set to TRUE when the condition uses an unknown name; when NULL that is an error.
 */
BOOLEAN
EvaluateCondition(
    _In_ PCVARIABLE_LIST List,
    _In_ PCLOCATION Where,
    _In_z_ PCSTR Text,
    _Out_opt_ PBOOLEAN IsUndefined)
{
    CONDITION Condition = { List, Where, Text, Text, FALSE };
    BOOLEAN Result = EvaluateOr(&Condition);

    SkipConditionSpace(&Condition);
    if (*Condition.Cursor)
        Fail(Where, "unexpected \"%s\" in \"%s\"", Condition.Cursor, Text);
    if (IsUndefined)
        *IsUndefined = Condition.IsUndefined;
    else if (Condition.IsUndefined)
        Fail(Where, "\"%s\" uses a variable that is not defined", Text);
    return Result;
}
