/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Public header for dui70 and its consumers
 * COPYRIGHT:   Copyright 2024 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <windows.h>
#include <oleacc.h>
#include <objbase.h>
#include <initguid.h>
#include <commctrl.h>
#include <uiautomationcore.h>
#include <uiautomationcoreapi.h>
#pragma push_macro("__in")
#pragma push_macro("__out")
#include <dbghelp.h>
#pragma pop_macro("__out")
#pragma pop_macro("__in")
#include <xmllite.h>

#ifdef _MSC_VER
/* Exported classes hold STL members (C4251), and DeferCycle appears as both class and
   struct in exported names (C4099); both match the original binaries */
#pragma warning(push)
#pragma warning(disable:4251 4099)
#endif

#if defined(DIRECTUI_EXPORTS)
#define UILIB_API __declspec(dllexport)
#elif defined(DIRECTUI_DELAYLOAD) && defined(__GNUC__)
/* Direct calls keep the dlltool delay thunks alive during section garbage collection. */
#define UILIB_API
#else
#define UILIB_API __declspec(dllimport)
#endif

/* Versions accepted by InitProcessPriv */
#define ROSUI_VERSION_WIN10_2022 14
#define ROSUI_VERSION_WIN7 8

#include "utils/DynamicArrayBase.h"

#include "DUserStructures.h"
#include "types.h"
#include "misc.h"
#include "Interfaces.h"

#include "AutoLock.h"
#include "AutoThread.h"
#include "AutoVariant.h"
#include "Value.h"

#include "Primitives.h"
#include "parser.h"
#include "Element.h"
#include "Browser.h"
#include "Bind.h"
#include "AnimationStrip.h"
#include "Button.h"
#include "base.h"
#include "AccessibleButton.h"
#include "AutoButton.h"
#include "PushButton.h"
#include "event.h"
#include "layout.h"
#include "BorderLayout.h"
#include "host.h"
#include "accessibility.h"
#include "provider.h"
#include "Movie.h"
#include "ElementWithHWND.h"
#include "HWNDElement.h"
#include "DialogElement.h"
#include "NativeHWNDHost.h"
#include "HWNDHost.h"
#include "CBase.h"
#include "CAVI.h"
#include "CPushButton.h"
#include "CBaseCheckRadioButton.h"
#include "CBaseScrollBar.h"
#include "CHScrollBar.h"
#include "CCheckBox.h"
#include "CCommandLink.h"
#include "CListBox.h"
#include "CListView.h"
#include "CProgressBar.h"
#include "CRadioButton.h"
#include "CCSysLink.h"
#include "CTrackBar.h"
#include "CTreeView.h"
#include "CVScrollBar.h"
#include "CallstackTracker.h"
#include "CheckBoxGlyph.h"
#include "Expandable.h"
#include "Clipper.h"
#include "Combobox.h"
#include "DuiNavigate.h"
#include "Edit.h"
#include "EventManager.h"
#include "ExpandCollapse.h"
#include "Expando.h"
#include "ExpandoButtonGlyph.h"
#include "FontCache.h"
#include "FontCheckOut.h"
#include "GridItem.h"
#include "Grid.h"
#include "InvokeHelper.h"
#include "LinkedList.h"
#include "Macro.h"
#include "NavScoring.h"
#include "Navigator.h"
#include "TextGraphic.h"
#include "PText.h"
#include "Page.h"
#include "Progress.h"
#include "RadioButtonGlyph.h"
#include "RangeValue.h"
#include "RefPointElement.h"
#include "RepeatButton.h"
#include "Repeater.h"
#include "ScrollBar.h"
#include "ScrollItem.h"
#include "Scroll.h"
#include "ScrollViewer.h"
#include "SelectionItem.h"
#include "Selection.h"
#include "Selector.h"
#include "SelectorNoDefault.h"
#include "SelectorSelectionItem.h"
#include "SelectorSelection.h"
#include "StyledScrollViewer.h"
#include "TableItem.h"
#include "Table.h"
#include "TaskPage.h"
#include "Thumb.h"
#include "Toggle.h"
#include "UnknownElement.h"
#include "Viewer.h"
#include "XBaby.h"
#include "XElement.h"
#include "XProvider.h"
#include "BrowserSelection.h"

#include "RichText.h"
#include "TouchButton.h"
#include "TouchCheckBox.h"
#include "TouchEdit2.h"
#include "TouchScrollViewer.h"
#include "MiscTouchControls.h"
#include "TouchTooltip.h"
#include "ModernProgressBar.h"
#include "TouchHWNDElement.h"

