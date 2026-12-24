/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Theme property getters
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#include "ThemeApi.hpp"
#include "../load/VSRecord.hpp"
#include "../load/ThemeLoader.hpp"
#include "../load/VSUnpack.hpp"
#include "../model/Tmt.hpp"

static const CThemeProperty* Resolve(HTHEME hTheme, int iPartId, int iStateId,
                                     int iPropId)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);

    if (!p || !p->pFile)
        return NULL;

    return p->pFile->ResolveProperty(p->iClass, iPartId, iStateId, iPropId);
}

#define E_PROP_ID_UNSUPPORTED HRESULT_FROM_WIN32(ERROR_NOT_FOUND)

/* Longest list a theme may store, the Vista INTLIST capacity */
#define UX_INTLIST_MAX 402

extern "C" {
HRESULT WINAPI GetThemeInt(HTHEME hTheme, int iPartId, int iStateId,
                           int iPropId, int* piVal)
{
    const CThemeProperty* p;

    if (!piVal)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    *piVal = p->value.GetInt();
    return S_OK;
}

HRESULT WINAPI GetThemeEnumValue(HTHEME hTheme, int iPartId, int iStateId,
                                 int iPropId, int* piVal)
{
    return GetThemeInt(hTheme, iPartId, iStateId, iPropId, piVal);
}

HRESULT WINAPI GetThemeBool(HTHEME hTheme, int iPartId, int iStateId,
                            int iPropId, BOOL* pfVal)
{
    const CThemeProperty* p;

    if (!pfVal)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    *pfVal = p->value.GetBool();
    return S_OK;
}

HRESULT WINAPI GetThemeColor(HTHEME hTheme, int iPartId, int iStateId,
                             int iPropId, COLORREF* pColor)
{
    const CThemeProperty* p;

    if (!pColor)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    *pColor = p->value.GetColor();
    return S_OK;
}

HRESULT WINAPI GetThemePosition(HTHEME hTheme, int iPartId, int iStateId,
                                int iPropId, POINT* pPoint)
{
    const CThemeProperty* p;

    if (!pPoint)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    *pPoint = p->value.GetPosition();
    return S_OK;
}

HRESULT WINAPI GetThemeRect(HTHEME hTheme, int iPartId, int iStateId,
                            int iPropId, RECT* pRect)
{
    const CThemeProperty* p;

    if (!pRect)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    *pRect = p->value.GetRect();
    return S_OK;
}

HRESULT WINAPI GetThemeMargins(HTHEME hTheme, HDC hdc, int iPartId, int iStateId,
                               int iPropId, RECT* prc, MARGINS* pMargins)
{
    const CThemeProperty* p;

    (void)hdc;
    (void)prc;

    if (!pMargins)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    *pMargins = p->value.GetMargins();
    return S_OK;
}

HRESULT WINAPI GetThemeFont(HTHEME hTheme, HDC hdc, int iPartId, int iStateId,
                            int iPropId, LOGFONTW* pFont)
{
    const CThemeProperty* p;
    const LOGFONTW* plf;

    if (!pFont)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    plf = p->value.GetFont();
    if (!plf)
        return E_PROP_ID_UNSUPPORTED;

    *pFont = *plf;

    if (hdc)
    {
        int nDpi = GetDeviceCaps(hdc, LOGPIXELSY);
        if (nDpi > 0 && nDpi != 96)
            pFont->lfHeight = MulDiv(pFont->lfHeight, nDpi, 96);
    }

    return S_OK;
}

HRESULT WINAPI GetThemeIntList(HTHEME hTheme, int iPartId, int iStateId,
                               int iPropId, INTLIST* pIntList)
{
    const CThemeProperty* p;
    const int* pn;
    int c;

    if (!pIntList)
        return E_POINTER;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    c = p->value.GetIntListValues(&pn);
    if (c > UX_INTLIST_MAX)
        return E_PROP_ID_UNSUPPORTED;

    /* The SDK INTLIST here is the short XP layout */
    if (c > MAX_INTLIST_COUNT)
        c = MAX_INTLIST_COUNT;

    pIntList->iValueCount = c;
    if (c > 0)
        memcpy(pIntList->iValues, pn, (SIZE_T)c * sizeof(*pn));

    return S_OK;
}

HRESULT WINAPI GetThemeString(HTHEME hTheme, int iPartId, int iStateId,
                              int iPropId, LPWSTR pszBuff, int cchMaxBuffChars)
{
    const CThemeProperty* p;

    if (!pszBuff || cchMaxBuffChars <= 0)
        return E_INVALIDARG;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    return StringCchCopyW(pszBuff, cchMaxBuffChars, p->value.GetString());
}

HRESULT WINAPI GetThemeFilename(HTHEME hTheme, int iPartId, int iStateId,
                                int iPropId, LPWSTR pszBuff, int cchMaxBuffChars)
{
    const CThemeProperty* p;

    if (!pszBuff || cchMaxBuffChars <= 0)
        return E_INVALIDARG;

    p = Resolve(hTheme, iPartId, iStateId, iPropId);
    if (!p)
        return E_PROP_ID_UNSUPPORTED;

    if (p->value.Kind() != TPID_FILENAME && p->value.Kind() != TPID_STRING)
    {
        UXGAP("GetThemeFilename on a resource-backed image - there is no path");
        return E_PROP_ID_UNSUPPORTED;
    }

    return StringCchCopyW(pszBuff, cchMaxBuffChars, p->value.GetString());
}

BOOL WINAPI IsThemePartDefined(HTHEME hTheme, int iPartId, int iStateId)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);
    const CThemeClass* pClass;
    const CThemePart* pPart;

    (void)iStateId;

    if (!p || !p->pFile)
        return FALSE;

    if (p->iClass < 0 || p->iClass >= p->pFile->classes.GetCount())
        return FALSE;

    if (iPartId == 0)
        return TRUE;

    /* An App::Class handle also has the parts of the base class it inherits from */
    for (int iClass = p->iClass, cDepth = 0;
         iClass >= 0 && iClass < (int)p->pFile->classes.GetCount() && cDepth < 64;
         cDepth++)
    {
        pClass = &p->pFile->classes[iClass];
        pPart = pClass->FindPart(iPartId);
        if (pPart)
            return TRUE;

        iClass = pClass->iBaseClass;
    }

    return FALSE;
}

