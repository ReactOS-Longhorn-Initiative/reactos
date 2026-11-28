#include "CImageCache.hpp"

CUxImage* CImageCache::GetOrDecode(UINT uResId, const void* pvBits, DWORD cbBits)
{
    CCachedImage* p;
    int i;

    for (i = 0; i < m_images.GetCount(); i++)
        if (m_images[i].uResId == uResId)
            return m_images[i].image.IsValid() ? &m_images[i].image : NULL;

    p = m_images.Add();
    if (!p)
        return NULL;

    p->uResId = uResId;

    if (FAILED(UxDecodeImage(pvBits, cbBits, &p->image)))
    {
        UXTRACE(("uxtheme_new: image resource %u failed to decode\n", uResId));
        return NULL;
    }

    UXTRACE(("uxtheme_new: decoded image %u -> %dx%d\n",
             uResId, p->image.Width(), p->image.Height()));
    return &p->image;
}