/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Exported helper functions
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"
#include "DUser.h"
#include <strsafe.h>
#include <string>
#include <vector>

#define NDEBUG
#include "rosuidebug.h"

/* Extra room reserved for inserting the main resource id */
static const DWORD s_ResidInsertPadding = 12;

unsigned long g_dwElSlot;

EXTERN_C
ATOM
WINAPI
StrToID(
    _In_z_ const wchar_t* ResourceId)
{
    return FindAtomW((LPCWSTR)ResourceId);
}

EXTERN_C
int
WINAPI
UnicodeToMultiByte(
    _In_reads_(CharCount) const wchar_t* Text,
    _In_ int CharCount,
    _In_ int OutLength)
{
    return 0;
}

EXTERN_C
int
WINAPI
MultiByteToUnicode(
    _In_reads_(ByteCount) LPCSTR Text,
    _In_ int ByteCount,
    _In_ int OutLength)
{
    return 0;
}

EXTERN_C
BOOL
WINAPI
IsAnimationsEnabled()
{
    return FALSE;
}

EXTERN_C
int
WINAPI
IsPalette(
    _In_opt_ HWND hWnd)
{
    return 0;
}

EXTERN_C
BOOL
WINAPI
IsUIAutomationProviderEnabled()
{
    return FALSE;
}

EXTERN_C
int
WINAPI
DUIDrawShadowText(
    _In_ HDC Dc,
    _In_reads_(CharCount) const wchar_t* Text,
    _In_ int CharCount,
    _In_ LPRECT Bounds,
    _In_ UINT Format,
    _In_ COLORREF TextColor)
{
    return 0;
}

EXTERN_C
int
WINAPI
BlurBitmap(
    _Inout_ void* Bits,
    _In_ void* Width,
    _In_ void* Height,
    _In_ void* RowWidth,
    _In_ void* FillColor)
{
    return 0;
}

EXTERN_C
HBRUSH
WINAPI
BrushFromEnumI(
    _In_ int Index)
{
    return NULL;
}

EXTERN_C
DWORD
WINAPI
ColorFromEnumI(
    _In_ int Index)
{
    /* System colors sit above the standard color table; immersive colors are not supported */
    if (Index >= ROSUI_SYSCOLOR_BASE && Index < 2 * ROSUI_SYSCOLOR_BASE)
        return GetSysColor(Index - ROSUI_SYSCOLOR_BASE);

    if (Index < ROSUI_SYSCOLOR_BASE)
        return GetStdColorI(Index);

    return 0;
}

EXTERN_C
LPVOID
WINAPI
DisableAnimations()
{
    return NULL;
}

EXTERN_C
int
WINAPI
DrawShadowTextEx(
    _In_ HDC Dc,
    _In_reads_(CharCount) const WCHAR* Text,
    _In_ int CharCount,
    _In_ LPRECT Bounds,
    _In_ UINT Format,
    _In_ COLORREF TextColor,
    _In_ COLORREF ShadowColor,
    _In_ int OffsetX,
    _In_ int OffsetY,
    _In_ COLORREF InitialAlpha,
    _In_ int IsApiInit)
{
    return 0;
}

/* The element a gadget displays; duser answers the request with the gadget's callback data */
EXTERN_C
void*
WINAPI
ElementFromGadget(
    _In_opt_ void* Gadget)
{
    RequestData Request = {};

    if (!Gadget)
        return NULL;

    Request.Size = sizeof(Request);
    Request.Message = DUSER_GETDATA;
    Request.Gadget = (HGADGET)Gadget;
    Request.DataType = ROSUI_VERSION_WIN10_2022;
    DUserSendEvent(&Request, 0);
    return Request.Result;
}

EXTERN_C
LPVOID
WINAPI
EnableAnimations()
{
    return NULL;
}

namespace DirectUI
{

/* Theme handles opened for markup and painting, keyed by window and class list */
class RosuiThemeHandleCache
{
public:
    RosuiThemeHandleCache() :
        m_LastStamp((ULONG_PTR)-2)
    {
        InitializeCriticalSection(&m_Lock);
    }