HRESULT WINAPI GetThemePropertyOrigin(HTHEME hTheme, int iPartId, int iStateId,
                                      int iPropId, PROPERTYORIGIN* pOrigin)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);
    const CThemeClass* pClass;
    const CThemePart* pPart;

    if (!pOrigin)
        return E_POINTER;

    if (!p || !p->pFile || p->iClass < 0)
        return E_HANDLE;

    pClass = &p->pFile->classes[p->iClass];
    pPart = pClass->FindPart(iPartId);

    if (pPart)
    {
        if (iStateId != 0)
        {
            const CThemeState* pState = pPart->FindState(iStateId);
            if (pState && pState->FindProperty(iPropId))
            {
                *pOrigin = PO_STATE;
                return S_OK;
            }
        }
        if (pPart->FindProperty(iPropId))
        {
            *pOrigin = PO_PART;
            return S_OK;
        }
    }

    if (iStateId > 0)
    {
        const CThemeState* pClassState = pClass->FindState(iStateId);
        if (pClassState && pClassState->FindProperty(iPropId))
        {
            *pOrigin = PO_STATE;
            return S_OK;
        }
    }

    if (pClass->FindProperty(iPropId))
    {
        *pOrigin = PO_CLASS;
        return S_OK;
    }

    if (p->pFile->ResolveProperty(p->iClass, iPartId, iStateId, iPropId))
    {
        *pOrigin = PO_GLOBAL;
        return S_OK;
    }

    *pOrigin = PO_NOTFOUND;
    return S_OK;
}

