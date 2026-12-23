/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     locale objects: facet tables, the classic and global locales, named locales
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <locale>
#include <clocale>
#include <cstring>
#include <new>
#include <intrin.h>

#define WIN32_LEAN_AND_MEAN
#include <windef.h>
#include <winbase.h>

namespace
{
    /* Category order of _Rt_locale_impl::_Names */
    const std::locale::category RtcppCategories[6] = {
        std::locale::collate, std::locale::ctype, std::locale::monetary,
        std::locale::numeric, std::locale::time, std::locale::messages
    };

    const char *const RtcppCategoryNames[6] = {
        "LC_COLLATE", "LC_CTYPE", "LC_MONETARY", "LC_NUMERIC", "LC_TIME", "LC_MESSAGES"
    };

    long RtcppIdCounter;

    /* Short spin locks: the global locale pointer and the classic locale build */
    class RtcppSpinLock
    {
    public:
        void
        Acquire() noexcept
        {
            while (_InterlockedCompareExchange(&Held, 1, 0) != 0)
                SwitchToThread();
        }

        void Release() noexcept { _InterlockedExchange(&Held, 0); }

    private:
        long Held = 0;
    };

    RtcppSpinLock RtcppGlobalLock;
    std::_Rt_locale_impl *RtcppGlobalImpl;

    long RtcppClassicState;
    std::_Rt_locale_impl *RtcppClassicImpl;
    alignas(std::locale) unsigned char RtcppClassicStorage[sizeof(std::locale)];

    using RtcppMakeFacet = const std::locale::facet *(*)(const char *Name, const std::_Rt_locale_desc &Desc);

    struct RTCPP_STANDARD_FACET
    {
        std::locale::id *Id;
        std::locale::category Category;
        const std::locale::facet *Classic;
        RtcppMakeFacet MakeNamed;
    };

    template <class Facet>
    const std::locale::facet *
    RtcppMakeByname(
        const char *Name,
        const std::_Rt_locale_desc &)
    {
        return new Facet(Name);
    }

    /* Facets with no named form: the named locale shares the classic one */
    const std::locale::facet *
    RtcppMakeNone(
        const char *,
        const std::_Rt_locale_desc &)
    {
        return nullptr;
    }

    template <class Facet>
    const std::locale::facet *
    RtcppMakeClassic()
    {
        return new Facet(1);
    }

    std::_Rt_locale_impl *
    RtcppNewImpl(
        size_t Count)
    {
        std::_Rt_locale_impl *Impl = new std::_Rt_locale_impl;

        Impl->_Refs = 1;
        Impl->_Permanent = false;
        Impl->_Count = Count;
        Impl->_Facets = new const std::locale::facet *[Count];
        for (size_t Index = 0; Index < Count; Index++)
            Impl->_Facets[Index] = nullptr;
        return Impl;
    }

    size_t
    RtcppIdCount() noexcept
    {
        return static_cast<size_t>(*static_cast<volatile long *>(&RtcppIdCounter)) + 1;
    }

    void
    RtcppSetFacet(
        std::_Rt_locale_impl *Impl,
        size_t Index,
        const std::locale::facet *Facet)
    {
        if (Index >= Impl->_Count)
        {
            size_t Count = Index + 8;
            const std::locale::facet **Grown = new const std::locale::facet *[Count];

            for (size_t Slot = 0; Slot < Count; Slot++)
                Grown[Slot] = Slot < Impl->_Count ? Impl->_Facets[Slot] : nullptr;
            delete[] Impl->_Facets;
            Impl->_Facets = Grown;
            Impl->_Count = Count;
        }

        if (Facet)
            Facet->_Rt_acquire();
        if (Impl->_Facets[Index])
            Impl->_Facets[Index]->_Rt_release();
        Impl->_Facets[Index] = Facet;
    }

