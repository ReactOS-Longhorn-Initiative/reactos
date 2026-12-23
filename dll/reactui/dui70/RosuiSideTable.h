/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Per object state for classes whose exported layout has no room for it
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <map>

namespace DirectUI
{

/* Owner keyed storage, so exported class layouts stay as they are */
template <typename Owner, typename Data>
class RosuiSideTable
{
public:
    RosuiSideTable()
    {
        InitializeCriticalSection(&m_Lock);
    }

    ~RosuiSideTable()
    {
        DeleteCriticalSection(&m_Lock);
    }

    /* Makes a zeroed entry on first use; entries never move until Forget */
    Data*
    Get(
        _In_ const Owner* Key)
    {
        Data* Entry;

        EnterCriticalSection(&m_Lock);
        Entry = &m_Entries[Key];
        LeaveCriticalSection(&m_Lock);
        return Entry;
    }

    /* NULL when the owner never stored anything */
    Data*
    Find(
        _In_ const Owner* Key)
    {
        Data* Entry = NULL;

        EnterCriticalSection(&m_Lock);
        auto Found = m_Entries.find(Key);
        if (Found != m_Entries.end())
            Entry = &Found->second;
        LeaveCriticalSection(&m_Lock);
        return Entry;
    }

    void
    Forget(
        _In_ const Owner* Key)
    {
        EnterCriticalSection(&m_Lock);
        m_Entries.erase(Key);
        LeaveCriticalSection(&m_Lock);
    }

private:
    CRITICAL_SECTION m_Lock;
    std::map<const Owner*, Data> m_Entries;
};

} // namespace DirectUI
