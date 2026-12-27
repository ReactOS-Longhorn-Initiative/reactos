/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests the exports, version, class lookup, factory and lifetime of explorerframe
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

typedef HRESULT (WINAPI *PFN_GET_VERSION)(DLLVERSIONINFO *);

static const GUID CLSID_NotThere =
    { 0x9D1C5A53, 0x6E0B, 0x4C0F, { 0x8E, 0x55, 0x21, 0x7B, 0x3F, 0x60, 0xD4, 0x19 } };

static
void
Test_Exports(void)
{
    static const struct
    {
        WORD Ordinal;
        PCSTR Name;
    } Exports[] =
    {
        { 110, NULL },
        { 111, NULL },
        { 112, "DllCanUnloadNow" },
        { 113, "DllGetClassObject" },
        { 114, "DllGetVersion" },
        { 134, NULL },
    };

    for (UINT i = 0; i < ARRAYSIZE(Exports); i++)
    {
        FARPROC Proc = GetProcAddress(EfModule, MAKEINTRESOURCEA(Exports[i].Ordinal));

        /* Later versions forward 110 and 111 to a module that is gone */
        if (Exports[i].Ordinal < 112)
            ok_win7(Proc != NULL, "Ordinal %u is missing\n", Exports[i].Ordinal);
        else
            ok(Proc != NULL, "Ordinal %u is missing\n", Exports[i].Ordinal);

        if (Exports[i].Name)
        {
            ok(Proc == GetProcAddress(EfModule, Exports[i].Name),
               "Ordinal %u is not %s\n", Exports[i].Ordinal, Exports[i].Name);
        }
    }

    ok(!GetProcAddress(EfModule, "WinList_Init"), "Ordinal 110 has a name\n");
    ok(!GetProcAddress(EfModule, "WinList_Terminate"), "Ordinal 111 has a name\n");
    ok(!GetProcAddress(EfModule, "SHGetNavigateTarget"), "Ordinal 134 has a name\n");
}

static
void
Test_Version(void)
{
    PFN_GET_VERSION GetVersionProc = (PFN_GET_VERSION)GetProcAddress(EfModule, "DllGetVersion");
    struct
    {
        DLLVERSIONINFO2 Info;
        DWORD Guard;
    } Version;

    ok(GetVersionProc != NULL, "DllGetVersion is missing\n");
    if (!GetVersionProc)
        return;

    ok_hr(GetVersionProc(NULL), E_INVALIDARG);

    static const DWORD BadSizes[] = { 0, sizeof(DLLVERSIONINFO) - 1, sizeof(DLLVERSIONINFO) + 4,
                                      sizeof(DLLVERSIONINFO2) + 8 };
    for (UINT i = 0; i < ARRAYSIZE(BadSizes); i++)
    {
        FillMemory(&Version, sizeof(Version), 0xCC);
        Version.Info.info1.cbSize = BadSizes[i];
        ok_hr(GetVersionProc(&Version.Info.info1), E_INVALIDARG);
        ok_hex(Version.Info.info1.dwMajorVersion, 0xCCCCCCCC);
    }

    FillMemory(&Version, sizeof(Version), 0xCC);
    Version.Info.info1.cbSize = sizeof(DLLVERSIONINFO);
    ok_hr(GetVersionProc(&Version.Info.info1), S_OK);
    ok_hex(Version.Info.dwFlags, 0xCCCCCCCC);
    ok_dec(Version.Info.info1.dwPlatformID, DLLVER_PLATFORM_WINDOWS);
    ok_win7(Version.Info.info1.dwMajorVersion == 6 && Version.Info.info1.dwMinorVersion == 1 &&
            Version.Info.info1.dwBuildNumber == 7601,
            "Version is %lu.%lu.%lu\n", Version.Info.info1.dwMajorVersion,
            Version.Info.info1.dwMinorVersion, Version.Info.info1.dwBuildNumber);

    FillMemory(&Version, sizeof(Version), 0xCC);
    Version.Info.info1.cbSize = sizeof(DLLVERSIONINFO2);
    ok_hr(GetVersionProc(&Version.Info.info1), S_OK);
    ok_hex(Version.Info.dwFlags, 0);
    ok_hex(Version.Guard, 0xCCCCCCCC);

    /* The lowest word is the file revision, which differs between updates */
    ULONGLONG Expected = MAKEDLLVERULL(Version.Info.info1.dwMajorVersion,
                                       Version.Info.info1.dwMinorVersion,
                                       Version.Info.info1.dwBuildNumber, 0);
    ok((Version.Info.ullVersion & ~0xFFFFULL) == Expected, "ullVersion is 0x%I64x\n",
       Version.Info.ullVersion);
}

