/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT
 * PURPOSE:     DirectUI child insertion and gadget order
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
        }
        UnInitThread();
    }
    UnInitProcessPriv(NULL);
}