HRESULT WINAPI GetThemeDocumentationProperty(LPCWSTR pszThemeName,
                                             LPCWSTR pszPropertyName,
                                             LPWSTR pszValueBuff,
                                             int cchMaxValChars)
{
    CThemeFile* pFile = NULL;
    HRESULT hr;
    int sym = -1;
    int i;

    static const struct { const WCHAR* psz; int sym; } rgNames[] = {
        { L"Name",        TMT_NAME },
        { L"DisplayName", TMT_DISPLAYNAME },
        { L"ToolTip",     TMT_TOOLTIP },
        { L"Company",     TMT_COMPANY },
        { L"Author",      TMT_AUTHOR },
        { L"Copyright",   TMT_COPYRIGHT },
        { L"Url",         TMT_URL },
        { L"Version",     TMT_VERSION },
        { L"Description", TMT_DESCRIPTION },
    };

    if (!pszValueBuff || cchMaxValChars <= 0)
        return E_INVALIDARG;

    for (i = 0; i < (int)ARRAYSIZE(rgNames); i++)
        if (_wcsicmp(pszPropertyName, rgNames[i].psz) == 0)
            sym = rgNames[i].sym;

    if (sym < 0)
        return E_PROP_ID_UNSUPPORTED;

    hr = CThemeLoader::LoadTheme(pszThemeName, NULL, NULL, &pFile);
    if (FAILED(hr))
        return hr;

    hr = E_PROP_ID_UNSUPPORTED;
    for (i = 0; i < pFile->rootProperties.GetCount(); i++)
    {
        if (pFile->rootProperties[i].lSymbolVal == sym)
        {
            hr = StringCchCopyW(pszValueBuff, cchMaxValChars,
                                pFile->rootProperties[i].value.GetString());
            break;
        }
    }

    pFile->Release();
    return hr;
}

COLORREF WINAPI GetThemeSysColor(HTHEME hTheme, int iColorId)
{
    const CThemeProperty* p;
    THEMEHANDLE* ph = ValidateThemeHandle(hTheme);

    if (ph && ph->pFile)
    {
        int iSys = ph->pFile->FindClass(L"sysmetrics");
        if (iSys >= 0)
        {
            p = ph->pFile->ResolveProperty(iSys, 0, 0, TMT_SCROLLBAR + iColorId);
            if (p)
                return p->value.GetColor();
        }
    }

    return GetSysColor(iColorId);
}

HBRUSH WINAPI GetThemeSysColorBrush(HTHEME hTheme, int iColorId)
{
    return CreateSolidBrush(GetThemeSysColor(hTheme, iColorId));
}

int
WINAPI
GetThemeSysSize(
    _In_opt_ HTHEME hTheme,
    _In_ int iSizeId)
{
    static const struct
    {
        int Metric;
        int Property;
    } Sizes[] =
    {
        { SM_CXFRAME,        TMT_SIZINGBORDERWIDTH },
        { SM_CYFRAME,        TMT_SIZINGBORDERWIDTH },
        { SM_CXVSCROLL,      TMT_SCROLLBARWIDTH },
        { SM_CYHSCROLL,      TMT_SCROLLBARHEIGHT },
        { SM_CXSIZE,         TMT_CAPTIONBARWIDTH },
        { SM_CYSIZE,         TMT_CAPTIONBARHEIGHT },
        { SM_CXSMSIZE,       TMT_SMCAPTIONBARWIDTH },
        { SM_CYSMSIZE,       TMT_SMCAPTIONBARHEIGHT },
        { SM_CXMENUSIZE,     TMT_MENUBARWIDTH },
        { SM_CYMENUSIZE,     TMT_MENUBARHEIGHT },
        { SM_CXPADDEDBORDER, TMT_PADDEDBORDERWIDTH }
    };
    THEMEHANDLE* ph;
    int iProperty = 0;

    SetLastError(ERROR_SUCCESS);
    if (!hTheme)
        return GetSystemMetrics(iSizeId);

    ph = ValidateThemeHandle(hTheme);
    if (!ph || !ph->pFile)
    {
        SetLastError(E_HANDLE);
        return 0;
    }

    for (const auto& Entry : Sizes)
    {
        if (Entry.Metric == iSizeId)
        {
            iProperty = Entry.Property;
            break;
        }
    }
    if (!iProperty)
    {
        SetLastError(E_INVALIDARG);
        return 0;
    }

    int iSys = ph->pFile->FindClass(L"sysmetrics");
    if (iSys >= 0)
    {
        const CThemeProperty* p = ph->pFile->ResolveProperty(iSys, 0, 0, iProperty);
        if (p)
            return MulDiv(p->value.GetInt(), ph->pFile->dpi, 96);
    }

    /* The sizing border excludes the fixed part of the window frame. */
    if (iSizeId == SM_CXFRAME)
        return GetSystemMetrics(SM_CXFRAME) - GetSystemMetrics(SM_CXDLGFRAME);
    if (iSizeId == SM_CYFRAME)
        return GetSystemMetrics(SM_CYFRAME) - GetSystemMetrics(SM_CYDLGFRAME);
    return GetSystemMetrics(iSizeId);
}

