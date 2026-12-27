/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Tests creation, identity, interfaces and lifetime of every explorerframe class
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#define EF_IID(Interface) { #Interface, &IID_##Interface }

static const GUID IID_FolderFilterSite =
    { 0xC0A651F5, 0xB48B, 0x11D2, { 0xB5, 0xED, 0x00, 0x60, 0x97, 0xC6, 0x86, 0xF6 } };
static const GUID IID_NewMenuClient =
    { 0xDCB07FDC, 0x3BB5, 0x451C, { 0x90, 0xBE, 0x96, 0x66, 0x44, 0xFE, 0xD7, 0xB0 } };
static const GUID IID_ExpDispSupport =
    { 0x0D7D1D00, 0x6FC0, 0x11D0, { 0xA9, 0x74, 0x00, 0xC0, 0x4F, 0xD7, 0x05, 0xA2 } };
static const GUID IID_ShellService =
    { 0x5836FB00, 0x8187, 0x11CF, { 0xA1, 0x2B, 0x00, 0xAA, 0x00, 0x4A, 0xE8, 0x37 } };

static const struct
{
    PCSTR Name;
    const IID *Iid;
} Interfaces[] =
{
    EF_IID(IBandSite),
    EF_IID(IBandSiteHelper),
    EF_IID(IConnectionPointContainer),
    EF_IID(IContextMenu),
    EF_IID(IContextMenu2),
    EF_IID(IContextMenu3),
    EF_IID(IDeskBand),
    EF_IID(IDeskBar),
    EF_IID(IDeskBarClient),
    EF_IID(IDispatch),
    EF_IID(IDockingWindow),
    EF_IID(IDropTarget),
    EF_IID(IExecuteCommand),
    { "IExpDispSupport", &IID_ExpDispSupport },
    EF_IID(IExplorerCommandState),
    { "IFolderFilterSite", &IID_FolderFilterSite },
    EF_IID(IGlobalFolderSettings),
    EF_IID(IInitializeCommand),
    EF_IID(IInputObject),
    EF_IID(IInputObjectSite),
    EF_IID(INameSpaceTreeControl),
    EF_IID(INameSpaceTreeControl2),
    { "INewMenuClient", &IID_NewMenuClient },
    EF_IID(IObjectWithAssociationElement),
    EF_IID(IObjectWithSelection),
    EF_IID(IObjectWithSite),
    EF_IID(IOleCommandTarget),
    EF_IID(IOleWindow),
    EF_IID(IPersist),
    EF_IID(IPersistFile),
    EF_IID(IPersistFolder),
    EF_IID(IPersistFolder2),
    EF_IID(IPersistIDList),
    EF_IID(IPersistPropertyBag),
    EF_IID(IPersistStream),
    EF_IID(IPersistStreamInit),
    EF_IID(IPropertyBag),
    EF_IID(IPropertyControlSite),
    EF_IID(IQueryContinue),
    EF_IID(IRunnableTask),
    EF_IID(IServiceProvider),
    EF_IID(IShellBrowser),
    EF_IID(IShellChangeNotify),
    EF_IID(IShellExtInit),
    EF_IID(IShellFolder),
    { "IShellService", &IID_ShellService },
    EF_IID(IShellView),
    EF_IID(IStream),
    EF_IID(ITaskbarList),
    EF_IID(ITaskbarList2),
    EF_IID(ITaskbarList3),
    EF_IID(ITaskbarList4),
    { "IVisualProperties", &IID_IEfVisualProperties },
    EF_IID(IWebBrowser),
    EF_IID(IWebBrowser2),
    EF_IID(IWebBrowserApp),
    EF_IID(IWinEventHandler),
};

/* Finds a whole word, so IContextMenu does not match IContextMenu2 */
static
BOOL
WINAPI
IsListed(
    _In_z_ PCSTR List,
    _In_z_ PCSTR Name)
{
    size_t Length = strlen(Name);

    for (PCSTR Found = strstr(List, Name); Found; Found = strstr(Found + 1, Name))
    {
        if ((Found == List || Found[-1] == ' ') && (!Found[Length] || Found[Length] == ' '))
            return TRUE;
    }

    return FALSE;
}