    HRESULT
    Get(
        _In_opt_ HWND Window,
        _In_z_ LPCWSTR ClassList,
        _Outptr_ HTHEME* Theme)
    {
        HRESULT hr = S_OK;

        *Theme = NULL;
        EnterCriticalSection(&m_Lock);
        for (const Entry& Cached : m_Entries)
        {
            if (Cached.Window == Window && !_wcsicmp(Cached.ClassList.c_str(), ClassList))
            {
                *Theme = Cached.Theme;
                break;
            }
        }

        if (!*Theme)
        {
            HTHEME Opened = OpenThemeData(Window, ClassList);

            if (Opened)
            {
                Entry NewEntry = { Window, ClassList, Opened };

                m_Entries.push_back(NewEntry);
                *Theme = Opened;
            }
            else
            {
                hr = E_FAIL;
            }
        }
        LeaveCriticalSection(&m_Lock);
        return hr;
    }

    /* A stamp seen last time is the same theme change, so its handles stay */
    void
    Flush(
        _In_ ULONG_PTR Stamp)
    {
        if (Stamp == (ULONG_PTR)-2)
            return;

        EnterCriticalSection(&m_Lock);
        if (Stamp == (ULONG_PTR)-1 || Stamp != m_LastStamp)
        {
            m_LastStamp = Stamp;
            for (const Entry& Cached : m_Entries)
                CloseThemeData(Cached.Theme);
            m_Entries.clear();
        }
        LeaveCriticalSection(&m_Lock);
    }

private:
    struct Entry
    {
        HWND Window;
        std::wstring ClassList;
        HTHEME Theme;
    };

    CRITICAL_SECTION m_Lock;
    ULONG_PTR m_LastStamp;
    std::vector<Entry> m_Entries;
};

static RosuiThemeHandleCache s_ThemeHandles;

HRESULT
WINAPI
RosuiGetThemeHandle(
    _In_opt_ HWND Window,
    _In_z_ LPCWSTR ClassList,
    _Outptr_ HTHEME* Theme)
{
    *Theme = NULL;
    if (!ClassList)
        return E_POINTER;
    return s_ThemeHandles.Get(Window, ClassList, Theme);
}

HWND
WINAPI
RosuiGetThemeWindow(
    _In_opt_ Element* Target)
{
    Element* Root = Target ? Target->GetRoot() : NULL;

    if (!Root || !Root->GetClassInfoW() ||
        !Root->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr()))
    {
        return NULL;
    }

    return static_cast<HWNDElement*>(Root)->GetHWND();
}

} // namespace DirectUI

EXTERN_C
void
WINAPI
FlushThemeHandles(
    _In_ ULONG_PTR Stamp)
{
    DirectUI::s_ThemeHandles.Flush(Stamp);
}

EXTERN_C
void
WINAPI
ForceDebugBreak()
{
}

EXTERN_C
DWORD
WINAPI
GetElementDataEntry(
    _In_ int ElementHandle)
{
    return 0;
}

EXTERN_C
Macro*
WINAPI
GetElementMacro(
    _In_ int ElementHandle)
{
    return NULL;
}

EXTERN_C
DirectUI::FontCache*
WINAPI
GetFontCache()
{
    return RosuiGetThreadFontCache();
}

EXTERN_C
HRESULT
WINAPI
GetThemeHandle(
    _In_z_ LPCWSTR ClassList,
    _Outptr_ void** Theme)
{
    return DirectUI::RosuiGetThemeHandle(NULL, ClassList, (HTHEME*)Theme);
}

EXTERN_C
HRESULT
WINAPI
HrSysAllocString(
    _In_opt_z_ OLECHAR* Source,
    _Outptr_ BSTR* Result)
{
    return E_NOTIMPL;
}

EXTERN_C
BOOL
WINAPI
InitPreprocessor()
{
    return FALSE;
}

EXTERN_C
HRESULT
WINAPI
SetDefAction(
    _In_ Element* Target,
    _In_ DWORD Role)
{
    return E_NOTIMPL;
}

EXTERN_C
BOOL
WINAPI
UiaHideOnGetObject(
    _In_ HWND hWnd,
    _In_ int WParam,
    _In_ int LParam)
{
    return FALSE;
}

