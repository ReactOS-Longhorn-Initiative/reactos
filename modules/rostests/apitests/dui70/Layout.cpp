/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT
 * PURPOSE:     DirectUI element ordering, inherited properties and layout
 */

#include <DirectUI.h>
#include <DUser.h>
#include <apitest.h>

static
int
__cdecl
CompareWidth(
    _In_ const void *First,
    _In_ const void *Second)
{
    Element *Left = *static_cast<Element *const *>(First);
    Element *Right = *static_cast<Element *const *>(Second);
    return Left->GetWidth() - Right->GetWidth();
}

static
void
CheckOrder(
    _In_ Element *Parent,
    _In_reads_opt_(Count) Element **Expected,
    _In_ UINT Count)
{
    Value *Snapshot = NULL;
    auto Children = Parent->GetChildren(&Snapshot);
    HGADGET Gadget = GetGadget(Parent->GetDisplayNode(), GGET_BOTTOMCHILD);
    UINT Actual = Children ? Children->GetSize() : 0;
    ok_int(Actual, Count);
    for (UINT i = 0; i < Count && i < Actual; i++)
    {
        ok_ptr(Children->GetItem(i), Expected[i]);
        ok_ptr(Expected[i]->GetParent(), Parent);
        ok_int(Expected[i]->GetIndex(), i);
        ok_ptr(Gadget, Expected[i]->GetDisplayNode());
        if (Gadget)
            Gadget = GetGadget(Gadget, GGET_PREV);
    }
    ok_ptr(Gadget, NULL);
    Snapshot->Release();
}

static void TestInsert()
{
    Element *Parent, *Other, *A, *B, *C, *D, *E;
    Element **Objects[] = { &Parent, &Other, &A, &B, &C, &D, &E };
    for (UINT i = 0; i < _countof(Objects); i++)
    {
        HRESULT hr = Element::Create(0, NULL, NULL, Objects[i]);
        ok_hex(hr, S_OK);
        if (FAILED(hr))
        {
            for (UINT j = 0; j < i; j++)
                (*Objects[j])->Destroy(false);
            return;
        }
    }

    ok_int(A->GetIndex(), -1);
    ok_hex(Parent->Add(A), S_OK);
    ok_hex(Parent->Add(D), S_OK);
    Value *Snapshot = NULL;
    auto Before = Parent->GetChildren(&Snapshot);
    Element *Pair[] = { B, C };
    ok_hex(Parent->Insert(Pair, _countof(Pair), 1), S_OK);
    Element *Middle[] = { A, B, C, D };
    CheckOrder(Parent, Middle, _countof(Middle));
    ok(Before && Before->GetSize() == 2 && Before->GetItem(1) == D, "Child snapshot changed\n");
    Snapshot->Release();

    ok_hex(Parent->Insert(E, 0), S_OK);
    Element *Front[] = { E, A, B, C, D };
    CheckOrder(Parent, Front, _countof(Front));
    ok_hex(Other->Insert(B, 0), S_OK);
    Element *Moved[] = { E, A, C, D };
    CheckOrder(Parent, Moved, _countof(Moved));
    CheckOrder(Other, &B, 1);

    ok_hex(E->SetWidth(10), S_OK);
    ok_hex(A->SetWidth(20), S_OK);
    ok_hex(C->SetWidth(20), S_OK);
    ok_hex(D->SetWidth(30), S_OK);
    ok_hex(B->SetWidth(20), S_OK);
    ok_hex(Parent->Add(B, CompareWidth), S_OK);
    Element *Sorted[] = { E, A, C, B, D };
    CheckOrder(Parent, Sorted, _countof(Sorted));
    CheckOrder(Other, NULL, 0);

    Element *Invalid[] = { B, NULL };
    ok_hex(Other->Insert(Invalid, 2, 0), E_INVALIDARG);
    ok_hex(Other->Insert(B, 1), E_INVALIDARG);
    ok_hex(B->Add(Parent), E_INVALIDARG);
    ok_hex(Parent->Insert(Pair, 0, 0), S_OK);
    CheckOrder(Parent, Sorted, _countof(Sorted));
    ok_hex(Parent->Insert(B, 2), S_OK);
    CheckOrder(Parent, Front, _countof(Front));
    Other->Destroy(false);
    Parent->Destroy(false);
}

