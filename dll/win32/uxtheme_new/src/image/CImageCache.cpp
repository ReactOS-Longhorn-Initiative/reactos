#include "CImageCache.hpp"

CUxImage*
CImageCache::GetOrDecode(
    _In_ UINT uResId,
    _In_ const void* pvBits,
    _In_ DWORD cbBits)
{
    Entry* entry = NULL;

    EnterCriticalSection(&m_lock);
    for (int i = 0; i < m_images.GetCount(); i++)
    {
        if (m_images[i]->Id == uResId && m_images[i]->Data == pvBits)
        {
            entry = m_images[i];
            break;
        }
    }

    /* Loading a glyph can grow the array while the background is still in use. */
    if (!entry)
    {
        void* memory = ThemeHeapAlloc(0, sizeof(*entry));
        if (memory)
        {
            Entry** slot = m_images.Add();
            if (slot)
            {
                entry = UX_NEW(memory) Entry();
                entry->Data = pvBits;
                entry->Id = uResId;
                *slot = entry;
                if (FAILED(UxDecodeImage(pvBits, cbBits, &entry->Image)))
                    entry->Image.Free();
            }
            else
            {
                ThemeHeapFree(memory);
            }
        }
    }

    LeaveCriticalSection(&m_lock);
    return entry && entry->Image.IsValid() ? &entry->Image : NULL;
}
