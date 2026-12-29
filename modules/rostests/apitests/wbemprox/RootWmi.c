/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests for the root\wmi namespace
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <apitest.h>

#define COBJMACROS
#include <objbase.h>
#include <oleauto.h>
#include <initguid.h>
#include <wbemcli.h>

/* The RosTest classes are in the MOF data of advapi32/WmiAcpi.asl */
#define RAISED_CODE     0xbe
#define NEW_VALUE       0x777

static
IWbemServices *
ConnectNamespace(
    _In_ PCWSTR Name,
    _In_ HRESULT Expected)
{
    IWbemLocator *Locator;
    IWbemServices *Services = NULL;
    BSTR Path = SysAllocString(Name);
    HRESULT hr;

    hr = CoCreateInstance(&CLSID_WbemLocator,
                          NULL,
                          CLSCTX_INPROC_SERVER,
                          &IID_IWbemLocator,
                          (void **)&Locator);
    ok_hex(hr, S_OK);
    if (hr == S_OK)
    {
        hr = IWbemLocator_ConnectServer(Locator, Path, NULL, NULL, NULL, 0, NULL, NULL, &Services);
        ok(hr == Expected, "%S gave 0x%lx\n", Name, hr);
        IWbemLocator_Release(Locator);
        if (FAILED(hr))
            Services = NULL;
    }

    if (Services)
    {
        hr = CoSetProxyBlanket((IUnknown *)Services,
                               RPC_C_AUTHN_WINNT,
                               RPC_C_AUTHZ_NONE,
                               NULL,
                               RPC_C_AUTHN_LEVEL_CALL,
                               RPC_C_IMP_LEVEL_IMPERSONATE,
                               NULL,
                               EOAC_NONE);
        ok_hex(hr, S_OK);
    }

    SysFreeString(Path);
    return Services;
}

static
HRESULT
GetObjectByPath(
    _In_ IWbemServices *Services,
    _In_ PCWSTR Name,
    _Outptr_result_maybenull_ IWbemClassObject **Object)
{
    BSTR Path = SysAllocString(Name);
    HRESULT hr;

    *Object = NULL;
    hr = IWbemServices_GetObject(Services, Path, 0, NULL, Object, NULL);
    SysFreeString(Path);
    return hr;
}

static
IEnumWbemClassObject *
RunQuery(
    _In_ IWbemServices *Services,
    _In_ PCWSTR Text,
    _In_ BOOL ForEvents)
{
    BSTR Language = SysAllocString(L"WQL");
    BSTR Query = SysAllocString(Text);
    IEnumWbemClassObject *Enum = NULL;
    LONG Flags = WBEM_FLAG_RETURN_IMMEDIATELY | WBEM_FLAG_FORWARD_ONLY;
    HRESULT hr;

    if (ForEvents)
        hr = IWbemServices_ExecNotificationQuery(Services, Language, Query, Flags, NULL, &Enum);
    else
        hr = IWbemServices_ExecQuery(Services, Language, Query, Flags, NULL, &Enum);
    ok(hr == S_OK, "%S gave 0x%lx\n", Text, hr);

    SysFreeString(Query);
    SysFreeString(Language);
    return (hr == S_OK) ? Enum : NULL;
}

static
void
CheckString(
    _In_ IWbemClassObject *Object,
    _In_ PCWSTR Name,
    _In_ PCWSTR Expected)
{
    VARIANT Value;
    HRESULT hr;

    VariantInit(&Value);
    hr = IWbemClassObject_Get(Object, Name, 0, &Value, NULL, NULL);
    ok(hr == S_OK, "%S gave 0x%lx\n", Name, hr);
    if (hr != S_OK)
        return;

    ok(V_VT(&Value) == VT_BSTR, "%S has type %u\n", Name, V_VT(&Value));
    if (V_VT(&Value) == VT_BSTR)
        ok(!_wcsicmp(V_BSTR(&Value), Expected), "%S is %S\n", Name, V_BSTR(&Value));
    VariantClear(&Value);
}

static
LONG
GetNumber(
    _In_ IWbemClassObject *Object,
    _In_ PCWSTR Name)
{
    VARIANT Value;
    LONG Number;
    HRESULT hr;

    VariantInit(&Value);
    hr = IWbemClassObject_Get(Object, Name, 0, &Value, NULL, NULL);
    ok(hr == S_OK, "%S gave 0x%lx\n", Name, hr);
    if (hr != S_OK)
        return -1;

    ok(V_VT(&Value) == VT_I4, "%S has type %u\n", Name, V_VT(&Value));
    Number = V_I4(&Value);
    VariantClear(&Value);
    return Number;
}

