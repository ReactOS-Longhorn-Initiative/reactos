/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Windows x86 calling conventions for DirectUI exports
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <new>

/* Windows 7 clients derive from these providers and allocate their own storage. */
static_assert(sizeof(ElementProvider) == 0x8C, "ElementProvider layout");
static_assert(sizeof(HWNDElementProvider) == 0x90, "HWNDElementProvider layout");

/* MSVC constructors return this in EAX. */
#define DEFINE_CONSTRUCTOR(Type)                 \
    extern "C" Type*                             \
    __attribute__((thiscall))                    \
    Construct##Type(                             \
        _Out_ Type* Storage)                     \
    {                                            \
        return new (Storage) Type();             \
    }

DEFINE_CONSTRUCTOR(BorderLayout)
DEFINE_CONSTRUCTOR(Button)
DEFINE_CONSTRUCTOR(Edit)
DEFINE_CONSTRUCTOR(Element)
DEFINE_CONSTRUCTOR(ElementProvider)
DEFINE_CONSTRUCTOR(FillLayout)
DEFINE_CONSTRUCTOR(HWNDElement)
DEFINE_CONSTRUCTOR(HWNDElementProvider)
DEFINE_CONSTRUCTOR(Layout)
DEFINE_CONSTRUCTOR(RefcountBase)
DEFINE_CONSTRUCTOR(Thumb)
DEFINE_CONSTRUCTOR(Viewer)

/* Abstract classes and protected constructors need the base constructor entry point. */
#define DEFINE_BASE_CONSTRUCTOR(Type, Symbol)             \
    extern "C" void __attribute__((thiscall))             \
    Init##Type(_Out_ Type* Storage) __asm__(Symbol);      \
                                                          \
    extern "C" Type*                                      \
    __attribute__((thiscall))                             \
    Construct##Type(                                      \
        _Out_ Type* Storage)                              \
    {                                                     \
        Init##Type(Storage);                              \
        return Storage;                                   \
    }

DEFINE_BASE_CONSTRUCTOR(ClassInfoBase, "__ZN8DirectUI13ClassInfoBaseC1Ev")
DEFINE_BASE_CONSTRUCTOR(ElementProxy, "__ZN8DirectUI12ElementProxyC1Ev")
DEFINE_BASE_CONSTRUCTOR(HWNDElementProxy, "__ZN8DirectUI16HWNDElementProxyC1Ev")
DEFINE_BASE_CONSTRUCTOR(IProvider, "__ZN8DirectUI9IProviderC1Ev")
DEFINE_BASE_CONSTRUCTOR(ProviderProxy, "__ZN8DirectUI13ProviderProxyC1Ev")

extern "C" CCBaseScrollBar*
__attribute__((thiscall))
ConstructCCBaseScrollBar(
    _Out_ CCBaseScrollBar* Storage,
    _In_ DWORD Style)
{
    return new (Storage) CCBaseScrollBar(Style);
}

extern "C" CritSecLock*
__attribute__((thiscall))
ConstructCritSecLock(
    _Out_ CritSecLock* Storage,
    _Inout_ CRITICAL_SECTION* Lock)
{
    return new (Storage) CritSecLock(Lock);
}

extern "C" DCSurface*
__attribute__((thiscall))
ConstructDCSurface(
    _Out_ DCSurface* Storage,
    _In_ HDC Dc)
{
    return new (Storage) DCSurface(Dc);
}

/* MSVC passes a hidden result pointer for UID and for member functions returning SIZE. */
#define DEFINE_EVENT_ID(Type, Method)            \
    extern "C" UID*                              \
    WINAPI                                       \
    Type##Method(                                \
        _Out_ UID* Result)                       \
    {                                            \
        *Result = Type::Method();                \
        return Result;                           \
    }

DEFINE_EVENT_ID(BaseScrollBar, Scroll)
DEFINE_EVENT_ID(Button, Click)
DEFINE_EVENT_ID(Button, Context)
DEFINE_EVENT_ID(Element, AnimationChange)
DEFINE_EVENT_ID(Element, KeyboardNavigate)
DEFINE_EVENT_ID(Thumb, Drag)

#define DEFINE_MEASURE(Type, Name, Method)                           \
    extern "C" SIZE*                                                 \
    __attribute__((thiscall))                                        \
    Type##Name(                                                      \
        _In_ Type* Target,                                           \
        _Out_ SIZE* Result,                                          \
        _In_ int Width,                                              \
        _In_ int Height,                                             \
        _In_opt_ Surface* Context)                                   \
    {                                                                \
        *Result = Target->Type::Method(Width, Height, Context);       \
        return Result;                                               \
    }

DEFINE_MEASURE(Edit, GetContentSize, GetContentSize)
DEFINE_MEASURE(Element, GetContentSize, GetContentSize)
DEFINE_MEASURE(Element, UpdateDesiredSize, _UpdateDesiredSize)
DEFINE_MEASURE(Viewer, SelfLayoutUpdateDesiredSize, _SelfLayoutUpdateDesiredSize)

/* The protected base implementation must bypass virtual dispatch. */
extern "C" SIZE
__attribute__((thiscall))
MeasureElement(
    _In_ Element* Target,
    _In_ int Width,
    _In_ int Height,
    _In_opt_ Surface* Context) __asm__("__ZN8DirectUI7Element28_SelfLayoutUpdateDesiredSizeEiiPNS_7SurfaceE");

extern "C" SIZE*
__attribute__((thiscall))
ElementSelfLayoutUpdateDesiredSize(
    _In_ Element* Target,
    _Out_ SIZE* Result,
    _In_ int Width,
    _In_ int Height,
    _In_opt_ Surface* Context)
{
    *Result = MeasureElement(Target, Width, Height, Context);
    return Result;
}

#define DEFINE_LAYOUT_MEASURE(Type)                                                         \
    extern "C" SIZE*                                                                        \
    __attribute__((thiscall))                                                               \
    Type##UpdateDesiredSize(                                                                \
        _In_ Type* Target,                                                                  \
        _Out_ SIZE* Result,                                                                 \
        _In_ Element* Container,                                                            \
        _In_ int Width,                                                                     \
        _In_ int Height,                                                                    \
        _In_opt_ Surface* Context)                                                          \
    {                                                                                       \
        *Result = Target->Type::UpdateDesiredSize(Container, Width, Height, Context);         \
        return Result;                                                                      \
    }

DEFINE_LAYOUT_MEASURE(BorderLayout)
DEFINE_LAYOUT_MEASURE(FillLayout)