#include "DUIStandardCreator.h"

#include "CClassFactory.h"

using namespace DirectUI;

/* Module key for global classes, which are available on every thread */
#define ROSUI_GLOBAL_CLASS (HINSTANCE)-1

EXTERN_C UILIB_API
HRESULT
WINAPI
InitProcessPriv(
    _In_ UINT32 Version,
    _In_opt_ HINSTANCE Module,
    _In_ BOOLEAN RegisterControls,
    _In_ bool EnableUiaProvider);

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace DirectUI
{

/* Registers the calling module's classes and the built-in controls */
inline
HRESULT
WINAPI
InitProcess(
    _In_ ULONG Version,
    _In_ bool EnableUiaProvider)
{
    return InitProcessPriv(Version, (HINSTANCE)&__ImageBase, TRUE, EnableUiaProvider);
}

} // namespace DirectUI

EXTERN_C UILIB_API
HRESULT
WINAPI
UnInitProcessPriv(
    _In_opt_ unsigned short* Module);

EXTERN_C UILIB_API
HRESULT
WINAPI
InitThread(
    _In_ int ThreadMode);

EXTERN_C UILIB_API
void
WINAPI
UnInitThread();

EXTERN_C UILIB_API
int
WINAPI
CreateDUIWrapper(
    _In_ DirectUI::Element* Root,
    _Outptr_ class XProvider** Provider);

EXTERN_C UILIB_API
int
WINAPI
CreateDUIWrapperEx(
    _In_ DirectUI::Element* Root,
    _In_opt_ class IXProviderCP* ProviderCP,
    _Outptr_ class XProvider** Provider);

EXTERN_C UILIB_API
int
WINAPI
CreateDUIWrapperFromResource(
    _In_opt_ HINSTANCE Module,
    _In_ const wchar_t* Resource,
    _In_opt_ const wchar_t* ResourceId,
    _In_opt_ const wchar_t* FileName,
    _Outptr_ class XResourceProvider** Provider);

EXTERN_C UILIB_API
int
WINAPI
GetScreenDPI();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterAllControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterBaseControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterBrowserControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterCommonControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterExtendedControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterMacroControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterMiscControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterStandardControls();

EXTERN_C UILIB_API
HRESULT
WINAPI
RegisterXControls();

EXTERN_C UILIB_API
BOOLEAN
WINAPI
StartMessagePump();

EXTERN_C UILIB_API
VOID
WINAPI
StopMessagePump();

extern UILIB_API unsigned long g_dwElSlot;
extern DirectUI::CClassFactory* GlobalCClassFactory;

EXTERN_C
UILIB_API
ATOM
WINAPI
StrToID(
    _In_ const wchar_t* ResourceId);

EXTERN_C
HRESULT
WINAPI
InternalInitProcessPriv(
    _In_ UINT32 Version,
    _In_opt_ HINSTANCE Module,
    _In_ BOOLEAN RegisterControls,
    _In_ bool EnableUiaProvider);

EXTERN_C
UILIB_API
int
WINAPI
UnicodeToMultiByte(
    _In_ const wchar_t* Source,
    _In_ int CharCount,
    _In_ int MultiByteCount);

EXTERN_C
UILIB_API
int
WINAPI
MultiByteToUnicode(
    _In_ LPCSTR Source,
    _In_ int ByteCount,
    _In_ int UnicodeCount);

EXTERN_C
UILIB_API
BOOL
WINAPI
IsAnimationsEnabled();

EXTERN_C
UILIB_API
int
WINAPI
IsPalette(
    _In_opt_ HWND Window);

EXTERN_C
UILIB_API
BOOL
WINAPI
IsUIAutomationProviderEnabled();

EXTERN_C
UILIB_API
int
WINAPI
DUIDrawShadowText(
    _In_ HDC Dc,
    _In_reads_(TextLength) const wchar_t* Text,
    _In_ int TextLength,
    _Inout_ LPRECT Bounds,
    _In_ UINT Format,
    _In_ COLORREF TextColor);

EXTERN_C
UILIB_API
int
WINAPI
BlurBitmap(
    _Inout_ void* BitmapBits,
    _In_ void* Width,
    _In_ void* Height,
    _In_ void* RowWidth,
    _In_ void* FillColor);

