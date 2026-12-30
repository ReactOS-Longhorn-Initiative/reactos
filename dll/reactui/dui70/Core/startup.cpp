/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Process and thread initialization, control registration, message pump
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

#include "DUser.h"

#define NDEBUG
#include "rosuidebug.h"

/* Message mode passed to InitGadgets for every DirectUI thread */
#define ROSUI_GADGET_MESSAGE_MODE 3

HMODULE hModDui70;
HMODULE gComctlHandle;

typedef HRESULT (WINAPI* ROSUI_REGISTER_ROUTINE)();

/* Element classes register in this order; later classes may depend on earlier ones */
static const ROSUI_REGISTER_ROUTINE s_BaseControls[] =
{
    Element::Register,
    ElementWithHWND::Register,
    HWNDElement::Register,
    HWNDHost::Register,
};

static const ROSUI_REGISTER_ROUTINE s_BrowserControls[] =
{
    Browser::Register,
    Navigator::Register,
    Pages::Register,
    Page::Register,
};

static const ROSUI_REGISTER_ROUTINE s_CommonControls[] =
{
    CCBase::Register,
    CCPushButton::Register,
    CCCommandLink::Register,
    CCBaseCheckRadioButton::Register,
    CCRadioButton::Register,
    CCCheckBox::Register,
    CCProgressBar::Register,
    CCListView::Register,
    CCTreeView::Register,
    CCListBox::Register,
    CCBaseScrollBar::Register,
    CCVScrollBar::Register,
    CCHScrollBar::Register,
    CCSysLink::Register,
    CCAVI::Register,
    CCTrackBar::Register,
};

static const ROSUI_REGISTER_ROUTINE s_ExtendedControls[] =
{
    AccessibleButton::Register,
    AutoButton::Register,
    PushButton::Register,
    DialogElement::Register,
};

static const ROSUI_REGISTER_ROUTINE s_MacroControls[] =
{
    Macro::Register,
    Repeater::Register,
    Bind::Register,
};

static const ROSUI_REGISTER_ROUTINE s_MiscControls[] =
{
    TextGraphic::Register,
    PText::Register,
    Movie::Register,
};

/*
 * TODO: Not implemented yet, in their place in the list: TouchCheckBoxGlyph,
 * TouchCommandButton and TouchEditBase (before TouchEdit2),
 * TouchHyperLink (after TouchEdit2), SnapshotElement (after TouchRepeatButton),
 * TouchSelect, TouchSelectItem and TouchSwitch (after TouchEditInner),
 * ItemList (after SelectorNoDefault), SemanticZoomToggle (after ExpandoButtonGlyph).
 */
static const ROSUI_REGISTER_ROUTINE s_StandardControls[] =
{
    AnimationStrip::Register,
    ModernProgressRing::Register,
    Button::Register,
    Combobox::Register,
    Edit::Register,
    Progress::Register,
    ModernProgressBar::Register,
    RefPointElement::Register,
    RepeatButton::Register,
    RichText::Register,
    InternalRichText::Register,
    ScrollBar::Register,
    BaseScrollViewer::Register,
    ScrollViewer::Register,
    StyledScrollViewer::Register,
    TouchButton::Register,
    TouchCheckBox::Register,
    TouchEdit2::Register,
    TouchRepeatButton::Register,
    TouchScrollViewer::Register,
    TouchScrollBar::Register,
    TouchCarouselScrollBar::Register,
    TouchEditInner::Register,
    TouchHWNDElement::Register,
    Selector::Register,
    SelectorNoDefault::Register,
    Thumb::Register,
    Viewer::Register,
    Expandable::Register,
    Expando::Register,
    CheckBoxGlyph::Register,
    RadioButtonGlyph::Register,
    ExpandoButtonGlyph::Register,
    UnknownElement::Register,
};

static const ROSUI_REGISTER_ROUTINE s_XControls[] =
{
    XElement::Register,
    XBaby::Register,
};

