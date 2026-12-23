/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     The per wrapped buffer locks behind basic_syncbuf
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <syncstream>
#include <rtcpp/sync.h>
#include <new>

namespace
{
    struct RTCPP_SYNC_ENTRY
    {
        const void *Wrapped;
        long Users;
        std::_Rt_srw_storage Lock;
        RTCPP_SYNC_ENTRY *Next;
    };

    /* Zero is the unlocked state, so the table lock needs no initializer */
    std::_Rt_srw_storage RtcppTableLock;
    RTCPP_SYNC_ENTRY *RtcppEntries;
}

void *
std::_Rt_syncbuf_attach(
    const void *Wrapped)
{
    _Rt_srw_guard Guard(RtcppTableLock);

    for (RTCPP_SYNC_ENTRY *Entry = RtcppEntries; Entry; Entry = Entry->Next)
    {
        if (Entry->Wrapped == Wrapped)
        {
            Entry->Users++;
            return Entry;
        }
    }

    RTCPP_SYNC_ENTRY *Entry = new RTCPP_SYNC_ENTRY;
    Entry->Wrapped = Wrapped;
    Entry->Users = 1;
    Entry->Next = RtcppEntries;
    RtcppEntries = Entry;
    return Entry;
}

void
std::_Rt_syncbuf_detach(
    void *Opaque) noexcept
{
    RTCPP_SYNC_ENTRY *const Target = static_cast<RTCPP_SYNC_ENTRY *>(Opaque);
    _Rt_srw_guard Guard(RtcppTableLock);

    if (--Target->Users != 0)
        return;

    for (RTCPP_SYNC_ENTRY **Link = &RtcppEntries; *Link; Link = &(*Link)->Next)
    {
        if (*Link == Target)
        {
            *Link = Target->Next;
            break;
        }
    }
    delete Target;
}

void
std::_Rt_syncbuf_lock(
    void *Opaque) noexcept
{
    _Rt_srw_lock(&static_cast<RTCPP_SYNC_ENTRY *>(Opaque)->Lock);
}

void
std::_Rt_syncbuf_unlock(
    void *Opaque) noexcept
{
    _Rt_srw_unlock(&static_cast<RTCPP_SYNC_ENTRY *>(Opaque)->Lock);
}
