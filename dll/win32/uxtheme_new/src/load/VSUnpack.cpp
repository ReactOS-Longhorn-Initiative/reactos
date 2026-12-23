/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Property record stream walker
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "VSUnpack.hpp"
#include "../model/Tmt.hpp"

static const WCHAR c_szCMAP[]  = L"CMAP";
static const WCHAR c_szVMAP[]  = L"VMAP";
static const WCHAR c_szBCMAP[] = L"BCMAP";
static const WCHAR c_szRMAP[]  = L"RMAP";
static const WCHAR c_szAMAP[]  = L"AMAP";

static const WCHAR c_szDocumentationElement[] = L"documentation";
static const WCHAR c_szGlobalsElement[]       = L"globals";
static const WCHAR c_szSysmetsElement[]       = L"SysMetrics";

static HRESULT ReadVSVariant(const BYTE* pb, int cb, int* pcbPos,
                             CStringW* pName, CStringW* pSize, CStringW* pColor);

/* The DPI plateau properties, which the loader leaves out */
static const int c_lFirstPlateauProp = 5128;
static const int c_lLastPlateauProp = 5142;

int
UxImageFileSymbol(
    _In_ int iSlot)
{
    return iSlot < 5 ? TMT_IMAGEFILE1 + iSlot : TMT_IMAGEFILE6 + iSlot - 5;
}

int
UxMinDpiSymbol(
    _In_ int iSlot)
{
    return iSlot < 5 ? TMT_MINDPI1 + iSlot : TMT_MINDPI6 + iSlot - 5;
}

int
UxComposedImageSymbol(
    _In_ int iSlot)
{
    return iSlot < 5 ? TMT_COMPOSEDIMAGEFILE1 + iSlot : TMT_COMPOSEDIMAGEFILE6 + iSlot - 5;
}

/* The scaling step a display DPI falls on */
static
int
GetDpiPlateau(
    _In_ int nDpi)
{
    if (nDpi >= 1 && nDpi < 120)
        return 96;
    if (nDpi < 144)
        return 120;
    if (nDpi < 192)
        return 144;
    if (nDpi < 240)
        return 192;
    if (nDpi < 288)
        return 240;
    if (nDpi < 384)
        return 288;
    return 384;
}

int GetScreenDpi(void)
{
    HDC hdc = GetDC(NULL);
    int nDpi = 96;

    if (hdc)
    {
        nDpi = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(NULL, hdc);
    }

    return nDpi ? nDpi : 96;
}

CVSUnpack::CVSUnpack(
    _In_ int dpi)
    : m_dpi(dpi), m_iCurClass(-1), m_iCurPart(0), m_iCurState(0), m_pStyle(NULL),
      m_iGlobalsClass(-1), m_iSysMetricsClass(-1),
      m_fGlobalsAdded(false), m_fSysMetricsAdded(false)
{
    m_ctx.pStyle = NULL;
    m_ctx.pMui = NULL;
    _ClearDpiRecords();
}

CVSUnpack::~CVSUnpack()
{
}

void CVSUnpack::_ClearDpiRecords()
{
    for (int i = 0; i < UX_IMAGE_SLOTS; i++)
    {
        m_rgImageDpiRec[i] = NULL;
        m_rgImageRec[i] = NULL;
        m_rgComposedRec[i] = NULL;
    }
}

HRESULT CVSUnpack::Initialize(const CPeModule* pStyle, const CPeModule* pMui)
{
    const void* pv;
    int cb;
    HRESULT hr;
    const WCHAR* psz;

    m_pStyle = pStyle;
    m_ctx.pStyle = pStyle;
    m_ctx.pMui = pMui;

    hr = _AcquireMap(c_szCMAP, &pv, &cb);
    if (FAILED(hr))
        return hr;

    psz = (const WCHAR*)pv;
    while (cb > 0)
    {
        int cch = (int)wcsnlen(psz, (SIZE_T)cb / sizeof(WCHAR));
        unsigned int cbStride;
        CStringW* pName;

        if (cch == 0 && cb < (int)sizeof(WCHAR))
            break;

        pName = m_rgClassNames.Add();
        if (!pName)
            return E_OUTOFMEMORY;

        hr = pName->Append(psz, cch);
        if (FAILED(hr))
            return hr;

        cbStride = 8u * ((unsigned int)(2 * cch + 9) >> 3);
        if ((int)cbStride <= 0 || (int)cbStride > cb)
            break;

        cb -= (int)cbStride;
        psz = (const WCHAR*)((const BYTE*)psz + cbStride);
    }

    return S_OK;
}