static
UINT
WINAPI
CountWords(
    _In_z_ PCSTR List)
{
    UINT Count = 0;

    for (; *List; List++)
    {
        if (*List != ' ' && (List[1] == ' ' || !List[1]))
            Count++;
    }

    return Count;
}

/* A list entry that no table row matches would never be tested */
static
void
Test_Tables(void)
{
    for (UINT i = 0; i < EfClassCount; i++)
    {
        UINT Known = 0;
        for (UINT j = 0; j < ARRAYSIZE(Interfaces); j++)
        {
            Known += IsListed(EfClasses[i].Interfaces, Interfaces[j].Name);
            Known += IsListed(EfClasses[i].LaterInterfaces, Interfaces[j].Name);
        }

        UINT Listed = CountWords(EfClasses[i].Interfaces) +
                      CountWords(EfClasses[i].LaterInterfaces);
        ok_int(Known, Listed);
    }
}

static
void
Test_Interfaces(
    _In_ const EF_CLASS *Class,
    _In_ IUnknown *Object)
{
    ULONG Refs = EfGetRefs(Object);

    for (UINT i = 0; i < ARRAYSIZE(Interfaces); i++)
    {
        BOOL Expected = IsListed(Class->Interfaces, Interfaces[i].Name) ||
                        (EfLater && IsListed(Class->LaterInterfaces, Interfaces[i].Name));
        IUnknown *Found = EF_BAD_POINTER;
        HRESULT Result = Object->QueryInterface(*Interfaces[i].Iid, (void **)&Found);

        if (!Expected)
        {
            ok(Result == E_NOINTERFACE, "%s gave 0x%lx\n", Interfaces[i].Name, Result);
            ok(FAILED(Result) ? Found == NULL : TRUE, "%s left the output at %p\n",
               Interfaces[i].Name, Found);
            if (SUCCEEDED(Result) && Found)
                Found->Release();
            continue;
        }

        ok(Result == S_OK && Found, "%s gave 0x%lx\n", Interfaces[i].Name, Result);
        if (FAILED(Result) || !Found)
            continue;

        IUnknown *Identity = NULL;
        ok_hr(Found->QueryInterface(IID_IUnknown, (void **)&Identity), S_OK);
        ok(Identity == Object, "%s has another identity\n", Interfaces[i].Name);
        EfRelease(Identity);

        IUnknown *Again = NULL;
        ok_hr(Found->QueryInterface(*Interfaces[i].Iid, (void **)&Again), S_OK);
        EfRelease(Again);
        Found->Release();
    }

    /* Asking a desk bar for a context menu creates a menu that refers back to it */
    if (!(Class->Flags & EFC_SELF_REFERENCE))
        ok_int(EfGetRefs(Object), Refs);
}

static
void
Test_Site(
    _In_ IUnknown *Object)
{
    IObjectWithSite *WithSite;
    CEfSite Site(NULL);

    if (FAILED(Object->QueryInterface(EF_ARGS(IObjectWithSite, &WithSite))))
        return;

    ok_hr(WithSite->SetSite(static_cast<IOleWindow *>(&Site)), S_OK);
    ok_hr(WithSite->SetSite(NULL), S_OK);
    ok(Site.Refs == 1, "The site has %ld references left\n", Site.Refs);
    ok_hr(WithSite->SetSite(NULL), S_OK);
    WithSite->Release();
}

/* Breaks the cycle between a desk bar and its band site */
static
void
CloseBar(
    _In_ IUnknown *Object)
{
    IDockingWindow *Window;
    IDeskBar *Bar;

    if (SUCCEEDED(Object->QueryInterface(EF_ARGS(IDockingWindow, &Window))))
    {
        Window->CloseDW(0);
        Window->Release();
    }

    if (SUCCEEDED(Object->QueryInterface(EF_ARGS(IDeskBar, &Bar))))
    {
        Bar->SetClient(NULL);
        Bar->Release();
    }
}