BOOL WINAPI GetThemeSysBool(HTHEME hTheme, int iBoolId)
{
    const CThemeProperty* p;
    THEMEHANDLE* ph = ValidateThemeHandle(hTheme);

    if (ph && ph->pFile)
    {
        int iSys = ph->pFile->FindClass(L"sysmetrics");
        if (iSys >= 0)
        {
            p = ph->pFile->ResolveProperty(iSys, 0, 0, iBoolId);
            if (p)
                return p->value.GetBool();
        }
    }

    return FALSE;
}

HRESULT WINAPI GetThemeSysInt(HTHEME hTheme, int iIntId, int* piValue)
{
    const CThemeProperty* p;
    THEMEHANDLE* ph = ValidateThemeHandle(hTheme);

    if (!piValue)
        return E_POINTER;

    if (ph && ph->pFile)
    {
        int iSys = ph->pFile->FindClass(L"sysmetrics");
        if (iSys >= 0)
        {
            p = ph->pFile->ResolveProperty(iSys, 0, 0, iIntId);
            if (p)
            {
                *piValue = p->value.GetInt();
                return S_OK;
            }
        }
    }

    return E_PROP_ID_UNSUPPORTED;
}

HRESULT WINAPI GetThemeSysFont(HTHEME hTheme, int iFontId, LOGFONTW* plf)
{
    const CThemeProperty* p;
    THEMEHANDLE* ph = ValidateThemeHandle(hTheme);

    if (!plf)
        return E_POINTER;

    if (ph && ph->pFile)
    {
        int iSys = ph->pFile->FindClass(L"sysmetrics");
        if (iSys >= 0)
        {
            p = ph->pFile->ResolveProperty(iSys, 0, 0, iFontId);
            if (p)
            {
                const LOGFONTW* plfSrc = p->value.GetFont();
                if (plfSrc)
                {
                    *plf = *plfSrc;
                    return S_OK;
                }
            }
        }
    }

    return E_PROP_ID_UNSUPPORTED;
}

HRESULT WINAPI GetThemeSysString(HTHEME hTheme, int iStringId,
                                 LPWSTR pszStringBuff, int cchMaxStringChars)
{
    const CThemeProperty* p;
    THEMEHANDLE* ph = ValidateThemeHandle(hTheme);

    if (!pszStringBuff || cchMaxStringChars <= 0)
        return E_INVALIDARG;

    if (ph && ph->pFile)
    {
        int iSys = ph->pFile->FindClass(L"sysmetrics");
        if (iSys >= 0)
        {
            p = ph->pFile->ResolveProperty(iSys, 0, 0, iStringId);
            if (p)
                return StringCchCopyW(pszStringBuff, cchMaxStringChars,
                                      p->value.GetString());
        }
    }

    return E_PROP_ID_UNSUPPORTED;
}

HRESULT WINAPI GetThemeMetric(HTHEME hTheme, HDC hdc, int iPartId, int iStateId,
                              int iPropId, int* piVal)
{
    (void)hdc;
    return GetThemeInt(hTheme, iPartId, iStateId, iPropId, piVal);
}

/*
 * A storyboard record starts with its total size and the offsets of its
 * property block and first transform. Transforms follow on 8 byte steps.
 */