EXTERN_C
UILIB_API
HBRUSH
WINAPI
BrushFromEnumI(
    _In_ int Index);

EXTERN_C
UILIB_API
DWORD
WINAPI
ColorFromEnumI(
    _In_ int Index);

EXTERN_C
UILIB_API
LPVOID
WINAPI
DisableAnimations();

EXTERN_C
UILIB_API
int
WINAPI
DrawShadowTextEx(
    _In_ HDC Dc,
    _In_reads_(TextLength) const WCHAR* Text,
    _In_ int TextLength,
    _Inout_ LPRECT Bounds,
    _In_ UINT Format,
    _In_ COLORREF TextColor,
    _In_ COLORREF ShadowColor,
    _In_ int OffsetX,
    _In_ int OffsetY,
    _In_ COLORREF InitialAlpha,
    _In_ int IsApiInit);

EXTERN_C
UILIB_API
void*
WINAPI
ElementFromGadget(
    _In_opt_ void* Gadget);

EXTERN_C
UILIB_API
LPVOID
WINAPI
EnableAnimations();

EXTERN_C
UILIB_API
void
WINAPI
FlushThemeHandles(
    _In_ ULONG_PTR Stamp);

EXTERN_C
UILIB_API
void
WINAPI
ForceDebugBreak();

EXTERN_C
UILIB_API
DWORD
WINAPI
GetElementDataEntry(
    _In_ int ElementHandle);

EXTERN_C
UILIB_API
Macro*
WINAPI
GetElementMacro(
    _In_ int ElementHandle);

EXTERN_C
UILIB_API
DirectUI::FontCache*
WINAPI
GetFontCache();

EXTERN_C
UILIB_API
HRESULT
WINAPI
GetThemeHandle(
    _In_ LPCWSTR ClassList,
    _Outptr_ void** Theme);

EXTERN_C
UILIB_API
HRESULT
WINAPI
HrSysAllocString(
    _In_ OLECHAR* Source,
    _Outptr_ BSTR* Result);

EXTERN_C
UILIB_API
HRESULT
WINAPI
HStrDup(
    _In_ LPCWSTR Source,
    _Outptr_ LPCWSTR* Result);

EXTERN_C
UILIB_API
BOOL
WINAPI
InitPreprocessor();

EXTERN_C
UILIB_API
HRESULT
WINAPI
SetDefAction(
    _In_ Element* Target,
    _In_ DWORD Role);

EXTERN_C
UILIB_API
BOOL
WINAPI
UiaHideOnGetObject(
    _In_ HWND Window,
    _In_ int WParam,
    _In_ int LParam);

EXTERN_C
UILIB_API
HANDLE
WINAPI
UiaOnDestroySink(
    _In_ HWND Window);

EXTERN_C
UILIB_API
HRESULT
WINAPI
UiaOnGetObject(
    _In_ void** Target,
    _In_ int WParam,
    _In_opt_ InvokeHelper* LParam,
    _In_ int Handled,
    _In_ int Result);

EXTERN_C
UILIB_API
BOOL
WINAPI
UiaOnToolTip(
    _In_ Element* Target,
    _In_ DWORD Flags);

EXTERN_C
UILIB_API
void
WINAPI
NotifyAccessibilityEvent(
    _In_ DWORD EventId,
    _In_ Element* Target);

EXTERN_C
UILIB_API
void*
WINAPI
PreprocessBuffer(
    _In_reads_(Length) LPCWSTR Buffer,
    _In_ SIZE_T Length,
    _In_ BOOLEAN InsertMainResId);

EXTERN_C
UILIB_API
HGDIOBJ
WINAPI
ProcessAlphaBitmapI(
    _In_ HBITMAP Bitmap);

EXTERN_C
UILIB_API
void
WINAPI
PurgeThemeHandles();

namespace DirectUI
{

/* Font height in pixels for a point size at Dpi; negative, as LOGFONT expects */
inline
int
WINAPI
PointToPixel(
    _In_ int Points,
    _In_ int Dpi)
{
    return -MulDiv(Points, Dpi, 72);
}

inline
int
WINAPI
PointToPixel(
    _In_ int Points)
{
    return PointToPixel(Points, GetScreenDPI());
}

void
MapRect(
    _In_opt_ Element* Target,
    _Out_ RECT* Destination,
    _In_ RECT* Source);

} // namespace DirectUI

#ifdef _MSC_VER
#pragma warning(pop)
#endif