HRESULT CVSUnpack::_AcquireMap(const WCHAR* pszMap, const void** ppvMap, int* pcbMap)
{
    DWORD cb = 0;
    HRESULT hr;

    hr = m_pStyle->GetResource(pszMap, pszMap, ppvMap, &cb);
    if (FAILED(hr))
        return hr;

    *pcbMap = (int)cb;
    return S_OK;
}

int CVSUnpack::_FindClass(const WCHAR* pszClass) const
{
    for (int i = 0; i < m_rgClassNames.GetCount(); i++)
        if (m_rgClassNames[i].EqualsI(pszClass))
            return i;
    return -1;
}

HRESULT CVSUnpack::_AddVSDataRecord(IParserCallBack* pfnCB, const VSRECORD* pRec)
{
    BYTE rgStack[256];
    BYTE* pb = rgStack;
    int cbData;
    HRESULT hr;

    cbData = pRec->cbData;
    if (cbData < 0)
        return E_INVALIDARG;

    if (cbData > (int)sizeof(rgStack))
    {
        pb = (BYTE*)ThemeHeapAlloc(0, (SIZE_T)cbData);
        if (!pb)
            return E_OUTOFMEMORY;
    }

    hr = LoadVSRecordData(&m_ctx, pRec, pb, &cbData);
    if (SUCCEEDED(hr))
    {
        hr = pfnCB->AddData(m_iCurClass, m_iCurPart, m_iCurState,
                            pRec->lSymbolVal, pRec->lType, pRec->uResID,
                            pb, cbData);
    }
    else
    {
        UXTRACE(("uxtheme_new: record sym=%d type=%d res=%u dropped (hr=%08lx)\n",
                 pRec->lSymbolVal, pRec->lType, pRec->uResID, (unsigned long)hr));
        hr = S_OK;
    }

    if (pb != rgStack)
        ThemeHeapFree(pb);

    return hr;
}

HRESULT CVSUnpack::_FixSymbolAndAddVSDataRecord(IParserCallBack* pfnCB,
                                                const VSRECORD* pRec,
                                                int lSymbolVal)
{
    BYTE rgData[292];
    VSRECORD* pFixed;

    if (pRec->lSymbolVal == lSymbolVal)
        return _AddVSDataRecord(pfnCB, pRec);

    if (pRec->uResID)
    {
        memcpy(rgData, pRec, sizeof(VSRECORD));
    }
    else
    {
        if ((unsigned int)(pRec->cbData + 32) > sizeof(rgData))
            return E_FAIL;
        memcpy(rgData, pRec, (SIZE_T)pRec->cbData + 32);
    }

    pFixed = (VSRECORD*)rgData;
    pFixed->lSymbolVal = lSymbolVal;
    return _AddVSDataRecord(pfnCB, pFixed);
}

int
CVSUnpack::_SlotOf(
    _In_ int lSymbolVal,
    _In_ int (*pfnSymbol)(int))
{
    for (int i = 0; i < UX_IMAGE_SLOTS; i++)
    {
        if (pfnSymbol(i) == lSymbolVal)
            return i;
    }
    return -1;
}

/* Numbered images and their DPIs wait for the end of the section, which picks among them */
bool
CVSUnpack::_DelayRecord(
    _In_ const VSRECORD* pRec)
{
    return _SlotOf(pRec->lSymbolVal, UxMinDpiSymbol) >= 0 ||
           _SlotOf(pRec->lSymbolVal, UxImageFileSymbol) >= 0 ||
           _SlotOf(pRec->lSymbolVal, UxComposedImageSymbol) >= 0;
}