typedef struct _UX_STORYBOARD_HEADER
{
    DWORD cbTotal;
    DWORD cbPropertyOffset;
    DWORD cbTransformOffset;
    DWORD dwReserved;
} UX_STORYBOARD_HEADER;

/* Byte offsets of the TA_PROPERTY values inside the property block */
static const struct
{
    int   eProperty;
    DWORD cbOffset;
} c_rgStoryboardFields[] =
{
    { 0,   0 },     /* flags */
    { 1,   4 },     /* transform count */
    { 2,   8 },     /* stagger delay */
    { 3,   12 },    /* stagger delay cap */
    { 4,   16 },    /* stagger delay factor */
    { 5,   20 },    /* z order */
    { 256, 24 },
    { 257, 28 },
    { 258, 32 },
};

#define UX_STORYBOARD_FIELD_SIZE    sizeof(DWORD)
#define UX_TRANSFORM_COUNT_OFFSET   4

/* Serialized size of each TA_TRANSFORM type, header included */
static const struct
{
    DWORD eType;
    DWORD cbSize;
} c_rgTransformSizes[] =
{
    { 0,   44 },    /* translate 2D */
    { 1,   44 },    /* scale 2D */
    { 256, 44 },
    { 257, 44 },
    { 3,   52 },    /* clip */
    { 2,   28 },    /* opacity */
    { 258, 56 },
    { 259, 56 },
    { 260, 56 },
};

static DWORD
GetTransformSize(
    _In_ DWORD eType)
{
    for (SIZE_T i = 0; i < ARRAYSIZE(c_rgTransformSizes); i++)
    {
        if (c_rgTransformSizes[i].eType == eType)
            return c_rgTransformSizes[i].cbSize;
    }
    return 0;
}

static const CValue*
FindAnimationValue(
    _In_ const THEMEHANDLE* pHandle,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId)
{
    const CThemeProperty* p;

    p = pHandle->pFile->ResolveProperty(pHandle->iClass, iPartId, iStateId, iPropId);
    return p ? &p->value : NULL;
}

static HRESULT
OpenAnimationHandle(
    _In_opt_ HTHEME hTheme,
    _Outptr_result_maybenull_ THEMEHANDLE** ppHandle)
{
    *ppHandle = NULL;
    if (!hTheme)
        return S_OK;

    *ppHandle = ValidateThemeHandle(hTheme);
    return *ppHandle ? S_OK : E_HANDLE;
}

/* Valid storyboard header, or NULL when the stored size overruns the record */
static const UX_STORYBOARD_HEADER*
GetStoryboardHeader(
    _In_ const CValue* pValue)
{
    const UX_STORYBOARD_HEADER* pHeader = (const UX_STORYBOARD_HEADER*)pValue->GetData();
    DWORD cbRecord = (DWORD)pValue->GetDataSize();

    if (!pHeader || cbRecord < sizeof(*pHeader) || pHeader->cbTotal > cbRecord)
        return NULL;

    return pHeader;
}

HRESULT
WINAPI
GetThemeAnimationProperty(
    _In_ HTHEME hTheme,
    _In_ int iStoryboardId,
    _In_ int iTargetId,
    _In_ int eProperty,
    _Out_writes_bytes_opt_(cbSize) PVOID pvProperty,
    _In_ DWORD cbSize,
    _Out_ DWORD* pcbSizeOut)
{
    const UX_STORYBOARD_HEADER* pHeader;
    const CValue* pValue;
    THEMEHANDLE* pHandle;
    DWORD cbField;
    HRESULT hr;

    hr = OpenAnimationHandle(hTheme, &pHandle);
    if (FAILED(hr))
        return hr;

    if (!pcbSizeOut || !pHandle || (!pvProperty && cbSize))
        return E_INVALIDARG;

    *pcbSizeOut = 0;
    for (SIZE_T i = 0; i < ARRAYSIZE(c_rgStoryboardFields); i++)
    {
        if (c_rgStoryboardFields[i].eProperty != eProperty)
            continue;

        *pcbSizeOut = UX_STORYBOARD_FIELD_SIZE;
        if (UX_STORYBOARD_FIELD_SIZE > cbSize)
            return HRESULT_FROM_WIN32(ERROR_MORE_DATA);

        pValue = FindAnimationValue(pHandle, iStoryboardId, iTargetId, TMT_ANIMATION);
        if (!pValue)
            return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

        pHeader = GetStoryboardHeader(pValue);
        if (!pHeader || !pvProperty)
            return E_FAIL;

        cbField = pHeader->cbPropertyOffset + c_rgStoryboardFields[i].cbOffset;
        if (cbField > (DWORD)pValue->GetDataSize() - UX_STORYBOARD_FIELD_SIZE)
            return E_FAIL;

        memcpy(pvProperty, (const BYTE*)pHeader + cbField, UX_STORYBOARD_FIELD_SIZE);
        return S_OK;
    }

    return E_INVALIDARG;
}