    std::_Rt_locale_impl *
    RtcppCopyImpl(
        const std::_Rt_locale_impl *Source)
    {
        size_t Count = RtcppIdCount();
        if (Count < Source->_Count)
            Count = Source->_Count;

        std::_Rt_locale_impl *Impl = RtcppNewImpl(Count);
        for (size_t Index = 0; Index < Source->_Count; Index++)
        {
            Impl->_Facets[Index] = Source->_Facets[Index];
            if (Impl->_Facets[Index])
                Impl->_Facets[Index]->_Rt_acquire();
        }
        for (int Slot = 0; Slot < 6; Slot++)
            Impl->_Names[Slot] = Source->_Names[Slot];
        return Impl;
    }

    /* Every standard facet, with its category and the classic instance */
    struct RtcppFacetTable
    {
        RTCPP_STANDARD_FACET Entries[40];
        size_t Count = 0;

        void
        Add(
            std::locale::id &Id,
            std::locale::category Category,
            const std::locale::facet *Classic,
            RtcppMakeFacet MakeNamed)
        {
            Entries[Count].Id = &Id;
            Entries[Count].Category = Category;
            Entries[Count].Classic = Classic;
            Entries[Count].MakeNamed = MakeNamed;
            Count++;
        }
    };

    RtcppFacetTable *RtcppFacets;

    void
    RtcppBuildTable()
    {
        using namespace std;
        RtcppFacetTable *Table = new RtcppFacetTable;

        Table->Add(std::collate<char>::id, locale::collate, RtcppMakeClassic<std::collate<char>>(), RtcppMakeByname<collate_byname<char>>);
        Table->Add(std::collate<wchar_t>::id, locale::collate, RtcppMakeClassic<std::collate<wchar_t>>(), RtcppMakeByname<collate_byname<wchar_t>>);

        Table->Add(std::ctype<char>::id, locale::ctype, new std::ctype<char>(nullptr, false, 1), RtcppMakeByname<ctype_byname<char>>);
        Table->Add(std::ctype<wchar_t>::id, locale::ctype, RtcppMakeClassic<std::ctype<wchar_t>>(), RtcppMakeByname<ctype_byname<wchar_t>>);
        Table->Add(codecvt<char, char, mbstate_t>::id, locale::ctype, RtcppMakeClassic<codecvt<char, char, mbstate_t>>(), RtcppMakeNone);
        Table->Add(codecvt<wchar_t, char, mbstate_t>::id, locale::ctype, RtcppMakeClassic<codecvt<wchar_t, char, mbstate_t>>(),
                   RtcppMakeByname<codecvt_byname<wchar_t, char, mbstate_t>>);
        Table->Add(codecvt<char16_t, char, mbstate_t>::id, locale::ctype, RtcppMakeClassic<codecvt<char16_t, char, mbstate_t>>(), RtcppMakeNone);
        Table->Add(codecvt<char32_t, char, mbstate_t>::id, locale::ctype, RtcppMakeClassic<codecvt<char32_t, char, mbstate_t>>(), RtcppMakeNone);
        Table->Add(codecvt<char16_t, char8_t, mbstate_t>::id, locale::ctype, RtcppMakeClassic<codecvt<char16_t, char8_t, mbstate_t>>(), RtcppMakeNone);
        Table->Add(codecvt<char32_t, char8_t, mbstate_t>::id, locale::ctype, RtcppMakeClassic<codecvt<char32_t, char8_t, mbstate_t>>(), RtcppMakeNone);

        Table->Add(moneypunct<char, false>::id, locale::monetary, RtcppMakeClassic<moneypunct<char, false>>(), RtcppMakeByname<moneypunct_byname<char, false>>);
        Table->Add(moneypunct<char, true>::id, locale::monetary, RtcppMakeClassic<moneypunct<char, true>>(), RtcppMakeByname<moneypunct_byname<char, true>>);
        Table->Add(moneypunct<wchar_t, false>::id, locale::monetary, RtcppMakeClassic<moneypunct<wchar_t, false>>(), RtcppMakeByname<moneypunct_byname<wchar_t, false>>);
        Table->Add(moneypunct<wchar_t, true>::id, locale::monetary, RtcppMakeClassic<moneypunct<wchar_t, true>>(), RtcppMakeByname<moneypunct_byname<wchar_t, true>>);
        Table->Add(money_get<char>::id, locale::monetary, RtcppMakeClassic<money_get<char>>(), RtcppMakeNone);
        Table->Add(money_get<wchar_t>::id, locale::monetary, RtcppMakeClassic<money_get<wchar_t>>(), RtcppMakeNone);
        Table->Add(money_put<char>::id, locale::monetary, RtcppMakeClassic<money_put<char>>(), RtcppMakeNone);
        Table->Add(money_put<wchar_t>::id, locale::monetary, RtcppMakeClassic<money_put<wchar_t>>(), RtcppMakeNone);

        Table->Add(numpunct<char>::id, locale::numeric, RtcppMakeClassic<numpunct<char>>(), RtcppMakeByname<numpunct_byname<char>>);
        Table->Add(numpunct<wchar_t>::id, locale::numeric, RtcppMakeClassic<numpunct<wchar_t>>(), RtcppMakeByname<numpunct_byname<wchar_t>>);
        Table->Add(num_get<char>::id, locale::numeric, RtcppMakeClassic<num_get<char>>(), RtcppMakeNone);
        Table->Add(num_get<wchar_t>::id, locale::numeric, RtcppMakeClassic<num_get<wchar_t>>(), RtcppMakeNone);
        Table->Add(num_put<char>::id, locale::numeric, RtcppMakeClassic<num_put<char>>(), RtcppMakeNone);
        Table->Add(num_put<wchar_t>::id, locale::numeric, RtcppMakeClassic<num_put<wchar_t>>(), RtcppMakeNone);

        Table->Add(time_get<char>::id, locale::time, RtcppMakeClassic<time_get<char>>(), RtcppMakeByname<time_get_byname<char>>);
        Table->Add(time_get<wchar_t>::id, locale::time, RtcppMakeClassic<time_get<wchar_t>>(), RtcppMakeByname<time_get_byname<wchar_t>>);
        Table->Add(time_put<char>::id, locale::time, RtcppMakeClassic<time_put<char>>(), RtcppMakeByname<time_put_byname<char>>);
        Table->Add(time_put<wchar_t>::id, locale::time, RtcppMakeClassic<time_put<wchar_t>>(), RtcppMakeByname<time_put_byname<wchar_t>>);

        Table->Add(std::messages<char>::id, locale::messages, RtcppMakeClassic<std::messages<char>>(), RtcppMakeByname<messages_byname<char>>);
        Table->Add(std::messages<wchar_t>::id, locale::messages, RtcppMakeClassic<std::messages<wchar_t>>(), RtcppMakeByname<messages_byname<wchar_t>>);

        RtcppFacets = Table;
    }

