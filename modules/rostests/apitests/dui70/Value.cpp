/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT
 * PURPOSE:     DirectUI value ownership and property lifetime
 */

#include <DirectUI.h>
#include <apitest.h>

static void TestDefaults()
{
    const struct
    {
        Value *Object;
        ValueType Type;
    } Defaults[] =
    {
        { Value::GetUnset(), ValueType::Unset },
        { Value::GetUnavailable(), ValueType::Unavailable },
        { Value::GetNull(), ValueType::Null },
        { Value::CreateBool(true), ValueType::Bool },
        { Value::GetIntZero(), ValueType::Int },
        { Value::GetStringNull(), ValueType::String },
        { Value::GetElListNull(), ValueType::Ellist },
        { Value::GetAtomZero(), ValueType::Atom }
    };

    for (const auto &Entry : Defaults)
    {
        Value *Object = Entry.Object;
        ok_int(Object->GetType(), (int)Entry.Type);
        ok_int(Object->GetRefCount(), -1);
        Object->AddRef();
        ok_int(Object->GetRefCount(), -1);
        Object->Release();
        ok_int(Object->GetRefCount(), -1);
    }
}

static void TestProperties()
{
    Element *Target = NULL;
    HRESULT hr = Element::Create(0, NULL, NULL, &Target);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    Value *First = Value::CreateString(L"First", NULL);
    Value *Second = Value::CreateString(L"Second", NULL);
    const PropertyInfo *Property = Element::ContentProp();
    ok_int(First->GetRefCount(), 1);
    ok_hex(Target->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, First), S_OK);
    ok_int(First->GetRefCount(), 2);

    Value *Read = Target->GetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    ok_ptr(Read, First);
    ok_int(First->GetRefCount(), 3);
    Read->Release();
    ok_hex(Target->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, First), S_OK);
    ok_int(First->GetRefCount(), 2);
    ok_hex(Target->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, Second), S_OK);
    ok_int(First->GetRefCount(), 1);
    ok_int(Second->GetRefCount(), 2);

    ok_hex(Target->RemoveLocalValue(Property), S_OK);
    ok_int(Second->GetRefCount(), 1);
    Read = Target->GetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    ok_ptr(Read, Value::GetUnset());
    Read->Release();

    ok_hex(Target->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, First), S_OK);
    ok_ptr(Value::CreateString(NULL, NULL), NULL);
    ok_hex(Target->SetContentString(NULL), E_OUTOFMEMORY);
    First->Release();
    PCWSTR Text = Target->GetContentString(&Read);
    ok(Text && !lstrcmpW(Text, L"First"), "Unexpected property content\n");
    ok_hex(Target->SetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, Second), S_OK);
    Text = Read->GetString();
    ok(Text && !lstrcmpW(Text, L"First"), "Snapshot changed after replacement\n");
    ok_int(Read->GetRefCount(), 1);
    Read->Release();
    Target->Destroy(false);
    ok_int(Second->GetRefCount(), 1);
    Second->Release();
}

static void TestChildren()
{
    Element *Parent = NULL, *Child = NULL;
    HRESULT hr = Element::Create(0, NULL, NULL, &Parent);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = Element::Create(0, NULL, NULL, &Child);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
    {
        Parent->Destroy(false);
        return;
    }

    Value *Snapshot = NULL;
    auto Children = Parent->GetChildren(&Snapshot);
    ok_ptr(Children, NULL);
    ok_ptr(Snapshot, Value::GetElListNull());
    Snapshot->Release();
    ok_hex(Parent->Add(Child), S_OK);
    Children = Parent->GetChildren(&Snapshot);
    ok(Children && Children->GetSize() == 1, "Expected one child\n");
    ok_int(Snapshot->GetRefCount(), 2);
    ok_ptr(Parent->GetChildren(NULL), Children);
    Value *Read = Parent->GetValue(Element::ChildrenProp(), ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    ok_ptr(Read, Snapshot);
    ok_int(Snapshot->GetRefCount(), 3);
    Read->Release();

    ok_hex(Parent->Remove(Child), S_OK);
    ok_ptr(Parent->GetChildren(NULL), NULL);
    ok_int(Snapshot->GetRefCount(), 1);
    ok(Children && Children->GetItem(0) == Child, "Original snapshot changed\n");
    Snapshot->Release();
    Child->Destroy(false);
    Parent->Destroy(false);
}

static void TestAtoms()
{
    static const WCHAR Name[] = L"ReactOS_DUI70_AtomTest";
    Value *Named = Value::CreateAtom(Name);
    ATOM Id = FindAtomW(Name);
    ok(Id != 0, "Expected a local atom\n");
    ok_int(Named->GetAtom(), Id);
    Value *Borrowed = Value::CreateAtom(Id);
    Borrowed->Release();
    ok_int(FindAtomW(Name), Id);
    Named->Release();
    ok_int(FindAtomW(Name), 0);
}

static void TestStyleSheets()
{
    static const WCHAR Markup[] =
        L"<duixml><stylesheets>"
        L"<style resid=\"One\"><if class=\"unused\"><element width=\"12\"/></if>"
        L"<element width=\"77\"/></style>"
        L"<style resid=\"Two\"><element width=\"22\"/></style>"
        L"</stylesheets></duixml>";
    DUIXmlParser *Parser = NULL;
    HRESULT hr = DUIXmlParser::Create(&Parser, NULL, NULL, NULL, NULL);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    ok_hex(Parser->SetXML(Markup, NULL, NULL), S_FALSE);
    Value *First = NULL, *Read = NULL;
    hr = Parser->GetSheet(L"One", &First);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
    {
        Parser->Destroy();
        return;
    }
    ok_int(First->GetRefCount(), 2);
    ok_hex(Parser->GetSheet(L"One", &Read), S_OK);
    ok_ptr(Read, First);
    if (Read)
        Read->Release();
    ok_hex(Parser->GetSheet(L"Two", &Read), S_OK);
    if (Read)
        Read->Release();

    Element *Target = NULL;
    hr = Element::Create(0, NULL, NULL, &Target);
    ok_hex(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        ok_hex(Target->SetValue(Element::SheetProp(), ROSUI_PROPERTY_VALUE_LOCAL, First), S_OK);
        ok_int(Target->GetWidth(), 77);
        Value* Wrapper = Value::CreateStyleSheet(First->GetStyleSheet());
        ok(Wrapper && Wrapper != First, "Expected an independent sheet value\n");
        if (Wrapper)
            Wrapper->Release();
        ok_int(Target->GetWidth(), 77);
        ok_hex(Parser->SetXML(L"<duixml><element resid=\"Other\"/></duixml>", NULL, NULL), S_FALSE);
        ok_hex(Parser->GetSheet(L"One", &Read), 0x8004005A);
        ok_ptr(Read, NULL);
        ok_int(First->GetRefCount(), 2);
    }
    Parser->Destroy();
    First->Release();
    if (Target)
    {
        ok_int(Target->GetWidth(), 77);
        Target->Destroy(false);
    }
}

START_TEST(Value)
{
    HRESULT hr = InitProcessPriv(ROSUI_VERSION_WIN7, NULL, FALSE, false);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = InitThread(0);
    ok_hex(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        hr = RegisterAllControls();
        ok_hex(hr, S_OK);
        if (SUCCEEDED(hr))
        {
            TestDefaults();
            TestProperties();
            TestChildren();
            TestAtoms();
            TestStyleSheets();
        }
        UnInitThread();
    }
    UnInitProcessPriv(NULL);
}