HRESULT
WINAPI
GetThemeAnimationTransform(
    _In_ HTHEME hTheme,
    _In_ int iStoryboardId,
    _In_ int iTargetId,
    _In_ DWORD dwTransformIndex,
    _Out_writes_bytes_opt_(cbSize) PVOID pTransform,
    _In_ DWORD cbSize,
    _Out_ DWORD* pcbSizeOut)
{
    const UX_STORYBOARD_HEADER* pHeader;
    const CValue* pValue;
    const BYTE* pbRecord;
    THEMEHANDLE* pHandle;
    DWORD cbRecord;
    DWORD cbPos;
    DWORD cTransforms;
    DWORD cbTransform;
    DWORD i;
    HRESULT hr;

    hr = OpenAnimationHandle(hTheme, &pHandle);
    if (FAILED(hr))
        return hr;

    if (!pcbSizeOut || !pHandle || (!pTransform && cbSize))
        return E_INVALIDARG;

    pValue = FindAnimationValue(pHandle, iStoryboardId, iTargetId, TMT_ANIMATION);
    if (!pValue)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    pHeader = GetStoryboardHeader(pValue);
    if (!pHeader)
        return E_INVALIDARG;

    pbRecord = (const BYTE*)pHeader;
    cbRecord = (DWORD)pValue->GetDataSize();
    if (pHeader->cbPropertyOffset > cbRecord - UX_TRANSFORM_COUNT_OFFSET - sizeof(DWORD))
        return E_INVALIDARG;

    cTransforms = *(const DWORD*)(pbRecord + pHeader->cbPropertyOffset + UX_TRANSFORM_COUNT_OFFSET);
    if (dwTransformIndex >= cTransforms)
        return E_INVALIDARG;

    cbPos = pHeader->cbTransformOffset;
    for (i = 0; cbPos < pHeader->cbTotal && cbPos + sizeof(DWORD) <= cbRecord; i++)
    {
        cbTransform = GetTransformSize(*(const DWORD*)(pbRecord + cbPos));

        if (i == dwTransformIndex)
        {
            *pcbSizeOut = cbTransform;
            if (cbTransform > cbSize)
                return HRESULT_FROM_WIN32(ERROR_MORE_DATA);

            if (cbTransform)
            {
                if (cbPos + cbTransform > cbRecord)
                    return E_FAIL;
                memcpy(pTransform, pbRecord + cbPos, cbTransform);
            }
            return S_OK;
        }

        /* An unknown type has no size, so the walk stays on it for every later index */
        if (!cbTransform)
        {
            *pcbSizeOut = 0;
            return S_OK;
        }

        cbPos += (cbTransform + 7) & ~7u;
    }

    return E_INVALIDARG;
}

/* A cubic bezier timing function is a type DWORD followed by four floats */
#define UX_TIMING_CUBIC_BEZIER      1
#define UX_TIMING_CUBIC_BEZIER_SIZE (sizeof(DWORD) + 4 * sizeof(float))