static
HRESULT
PutNumber(
    _In_ IWbemClassObject *Object,
    _In_ PCWSTR Name,
    _In_ LONG Number)
{
    VARIANT Value;

    V_VT(&Value) = VT_I4;
    V_I4(&Value) = Number;
    return IWbemClassObject_Put(Object, Name, 0, &Value, 0);
}

static
void
CheckInstance(
    _In_ IWbemClassObject *Object,
    _In_ PCWSTR NameStart)
{
    VARIANT Value;
    HRESULT hr;

    VariantInit(&Value);
    hr = IWbemClassObject_Get(Object, L"InstanceName", 0, &Value, NULL, NULL);
    ok_hex(hr, S_OK);
    ok(V_VT(&Value) == VT_BSTR, "InstanceName has type %u\n", V_VT(&Value));
    if (hr == S_OK && V_VT(&Value) == VT_BSTR)
    {
        ok(!_wcsnicmp(V_BSTR(&Value), NameStart, wcslen(NameStart)),
           "Unexpected name %S\n", V_BSTR(&Value));
    }
    VariantClear(&Value);

    hr = IWbemClassObject_Get(Object, L"Active", 0, &Value, NULL, NULL);
    ok_hex(hr, S_OK);
    ok(V_VT(&Value) == VT_BOOL && V_BOOL(&Value), "The instance is not active\n");
    VariantClear(&Value);
}

static
void
TestNamespaces(void)
{
    IWbemServices *Services;

    Services = ConnectNamespace(L"ROOT\\NoSuchNamespace", WBEM_E_INVALID_NAMESPACE);
    ok(!Services, "Connected to a missing namespace\n");
    if (Services)
        IWbemServices_Release(Services);

    /* The classes of root\cimv2 are not in root\wmi, and the other way around */
    Services = ConnectNamespace(L"ROOT\\CIMV2", S_OK);
    if (Services)
    {
        IWbemClassObject *Object;
        HRESULT hr;

        hr = GetObjectByPath(Services, L"MSAcpi_ThermalZoneTemperature", &Object);
        ok(FAILED(hr), "Found a WMI class in root\\cimv2\n");
        if (hr == S_OK && Object)
            IWbemClassObject_Release(Object);
        IWbemServices_Release(Services);
    }
}

static
void
TestClasses(
    _In_ IWbemServices *Services)
{
    IWbemClassObject *Object;
    IWbemQualifierSet *Qualifiers;
    VARIANT Value;
    HRESULT hr;

    ok_hex(GetObjectByPath(Services, L"NoSuchClass", &Object), WBEM_E_NOT_FOUND);
    ok_hex(GetObjectByPath(Services, L"Win32_Process", &Object), WBEM_E_NOT_FOUND);

    hr = GetObjectByPath(Services, L"MSAcpi_ThermalZoneTemperature", &Object);
    ok_hex(hr, S_OK);
    if (hr != S_OK)
        return;

    CheckString(Object, L"__CLASS", L"MSAcpi_ThermalZoneTemperature");
    CheckString(Object, L"__SUPERCLASS", L"MSAcpi");

    hr = IWbemClassObject_GetQualifierSet(Object, &Qualifiers);
    ok_hex(hr, S_OK);
    if (hr == S_OK)
    {
        VariantInit(&Value);
        hr = IWbemQualifierSet_Get(Qualifiers, L"guid", 0, &Value, NULL);
        ok_hex(hr, S_OK);
        if (hr == S_OK)
        {
            ok(V_VT(&Value) == VT_BSTR, "The GUID has type %u\n", V_VT(&Value));
            ok(wcsstr(_wcsupr(V_BSTR(&Value)), L"A1BC18C0-A7C8-11D1-BF3C-00A0C9062910") != NULL,
               "The GUID is %S\n", V_BSTR(&Value));
            VariantClear(&Value);
        }

        hr = IWbemQualifierSet_Get(Qualifiers, L"NoSuchQualifier", 0, &Value, NULL);
        ok_hex(hr, WBEM_E_NOT_FOUND);
        IWbemQualifierSet_Release(Qualifiers);
    }

    IWbemClassObject_Release(Object);
}