class VisibilityListener : public IElementListener
{
public:
    UINT Specified = 0;
    UINT Computed = 0;

    void
    OnListenerAttach(
        _In_ Element *) override
    {
    }

    void
    OnListenerDetach(
        _In_ Element *) override
    {
    }

    bool
    OnListenedPropertyChanging(
        _In_ Element *,
        _In_ const PropertyInfo *,
        _In_ int,
        _In_ Value *,
        _In_ Value *) override
    {
        return true;
    }

    void
    OnListenedPropertyChanged(
        _In_ Element *,
        _In_ const PropertyInfo *Property,
        _In_ int Store,
        _In_ Value *OldValue,
        _In_ Value *NewValue) override
    {
        if (Property != Element::VisibleProp())
            return;

        ok(OldValue->GetBool() != NewValue->GetBool(), "Visibility did not change\n");
        if (Store == ROSUI_PROPERTY_VALUE_SPECIFIED)
            Specified++;
        if (Store == ROSUI_PROPERTY_VALUE_COMPUTED)
            Computed++;
    }

    void
    OnListenedInput(
        _In_ Element *,
        _Inout_ InputEvent *) override
    {
    }

    void
    OnListenedEvent(
        _In_ Element *,
        _In_ Event *) override
    {
    }
};

static
void
TestNotifications(
    _In_ Element *Parent,
    _In_ Element *Child,
    _In_ Element *Leaf)
{
    VisibilityListener Listener;
    ok_hex(Leaf->AddListener(&Listener), S_OK);
    ok_hex(Child->SetVisible(true), S_OK);
    ok_int(Listener.Specified, 1);
    ok_int(Listener.Computed, 0);
    ok_hex(Parent->SetVisible(true), S_OK);
    ok_int(Listener.Specified, 1);
    ok_int(Listener.Computed, 1);
    ok_hex(Parent->SetVisible(false), S_OK);
    ok_int(Listener.Specified, 1);
    ok_int(Listener.Computed, 2);
    ok_hex(Child->SetVisible(false), S_OK);
    ok_int(Listener.Specified, 2);
    ok_int(Listener.Computed, 2);
    ok_hex(Parent->SetVisible(true), S_OK);
    ok_int(Listener.Specified, 2);
    ok_int(Listener.Computed, 2);
    ok_hex(Child->RemoveLocalValue(Element::VisibleProp()), S_OK);
    ok_int(Listener.Specified, 3);
    ok_int(Listener.Computed, 3);
    Leaf->RemoveListener(&Listener);
}

static
void
CheckExtent(
    _In_ Element *Target,
    _In_ int Width,
    _In_ int Height)
{
    Value *Read = NULL;
    const SIZE *Extent = Target->GetExtent(&Read);
    ok_int(Extent->cx, Width);
    ok_int(Extent->cy, Height);
    Read->Release();
}

static
void
TestPlacement(
    _In_ Element *Parent,
    _In_ Element *Child,
    _In_ Element *Leaf)
{
    ok_hex(Parent->SetVisible(true), S_OK);
    ok_hex(Leaf->SetWidth(62), S_OK);
    ok_hex(Leaf->SetHeight(36), S_OK);
    ok_hex(Leaf->SetLayoutPos(ROSUI_LP_LEFT), S_OK);
    Parent->PerformLayout(200, 120);
    CheckExtent(Leaf, 62, 120);
    ok_hex(Leaf->SetWidth(90), S_OK);
    Leaf->UpdateLayout();
    CheckExtent(Leaf, 90, 120);
    ok_hex(Child->SetPadding(4, 2, 3, 5), S_OK);
    Child->UpdateLayout();
    CheckExtent(Leaf, 90, 113);
    ok_hex(Leaf->SetLayoutPos(ROSUI_LP_NONE), S_OK);
    Parent->UpdateLayout();
    CheckExtent(Leaf, 0, 0);
    ok_hex(Leaf->SetLayoutPos(ROSUI_LP_ABSOLUTE), S_OK);
    ok_hex(Leaf->SetX(8), S_OK);
    ok_hex(Leaf->SetY(12), S_OK);
    Parent->UpdateLayout();
    CheckExtent(Leaf, 90, 36);
    Value *Read = NULL;
    const POINT *Location = Leaf->GetLocation(&Read);
    ok_int(Location->x, 8);
    ok_int(Location->y, 12);
    Read->Release();
    ok_hex(Leaf->RemoveLocalValue(Element::LayoutPosProp()), S_OK);
    Parent->UpdateLayout();
    CheckExtent(Leaf, 193, 113);
}