/* Runs each routine in order and stops at the first failure */
static HRESULT
RegisterControlGroup(
    _In_reads_(RoutineCount) const ROSUI_REGISTER_ROUTINE* Routines,
    _In_ SIZE_T RoutineCount)
{
    HRESULT hr = S_OK;

    for (SIZE_T i = 0; i < RoutineCount; i++)
    {
        hr = Routines[i]();
        if (FAILED(hr))
            return hr;
    }

    return hr;
}

/* The reference registers the PVL animation behavior factory; there is no behavior engine yet */
EXTERN_C
__declspec(dllexport)
HRESULT
WINAPI
RegisterPVLBehaviorFactory()
{
    return S_OK;
}

namespace DirectUI
{

/* InitProcessPriv calls not yet matched by UnInitProcessPriv */
static LONG s_InitProcessRef;

/* TODO: Gather the remaining function pointers here; for now this sets up the class factory */
HRESULT
WINAPI
InternalInitProcessPriv(
    _In_ UINT32 Version,
    _In_opt_ HINSTANCE Module,
    _In_ BOOLEAN RegisterControls,
    _In_ bool EnableUiaProvider)
{
    HRESULT hr;

    /* Unbuffered, so diagnostics survive when the host app crashes or is killed */
    setvbuf(stdout, NULL, _IONBF, 0);

    if (!gComctlHandle)
        gComctlHandle = LoadLibraryW(L"comctl32.dll");

    hr = FontCache::InitProcess();
    if (FAILED(hr))
        return hr;

    hr = ElementProviderManager::Init();
    if (FAILED(hr))
        return hr;

    /* A teardown keeps the factory object, so it only needs emptying */
    if (!GlobalCClassFactory)
        GlobalCClassFactory = new CClassFactory();
    return GlobalCClassFactory->Initialize();
}

} // namespace DirectUI

/*
 * Only the first caller sets up the process and registers the built-in controls; every
 * caller adds a reference for its module so its classes live until it uninitializes.
 * Windows rejects unknown versions; any version is accepted here.
 */
HRESULT
WINAPI
InitProcessPriv(
    _In_ UINT32 Version,
    _In_opt_ HINSTANCE Module,
    _In_ BOOLEAN RegisterControls,
    _In_ bool EnableUiaProvider)
{
    CritSecLock Lock(Element::GetFactoryLock());
    BOOL IsFirst;
    HRESULT hr = S_OK;

    if (Version == ROSUI_VERSION_WIN7)
        DPRINT("ROSUI_VERSION_WIN7\n");
    else
        DPRINT("ROSUI_VERSION_WIN10_2022\n");

    IsFirst = (++DirectUI::s_InitProcessRef == 1);
    if (IsFirst)
    {
        hr = DirectUI::InternalInitProcessPriv(Version, Module, RegisterControls,
                                               EnableUiaProvider);
        if (FAILED(hr))
        {
            DirectUI::s_InitProcessRef--;
            return hr;
        }
    }

    GlobalCClassFactory->ModuleAddRef(Module);

    if (IsFirst && RegisterControls)
    {
        hr = RegisterAllControls();
        if (FAILED(hr))
            UnInitProcessPriv((unsigned short*)Module);
    }

    return hr;
}

/* The last reference drops every registered class */
HRESULT
WINAPI
UnInitProcessPriv(
    _In_opt_ unsigned short* Module)
{
    CritSecLock Lock(Element::GetFactoryLock());

    if (!GlobalCClassFactory)
        return E_FAIL;

    GlobalCClassFactory->ModuleRelease((HINSTANCE)Module);

    if (DirectUI::s_InitProcessRef <= 0)
    {
        DirectUI::s_InitProcessRef = 0;
        return E_FAIL;
    }

    if (!--DirectUI::s_InitProcessRef)
        GlobalCClassFactory->Initialize();

    return S_OK;
}