static
void
TestThermalZone(
    _In_ IWbemServices *Services)
{
    IEnumWbemClassObject *Enum;
    IWbemClassObject *Object;
    ULONG Returned;
    LONG Temperature;

    Enum = RunQuery(Services, L"SELECT * FROM MSAcpi_ThermalZoneTemperature", FALSE);
    if (!Enum)
        return;

    Returned = 0;
    if (IEnumWbemClassObject_Next(Enum, 10000, 1, &Object, &Returned) == S_OK && Returned)
    {
        CheckInstance(Object, L"ACPI\\");
        Temperature = GetNumber(Object, L"CurrentTemperature");
        ok(Temperature > 2000 && Temperature < 5000, "Temperature is %ld\n", Temperature);
        IWbemClassObject_Release(Object);
    }
    else
    {
        skip("No thermal zone\n");
    }
    IEnumWbemClassObject_Release(Enum);
}

static
void
TestInstances(
    _In_ IWbemServices *Services)
{
    IEnumWbemClassObject *Enum;
    IWbemClassObject *Objects[4];
    LONG OldValue;
    ULONG Returned = 0, i;
    HRESULT hr;

    Enum = RunQuery(Services, L"SELECT * FROM RosTestInteger", FALSE);
    if (!Enum)
        return;

    hr = IEnumWbemClassObject_Next(Enum, 10000, 4, Objects, &Returned);
    ok_hex(hr, WBEM_S_FALSE);
    ok_long(Returned, 3);
    for (i = 0; i < Returned; i++)
        CheckInstance(Objects[i], L"ACPI\\PNP0C14\\");
    IEnumWbemClassObject_Release(Enum);

    if (Returned == 3)
    {
        OldValue = GetNumber(Objects[1], L"Value");
        ok_hex(PutNumber(Objects[1], L"Value", NEW_VALUE), S_OK);
        hr = IWbemServices_PutInstance(Services, Objects[1], 0, NULL, NULL);
        ok_hex(hr, S_OK);

        Enum = RunQuery(Services, L"SELECT * FROM RosTestInteger WHERE Value = 1911", FALSE);
        if (Enum)
        {
            IWbemClassObject *Changed;
            ULONG Count = 0;

            hr = IEnumWbemClassObject_Next(Enum, 10000, 1, &Changed, &Count);
            ok_hex(hr, S_OK);
            ok_long(Count, 1);
            if (Count)
            {
                ok_long(GetNumber(Changed, L"Value"), NEW_VALUE);
                IWbemClassObject_Release(Changed);
            }

            hr = IEnumWbemClassObject_Next(Enum, 10000, 1, &Changed, &Count);
            ok_hex(hr, WBEM_S_FALSE);
            ok_long(Count, 0);
            IEnumWbemClassObject_Release(Enum);
        }

        ok_hex(PutNumber(Objects[1], L"Value", OldValue), S_OK);
        hr = IWbemServices_PutInstance(Services, Objects[1], 0, NULL, NULL);
        ok_hex(hr, S_OK);
    }

    for (i = 0; i < Returned; i++)
        IWbemClassObject_Release(Objects[i]);

    Enum = RunQuery(Services, L"SELECT * FROM RosTestText", FALSE);
    if (!Enum)
        return;
    hr = IEnumWbemClassObject_Next(Enum, 10000, 1, Objects, &Returned);
    ok_hex(hr, S_OK);
    ok_long(Returned, 1);
    if (Returned)
    {
        CheckString(Objects[0], L"Text", L"Initial text");
        IWbemClassObject_Release(Objects[0]);
    }
    IEnumWbemClassObject_Release(Enum);
}

