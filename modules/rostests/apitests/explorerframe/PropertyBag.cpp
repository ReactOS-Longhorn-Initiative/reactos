/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the docking bar property bag
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

static const GUID IID_DockPropertySeed =
    { 0x4AF4A5FA, 0x912A, 0x11D1, { 0xB9, 0x45, 0x00, 0xA0, 0xC9, 0x03, 0x12, 0xE1 } };

/* Local name for the undocumented interface that fills the bag */
struct IDockPropertySeed : public IUnknown
{
    STDMETHOD(SetValue)(
        _In_ int Index,
        _In_ DWORD Value) PURE;
};

static const PCWSTR Names[] =
{
    L"Side", L"Mode", L"Left", L"Top", L"Right", L"Bottom", L"Deleteable", L"X", L"Y", L"CX", L"CY"
};

static
void
Test_Unset(
    _In_ IPropertyBag *Bag)
{
    for (UINT i = 0; i < ARRAYSIZE(Names); i++)
    {
        VARIANT Value;

        V_VT(&Value) = VT_UI2;
        V_I4(&Value) = 0x1234;
        ok_hr(Bag->Read(Names[i], &Value, NULL), E_FAIL);
        ok_int(V_VT(&Value), VT_UI2);
        ok_hex(V_I4(&Value), 0x1234);
    }
}

static
void
Test_Values(
    _In_ IPropertyBag *Bag,
    _In_ IDockPropertySeed *Seed)
{
    VARIANT Value;

    for (UINT i = 0; i < ARRAYSIZE(Names); i++)
        ok_hr(Seed->SetValue(i, 0x80000000 + i), S_OK);

    for (UINT i = 0; i < ARRAYSIZE(Names); i++)
    {
        VariantInit(&Value);
        ok_hr(Bag->Read(Names[i], &Value, NULL), S_OK);
        ok_int(V_VT(&Value), VT_I4);
        ok_hex(V_I4(&Value), 0x80000000 + i);
    }

    /* Zero counts as set, and the requested type does not matter */
    ok_hr(Seed->SetValue(0, 0), S_OK);
    V_VT(&Value) = VT_BSTR;
    V_BSTR(&Value) = NULL;
    ok_hr(Bag->Read(Names[0], &Value, NULL), S_OK);
    ok_int(V_VT(&Value), VT_I4);
    ok_int(V_I4(&Value), 0);
}

START_TEST(PropertyBag)
{
    IDockPropertySeed *Seed = NULL;
    IPropertyBag *Bag;
    VARIANT Value;

    if (!EfStart() || !EfCreateChecked(EfDockPropertyBag, EF_ARGS(IPropertyBag, &Bag)))
        return;

    Test_Unset(Bag);
    ok_hr(Bag->QueryInterface(IID_DockPropertySeed, (void **)&Seed), S_OK);
    if (Seed)
    {
        Test_Values(Bag, Seed);

        VariantInit(&Value);
        ok_hr(Bag->Read(L"side", &Value, NULL), E_FAIL);
        ok_hr(Bag->Read(L"Nope", &Value, NULL), E_FAIL);
        ok_hr(Bag->Read(L"", &Value, NULL), E_FAIL);

        V_VT(&Value) = VT_I4;
        V_I4(&Value) = 77;
        ok_hr(Bag->Write(Names[1], &Value), E_NOTIMPL);
        ok_hr(Bag->Read(Names[1], &Value, NULL), S_OK);
        ok_hex(V_I4(&Value), 0x80000001);
        Seed->Release();
    }

    ok_int(Bag->Release(), 0);
}