    /* Builds the C locale once; callers that race the first build wait for it */
    void
    RtcppEnsureClassic() noexcept
    {
        if (*static_cast<volatile long *>(&RtcppClassicState) == 2)
            return;

        if (_InterlockedCompareExchange(&RtcppClassicState, 1, 0) == 0)
        {
            RtcppBuildTable();

            std::_Rt_locale_impl *Impl = RtcppNewImpl(RtcppIdCount() + 8);
            Impl->_Permanent = true;
            for (size_t Index = 0; Index < RtcppFacets->Count; Index++)
                RtcppSetFacet(Impl, RtcppFacets->Entries[Index].Id->_Rt_get(), RtcppFacets->Entries[Index].Classic);
            for (int Slot = 0; Slot < 6; Slot++)
                Impl->_Names[Slot] = "C";

            RtcppClassicImpl = Impl;
            new (RtcppClassicStorage) std::locale(Impl);
            _InterlockedExchange(&RtcppClassicState, 2);
            return;
        }

        while (*static_cast<volatile long *>(&RtcppClassicState) != 2)
            SwitchToThread();
    }

    /* Replaces the facets of the categories in Cats with those of the named locale */
    void
    RtcppApplyName(
        std::_Rt_locale_impl *Impl,
        const char *Name,
        std::locale::category Cats)
    {
        std::_Rt_locale_desc Desc;
        std::string Canonical;

        if (!std::_Rt_locale_lookup(Name, Desc, &Canonical))
            std::_Rt_throw_runtime_error("locale name not valid");

        const bool Classic = Desc._Lcid == 0 && Desc._Code_page == 0;
        for (size_t Index = 0; Index < RtcppFacets->Count; Index++)
        {
            const RTCPP_STANDARD_FACET &Entry = RtcppFacets->Entries[Index];

            if (!(Entry.Category & Cats))
                continue;

            const std::locale::facet *Facet = Classic ? nullptr : Entry.MakeNamed(Canonical.c_str(), Desc);
            if (!Facet)
                Facet = Entry.Classic;
            RtcppSetFacet(Impl, Entry.Id->_Rt_get(), Facet);
        }

        for (int Slot = 0; Slot < 6; Slot++)
        {
            if (RtcppCategories[Slot] & Cats)
                Impl->_Names[Slot] = Canonical;
        }
    }