static
void
Test_Aggregation(
    _In_ const EF_CLASS *Class,
    _In_ IClassFactory *Factory)
{
    CEfSite Outer(NULL);
    IUnknown *Object = EF_BAD_POINTER;
    HRESULT Result;

    Result = Factory->CreateInstance(static_cast<IOleWindow *>(&Outer), IID_IUnknown,
                                     (void **)&Object);
    if (!(Class->Flags & EFC_AGGREGATES))
    {
        ok_hr(Result, CLASS_E_NOAGGREGATION);
        ok_ptr(Object, NULL);
        return;
    }

    ok_hr(Result, S_OK);
    if (FAILED(Result))
        return;

    /* Only IUnknown belongs to the inner object */
    IUnknown *Identity = NULL;
    ok_hr(Object->QueryInterface(IID_IUnknown, (void **)&Identity), S_OK);
    ok_ptr(Identity, Object);
    EfRelease(Identity);

    IPersist *Persist = NULL;
    ok_hr(Object->QueryInterface(EF_ARGS(IPersist, &Persist)), S_OK);
    if (Persist)
    {
        ok(Outer.Refs == 2, "The outer object has %ld references\n", Outer.Refs);
        ok_hr(Persist->QueryInterface(IID_IUnknown, (void **)&Identity), S_OK);
        ok_ptr(Identity, static_cast<IOleWindow *>(&Outer));
        EfRelease(Identity);
        Persist->Release();
    }

    ok_int(Object->Release(), 0);
    ok(Outer.Refs == 1, "The outer object has %ld references left\n", Outer.Refs);
}

static
void
Test_Class(
    _In_ const EF_CLASS *Class)
{
    IClassFactory *Factory = NULL;
    IUnknown *Object = NULL, *Second = NULL;
    HRESULT Result;

    Result = EfGetClassObject(Class->Clsid, EF_ARGS(IClassFactory, &Factory));
    if (EfLater && (Class->Flags & EFC_LATER_REMOVED))
    {
        ok_hr(Result, CLASS_E_CLASSNOTAVAILABLE);
        return;
    }

    ok_hr(Result, S_OK);
    if (FAILED(Result) || !Factory)
        return;

    Result = Factory->CreateInstance(NULL, IID_IUnknown, (void **)&Object);
    if (EfLater && (Class->Flags & EFC_LATER_NOTIMPL))
    {
        ok_hr(Result, E_NOTIMPL);
        Factory->Release();
        return;
    }

    ok_hr(Result, S_OK);
    Test_Aggregation(Class, Factory);
    if (FAILED(Result) || !Object)
    {
        Factory->Release();
        return;
    }

    ok_hr(Factory->CreateInstance(NULL, IID_IUnknown, (void **)&Second), S_OK);
    ok(Second != Object, "Both calls gave the same object\n");
    if (Second && (Class->Flags & EFC_SELF_REFERENCE))
        CloseBar(Second);
    EfRelease(Second);

    IStream *Unsupported = (IStream *)EF_BAD_POINTER;
    ok_hr(Factory->CreateInstance(NULL, EF_ARGS(IStream, &Unsupported)), E_NOINTERFACE);
    ok_ptr(Unsupported, NULL);
    Factory->Release();

    ok_hr(EfCanUnload(), S_FALSE);
    Test_Interfaces(Class, Object);
    Test_Site(Object);

    if (Class->Flags & EFC_SELF_REFERENCE)
    {
        CloseBar(Object);
        Object->Release();
        return;
    }

    ok_int(EfGetRefs(Object), 1);
    ok_int(Object->Release(), 0);
    ok_hr(EfCanUnload(), S_OK);
}

START_TEST(Classes)
{
    if (!EfStart())
        return;

    Test_Tables();

    /* A desk bar can keep the module loaded, so those classes go last */
    for (UINT Pass = 0; Pass < 2; Pass++)
    {
        for (UINT i = 0; i < EfClassCount; i++)
        {
            if (!(EfClasses[i].Flags & EFC_SELF_REFERENCE) != !Pass)
                continue;

            winetest_push_context("%s", EfClasses[i].Name);
            Test_Class(&EfClasses[i]);
            winetest_pop_context();
        }
    }
}