static
void
TestInheritance(
    _In_ Element *Parent,
    _In_ Element *Child,
    _In_ Element *Leaf)
{
    ok(!Parent->GetVisible(), "Unexpected initial visibility\n");
    ok(!(GetGadgetStyle(Parent->GetDisplayNode()) & GS_VISIBLE), "Unexpected visible root\n");
    ok_hex(Parent->SetVisible(true), S_OK);
    ok(GetGadgetStyle(Parent->GetDisplayNode()) & GS_VISIBLE, "Root remained hidden\n");
    ok(Leaf->GetVisible(), "Expected inherited visibility\n");
    ok_hex(Child->SetVisible(true), S_OK);
    ok_hex(Parent->SetVisible(false), S_OK);
    ok(!Child->GetVisible() && !Leaf->GetVisible(), "Hidden ancestor ignored\n");
    Value *Read = Leaf->GetValue(Element::VisibleProp(), ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    ok(Read->GetBool(), "Expected inherited specified visibility\n");
    Read->Release();
    Read = Leaf->GetValue(Element::VisibleProp(), ROSUI_PROPERTY_VALUE_COMPUTED, NULL);
    ok(!Read->GetBool(), "Expected computed visibility to follow the parent\n");
    Read->Release();
    ok_hex(Parent->SetVisible(true), S_OK);
    ok(Leaf->GetVisible(), "Child stayed hidden\n");
    ok_hex(Child->SetVisible(false), S_OK);
    ok(!(GetGadgetStyle(Leaf->GetDisplayNode()) & GS_VISIBLE), "Hidden gadget still visible\n");
    ok_hex(Child->RemoveLocalValue(Element::VisibleProp()), S_OK);
    ok(GetGadgetStyle(Leaf->GetDisplayNode()) & GS_VISIBLE, "Gadget did not reappear\n");
    ok_hex(Parent->SetEnabled(false), S_OK);
    ok(!Leaf->GetEnabled(), "Expected inherited disabled state\n");
    ok(!(GetGadgetStyle(Leaf->GetDisplayNode()) & GS_ENABLED), "Disabled gadget still enabled\n");
    ok_hex(Child->SetEnabled(true), S_OK);
    ok(GetGadgetStyle(Leaf->GetDisplayNode()) & GS_ENABLED, "Gadget remained disabled\n");
    ok(Leaf->GetEnabled(), "Explicit enabled state ignored\n");
    ok_hex(Child->RemoveLocalValue(Element::EnabledProp()), S_OK);
    ok(!Leaf->GetEnabled(), "Expected disabled state after removal\n");

    ok_hex(Parent->SetBackgroundStdColor(COLOR_BTNFACE), S_OK);
    ok_hex(Parent->SetForegroundStdColor(COLOR_BTNTEXT), S_OK);
    ok_int(Leaf->GetBackgroundStdColor(), COLOR_BTNFACE);
    ok_int(Leaf->GetForegroundStdColor(), COLOR_BTNTEXT);
    ok_hex(Parent->SetFontFace(L"Arial"), S_OK);
    Read = NULL;
    const WCHAR *Face = (const WCHAR *)Leaf->GetFontFace(&Read);
    ok_wstr(Face, L"Arial");
    if (Read)
        Read->Release();
    ok_hex(Parent->SetFontWeight(FW_BOLD), S_OK);
    ok_hex(Parent->SetFontSize(-24), S_OK);
    ok_hex(Parent->SetContentAlign(2), S_OK);
    ok_hex(Parent->SetSelected(true), S_OK);
    ok_hex(Parent->SetWidth(50), S_OK);
    ok_int(Leaf->GetFontWeight(), FW_BOLD);
    ok_int(Leaf->GetFontSize(), -24);
    ok_int(Leaf->GetContentAlign(), 2);
    ok(Leaf->GetSelected(), "Selection did not propagate\n");
    ok_int(Leaf->GetWidth(), -1);
    Read = Leaf->GetValue(Element::FontWeightProp(), ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    ok_ptr(Read, Value::GetUnset());
    Read->Release();
    ok_hex(Child->SetFontWeight(FW_LIGHT), S_OK);
    ok_int(Leaf->GetFontWeight(), FW_LIGHT);
    ok_hex(Child->RemoveLocalValue(Element::FontWeightProp()), S_OK);
    ok_int(Leaf->GetFontWeight(), FW_BOLD);
    ok_hex(Parent->Remove(Child), S_OK);
    ok_int(Leaf->GetFontWeight(), FW_NORMAL);
    ok(Leaf->GetEnabled(), "Detached tree remained disabled\n");
    ok_hex(Parent->Add(Child), S_OK);
    ok_int(Leaf->GetFontWeight(), FW_BOLD);
}

static
void
CheckSize(
    _In_ Element *Target,
    _In_ int Width,
    _In_ int Height)
{
    SIZE Size = Target->_UpdateDesiredSize(200, 120, NULL);
    ok_int(Size.cx, Width);
    ok_int(Size.cy, Height);
}

static
void
TestMeasure(
    _In_ Element *Parent,
    _In_ Element *Child,
    _In_ Element *Leaf)
{
    ok_hex(Parent->SetVisible(true), S_OK);
    ok_hex(Leaf->SetWidth(100), S_OK);
    ok_hex(Leaf->SetHeight(50), S_OK);
    CheckSize(Parent, 100, 50);
    ok_hex(Leaf->SetVisible(false), S_OK);
    CheckSize(Parent, 100, 50);
    ok_hex(Leaf->SetVisible(true), S_OK);
    CheckSize(Parent, 100, 50);
    ok_hex(Leaf->SetWidth(130), S_OK);
    CheckSize(Parent, 130, 50);
    ok_hex(Leaf->SetHeight(75), S_OK);
    CheckSize(Parent, 130, 75);
    ok_hex(Leaf->SetLayoutPos(ROSUI_LP_NONE), S_OK);
    CheckSize(Parent, 0, 0);
    ok(!(GetGadgetStyle(Leaf->GetDisplayNode()) & GS_VISIBLE), "Excluded gadget still visible\n");
    ok_hex(Leaf->SetLayoutPos(ROSUI_LP_ABSOLUTE), S_OK);
    CheckSize(Parent, 0, 0);
    ok_hex(Leaf->SetLayoutPos(ROSUI_LP_AUTO), S_OK);
    CheckSize(Parent, 130, 75);
    ok(GetGadgetStyle(Leaf->GetDisplayNode()) & GS_VISIBLE, "Gadget stayed excluded\n");
    SIZE Size = Leaf->_UpdateDesiredSize(12, 34, NULL);
    ok_int(Size.cx, 12);
    ok_int(Size.cy, 34);
    ok_hex(Leaf->RemoveLocalValue(Element::WidthProp()), S_OK);
    CheckSize(Parent, 0, 75);
    ok_hex(Child->Remove(Leaf), S_OK);
    CheckSize(Parent, 0, 0);
    ok_hex(Child->Add(Leaf), S_OK);
    CheckSize(Parent, 0, 75);
    ok_hex(Leaf->SetMinSize(30, 90), S_OK);
    CheckSize(Parent, 30, 90);
    ok_hex(Child->SetPadding(4, 2, 3, 5), S_OK);
    CheckSize(Parent, 37, 97);
    ok_hex(Child->RemoveLocalValue(Element::PaddingProp()), S_OK);
    CheckSize(Parent, 30, 90);
}

static
void
TestStyleChanges(
    _In_ Element *Parent,
    _In_ Element *Child,
    _In_ Element *Leaf)
{
    static const WCHAR Markup[] =
        L"<duixml><stylesheets><style resid=\"Sizing\">"
        L"<if class=\"wide\"><element width=\"76\" fontsize=\"12pt\"/></if>"
        L"<if selected=\"true\"><element height=\"44\"/></if>"
        L"</style></stylesheets></duixml>";
    DUIXmlParser *Parser = NULL;
    HRESULT hr = DUIXmlParser::Create(&Parser, NULL, NULL, NULL, NULL);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    Value *Sheet = NULL;
    ok_hex(Parser->SetXML(Markup, NULL, NULL), S_FALSE);
    hr = Parser->GetSheet(L"Sizing", &Sheet);
    ok_hex(hr, S_OK);
    Parser->Destroy();
    if (FAILED(hr))
        return;

    ok_hex(Parent->SetFontSize(-20), S_OK);
    ok_hex(Parent->SetValue(Element::SheetProp(), ROSUI_PROPERTY_VALUE_LOCAL, Sheet), S_OK);
    Sheet->Release();
    CheckSize(Parent, 0, 0);
    ok_hex(Leaf->SetClass(L"wide"), S_OK);
    CheckSize(Parent, 76, 0);
    ok_int(Leaf->GetFontSize(), -MulDiv(12, RosuiGetSystemDPI(), 72));
    ok_hex(Leaf->SetWidth(111), S_OK);
    CheckSize(Parent, 111, 0);
    ok_hex(Leaf->RemoveLocalValue(Element::WidthProp()), S_OK);
    CheckSize(Parent, 76, 0);
    ok_hex(Parent->SetSelected(true), S_OK);
    ok_int(Leaf->GetHeight(), 44);
    CheckSize(Parent, 76, 44);
    ok_hex(Child->SetSelected(false), S_OK);
    ok_int(Leaf->GetHeight(), -1);
    ok_hex(Child->RemoveLocalValue(Element::SelectedProp()), S_OK);
    ok_int(Leaf->GetHeight(), 44);
    ok_hex(Leaf->RemoveLocalValue(Element::ClassProp()), S_OK);
    ok_int(Leaf->GetFontSize(), -20);
    CheckSize(Parent, 0, 44);
    ok_hex(Parent->RemoveLocalValue(Element::SheetProp()), S_OK);
    CheckSize(Parent, 0, 0);

    ok_hex(Parent->SetFontSize(-10), S_OK);
    ok_hex(Leaf->SetContentString(L"Text"), S_OK);
    SIZE Small = Parent->_UpdateDesiredSize(200, 120, NULL);
    ok_hex(Parent->SetFontSize(-30), S_OK);
    SIZE Large = Parent->_UpdateDesiredSize(200, 120, NULL);
    ok(Small.cy > 0 && Large.cy > Small.cy, "Text heights %ld and %ld\n", Small.cy, Large.cy);
    ok_hex(Leaf->RemoveLocalValue(Element::ContentProp()), S_OK);
    CheckSize(Parent, 0, 0);
}

static
bool
SetFillLayout(
    _In_ Element *Target)
{
    Layout *Fill = NULL;
    HRESULT hr = FillLayout::Create(&Fill);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return false;

    hr = Target->SetLayout(Fill);
    ok_hex(hr, S_OK);
    return SUCCEEDED(hr);
}

static
void
TestTree(
    _In_ void (*Test)(Element *, Element *, Element *))
{
    Element *Parent, *Child, *Leaf;
    HRESULT hr = Element::Create(0, NULL, NULL, &Parent);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    hr = Element::Create(0, NULL, NULL, &Child);
    ok_hex(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        ok_hex(Parent->Add(Child), S_OK);
        hr = Element::Create(0, NULL, NULL, &Leaf);
        ok_hex(hr, S_OK);
        if (SUCCEEDED(hr))
        {
            ok_hex(Child->Add(Leaf), S_OK);
            if (SetFillLayout(Parent) && SetFillLayout(Child))
                Test(Parent, Child, Leaf);
        }
    }
    Parent->Destroy(false);
}

START_TEST(Layout)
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
            TestInsert();
            TestTree(TestInheritance);
            TestTree(TestNotifications);
            TestTree(TestMeasure);
            TestTree(TestPlacement);
            TestTree(TestStyleChanges);
        }
        UnInitThread();
    }
    UnInitProcessPriv(NULL);
}