HRESULT
WINAPI
InitThread(
    _In_ int ThreadMode)
{
    INITGADGET Init = { 0 };
    Init.Size = sizeof(Init);
    Init.ThreadMode = ThreadMode;
    Init.MessageMode = ROSUI_GADGET_MESSAGE_MODE;

    if (!InitGadgets(&Init))
        return GetLastError();

    return DirectUI::FontCache::InitThread();
}

void
WINAPI
UnInitThread()
{
    DUserFlushMessages();
    DUserFlushDeferredMessages();
    DirectUI::FontCache::UninitThread();
}

/* TODO: Check whether the last parameter of these is XProvider* or XProvider** */
int
WINAPI
CreateDUIWrapper(
    _In_ DirectUI::Element* Root,
    _Outptr_ class XProvider** Provider)
{
    return 0;
}

int
WINAPI
CreateDUIWrapperEx(
    _In_ DirectUI::Element* Root,
    _In_opt_ class IXProviderCP* ProviderCP,
    _Outptr_ class XProvider** Provider)
{
    return 0;
}

int
WINAPI
CreateDUIWrapperFromResource(
    _In_opt_ HINSTANCE Module,
    _In_ const wchar_t* Resource,
    _In_opt_ const wchar_t* ResourceId,
    _In_opt_ const wchar_t* FileName,
    _Outptr_ class XResourceProvider** Provider)
{
    return 0;
}

int
WINAPI
GetScreenDPI()
{
    HDC ScreenDc = GetDC(NULL);
    int Dpi;

    if (!ScreenDc)
        return 0;

    Dpi = GetDeviceCaps(ScreenDc, LOGPIXELSY);
    ReleaseDC(NULL, ScreenDc);
    return Dpi;
}

HRESULT
WINAPI
RegisterAllControls()
{
    HRESULT hr = RegisterBaseControls();
    if (FAILED(hr))
        return hr;

    hr = RegisterStandardControls();
    if (FAILED(hr))
        return hr;

    hr = RegisterExtendedControls();
    if (FAILED(hr))
        return hr;

    hr = RegisterMacroControls();
    if (FAILED(hr))
        return hr;

    hr = RegisterBrowserControls();
    if (FAILED(hr))
        return hr;

    hr = RegisterXControls();
    if (FAILED(hr))
        return hr;

    hr = RegisterMiscControls();
    if (FAILED(hr))
        return hr;

    return RegisterCommonControls();
}

HRESULT
WINAPI
RegisterBaseControls()
{
    return RegisterControlGroup(s_BaseControls, ARRAYSIZE(s_BaseControls));
}

HRESULT
WINAPI
RegisterBrowserControls()
{
    return RegisterControlGroup(s_BrowserControls, ARRAYSIZE(s_BrowserControls));
}

HRESULT
WINAPI
RegisterCommonControls()
{
    return RegisterControlGroup(s_CommonControls, ARRAYSIZE(s_CommonControls));
}

HRESULT
WINAPI
RegisterExtendedControls()
{
    return RegisterControlGroup(s_ExtendedControls, ARRAYSIZE(s_ExtendedControls));
}

HRESULT
WINAPI
RegisterMacroControls()
{
    return RegisterControlGroup(s_MacroControls, ARRAYSIZE(s_MacroControls));
}

HRESULT
WINAPI
RegisterMiscControls()
{
    return RegisterControlGroup(s_MiscControls, ARRAYSIZE(s_MiscControls));
}

HRESULT
WINAPI
RegisterStandardControls()
{
    return RegisterControlGroup(s_StandardControls, ARRAYSIZE(s_StandardControls));
}

HRESULT
WINAPI
RegisterXControls()
{
    return RegisterControlGroup(s_XControls, ARRAYSIZE(s_XControls));
}

/* Returns FALSE once WM_QUIT is received; GetMessage errors keep the loop running */
BOOLEAN
WINAPI
StartMessagePump()
{
    MSG Message;

    while (GetMessageW(&Message, NULL, 0, 0))
    {
        TranslateMessage(&Message);
        DispatchMessageW(&Message);
    }

    return FALSE;
}

VOID
WINAPI
StopMessagePump()
{
    PostQuitMessage(0);
}