/* Calls a method of the only RosTestMethods instance */
static
HRESULT
CallMethod(
    _In_ IWbemServices *Services,
    _In_ PCWSTR Method,
    _In_ PCWSTR Parameter,
    _In_ LONG Number,
    _Outptr_result_maybenull_ IWbemClassObject **Output)
{
    IWbemClassObject *Class, *Instance, *Signature = NULL, *Input = NULL;
    IEnumWbemClassObject *Enum;
    BSTR Name;
    VARIANT Path;
    ULONG Returned = 0;
    HRESULT hr;

    *Output = NULL;

    Enum = RunQuery(Services, L"SELECT * FROM RosTestMethods", FALSE);
    if (!Enum)
        return E_FAIL;
    hr = IEnumWbemClassObject_Next(Enum, 10000, 1, &Instance, &Returned);
    ok_hex(hr, S_OK);
    IEnumWbemClassObject_Release(Enum);
    if (!Returned)
        return E_FAIL;

    VariantInit(&Path);
    hr = IWbemClassObject_Get(Instance, L"__PATH", 0, &Path, NULL, NULL);
    ok_hex(hr, S_OK);
    ok(V_VT(&Path) == VT_BSTR, "The path has type %u\n", V_VT(&Path));
    IWbemClassObject_Release(Instance);

    hr = GetObjectByPath(Services, L"RosTestMethods", &Class);
    ok_hex(hr, S_OK);
    if (hr == S_OK)
    {
        hr = IWbemClassObject_GetMethod(Class, Method, 0, &Signature, NULL);
        ok_hex(hr, S_OK);
        IWbemClassObject_Release(Class);
    }
    if (Signature)
    {
        hr = IWbemClassObject_SpawnInstance(Signature, 0, &Input);
        ok_hex(hr, S_OK);
        IWbemClassObject_Release(Signature);
    }
    if (Input && V_VT(&Path) == VT_BSTR)
    {
        ok_hex(PutNumber(Input, Parameter, Number), S_OK);

        Name = SysAllocString(Method);
        hr = IWbemServices_ExecMethod(Services, V_BSTR(&Path), Name, 0, NULL, Input, Output, NULL);
        SysFreeString(Name);
        IWbemClassObject_Release(Input);
    }

    VariantClear(&Path);
    return hr;
}

static
void
TestMethods(
    _In_ IWbemServices *Services)
{
    IWbemClassObject *Output;
    HRESULT hr;

    hr = CallMethod(Services, L"Echo", L"Input", 0x12345678, &Output);
    ok_hex(hr, S_OK);
    ok(Output != NULL, "No output\n");
    if (Output)
    {
        ok_long(GetNumber(Output, L"Output"), 0x12345678);
        IWbemClassObject_Release(Output);
    }
}

static
void
TestEvents(
    _In_ IWbemServices *Services)
{
    IEnumWbemClassObject *Enum;
    IWbemClassObject *Object, *Output;
    ULONG Returned = 1;
    HRESULT hr;

    Enum = RunQuery(Services, L"SELECT * FROM RosTestEvent", TRUE);
    if (!Enum)
        return;

    hr = IEnumWbemClassObject_Next(Enum, 0, 1, &Object, &Returned);
    ok_hex(hr, WBEM_S_TIMEDOUT);
    ok_long(Returned, 0);

    hr = CallMethod(Services, L"Raise", L"Value", 42, &Output);
    ok_hex(hr, S_OK);
    if (Output)
        IWbemClassObject_Release(Output);

    hr = IEnumWbemClassObject_Next(Enum, 10000, 1, &Object, &Returned);
    ok_hex(hr, S_OK);
    ok_long(Returned, 1);
    if (Returned)
    {
        CheckString(Object, L"__CLASS", L"RosTestEvent");
        CheckInstance(Object, L"ACPI\\PNP0C14\\");
        ok_long(GetNumber(Object, L"Code"), RAISED_CODE);
        ok_long(GetNumber(Object, L"Value"), 42);
        IWbemClassObject_Release(Object);
    }
    IEnumWbemClassObject_Release(Enum);
}

START_TEST(RootWmi)
{
    IWbemServices *Services;
    IWbemClassObject *Object;
    HRESULT hr;

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;
    CoInitializeSecurity(NULL,
                         -1,
                         NULL,
                         NULL,
                         RPC_C_AUTHN_LEVEL_DEFAULT,
                         RPC_C_IMP_LEVEL_IMPERSONATE,
                         NULL,
                         EOAC_NONE,
                         NULL);

    TestNamespaces();

    Services = ConnectNamespace(L"ROOT\\WMI", S_OK);
    if (Services)
    {
        TestClasses(Services);
        TestThermalZone(Services);

        if (GetObjectByPath(Services, L"RosTestInteger", &Object) == S_OK)
        {
            IWbemClassObject_Release(Object);
            TestInstances(Services);
            TestMethods(Services);
            TestEvents(Services);
        }
        else
        {
            skip("No device from WmiAcpi.asl\n");
        }
        IWbemServices_Release(Services);
    }

    CoUninitialize();
}