HRESULT
WINAPI
GetThemeTimingFunction(
    _In_ HTHEME hTheme,
    _In_ int iTimingFunctionId,
    _Out_writes_bytes_opt_(cbSize) PVOID pTimingFunction,
    _In_ DWORD cbSize,
    _Out_ DWORD* pcbSizeOut)
{
    const CValue* pValue;
    THEMEHANDLE* pHandle;
    DWORD cbFunction = 0;
    HRESULT hr;

    hr = OpenAnimationHandle(hTheme, &pHandle);
    if (FAILED(hr))
        return hr;

    if (!pcbSizeOut || !pHandle || (!pTimingFunction && cbSize))
        return E_INVALIDARG;

    pValue = FindAnimationValue(pHandle, iTimingFunctionId, 0, TMT_TIMINGFUNCTION);
    if (!pValue || pValue->GetDataSize() < (int)sizeof(DWORD))
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    if (*(const DWORD*)pValue->GetData() == UX_TIMING_CUBIC_BEZIER)
        cbFunction = UX_TIMING_CUBIC_BEZIER_SIZE;

    *pcbSizeOut = cbFunction;
    if (cbFunction > cbSize)
        return HRESULT_FROM_WIN32(ERROR_MORE_DATA);

    if (cbFunction)
    {
        if (!pTimingFunction || (DWORD)pValue->GetDataSize() < cbFunction)
            return E_FAIL;
        memcpy(pTimingFunction, pValue->GetData(), cbFunction);
    }

    return S_OK;
}

/*
 * The list is the state count N followed by an N by N table of durations,
 * one row per starting state.
 */
HRESULT
WINAPI
GetThemeTransitionDuration(
    _In_ HTHEME hTheme,
    _In_ int iPartId,
    _In_ int iStateIdFrom,
    _In_ int iStateIdTo,
    _In_ int iPropId,
    _Out_ DWORD* pdwDuration)
{
    THEMEHANDLE* pHandle = ValidateThemeHandle(hTheme);
    const CThemeProperty* p;
    const int* pn;
    int cValues;
    int cStates;
    int iEntry;

    if (!pHandle)
        return E_HANDLE;

    if (!pdwDuration || iStateIdFrom <= 0 || iStateIdTo <= 0)
        return E_INVALIDARG;

    *pdwDuration = 0;

    p = pHandle->pFile->ResolveProperty(pHandle->iClass, iPartId, iStateIdFrom, iPropId);
    if (!p)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    cValues = p->value.GetIntListValues(&pn);
    if (cValues > UX_INTLIST_MAX)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    cStates = (cValues > 0) ? pn[0] : 0;
    if (iStateIdFrom > cStates || iStateIdTo > cStates)
        return E_INVALIDARG;

    if (cValues == 1)
        return S_OK;

    /* Entries past the stored values read as zero */
    iEntry = iStateIdTo + cStates * (iStateIdFrom - 1);
    if (iEntry < cValues)
        *pdwDuration = (DWORD)pn[iEntry];

    return S_OK;
}

HRESULT
WINAPI
GetThemeBitmap(
    _In_ HTHEME hTheme,
    _In_ int iPartId,
    _In_ int iStateId,
    _In_ int iPropId,
    _In_ ULONG dwFlags,
    _Out_ HBITMAP* phBitmap)
{
    UNREFERENCED_PARAMETER(iPartId);
    UNREFERENCED_PARAMETER(iStateId);
    UNREFERENCED_PARAMETER(iPropId);
    UNREFERENCED_PARAMETER(dwFlags);

    if (!phBitmap)
        return E_POINTER;

    *phBitmap = NULL;
    if (!ValidateThemeHandle(hTheme))
        return E_HANDLE;

    UXGAP("GetThemeBitmap");
    return E_FAIL;
}

HRESULT
WINAPI
GetThemeClass(
    _In_ HTHEME hTheme,
    _Out_writes_(cchClass) PWSTR pszClass,
    _In_ int cchClass)
{
    THEMEHANDLE* p = ValidateThemeHandle(hTheme);

    if (!p)
        return E_HANDLE;

    if (cchClass <= 0)
    {
        if (cchClass && pszClass)
            *pszClass = L'\0';
        return E_INVALIDARG;
    }

    return StringCchCopyW(pszClass, (size_t)cchClass, p->pFile->classes[p->iClass].strClass.Get());
}

}