HRESULT CVSUnpack::_SaveRecord(const VSRECORD* pRec)
{
    int iSlot;

    iSlot = _SlotOf(pRec->lSymbolVal, UxMinDpiSymbol);
    if (iSlot >= 0)
    {
        m_rgImageDpiRec[iSlot] = pRec;
        return S_OK;
    }

    iSlot = _SlotOf(pRec->lSymbolVal, UxImageFileSymbol);
    if (iSlot >= 0)
    {
        m_rgImageRec[iSlot] = pRec;
        return S_OK;
    }

    iSlot = _SlotOf(pRec->lSymbolVal, UxComposedImageSymbol);
    if (iSlot >= 0)
        m_rgComposedRec[iSlot] = pRec;

    return S_OK;
}

/*
 * For the screen's DPI, 96 and the screen's plateau, the slot with the highest MINDPI not above
 * it is kept. Slots without a MINDPI are always kept. Kept records are renumbered from slot 1.
 */
HRESULT CVSUnpack::_FlushDelayedRecords(IParserCallBack* pfnCB)
{
    enum { SlotDropped = 0, SlotPicked = 1, SlotNoDpi = 2 };
    int rgDpi[UX_IMAGE_SLOTS];
    BYTE rgKeep[UX_IMAGE_SLOTS];
    int rgTarget[3];
    bool fAnyDpi = false;
    HRESULT hr = S_OK;
    int iNext;
    int i;
    int t;

    for (i = 0; i < UX_IMAGE_SLOTS; i++)
    {
        rgDpi[i] = -1;
        rgKeep[i] = SlotDropped;
    }

    for (i = 0; i < UX_IMAGE_SLOTS; i++)
    {
        int nDpi = 0;
        int cbData = sizeof(nDpi);

        if (!m_rgImageDpiRec[i])
        {
            rgKeep[i] = SlotNoDpi;
            continue;
        }

        if (m_rgImageDpiRec[i]->cbData > (int)sizeof(nDpi) ||
            FAILED(LoadVSRecordData(&m_ctx, m_rgImageDpiRec[i], &nDpi, &cbData)))
        {
            break;
        }

        rgDpi[i] = nDpi;
        fAnyDpi = true;
    }

    if (fAnyDpi)
    {
        rgTarget[0] = m_dpi;
        rgTarget[1] = 96;
        rgTarget[2] = GetDpiPlateau(rgTarget[0]);

        for (t = 0; t < (int)ARRAYSIZE(rgTarget); t++)
        {
            int iBest = -1;
            int nBestGap = 0x7FFFFFFF;

            for (i = 0; i < UX_IMAGE_SLOTS; i++)
            {
                int nGap;

                if (rgDpi[i] == -1)
                    continue;

                nGap = rgTarget[t] - rgDpi[i];
                if (nGap >= 0 && nGap < nBestGap)
                {
                    iBest = i;
                    nBestGap = nGap;
                    if (!nGap)
                        break;
                }
            }

            if (iBest >= 0)
                rgKeep[iBest] = SlotPicked;
        }
    }

    iNext = 0;
    for (i = 0; i < UX_IMAGE_SLOTS && SUCCEEDED(hr); i++)
    {
        if (rgKeep[i] == SlotPicked)
            hr = _FixSymbolAndAddVSDataRecord(pfnCB, m_rgImageDpiRec[i], UxMinDpiSymbol(iNext++));
    }

    iNext = 0;
    for (i = 0; i < UX_IMAGE_SLOTS && SUCCEEDED(hr); i++)
    {
        if (m_rgImageRec[i] && rgKeep[i] != SlotDropped)
            hr = _FixSymbolAndAddVSDataRecord(pfnCB, m_rgImageRec[i], UxImageFileSymbol(iNext++));
    }

    iNext = 0;
    for (i = 0; i < UX_IMAGE_SLOTS && SUCCEEDED(hr); i++)
    {
        if (m_rgComposedRec[i] && rgKeep[i] != SlotDropped)
            hr = _FixSymbolAndAddVSDataRecord(pfnCB, m_rgComposedRec[i], UxComposedImageSymbol(iNext++));
    }

    _ClearDpiRecords();

    return hr;
}