    /* Splits "LC_COLLATE=x;LC_CTYPE=y;..." into its parts; false when Name is not of that form */
    bool
    RtcppApplyComposite(
        std::_Rt_locale_impl *Impl,
        const char *Name,
        std::locale::category Cats)
    {
        if (strncmp(Name, "LC_", 3) != 0)
            return false;

        const char *Cursor = Name;
        while (*Cursor)
        {
            const char *Equal = strchr(Cursor, '=');
            if (!Equal)
                std::_Rt_throw_runtime_error("locale name not valid");

            const char *End = strchr(Equal + 1, ';');
            if (!End)
                End = Equal + strlen(Equal);

            const std::string Key(Cursor, static_cast<size_t>(Equal - Cursor));
            const std::string Value(Equal + 1, static_cast<size_t>(End - Equal - 1));
            bool Known = false;

            for (int Slot = 0; Slot < 6; Slot++)
            {
                if (Key == RtcppCategoryNames[Slot])
                {
                    Known = true;
                    if (RtcppCategories[Slot] & Cats)
                        RtcppApplyName(Impl, Value.c_str(), RtcppCategories[Slot]);
                }
            }
            if (!Known)
                std::_Rt_throw_runtime_error("locale name not valid");

            Cursor = *End ? End + 1 : End;
        }
        return true;
    }

    std::_Rt_locale_impl *
    RtcppGlobalAcquire() noexcept
    {
        RtcppEnsureClassic();
        RtcppGlobalLock.Acquire();
        std::_Rt_locale_impl *Impl = RtcppGlobalImpl ? RtcppGlobalImpl : RtcppClassicImpl;
        std::_Rt_locale_acquire(Impl);
        RtcppGlobalLock.Release();
        return Impl;
    }

    /* Releases an impl that a failed constructor still owns */
    struct RtcppImplGuard
    {
        std::_Rt_locale_impl *Impl;

        ~RtcppImplGuard()
        {
            if (Impl)
                std::_Rt_locale_destroy(Impl);
        }
    };
}

size_t
std::_Rt_locale_assign_id(
    long *Slot) noexcept
{
    const long Fresh = _InterlockedIncrement(&RtcppIdCounter);
    const long Seen = _InterlockedCompareExchange(Slot, Fresh, 0);

    /* Another thread won the race; the fresh number is simply never used */
    return static_cast<size_t>(Seen ? Seen : Fresh);
}

void
std::_Rt_locale_destroy(
    _Rt_locale_impl *Impl) noexcept
{
    for (size_t Index = 0; Index < Impl->_Count; Index++)
    {
        if (Impl->_Facets[Index])
            Impl->_Facets[Index]->_Rt_release();
    }
    delete[] Impl->_Facets;
    delete Impl;
}

std::_Rt_locale_impl *
std::_Rt_locale_with_facet(
    const _Rt_locale_impl *Source,
    const locale::facet *New,
    size_t Index)
{
    RtcppImplGuard Guard{ RtcppCopyImpl(Source) };

    RtcppSetFacet(Guard.Impl, Index, New);
    for (int Slot = 0; Slot < 6; Slot++)
        Guard.Impl->_Names[Slot] = "*";

    _Rt_locale_impl *Impl = Guard.Impl;
    Guard.Impl = nullptr;
    return Impl;
}