EXTERN_C
HANDLE
WINAPI
UiaOnDestroySink(
    _In_ HWND hWnd)
{
    return NULL;
}

EXTERN_C
HRESULT
WINAPI
UiaOnGetObject(
    _In_ void** Target,
    _In_ int WParam,
    _In_opt_ InvokeHelper* Helper,
    _In_ int IsHandled,
    _In_ int Result)
{
    return E_NOTIMPL;
}

EXTERN_C
BOOL
WINAPI
UiaOnToolTip(
    _In_ Element* Target,
    _In_ DWORD EventId)
{
    return FALSE;
}

EXTERN_C
void
WINAPI
NotifyAccessibilityEvent(
    _In_ DWORD EventId,
    _In_ Element* Target)
{
}

/* Returns ERROR_ARITHMETIC_OVERFLOW (a Win32 code, not an HRESULT) on overflow */
EXTERN_C
HRESULT
SizeTAdd(
    _In_ DWORD Augend,
    _In_ DWORD Addend,
    _Out_ DWORD* Result)
{
    if (Augend + Addend < Augend)
    {
        *Result = MAXDWORD;
        return ERROR_ARITHMETIC_OVERFLOW;
    }

    *Result = Augend + Addend;
    return S_OK;
}

EXTERN_C
HRESULT
ULongLongToUInt(
    _In_ ULONGLONG Operand,
    _Out_ DWORD* Result)
{
    if (Operand > UINT_MAX)
    {
        *Result = MAXDWORD;
        return ERROR_ARITHMETIC_OVERFLOW;
    }

    *Result = (DWORD)Operand;
    return S_OK;
}

EXTERN_C
HRESULT
WINAPI
HStrDup(
    _In_z_ LPCWSTR Source,
    _Outptr_result_maybenull_ LPCWSTR* Result)
{
    DWORD BufferLength;
    HRESULT hr = SizeTAdd(lstrlenW(Source), 1, &BufferLength);
    if (FAILED(hr))
        return hr;

    wchar_t* Copy = new wchar_t[BufferLength];
    if (Copy)
    {
        hr = StringCchCopyW((LPWSTR)Copy, BufferLength, Source);
        if (FAILED(hr))
        {
            delete[] Copy;
            Copy = NULL;
        }
    }

    *Result = Copy;
    return hr;
}

EXTERN_C
DWORD
FindResidInsertionPoint(
    _In_reads_(SourceLength) LPCWSTR Source,
    _In_ SIZE_T SourceLength)
{
    DPRINT1("TODO: not implemented\n");
    return 0;
}

EXTERN_C
void*
WINAPI
PreprocessBuffer(
    _In_reads_(SourceLength) LPCWSTR Source,
    _In_ SIZE_T SourceLength,
    _In_ BOOLEAN InsertMainResId)
{
    DWORD BufferSize;
    DWORD TerminatorIndex = (DWORD)SourceLength;

    if (SizeTAdd(SourceLength, s_ResidInsertPadding, &BufferSize) < 0)
        return NULL;

    /* Overwrites the padded size from the check above */
    if (ULongLongToUInt(SourceLength * sizeof(*Source), &BufferSize) < 0)
        return NULL;

    char* Buffer = new char[BufferSize + (DWORD)sizeof(*Source)];
    if (!Buffer)
        return NULL;

    DWORD InsertionPoint = FindResidInsertionPoint(Source, SourceLength);
    if (InsertionPoint && InsertMainResId)
        DPRINT1("TODO: main resource id insertion is not implemented\n");
    else
        memcpy(Buffer, Source, SourceLength * sizeof(*Source));

    ((WORD*)Buffer)[TerminatorIndex] = 0;
    return Buffer;
}

EXTERN_C
HGDIOBJ
WINAPI
ProcessAlphaBitmapI(
    _In_ HBITMAP Bitmap)
{
    return NULL;
}

EXTERN_C
void
WINAPI
PurgeThemeHandles()
{
}

namespace DirectUI
{

void
MapRect(
    _In_opt_ Element* Target,
    _Out_ RECT* Destination,
    _In_ RECT* Source)
{
    *Destination = *Source;
}

} // namespace DirectUI
