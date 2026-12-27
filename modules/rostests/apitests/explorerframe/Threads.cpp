/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests explorerframe objects on several threads and across apartments
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#define THREAD_COUNT 4
#define THREAD_ROUNDS 25
#define THREAD_TIMEOUT 30000

/* Threads only count, because the test framework keeps its state per thread */
typedef struct
{
    DWORD Apartment;
    LONG Failures;
    LONG Created;
} THREAD_WORK;

static const EF_CLASS_INDEX LightClasses[] =
{
    EfDockPropertyBag, EfTaskbarList, EfTravelBand, EfRebarBandSite, EfBandSiteMenu,
    EfFrameAutomation, EfExplorerLauncher, EfNamespaceTree
};

static
DWORD
WINAPI
CreateObjects(
    _In_ PVOID Parameter)
{
    THREAD_WORK *Work = (THREAD_WORK *)Parameter;

    if (FAILED(CoInitializeEx(NULL, Work->Apartment)))
    {
        InterlockedIncrement(&Work->Failures);
        return 0;
    }

    for (UINT Round = 0; Round < THREAD_ROUNDS; Round++)
    {
        for (UINT i = 0; i < ARRAYSIZE(LightClasses); i++)
        {
            IUnknown *Object = NULL;

            if (EfCreate(LightClasses[i], IID_IUnknown, (void **)&Object) != S_OK || !Object)
            {
                InterlockedIncrement(&Work->Failures);
                continue;
            }

            InterlockedIncrement(&Work->Created);
            if (EfCanUnload() != S_FALSE)
                InterlockedIncrement(&Work->Failures);
            if (Object->Release() != 0)
                InterlockedIncrement(&Work->Failures);
        }
    }

    CoUninitialize();
    return 0;
}

/* The module count must come out even after everybody is done */
static
void
Test_ModuleCount(void)
{
    THREAD_WORK Work = { COINIT_APARTMENTTHREADED, 0, 0 };
    HANDLE Threads[THREAD_COUNT];
    DWORD Id;

    ok_hr(EfCanUnload(), S_OK);
    for (UINT i = 0; i < ARRAYSIZE(Threads); i++)
        Threads[i] = CreateThread(NULL, 0, CreateObjects, &Work, 0, &Id);

    ok_int(WaitForMultipleObjects(ARRAYSIZE(Threads), Threads, TRUE, THREAD_TIMEOUT),
           WAIT_OBJECT_0);
    for (UINT i = 0; i < ARRAYSIZE(Threads); i++)
        CloseHandle(Threads[i]);

    ok_int(Work.Failures, 0);
    ok_int(Work.Created, THREAD_COUNT * THREAD_ROUNDS * ARRAYSIZE(LightClasses));
    ok_hr(EfCanUnload(), S_OK);
}

typedef struct
{
    HRESULT Create, Get;
    DWORD Version;
} SETTINGS_WORK;

static
DWORD
WINAPI
ReadSettings(
    _In_ PVOID Parameter)
{
    SETTINGS_WORK *Work = (SETTINGS_WORK *)Parameter;
    IGlobalFolderSettings *Settings = NULL;
    DEFFOLDERSETTINGS Data;

    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    Work->Create = EfCreate(EfFolderSettings, EF_ARGS(IGlobalFolderSettings, &Settings));
    if (Settings)
    {
        Work->Get = Settings->Get(&Data, sizeof(Data));
        Work->Version = Data.Version;
        Settings->Release();
    }
    CoUninitialize();
    return 0;
}

/* The folder settings are marked for both kinds of apartment */
static
void
Test_Multithreaded(void)
{
    SETTINGS_WORK Work = { E_FAIL, E_FAIL, 0 };
    DWORD Id;
    HANDLE Thread = CreateThread(NULL, 0, ReadSettings, &Work, 0, &Id);

    ok_int(WaitForSingleObject(Thread, THREAD_TIMEOUT), WAIT_OBJECT_0);
    CloseHandle(Thread);
    ok_hr(Work.Create, S_OK);
    ok_hr(Work.Get, S_OK);
    ok_int(Work.Version, DEFFOLDERSETTINGS::VER_XP);
}

typedef struct
{
    IStream *Stream;
    HRESULT Unmarshal, GetClass;
    CLSID Clsid;
    BOOL SamePointer;
    IUnknown *Original;
} MARSHAL_WORK;

static
DWORD
WINAPI
CallThroughProxy(
    _In_ PVOID Parameter)
{
    MARSHAL_WORK *Work = (MARSHAL_WORK *)Parameter;
    IPersistStream *Persist = NULL;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    Work->Unmarshal = CoGetInterfaceAndReleaseStream(Work->Stream,
                                                     EF_ARGS(IPersistStream, &Persist));
    if (Persist)
    {
        Work->SamePointer = (static_cast<IUnknown *>(Persist) == Work->Original);
        Work->GetClass = Persist->GetClassID(&Work->Clsid);
        Persist->Release();
    }
    CoUninitialize();
    return 0;
}

static
void
Test_Marshal(void)
{
    MARSHAL_WORK Work = { NULL, E_FAIL, E_FAIL };
    IPersistStream *Persist;
    HANDLE Thread;
    DWORD Id;

    if (!EfCreateChecked(EfRebarBandSite, EF_ARGS(IPersistStream, &Persist)))
        return;

    Work.Original = Persist;
    ok_hr(CoMarshalInterThreadInterfaceInStream(IID_IPersistStream, Persist, &Work.Stream), S_OK);
    Thread = CreateThread(NULL, 0, CallThroughProxy, &Work, 0, &Id);
    EF_WAIT(WaitForSingleObject(Thread, 0) == WAIT_OBJECT_0, THREAD_TIMEOUT);
    ok_int(WaitForSingleObject(Thread, 0), WAIT_OBJECT_0);
    CloseHandle(Thread);

    ok_hr(Work.Unmarshal, S_OK);
    ok_hr(Work.GetClass, S_OK);
    ok(Work.Clsid == EfClasses[EfRebarBandSite].Clsid, "Got another class ID\n");
    ok(!Work.SamePointer, "The other thread got the object itself\n");

    CoDisconnectObject(Persist, 0);
    ok_int(Persist->Release(), 0);
}

START_TEST(Threads)
{
    if (!EfStart())
        return;

    Test_ModuleCount();
    Test_Multithreaded();
    Test_Marshal();
}