/* Classes before [globals] and SysMetrics are seen get those two placed first */
HRESULT
CVSUnpack::_BeginClassSection(
    _In_ IParserCallBack* pfnCB,
    _In_ int iClass)
{
    HRESULT hr;

    if (iClass == m_iGlobalsClass)
    {
        m_fGlobalsAdded = true;
    }
    else if (iClass == m_iSysMetricsClass)
    {
        m_fSysMetricsAdded = true;
    }
    else
    {
        if (!m_fGlobalsAdded)
        {
            hr = pfnCB->AddClass(c_szGlobalsElement);
            if (FAILED(hr))
                return hr;
            m_fGlobalsAdded = true;
        }

        if (!m_fSysMetricsAdded)
        {
            hr = pfnCB->AddClass(c_szSysmetsElement);
            if (FAILED(hr))
                return hr;
            m_fSysMetricsAdded = true;
        }
    }

    return pfnCB->AddClass(m_rgClassNames[iClass].Get());
}

/* Storyboards and timing functions; each record carries its own class, part and state */
HRESULT
CVSUnpack::LoadAnimationDataMap(
    _In_ IParserCallBack* pfnCB)
{
    const void* pv;
    int cb;
    int cbPos = 0;
    const VSRECORD* pRec;
    HRESULT hr;

    hr = _AcquireMap(c_szAMAP, &pv, &cb);
    if (FAILED(hr))
        return hr;

    for (pRec = (const VSRECORD*)pv;
         pRec && SUCCEEDED(hr);
         pRec = GetNextVSRecord(pRec, cb, &cbPos))
    {
        if (pRec->iClass < 0 || pRec->iClass >= m_rgClassNames.GetCount())
            return E_ABORT;

        m_iCurClass = pRec->iClass;
        m_iCurPart = pRec->iPart;
        m_iCurState = pRec->iState;
        hr = _AddVSDataRecord(pfnCB, pRec);
    }

    return hr;
}

HRESULT CVSUnpack::LoadRootMap(IParserCallBack* pfnCB)
{
    const void* pv;
    int cb;
    int cbPos = 0;
    int iDocClass;
    const VSRECORD* pRec;
    HRESULT hr;

    hr = _AcquireMap(c_szRMAP, &pv, &cb);
    if (FAILED(hr))
        return hr;

    iDocClass = _FindClass(c_szDocumentationElement);
    (void)iDocClass;

    m_iCurPart = 0;
    m_iCurState = 0;

    for (pRec = (const VSRECORD*)pv;
         pRec && SUCCEEDED(hr);
         pRec = GetNextVSRecord(pRec, cb, &cbPos))
    {
        m_iCurClass = pRec->iClass;
        hr = _AddVSDataRecord(pfnCB, pRec);
    }

    return hr;
}

HRESULT CVSUnpack::EnumVariants(IParserCallBack* pfnCB)
{
    const void* pv;
    int cb;
    int cbPos = 0;
    HRESULT hr;

    hr = _AcquireMap(c_szVMAP, &pv, &cb);
    if (FAILED(hr))
        return hr;

    while (cbPos < cb)
    {
        CStringW strVariant, strSize, strColor;

        hr = ReadVSVariant((const BYTE*)pv, cb, &cbPos,
                           &strVariant, &strSize, &strColor);
        if (FAILED(hr))
            break;

        hr = pfnCB->AddVariant(strVariant.Get(), strSize.Get(), strColor.Get());
        if (FAILED(hr))
            return hr;
    }

    return S_OK;
}

HRESULT CVSUnpack::LoadBaseClassDataMap(IParserCallBack* pfnCB)
{
    const void* pv;
    int cb;
    const int* pn;
    int cClasses;
    HRESULT hr;

    hr = _AcquireMap(c_szBCMAP, &pv, &cb);
    if (FAILED(hr))
    {
        return S_OK;
    }

    if (cb < (int)sizeof(int))
        return S_OK;

    cClasses = *(const int*)pv;
    pn = (const int*)pv + 1;

    if (cClasses < 0 || (SIZE_T)cClasses * sizeof(int) + sizeof(int) > (SIZE_T)cb)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    for (int i = 0; i < cClasses && SUCCEEDED(hr); i++)
        hr = pfnCB->AddBaseClass(i, pn[i]);

    return hr;
}

