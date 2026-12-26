/*
 * PROJECT:     ReactOS API Tests
 * LICENSE:     MIT
 * PURPOSE:     DirectUI x86 export names and calling conventions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <DirectUI.h>
#include <apitest.h>

template<typename T>
static T
GetExport(
    _In_ HMODULE Module,
    _In_z_ PCSTR Name)
{
    FARPROC Address = GetProcAddress(Module, Name);
    ok(Address != NULL, "Missing export %s\n", Name);
    return reinterpret_cast<T>(reinterpret_cast<void*>(Address));
}

static void
TestConstructor(
    _In_ HMODULE Module)
{
    typedef CritSecLock* (__attribute__((thiscall)) *Constructor)(CritSecLock*, CRITICAL_SECTION*);
    typedef void (__attribute__((thiscall)) *Destructor)(CritSecLock*);
    auto Construct = GetExport<Constructor>(Module,
        "??0CritSecLock@DirectUI@@QAE@PAU_RTL_CRITICAL_SECTION@@@Z");
    auto Destruct = GetExport<Destructor>(Module, "??1CritSecLock@DirectUI@@QAE@XZ");
    if (!Construct || !Destruct)
        return;

    CRITICAL_SECTION Section;
    alignas(CritSecLock) BYTE Storage[sizeof(CritSecLock)];
    auto Lock = reinterpret_cast<CritSecLock*>(Storage);
    InitializeCriticalSection(&Section);
    CritSecLock* Result = Construct(Lock, &Section);
    ok_ptr(Result, Lock);
    ok_int(Section.RecursionCount, 1);
    Destruct(Lock);
    ok_int(Section.RecursionCount, 0);
    DeleteCriticalSection(&Section);
}

template<typename T, size_t Capacity>
static void
TestProvider(
    _In_ HMODULE Module,
    _In_z_ PCSTR ConstructorName,
    _In_z_ PCSTR DestructorName)
{
    typedef T* (__attribute__((thiscall)) *Constructor)(T*);
    typedef void (__attribute__((thiscall)) *Destructor)(T*);
    auto Construct = GetExport<Constructor>(Module, ConstructorName);
    auto Destruct = GetExport<Destructor>(Module, DestructorName);
    if (!Construct || !Destruct)
        return;

    /* A derived class may place its own data immediately after the Windows 7 base. */
    struct
    {
        alignas(T) BYTE Storage[Capacity];
        DWORD Guard;
    } Slot;
    Slot.Guard = 0x12345678;
    auto Provider = reinterpret_cast<T*>(Slot.Storage);
    T* Result = Construct(Provider);
    ok_ptr(Result, Provider);
    ok_hex(Slot.Guard, 0x12345678);
    Destruct(Provider);
    ok_hex(Slot.Guard, 0x12345678);
}

static void
TestEventIds(
    _In_ HMODULE Module)
{
    static const struct
    {
        PCSTR Name;
        UID (WINAPI *Native)();
    } Events[] =
    {
        { "?Click@Button@DirectUI@@SG?AVUID@@XZ", Button::Click },
        { "?Context@Button@DirectUI@@SG?AVUID@@XZ", Button::Context },
        { "?Drag@Thumb@DirectUI@@SG?AVUID@@XZ", Thumb::Drag },
        { "?Scroll@BaseScrollBar@DirectUI@@SG?AVUID@@XZ", BaseScrollBar::Scroll },
        { "?AnimationChange@Element@DirectUI@@SG?AVUID@@XZ", Element::AnimationChange },
        { "?KeyboardNavigate@Element@DirectUI@@SG?AVUID@@XZ", Element::KeyboardNavigate }
    };

    for (const auto& Event : Events)
    {
        auto GetId = GetExport<UID* (WINAPI *)(UID*)>(Module, Event.Name);
        if (!GetId)
            continue;

        UID Id;
        UID* Result = GetId(&Id);
        ok_ptr(Result, &Id);
        ok_ptr(Id.m_Value, Event.Native().m_Value);
    }
}

static void
TestElement(
    _In_ HMODULE Module)
{
    typedef bool (__attribute__((thiscall)) *GetVisible)(Element*);
    typedef SIZE* (__attribute__((thiscall)) *Measure)(Element*, SIZE*, int, int, Surface*);
    auto Create = GetExport<decltype(&Element::Create)>(Module,
        "?Create@Element@DirectUI@@SGJIPAV12@PAKPAPAV12@@Z");
    auto Visible = GetExport<GetVisible>(Module, "?GetVisible@Element@DirectUI@@QAE_NXZ");
    auto Property = GetExport<decltype(&Element::VisibleProp)>(Module,
        "?VisibleProp@Element@DirectUI@@SGPBUPropertyInfo@2@XZ");
    auto GetSize = GetExport<Measure>(Module,
        "?GetContentSize@Element@DirectUI@@UAE?AUtagSIZE@@HHPAVSurface@2@@Z");
    if (!Create || !Visible || !Property || !GetSize)
        return;

    ok_ptr(Property(), Element::VisibleProp());
    Element* Target = NULL;
    HRESULT hr = Create(0, NULL, NULL, &Target);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    ok_hex(Target->SetVisible(false), S_OK);
    ok(!Visible(Target), "Element should be hidden\n");
    ok_hex(Target->SetVisible(true), S_OK);
    ok(Visible(Target), "Element should be visible\n");

    ok_hex(Target->SetContentString(L"DirectUI"), S_OK);
    SIZE Expected = Target->Element::GetContentSize(300, 100, NULL);
    SIZE Size = { -1, -1 };
    SIZE* Result = GetSize(Target, &Size, 300, 100, NULL);
    ok_ptr(Result, &Size);
    ok_int(Size.cx, Expected.cx);
    ok_int(Size.cy, Expected.cy);
    Target->Destroy(false);
}

START_TEST(Exports)
{
    HMODULE Module = GetModuleHandleW(L"dui70.dll");
    auto Init = GetExport<decltype(&InitProcessPriv)>(Module, "InitProcessPriv");
    auto Uninit = GetExport<decltype(&UnInitProcessPriv)>(Module, "UnInitProcessPriv");
    auto Start = GetExport<decltype(&InitThread)>(Module, "InitThread");
    auto Stop = GetExport<decltype(&UnInitThread)>(Module, "UnInitThread");
    if (!Init || !Uninit || !Start || !Stop)
        return;

    HRESULT hr = Init(ROSUI_VERSION_WIN7, NULL, FALSE, false);
    ok_hex(hr, S_OK);
    if (FAILED(hr))
        return;

    hr = Start(0);
    ok_hex(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        hr = RegisterAllControls();
        ok_hex(hr, S_OK);
        if (SUCCEEDED(hr))
        {
            auto Name = GetExport<int*>(Module, "?NameProperty@Schema@DirectUI@@2HA");
            ok_ptr(Name, &Schema::NameProperty);
            TestConstructor(Module);
            TestProvider<ElementProvider, 0x8C>(Module,
                "??0ElementProvider@DirectUI@@QAE@XZ", "??1ElementProvider@DirectUI@@UAE@XZ");
            TestProvider<HWNDElementProvider, 0x90>(Module,
                "??0HWNDElementProvider@DirectUI@@QAE@XZ", "??1HWNDElementProvider@DirectUI@@UAE@XZ");
            TestEventIds(Module);
            TestElement(Module);
        }
        Stop();
    }
    Uninit(NULL);
}