static
void
Test_ClassLookup(void)
{
    const CLSID &Known = EfClasses[EfDockPropertyBag].Clsid;
    IUnknown *First, *Second;

    First = EF_BAD_POINTER;
    ok_hr(EfGetClassObject(CLSID_NotThere, IID_IClassFactory, (void **)&First),
          CLASS_E_CLASSNOTAVAILABLE);
    ok_ptr(First, NULL);

    First = EF_BAD_POINTER;
    ok_hr(EfGetClassObject(CLSID_NotThere, IID_IDispatch, (void **)&First),
          CLASS_E_CLASSNOTAVAILABLE);
    ok_ptr(First, NULL);

    First = EF_BAD_POINTER;
    ok_hr(EfGetClassObject(Known, IID_IDispatch, (void **)&First), CLASS_E_CLASSNOTAVAILABLE);
    ok_ptr(First, NULL);

    First = Second = NULL;
    ok_hr(EfGetClassObject(Known, IID_IClassFactory, (void **)&First), S_OK);
    ok_hr(EfGetClassObject(Known, IID_IUnknown, (void **)&Second), S_OK);
    ok(First && First == Second, "Factories are %p and %p\n", First, Second);
    EfRelease(First);
    EfRelease(Second);
}

static
void
Test_Factory(void)
{
    IClassFactory *Factory = NULL;
    IUnknown *Object;

    ok_hr(EfGetClassObject(EfClasses[EfDockPropertyBag].Clsid, EF_ARGS(IClassFactory, &Factory)),
          S_OK);
    if (!Factory)
        return;

    Object = NULL;
    ok_hr(Factory->QueryInterface(IID_IUnknown, (void **)&Object), S_OK);
    ok_ptr(Object, Factory);
    EfRelease(Object);

    Object = EF_BAD_POINTER;
    ok_hr(Factory->QueryInterface(IID_IDispatch, (void **)&Object), E_NOINTERFACE);
    ok_ptr(Object, NULL);

    /* The factories are static and report fixed counts */
    for (UINT i = 0; i < 2; i++)
        ok(Factory->AddRef() == 2, "AddRef is not 2\n");
    for (UINT i = 0; i < 2; i++)
        ok(Factory->Release() == 1, "Release is not 1\n");

    Object = EF_BAD_POINTER;
    ok_hr(Factory->CreateInstance(Factory, IID_IUnknown, (void **)&Object), CLASS_E_NOAGGREGATION);
    ok_ptr(Object, NULL);

    Object = EF_BAD_POINTER;
    ok_hr(Factory->CreateInstance(Factory, IID_IPropertyBag, (void **)&Object),
          CLASS_E_NOAGGREGATION);
    ok_ptr(Object, NULL);

    Object = EF_BAD_POINTER;
    ok_hr(Factory->CreateInstance(NULL, IID_IDispatch, (void **)&Object), E_NOINTERFACE);
    ok_ptr(Object, NULL);

    Factory->Release();
}

static
void
Test_Lifetime(void)
{
    IClassFactory *Factory = NULL;
    IUnknown *Object = NULL;

    ok_hr(EfCanUnload(), S_OK);
    ok_hr(EfGetClassObject(EfClasses[EfDockPropertyBag].Clsid, EF_ARGS(IClassFactory, &Factory)),
          S_OK);
    if (!Factory)
        return;

    ok_hr(EfCanUnload(), S_FALSE);
    ok_hr(Factory->CreateInstance(NULL, IID_IUnknown, (void **)&Object), S_OK);
    ok_hr(Factory->LockServer(TRUE), S_OK);
    ok_hr(Factory->LockServer(TRUE), S_OK);
    Factory->Release();
    ok_hr(EfCanUnload(), S_FALSE);

    EfRelease(Object);
    ok_hr(EfCanUnload(), S_FALSE);

    /* The lock keeps the module, and so its static factory, in place */
    ok_hr(Factory->LockServer(FALSE), S_OK);
    ok_hr(EfCanUnload(), S_FALSE);
    ok_hr(Factory->LockServer(FALSE), S_OK);
    ok_hr(EfCanUnload(), S_OK);
}

START_TEST(Core)
{
    if (!EfStart())
        return;

    /* Runs first, before any other object can hold the module */
    Test_Lifetime();
    Test_Exports();
    Test_Version();
    Test_ClassLookup();
    Test_Factory();
}