static HRESULT ReadVSVariant(const BYTE* pb, int cb, int* pcbPos,
                             CStringW* pName, CStringW* pSize, CStringW* pColor)
{
    CStringW* rg[3];
    int i;

    rg[0] = pName;
    rg[1] = pSize;
    rg[2] = pColor;

    if (cb < 4 || *pcbPos >= cb)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    for (i = 0; i < 3; i++)
    {
        unsigned int cch;
        unsigned int cbStride;

        if (*pcbPos + 4 > cb)
            return E_FAIL;

        cch = *(const unsigned int*)(pb + *pcbPos);
        if (!cch)
            return E_INVALIDARG;

        *pcbPos += 4;

        cbStride = 8u * ((2u * cch + 7u) >> 3);
        if (*pcbPos + (int)cbStride > cb)
            return E_FAIL;

        if (rg[i])
        {
            rg[i]->Set(L"");
            rg[i]->Append((const WCHAR*)(pb + *pcbPos), (int)cch - 1);
        }

        *pcbPos += (int)cbStride;

        if (*pcbPos >= cb)
            return S_OK;
    }

    return S_OK;
}

HRESULT CVSUnpack::LoadClassDataMap(const WCHAR* pszColor, const WCHAR* pszSize,
                                    IParserCallBack* pfnCB)
{
    const void* pvVMap;
    int cbVMap;
    int cbPos = 0;
    bool fHit = false;
    HRESULT hr;

    const void* pvClassData = NULL;
    int cbClassData = 0;

    hr = _AcquireMap(c_szVMAP, &pvVMap, &cbVMap);
    if (FAILED(hr))
        return hr;

    while (!fHit && cbPos < cbVMap)
    {
        CStringW strVariant, strSize, strColor;

        hr = ReadVSVariant((const BYTE*)pvVMap, cbVMap, &cbPos,
                           &strVariant, &strSize, &strColor);
        if (FAILED(hr))
            break;

        if ((!pszColor || strColor.EqualsI(pszColor)) &&
            (!pszSize || strSize.EqualsI(pszSize)))
        {
            fHit = true;
            m_strVariant = strVariant;
            m_strSize = strSize;
            m_strColor = strColor;

            {
                DWORD cb = 0;
                hr = m_pStyle->GetResource(L"VARIANT", strVariant.Get(),
                                           &pvClassData, &cb);
                cbClassData = (int)cb;
            }
        }
    }

    if (!fHit)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (FAILED(hr))
        return hr;

    m_iGlobalsClass = _FindClass(c_szGlobalsElement);
    m_iSysMetricsClass = _FindClass(c_szSysmetsElement);
    m_fGlobalsAdded = false;
    m_fSysMetricsAdded = false;

    {
        int iClass = -1;
        int iPart = 0;
        int iState = 0;
        const VSRECORD* pRec = (const VSRECORD*)pvClassData;

        cbPos = 0;
        m_iCurClass = -1;
        m_iCurPart = 0;
        m_iCurState = 0;

        while (pRec && SUCCEEDED(hr))
        {
            bool fNewClass = (iClass != pRec->iClass);
            bool fNewPart = (iPart != pRec->iPart);

            if (fNewClass || fNewPart || iState != pRec->iState)
            {
                hr = _FlushDelayedRecords(pfnCB);
                if (FAILED(hr))
                    break;

                if (pRec->iClass < 0 || pRec->iClass >= m_rgClassNames.GetCount())
                {
                    hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
                    break;
                }

                if (fNewClass)
                {
                    hr = _BeginClassSection(pfnCB, pRec->iClass);
                    if (FAILED(hr))
                        break;
                }

                iPart = pRec->iPart;
                iState = pRec->iState;
                iClass = pRec->iClass;
            }

            m_iCurClass = iClass;
            m_iCurPart = iPart;
            m_iCurState = iState;

            if (_DelayRecord(pRec))
                hr = _SaveRecord(pRec);
            else if (pRec->lSymbolVal < c_lFirstPlateauProp || pRec->lSymbolVal > c_lLastPlateauProp)
                hr = _AddVSDataRecord(pfnCB, pRec);

            pRec = GetNextVSRecord(pRec, cbClassData, &cbPos);
        }

        if (SUCCEEDED(hr))
            hr = _FlushDelayedRecords(pfnCB);
    }

    return hr;
}