std::locale::locale() noexcept : _Impl(RtcppGlobalAcquire())
{
}

std::locale::locale(
    const char *Name) : _Impl(nullptr)
{
    if (!Name)
        _Rt_throw_runtime_error("locale name is null");

    RtcppEnsureClassic();
    RtcppImplGuard Guard{ RtcppCopyImpl(RtcppClassicImpl) };
    if (!RtcppApplyComposite(Guard.Impl, Name, all))
        RtcppApplyName(Guard.Impl, Name, all);
    _Impl = Guard.Impl;
    Guard.Impl = nullptr;
}

std::locale::locale(
    const locale &Other,
    const char *Name,
    category Cats) : _Impl(nullptr)
{
    if (!Name)
        _Rt_throw_runtime_error("locale name is null");

    RtcppEnsureClassic();
    RtcppImplGuard Guard{ RtcppCopyImpl(Other._Impl) };
    if (!RtcppApplyComposite(Guard.Impl, Name, Cats))
        RtcppApplyName(Guard.Impl, Name, Cats);
    _Impl = Guard.Impl;
    Guard.Impl = nullptr;
}

std::locale::locale(
    const locale &Other,
    const locale &One,
    category Cats) : _Impl(nullptr)
{
    RtcppEnsureClassic();
    RtcppImplGuard Guard{ RtcppCopyImpl(Other._Impl) };

    for (size_t Index = 0; Index < RtcppFacets->Count; Index++)
    {
        const RTCPP_STANDARD_FACET &Entry = RtcppFacets->Entries[Index];

        if (Entry.Category & Cats)
            RtcppSetFacet(Guard.Impl, Entry.Id->_Rt_get(), One._Rt_find(Entry.Id->_Rt_get()));
    }

    /* The result keeps a name only when both sides had one */
    bool Named = true;
    for (int Slot = 0; Slot < 6; Slot++)
    {
        if (Other._Impl->_Names[Slot] == "*" || One._Impl->_Names[Slot] == "*")
            Named = false;
    }
    for (int Slot = 0; Slot < 6; Slot++)
    {
        if (!Named)
            Guard.Impl->_Names[Slot] = "*";
        else if (RtcppCategories[Slot] & Cats)
            Guard.Impl->_Names[Slot] = One._Impl->_Names[Slot];
    }

    _Impl = Guard.Impl;
    Guard.Impl = nullptr;
}

std::string
std::locale::name() const
{
    bool Same = true;

    for (int Slot = 0; Slot < 6; Slot++)
    {
        if (_Impl->_Names[Slot] == "*")
            return "*";
        if (_Impl->_Names[Slot] != _Impl->_Names[0])
            Same = false;
    }
    if (Same)
        return _Impl->_Names[0];

    std::string Composite;
    for (int Slot = 0; Slot < 6; Slot++)
    {
        if (Slot)
            Composite += ';';
        Composite += RtcppCategoryNames[Slot];
        Composite += '=';
        Composite += _Impl->_Names[Slot];
    }
    return Composite;
}

bool
std::locale::operator==(
    const locale &Other) const
{
    if (_Impl == Other._Impl)
        return true;

    const std::string Mine = name();
    return Mine != "*" && Mine == Other.name();
}

std::locale
std::locale::global(
    const locale &Loc)
{
    RtcppEnsureClassic();
    _Rt_locale_acquire(Loc._Impl);

    RtcppGlobalLock.Acquire();
    _Rt_locale_impl *Old = RtcppGlobalImpl ? RtcppGlobalImpl : RtcppClassicImpl;
    RtcppGlobalImpl = Loc._Impl;
    RtcppGlobalLock.Release();

    /* The C library follows when the name means something to it */
    const std::string Name = Loc.name();
    if (Name == "C")
        setlocale(LC_ALL, "C");

    /* The reference the global slot held moves into the returned object */
    return locale(Old);
}

const std::locale &
std::locale::classic()
{
    RtcppEnsureClassic();
    return *reinterpret_cast<const locale *>(RtcppClassicStorage);
}
