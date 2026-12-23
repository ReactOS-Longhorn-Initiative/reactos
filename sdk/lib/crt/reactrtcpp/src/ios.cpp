/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     ios_base and the iostream error category
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <ios>
#include <new>
#include <cstring>
#include <intrin.h>

namespace
{
    /* Fixed identity, so iostream codes compare equal across modules */
    constexpr unsigned long long RtcppIostreamIdentity = 4;

    class RtcppIostreamCategory final : public std::error_category
    {
    public:
        constexpr RtcppIostreamCategory() noexcept : error_category(RtcppIostreamIdentity)
        {
        }

        const char *
        name() const noexcept override
        {
            return "iostream";
        }

        std::string
        message(
            int Value) const override
        {
            if (Value == static_cast<int>(std::io_errc::stream))
                return "iostream stream error";
            return "unknown iostream error";
        }
    };

    constinit RtcppIostreamCategory RtcppIostream;

    long RtcppNextWordIndex;
    bool RtcppSyncWithStdio = true;
}

const std::error_category &
std::iostream_category() noexcept
{
    return RtcppIostream;
}

std::ios_base::ios_base()
    : _Flags(skipws | dec), _Precision(6), _Width(0), _State(goodbit), _Except(goodbit), _Iwords(nullptr), _Pwords(nullptr),
      _Word_count(0), _Callbacks(nullptr), _Callback_count(0), _Iword_dummy(0), _Pword_dummy(nullptr)
{
}

std::ios_base::~ios_base()
{
    _Rt_call_callbacks(erase_event);
    _Rt_free_words();
    delete[] _Callbacks;
}

void
std::ios_base::_Rt_init_base()
{
    _Flags = skipws | dec;
    _Precision = 6;
    _Width = 0;
    _State = goodbit;
    _Except = goodbit;
    _Loc = locale();
    _Rt_free_words();
    delete[] _Callbacks;
    _Callbacks = nullptr;
    _Callback_count = 0;
}

void
std::ios_base::_Rt_free_words() noexcept
{
    delete[] _Iwords;
    delete[] _Pwords;
    _Iwords = nullptr;
    _Pwords = nullptr;
    _Word_count = 0;
}

void
std::ios_base::_Rt_set_state(
    iostate New,
    bool Rethrow)
{
    _State = New;
    if (Rethrow)
    {
        if (_Except & badbit)
            throw;
        return;
    }
    if (_State & _Except)
    {
        if (_State & _Except & badbit)
            throw failure("ios_base::badbit set");
        if (_State & _Except & failbit)
            throw failure("ios_base::failbit set");
        throw failure("ios_base::eofbit set");
    }
}

std::locale
std::ios_base::imbue(
    const locale &Loc)
{
    locale Old = _Loc;

    _Loc = Loc;
    _Rt_call_callbacks(imbue_event);
    return Old;
}

int
std::ios_base::xalloc()
{
    return static_cast<int>(_InterlockedIncrement(&RtcppNextWordIndex) - 1);
}

/* Grows both word arrays so Index is valid; false when memory runs out */
static
bool
RtcppGrowWords(
    long *&Iwords,
    void **&Pwords,
    int &Count,
    int Index)
{
    if (Index < Count)
        return true;

    const int NewCount = Index + 1 > Count * 2 ? Index + 1 : Count * 2;
    long *NewIwords = new (std::nothrow) long[NewCount];
    void **NewPwords = new (std::nothrow) void *[NewCount];

    if (!NewIwords || !NewPwords)
    {
        delete[] NewIwords;
        delete[] NewPwords;
        return false;
    }

    for (int Slot = 0; Slot < NewCount; Slot++)
    {
        NewIwords[Slot] = Slot < Count ? Iwords[Slot] : 0;
        NewPwords[Slot] = Slot < Count ? Pwords[Slot] : nullptr;
    }

    delete[] Iwords;
    delete[] Pwords;
    Iwords = NewIwords;
    Pwords = NewPwords;
    Count = NewCount;
    return true;
}

