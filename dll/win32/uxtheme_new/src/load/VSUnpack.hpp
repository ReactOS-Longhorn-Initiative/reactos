/*
 * PROJECT:     ReactOS uxtheme_new
 * LICENSE:     LGPL-2.1-or-later (https://spdx.org/licenses/LGPL-2.1-or-later)
 * PURPOSE:     Property record stream walker
 * COPYRIGHT:   Copyright 2026 Justin Miller <justinmiller100@gmail.com>
 */

#pragma once

#include "../UxThemeP.hpp"
#include "PeModule.hpp"
#include "Primitives.hpp"
#include "VSRecord.hpp"

class IParserCallBack
{
public:
    virtual HRESULT AddData(int iClass, int iPart, int iState,
                            int lSymbolVal, int lType, UINT uResID,
                            const void* pvData, int cbData) = 0;

    virtual HRESULT AddBaseClass(int idClass, int idBaseClass) = 0;

    virtual HRESULT AddVariant(const WCHAR* pszName, const WCHAR* pszSize,
                               const WCHAR* pszColor) = 0;

    /* A class gets its place in the load order, which BCMAP indexes */
    virtual HRESULT AddClass(
        _In_ const WCHAR* pszClass) = 0;
};

/* Images and their DPIs come in up to seven numbered slots */
#define UX_IMAGE_SLOTS 7

int UxImageFileSymbol(
    _In_ int iSlot);

int UxMinDpiSymbol(
    _In_ int iSlot);

int UxComposedImageSymbol(
    _In_ int iSlot);

class CVSUnpack
{
public:
    explicit CVSUnpack(_In_ int dpi);
    ~CVSUnpack();

    HRESULT Initialize(const CPeModule* pStyle, const CPeModule* pMui);

    HRESULT LoadRootMap(IParserCallBack* pfnCB);

    HRESULT LoadClassDataMap(const WCHAR* pszColor, const WCHAR* pszSize,
                             IParserCallBack* pfnCB);

    HRESULT LoadBaseClassDataMap(IParserCallBack* pfnCB);

    HRESULT LoadAnimationDataMap(
        _In_ IParserCallBack* pfnCB);

    HRESULT EnumVariants(IParserCallBack* pfnCB);

    int          GetClassCount() const { return m_rgClassNames.GetCount(); }
    const WCHAR* GetClassName(int i) const { return m_rgClassNames[i].Get(); }

    const WCHAR* GetVariantName() const { return m_strVariant.Get(); }
    const WCHAR* GetVariantSize() const { return m_strSize.Get(); }
    const WCHAR* GetVariantColor() const { return m_strColor.Get(); }

private:
    CVSUnpack(const CVSUnpack&);
    CVSUnpack& operator=(const CVSUnpack&);

    HRESULT _AcquireMap(const WCHAR* pszMap, const void** ppvMap, int* pcbMap);
    int     _FindClass(const WCHAR* pszClass) const;

    HRESULT _AddVSDataRecord(IParserCallBack* pfnCB, const VSRECORD* pRec);
    HRESULT _FixSymbolAndAddVSDataRecord(IParserCallBack* pfnCB,
                                         const VSRECORD* pRec, int lSymbolVal);

    static bool _DelayRecord(const VSRECORD* pRec);
    static int _SlotOf(
        _In_ int lSymbolVal,
        _In_ int (*pfnSymbol)(int));
    HRESULT _SaveRecord(const VSRECORD* pRec);
    HRESULT _BeginClassSection(
        _In_ IParserCallBack* pfnCB,
        _In_ int iClass);
    HRESULT _FlushDelayedRecords(IParserCallBack* pfnCB);
    void    _ClearDpiRecords();

    int m_dpi;
    int m_iCurClass;
    int m_iCurPart;
    int m_iCurState;

    VSLOADCTX m_ctx;
    const CPeModule* m_pStyle;

    CArray<CStringW> m_rgClassNames;

    CStringW m_strVariant;
    CStringW m_strSize;
    CStringW m_strColor;

    const VSRECORD* m_rgImageDpiRec[UX_IMAGE_SLOTS];
    const VSRECORD* m_rgImageRec[UX_IMAGE_SLOTS];
    const VSRECORD* m_rgComposedRec[UX_IMAGE_SLOTS];

    int  m_iGlobalsClass;
    int  m_iSysMetricsClass;
    bool m_fGlobalsAdded;
    bool m_fSysMetricsAdded;
};

int GetScreenDpi(void);