long &
std::ios_base::iword(
    int Index)
{
    if (Index < 0 || !RtcppGrowWords(_Iwords, _Pwords, _Word_count, Index))
    {
        _Iword_dummy = 0;
        _Rt_set_state(_State | badbit, false);
        return _Iword_dummy;
    }
    return _Iwords[Index];
}

void *&
std::ios_base::pword(
    int Index)
{
    if (Index < 0 || !RtcppGrowWords(_Iwords, _Pwords, _Word_count, Index))
    {
        _Pword_dummy = nullptr;
        _Rt_set_state(_State | badbit, false);
        return _Pword_dummy;
    }
    return _Pwords[Index];
}

void
std::ios_base::register_callback(
    event_callback Callback,
    int Index)
{
    _Rt_callback *Grown = new _Rt_callback[_Callback_count + 1];

    for (int Slot = 0; Slot < _Callback_count; Slot++)
        Grown[Slot] = _Callbacks[Slot];
    Grown[_Callback_count]._Function = Callback;
    Grown[_Callback_count]._Index = Index;
    delete[] _Callbacks;
    _Callbacks = Grown;
    _Callback_count++;
}

/* Callbacks run in the opposite order of registration */
void
std::ios_base::_Rt_call_callbacks(
    event Event)
{
    for (int Slot = _Callback_count; Slot > 0; Slot--)
        _Callbacks[Slot - 1]._Function(Event, *this, _Callbacks[Slot - 1]._Index);
}

void
std::ios_base::_Rt_copy_base(
    const ios_base &Other)
{
    long *NewIwords = nullptr;
    void **NewPwords = nullptr;
    _Rt_callback *NewCallbacks = nullptr;

    if (Other._Word_count)
    {
        NewIwords = new long[Other._Word_count];
        NewPwords = new (std::nothrow) void *[Other._Word_count];
        if (!NewPwords)
        {
            delete[] NewIwords;
            throw std::bad_alloc();
        }
        memcpy(NewIwords, Other._Iwords, sizeof(*NewIwords) * Other._Word_count);
        memcpy(NewPwords, Other._Pwords, sizeof(*NewPwords) * Other._Word_count);
    }
    if (Other._Callback_count)
    {
        NewCallbacks = new (std::nothrow) _Rt_callback[Other._Callback_count];
        if (!NewCallbacks)
        {
            delete[] NewIwords;
            delete[] NewPwords;
            throw std::bad_alloc();
        }
        for (int Slot = 0; Slot < Other._Callback_count; Slot++)
            NewCallbacks[Slot] = Other._Callbacks[Slot];
    }

    _Rt_free_words();
    delete[] _Callbacks;
    _Iwords = NewIwords;
    _Pwords = NewPwords;
    _Word_count = Other._Word_count;
    _Callbacks = NewCallbacks;
    _Callback_count = Other._Callback_count;
    _Flags = Other._Flags;
    _Precision = Other._Precision;
    _Width = Other._Width;
    _Loc = Other._Loc;
}

void
std::ios_base::_Rt_swap_base(
    ios_base &Other) noexcept
{
    std::swap(_Flags, Other._Flags);
    std::swap(_Precision, Other._Precision);
    std::swap(_Width, Other._Width);
    std::swap(_State, Other._State);
    std::swap(_Except, Other._Except);
    std::swap(_Iwords, Other._Iwords);
    std::swap(_Pwords, Other._Pwords);
    std::swap(_Word_count, Other._Word_count);
    std::swap(_Callbacks, Other._Callbacks);
    std::swap(_Callback_count, Other._Callback_count);

    locale Held = _Loc;
    _Loc = Other._Loc;
    Other._Loc = Held;
}

/* The standard streams always go through the C runtime, so turning sync off changes nothing */
bool
std::ios_base::sync_with_stdio(
    bool Sync)
{
    const bool Old = RtcppSyncWithStdio;

    RtcppSyncWithStdio = Sync;
    return Old;
}
