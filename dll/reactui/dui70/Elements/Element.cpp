/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element property storage, layout, painting and input routing
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "ElementClassInfo.h"
#include "DUser.h"
#include "RosuiNavigate.h"
#include <uxtheme.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <vector>

#define NDEBUG
#include "rosuidebug.h"

namespace DirectUI
{

/* Initialize() flag: do not create a display gadget */
static const unsigned int ROSUI_ELEMENT_NO_GADGET = 0x1;

/* Initialize() flag: the element lays out its own children (_SelfLayoutDoLayout) */
static const unsigned int ROSUI_ELEMENT_SELF_LAYOUT = 0x2;

/* Size limit for elements measured without a parent layout, and LayoutPos absolute ones */
static const int ROSUI_UNCONSTRAINED = 0x7FFF;

/* Display gadget creation and style values */
static const UINT ROSUI_GADGET_KIND_CHILD = 5;
static const UINT ROSUI_GADGET_STYLE = GS_RELATIVE | GS_OPAQUE;
static const UINT ROSUI_GADGET_STYLE_MASK = GS_RELATIVE | GS_VISIBLE | GS_KEYBOARDFOCUS |
                                            GS_MOUSEFOCUS | GS_HREDRAW | GS_VREDRAW | GS_OPAQUE;

/* Low bits of PropertyInfo::Flags select where the value is stored */
static const int ROSUI_PROPERTY_STORAGE_MASK = 0x3;
static const int ROSUI_PROPERTY_STORAGE_LOCAL_ONLY = 0x1;

/* Event Destroy(true) posts to the gadget, deleted once the message loop delivers it */
static const int ROSUI_ASYNC_DESTROY_MSG = 0x83FF;

/* PostEvent and QueueDefaultAction messages, handled when the message loop delivers them */
static const int ROSUI_POSTED_EVENT_MSG = 0x83F8;
static const int ROSUI_DEFAULT_ACTION_MSG = 0x83FC;

/* Event stage used while an event walks down the whole tree */
static const UINT ROSUI_BROADCAST_STAGE = 4;

/* A posted event; the element frees it with HeapFree once OnEvent has seen it */
struct RosuiPostedEventMsg : EventMsg
{
    Event* PostedEvent;
};

/* Active property bits: mouse input, Tab key stops, and keeping key focus where it is on a click */
static const int ROSUI_ACTIVE_MOUSE = 0x1;
static const int ROSUI_ACTIVE_KEYBOARD = 0x2;
static const int ROSUI_ACTIVE_NO_SYNC_FOCUS = 0x4;

/* Std color getters report this when the color property holds a fill */
static const int ROSUI_NO_STD_COLOR = -1;

/* Shortcut value that asks for '&' markers to be dropped from displayed names */
static const int ROSUI_SHORTCUT_STRIP = -1;

/* ShadowIntensity default, in percent */
static const int ROSUI_DEFAULT_SHADOW_INTENSITY = 100;

static const int ROSUI_DEFAULT_DPI = 96;
static const int ROSUI_POINTS_PER_INCH = 72;
static const int ROSUI_DEFAULT_FONT_POINT_SIZE = 9;
static const int ROSUI_UNBOUNDED_TEXT_WIDTH = 0x7FFF;

/* Tree dump diagnostics, enabled with DUI_DUMPTREE=1 */
static const int ROSUI_DUMP_TREE_MAX_PER_ROOT = 3;
static const int ROSUI_DUMP_TREE_MAX_ELEMENTS = 400;

/* Progress ring geometry and timing */
static const int ROSUI_SPINNER_INSET = 4;
static const int ROSUI_SPINNER_MIN_RADIUS = 4;
static const int ROSUI_SPINNER_MIN_DOT_RADIUS = 2;
static const int ROSUI_SPINNER_DOT_RADIUS_DIVISOR = 7;
static const int ROSUI_SPINNER_DOT_COUNT = 5;
static const DWORD ROSUI_SPINNER_PERIOD_MS = 1800;
static const double ROSUI_SPINNER_DOT_SPACING = 0.085;
static const double ROSUI_SPINNER_EASING = 0.15;
static const double ROSUI_TWO_PI = 6.28318530717958647692;
static const double ROSUI_HALF_PI = 1.5707963267948966;

/* Colors for the control looks drawn on behalf of UnknownElement */
static const COLORREF ROSUI_SPINNER_COLOR = RGB(76, 76, 76);
static const COLORREF ROSUI_EDIT_FILL_COLOR = RGB(255, 255, 255);
static const COLORREF ROSUI_EDIT_FRAME_COLOR = RGB(122, 122, 122);
static const COLORREF ROSUI_DEFAULT_BUTTON_COLOR = RGB(0, 120, 215);
static const COLORREF ROSUI_DEFAULT_BUTTON_HOVER_COLOR = RGB(25, 135, 225);
static const COLORREF ROSUI_DEFAULT_BUTTON_PRESSED_COLOR = RGB(0, 84, 153);
static const COLORREF ROSUI_DEFAULT_BUTTON_TEXT_COLOR = RGB(255, 255, 255);
static const COLORREF ROSUI_BUTTON_COLOR = RGB(225, 225, 225);
static const COLORREF ROSUI_BUTTON_HOVER_COLOR = RGB(233, 233, 233);
static const COLORREF ROSUI_BUTTON_PRESSED_COLOR = RGB(204, 204, 204);
static const COLORREF ROSUI_BUTTON_TEXT_COLOR = RGB(0, 0, 0);
static const COLORREF ROSUI_FOCUS_FRAME_COLOR = RGB(0, 0, 0);
static const COLORREF ROSUI_DEFAULT_TEXT_COLOR = RGB(0, 0, 0);

const PropertyInfo* elementPropInfo[] =
{
    Element::HeightProp(),
    Element::WidthProp(),
    Element::AccessibleProp(),
    Element::LayoutPosProp(),
    Element::PaddingProp(),
    // TODO: check GroupFlags, the capability and the default value
    Element::ForegroundProp(),
    // TODO: check GroupFlags, the capability and the default value
    Element::BackgroundProp(),
    Element::MarginProp(),
    Element::ContentProp(),
    Element::IDProp(),
    Element::LayoutProp(),
    Element::AlphaProp(),
    Element::FontProp(),
    Element::BorderThicknessProp(),
    Element::AnimationProp(),

    /* Not implemented yet */
    Element::ParentProp(),
    Element::PosInLayoutProp(),
    Element::SizeInLayoutProp(),
    Element::DesiredSizeProp(),
    Element::LastDSConstProp(),
    Element::LocationProp(),
    Element::ExtentProp(),
    Element::ActiveProp(),
    Element::ChildrenProp(),
    Element::VisibleProp(),
    Element::XProp(),
    Element::YProp(),
    Element::ContentAlignProp(),
    Element::KeyFocusedProp(),
    Element::KeyWithinProp(),
    Element::MouseFocusedProp(),
    Element::MouseWithinProp(),
    Element::SheetProp(),
    Element::BorderStyleProp(),
    Element::BorderColorProp(),
    Element::FontFaceProp(),
    Element::FontSizeProp(),
    Element::FontWeightProp(),
    Element::FontStyleProp(),
    Element::FontQualityProp(),
    Element::ClassProp(),
    Element::SelectedProp(),
    Element::CursorProp(),
    Element::DirectionProp(),
    Element::AccRoleProp(),
    Element::AccStateProp(),
    Element::AccNameProp(),
    Element::AccDescProp(),
    Element::AccValueProp(),
    Element::AccDefActionProp(),
    Element::AccHelpProp(),
    Element::AccItemTypeProp(),
    Element::AccItemStatusProp(),
    Element::ShortcutProp(),
    Element::EnabledProp(),
    Element::MinSizeProp(),
    Element::OverhangProp(),
    Element::TooltipProp(),
    Element::TooltipMaxWidthProp(),
    Element::WindowActiveProp(),
    Element::AbsorbsShortcutProp(),
    Element::CompositedTextProp(),
    Element::TextGlowSizeProp(),
    Element::HighDPIProp(),
    Element::DPIProp(),
    Element::CustomProp(),
    Element::ShadowIntensityProp(),
    Element::BehaviorsProp(),
    Element::EdgeHighlightThicknessProp(),
    Element::EdgeHighlightColorProp(),
    Element::ScaleFactorProp(),
    Element::UsesDesktopPerMonitorScalingProp()
};

CRITICAL_SECTION Element::m_criticalSection = {};
IClassInfo* Element::s_pClassInfo;

static RECT s_ZeroRect = { 0, 0, 0, 0 };
static SIZE s_ZeroSize = { 0, 0 };

// m_Gadget stays NULL until Initialize(): some classes skip it and Insert() checks for it
Element::Element() :
    m_Gadget(NULL),
    m_Parent(NULL),
    m_TypeName(NULL),
    m_IsLayoutDirty(false),
    m_KeyFocusHolder(NULL),
    m_IsHosted(false),
    m_IsDestroyed(false)
{
}

Element::Element(
    _In_ const Element& Other) :
    m_Gadget(NULL),
    m_Parent(NULL),
    m_TypeName(NULL),
    m_IsLayoutDirty(false),
    m_KeyFocusHolder(NULL),
    m_IsHosted(false),
    m_IsDestroyed(false)
{
}

static
Element*
RosuiGetTreeRoot(
    _In_ Element* Target)
{
    Element* Root = Target;
    while (Root->GetParent())
        Root = Root->GetParent();

    return Root;
}

/* Flags the tree root for relayout on its next paint, for trees changed after hosting */
static
void
RosuiMarkLayoutDirty(
    _In_ Element* Target)
{
    Element* Root = RosuiGetTreeRoot(Target);

    Root->m_IsLayoutDirty = true;
    if (Root->m_Gadget)
        InvalidateGadget(Root->m_Gadget);
}

/* Listeners are kept beside the elements, so the exported class layout stays as it is */
typedef std::vector<IElementListener*> RosuiListenerList;

class RosuiListenerTable
{
public:
    RosuiListenerTable()
    {
        InitializeCriticalSection(&m_Lock);
    }

    /* Copy of an element's listeners, so a callback may add or remove listeners safely */
    RosuiListenerList
    Snapshot(
        _In_ Element* Target)
    {
        RosuiListenerList Copy;

        EnterCriticalSection(&m_Lock);
        auto Found = m_Listeners.find(Target);
        if (Found != m_Listeners.end())
            Copy = Found->second;
        LeaveCriticalSection(&m_Lock);
        return Copy;
    }

    bool
    Add(
        _In_ Element* Target,
        _In_ IElementListener* Listener)
    {
        EnterCriticalSection(&m_Lock);
        m_Listeners[Target].push_back(Listener);
        LeaveCriticalSection(&m_Lock);
        return true;
    }

    bool
    Remove(
        _In_ Element* Target,
        _In_ IElementListener* Listener)
    {
        bool IsRemoved = false;

        EnterCriticalSection(&m_Lock);
        auto Found = m_Listeners.find(Target);
        if (Found != m_Listeners.end())
        {
            auto Entry = std::find(Found->second.begin(), Found->second.end(), Listener);
            if (Entry != Found->second.end())
            {
                Found->second.erase(Entry);
                IsRemoved = true;
            }
            if (Found->second.empty())
                m_Listeners.erase(Found);
        }
        LeaveCriticalSection(&m_Lock);
        return IsRemoved;
    }

    void
    Forget(
        _In_ Element* Target)
    {
        EnterCriticalSection(&m_Lock);
        m_Listeners.erase(Target);
        LeaveCriticalSection(&m_Lock);
    }

private:
    CRITICAL_SECTION m_Lock;
    std::map<Element*, RosuiListenerList> m_Listeners;
};

static
RosuiListenerTable&
RosuiGetListenerTable()
{
    static RosuiListenerTable s_Table;
    return s_Table;
}

/* Layout results of an element: its desired size and the rect its parent's layout gave it */
struct RosuiLayoutState
{
    SIZE Desired;
    SIZE LastConstraint;
    LONG Generation;

    POINT Position;
    SIZE Size;

    /* Gadget rect last applied, so unchanged elements are left alone */
    RECT AppliedRect;
    bool HasAppliedRect;

    /* LayoutPos the parent's layout object was last told about */
    int AnnouncedLayoutPos;
    bool IsLayoutPosAnnounced;

    bool IsSelfLayout;

    Value* DisplayedContent;
    Value* DisplayedName;
};

/* Kept beside the elements, like the listeners, so the exported class layout stays as it is */
class RosuiLayoutStateTable
{
public:
    RosuiLayoutStateTable()
    {
        InitializeCriticalSection(&m_Lock);
    }

    /* Entries never move once created, so the pointer stays valid until Forget */
    RosuiLayoutState*
    Get(
        _In_ const Element* Target)
    {
        RosuiLayoutState* State;

        EnterCriticalSection(&m_Lock);
        auto Found = m_States.find(Target);
        if (Found == m_States.end())
        {
            RosuiLayoutState Empty = {};
            Found = m_States.insert(std::make_pair(Target, Empty)).first;
        }
        State = &Found->second;
        LeaveCriticalSection(&m_Lock);
        return State;
    }

    void
    Forget(
        _In_ const Element* Target)
    {
        EnterCriticalSection(&m_Lock);
        auto Found = m_States.find(Target);
        if (Found != m_States.end())
        {
            if (Found->second.DisplayedContent)
                Found->second.DisplayedContent->Release();
            if (Found->second.DisplayedName)
                Found->second.DisplayedName->Release();
            m_States.erase(Found);
        }
        LeaveCriticalSection(&m_Lock);
    }

private:
    CRITICAL_SECTION m_Lock;
    std::map<const Element*, RosuiLayoutState> m_States;
};

static
RosuiLayoutStateTable&
RosuiGetLayoutStateTable()
{
    static RosuiLayoutStateTable s_Table;
    return s_Table;
}

static
RosuiLayoutState*
RosuiGetLayoutState(
    _In_ const Element* Target)
{
    return RosuiGetLayoutStateTable().Get(Target);
}

/* Bumped by every full layout pass; desired sizes from an older pass are measured again */
static volatile LONG s_LayoutGeneration = 1;

/* Layout passes running on this process, used to keep UpdateLayout from nesting one */
static volatile LONG s_LayoutPassDepth = 0;

/* Keeps the Extent property in step with the size the layout gave the element */
static
void
RosuiSetExtent(
    _In_ Element* Target,
    _In_ int Width,
    _In_ int Height)
{
    Value* OldExtent = Target->GetValue(Element::ExtentProp(), ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    bool IsSame = OldExtent->GetType() == (int)ValueType::Size &&
                  OldExtent->GetSize()->cx == Width && OldExtent->GetSize()->cy == Height;

    OldExtent->Release();
    if (!IsSame)
        RosuiSetLocalValue(Target, Element::ExtentProp, Value::CreateSize(Width, Height));
}

Element::~Element()
{
    for (const auto& Entry : m_PropertyValues)
        Entry.second->Release();
    delete[] m_TypeName;
    RosuiGetListenerTable().Forget(this);
    RosuiGetLayoutStateTable().Forget(this);
}

Element&
Element::operator=(
    _In_ const Element& Other)
{
    return *this;
}

long
Element::Initialize(
    _In_ unsigned int Flags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    // TODO: the rest of the element setup
    if (Flags & ROSUI_ELEMENT_SELF_LAYOUT)
        RosuiGetLayoutState(this)->IsSelfLayout = true;

    if (Flags & ROSUI_ELEMENT_NO_GADGET)
        return S_OK;

    m_Gadget = CreateGadget(NULL, ROSUI_GADGET_KIND_CHILD, _DisplayNodeCallback, this);
    if (!m_Gadget)
        return GetLastError();

    SetGadgetMessageFilter(m_Gadget,
                           NULL,
                           ROSUI_FILTER_PAINT | ROSUI_FILTER_STATE_CHANGE,
                           ROSUI_FILTER_ALL);
    SetGadgetStyle(m_Gadget, ROSUI_GADGET_STYLE, ROSUI_GADGET_STYLE_MASK);

    if (DeferCookie)
        StartDefer(DeferCookie);

    return S_OK;
}

long
WINAPI
Element::Create(
    _In_ unsigned int Flags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    *Result = HNewAndZero<Element>();
    if (!*Result)
        return E_OUTOFMEMORY;
    return (*Result)->Initialize(Flags, Parent, DeferCookie);
}

bool
Element::IsRTLReading()
{
    return false;
}

bool
Element::IsContentProtected()
{
    return false;
}

long
WINAPI
Element::UnRegister(
    _Inout_opt_ IClassInfo** ClassInfo)
{
    return S_OK;
}

Element*
Element::GetParent()
{
    return m_Parent;
}

/* Returns the specified rect value of a property, or a zero rect when it holds another type */
static
const RECT*
RosuiGetSpecifiedRect(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _Outptr_opt_ Value** Result)
{
    Value* RectValue = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const RECT* Data = RectValue->GetType() == (int)ValueType::Rect ?
                       RectValue->GetRect() : &s_ZeroRect;
    if (Result)
        *Result = RectValue;
    else
        RectValue->Release();
    return Data;
}

static
int
RosuiGetSpecifiedInt(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ int DefaultValue);

/* Reads a specified Bool property, returning DefaultValue when it holds another type */
static
bool
RosuiGetSpecifiedBool(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ bool DefaultValue)
{
    Value* BoolValue = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool Result = DefaultValue;
    if (BoolValue->GetType() == (int)ValueType::Bool)
        Result = BoolValue->GetBool();

    BoolValue->Release();
    return Result;
}

/* Returns the specified string of a property, or NULL when it holds another type */
static
const wchar_t*
RosuiGetSpecifiedString(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _Outptr_opt_ Value** Result)
{
    Value* StringValue = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const wchar_t* Text = NULL;
    if (StringValue->GetType() == (int)ValueType::String)
        Text = StringValue->GetString();

    if (Result)
        *Result = StringValue;
    else
        StringValue->Release();

    return Text;
}

/* Fill reported for color properties holding a std color index instead of a fill */
static Fill s_TransparentFill = { ROSUI_FILL_SOLID };

/* Returns the specified fill of a color property */
static
const Fill*
RosuiGetSpecifiedFill(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _Outptr_opt_ Value** Result)
{
    Value* ColorValue = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const Fill* ColorFill = ColorValue->GetFill();
    if (!ColorFill)
        ColorFill = &s_TransparentFill;

    if (Result)
        *Result = ColorValue;
    else
        ColorValue->Release();

    return ColorFill;
}

HRESULT
RosuiSetLocalValue(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_opt_ Value* NewValue)
{
    if (!NewValue)
        return E_OUTOFMEMORY;

    HRESULT hr = Target->SetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_LOCAL, NewValue);
    NewValue->Release();
    return hr;
}

RECT const*
Element::GetPadding(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedRect(this, PaddingProp, Result);
}

bool
Element::GetOverhang()
{
    return RosuiGetSpecifiedBool(this, OverhangProp, false);
}

Element*
Element::GetMouseWithinChild()
{
    return NULL;
}

// Reads the local value only: the specified value would recurse through stylesheet matching
bool
RosuiGetLocalBool(
    _In_ Element* Target,
    _In_opt_ const PropertyInfo* Property,
    _In_ bool DefaultValue)
{
    if (!Property)
        return DefaultValue;

    Value* LocalValue = Target->GetValue(Property, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    bool Result = DefaultValue;
    if (LocalValue->GetType() == (int)ValueType::Bool)
        Result = LocalValue->GetBool();

    LocalValue->Release();
    return Result;
}

bool
Element::GetMouseWithin()
{
    return RosuiGetLocalBool(this, MouseWithinProp(), false);
}

bool
Element::GetMouseFocused()
{
    return RosuiGetLocalBool(this, MouseFocusedProp(), false);
}

SIZE const*
Element::GetMinSize(
    _Outptr_opt_ Value** Result)
{
    Value* SizeValue = GetValue(MinSizeProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const SIZE* Data = SizeValue->GetType() == (int)ValueType::Size ?
                       SizeValue->GetSize() : &s_ZeroSize;
    if (Result)
        *Result = SizeValue;
    else
        SizeValue->Release();
    return Data;
}

RECT const*
Element::GetBorderThickness(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedRect(this, BorderThicknessProp, Result);
}

RECT const*
Element::GetMargin(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedRect(this, MarginProp, Result);
}

static
void
RosuiGetLayoutLocation(
    _In_ Element* Target,
    _Out_ POINT* Location);

POINT const*
Element::GetLocation(
    _Outptr_ Value** Result)
{
    POINT Location;

    RosuiGetLayoutLocation(this, &Location);
    *Result = Value::CreatePoint(Location.x, Location.y);
    return (*Result)->GetPoint();
}

int
Element::GetLayoutPos()
{
    Value* PosValue = GetValue(LayoutPosProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int LayoutPos = ROSUI_LP_AUTO;
    if (PosValue->GetType() == (int)ValueType::Int)
        LayoutPos = PosValue->GetInt();

    PosValue->Release();
    return LayoutPos;
}

Layout*
Element::GetLayout(
    _Outptr_opt_ Value** Result)
{
    Value* LayoutValue = GetValue(LayoutProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    Layout* ElementLayout = NULL;
    if (LayoutValue->GetType() == (int)ValueType::Layout)
        ElementLayout = LayoutValue->GetLayout();

    if (Result)
        *Result = LayoutValue;
    else
        LayoutValue->Release();

    return ElementLayout;
}

Element*
Element::GetKeyWithinChild()
{
    return NULL;
}

bool
Element::GetKeyWithin()
{
    Element* Holder = RosuiGetTreeRoot(this)->m_KeyFocusHolder;

    for (; Holder; Holder = Holder->m_Parent)
    {
        if (Holder == this)
            return true;
    }
    return false;
}

/* Wraps a name from RemoveShortcutFromName in a string value and frees the name */
static
const wchar_t*
RosuiReturnDisplayedName(
    _In_ Element* Target,
    _In_ bool IsContent,
    _In_opt_ unsigned short* Name,
    _Outptr_opt_ Value** Result)
{
    Value* NameValue = NULL;
    if (Name)
    {
        NameValue = Value::CreateString((const wchar_t*)Name, NULL);
        HeapFree(GetProcessHeap(), 0, Name);
    }

    if (!NameValue)
        NameValue = Value::GetStringNull();

    const wchar_t* Text = NameValue->GetString();
    if (Result)
        *Result = NameValue;
    else
    {
        RosuiLayoutState* State = RosuiGetLayoutState(Target);
        Value*& Saved = IsContent ? State->DisplayedContent : State->DisplayedName;
        if (Saved)
            Saved->Release();
        Saved = NameValue;
    }

    return Text;
}

const wchar_t*
Element::GetContentStringAsDisplayed(
    _Outptr_opt_ Value** Result)
{
    Value* ContentValue = GetValue(ContentProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    unsigned short* Name = NULL;
    if (ContentValue->GetType() == (int)ValueType::String)
        Name = RemoveShortcutFromName(ContentValue->GetString());

    ContentValue->Release();
    return RosuiReturnDisplayedName(this, true, Name, Result);
}

Element*
Element::GetUiaFocusDelegate()
{
    return NULL;
}

long
Element::AddBehavior(
    _In_ IDuiBehavior* Behavior)
{
    return E_NOTIMPL;
}

long
Element::RemoveBehavior(
    _In_ IDuiBehavior* Behavior)
{
    return E_NOTIMPL;
}

void
Element::GetImmersiveFocusRectOffsets(
    _Out_ RECT* Offsets)
{
}

bool
Element::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    // TODO: tell the children
    return true;
}

bool
Element::OnPropertyChanging(
    _In_ PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    return true;
}

void
Element::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

void
Element::OnPropertyChanged(
    _In_ PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

void
Element::OnGroupChanged(
    _In_ int Groups,
    _In_ bool IsLowPriority)
{
    SetGadgetStyle(m_Gadget, GS_VISIBLE, GS_VISIBLE);
}

/* Maps a navigation key to its direction; 0 when the key does not navigate */
static
int
RosuiNavigateDirectionFromKey(
    _In_ Element* Target,
    _In_ KeyboardEvent* KeyEvent)
{
    if (KeyEvent->nCode == GKEY_CHAR)
    {
        if (KeyEvent->ch != VK_TAB || (KeyEvent->uModifiers & GMODIFIER_CONTROL))
            return 0;

        return (KeyEvent->uModifiers & GMODIFIER_SHIFT) ? ROSUI_NAV_PREVIOUS : ROSUI_NAV_NEXT;
    }

    if (KeyEvent->nCode != GKEY_DOWN)
        return 0;

    switch (KeyEvent->ch)
    {
        case VK_END:
            return ROSUI_NAV_LAST;
        case VK_HOME:
            return ROSUI_NAV_FIRST;
        case VK_LEFT:
            return Target->IsRTL() ? ROSUI_NAV_RIGHT : ROSUI_NAV_LEFT;
        case VK_RIGHT:
            return Target->IsRTL() ? ROSUI_NAV_LEFT : ROSUI_NAV_RIGHT;
        case VK_UP:
            return ROSUI_NAV_UP;
        case VK_DOWN:
            return ROSUI_NAV_DOWN;
    }

    return 0;
}

/*
 * Navigation keys that reach their target become a KeyboardNavigate event routed from it.
 * Tab moves on its character, so its key down is only swallowed.
 */
void
Element::OnInput(
    _Inout_ InputEvent* Input)
{
    if (Input->nStage == GMF_DIRECT && Input->nDevice == GINPUT_KEYBOARD)
    {
        KeyboardEvent* KeyEvent = (KeyboardEvent*)Input;
        int Direction;

        if (KeyEvent->nCode == GKEY_DOWN && KeyEvent->ch == VK_TAB)
        {
            Input->fHandled = true;
            return;
        }

        Direction = RosuiNavigateDirectionFromKey(this, KeyEvent);
        if (Direction)
        {
            KeyboardNavigateEvent NavigateEvent = {};

            NavigateEvent.uidType = KeyboardNavigate();
            NavigateEvent.iNavDir = Direction;
            NavigateEvent.fSetFocus = true;
            Input->peTarget->FireEvent(&NavigateEvent, true, false);
            Input->fHandled = true;
            return;
        }
    }

    RosuiListenerList Listeners = RosuiGetListenerTable().Snapshot(this);

    for (IElementListener* Listener : Listeners)
    {
        Listener->OnListenedInput(this, Input);
        if (Input->fHandled)
            break;
    }
}

/* KeyWithin follows the key focus: set while the focus is in this subtree */
void
Element::OnKeyFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
    bool IsWithin = false;
    Element* Item;

    for (Item = To; Item; Item = Item->m_Parent)
    {
        if (Item == this)
        {
            IsWithin = true;
            break;
        }
    }

    if (IsWithin)
        SetValue(KeyWithinProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(true));
    else
        _RemoveLocalValue(KeyWithinProp(), false);
}

void
Element::OnMouseFocusMoved(
    _In_opt_ Element* From,
    _In_opt_ Element* To)
{
}

static
void
RosuiInvalidateChildren(
    _In_ Element* Parent)
{
    auto Found = Parent->m_PropertyValues.find(Element::ChildrenProp());
    if (Found != Parent->m_PropertyValues.end())
    {
        Found->second->Release();
        Parent->m_PropertyValues.erase(Found);
    }
}

/*
 * Takes a dying element out of its parent's child list. The gadget is left alone, duser is
 * already tearing it down, and key focus held anywhere in the subtree is dropped.
 */
static
void
RosuiDetachDestroyed(
    _In_ Element* Target)
{
    Element* Root = RosuiGetTreeRoot(Target);
    Element* Parent = Target->m_Parent;
    Layout* ParentLayout;
    Element* Holder;

    for (Holder = Root->m_KeyFocusHolder; Holder; Holder = Holder->m_Parent)
    {
        if (Holder == Target)
        {
            Root->m_KeyFocusHolder = NULL;
            break;
        }
    }

    if (!Parent)
        return;

    Parent->m_Children.remove(Target);
    RosuiInvalidateChildren(Parent);
    Target->m_Parent = NULL;

    ParentLayout = Parent->GetLayout(NULL);
    if (ParentLayout)
        ParentLayout->OnRemove(Parent, &Target, 1);

    RosuiMarkLayoutDirty(Parent);
}

void
Element::OnDestroy()
{
    RosuiListenerList Listeners;

    m_IsDestroyed = true;
    RosuiDetachDestroyed(this);

    Listeners = RosuiGetListenerTable().Snapshot(this);
    RosuiGetListenerTable().Forget(this);
    for (IElementListener* Listener : Listeners)
        Listener->OnListenerDetach(this);
}

/*
 * A KeyboardNavigate event looks for the next stop from the child it came through. Found,
 * the stop takes key focus and the event ends here; otherwise it keeps bubbling.
 */
void
Element::OnEvent(
    _In_ Event* EventToHandle)
{
    if ((EventToHandle->nStage == GMF_DIRECT || EventToHandle->nStage == GMF_BUBBLED) &&
        EventToHandle->uidType.m_Value == KeyboardNavigate().m_Value)
    {
        KeyboardNavigateEvent* NavigateEvent = (KeyboardNavigateEvent*)EventToHandle;
        Element* Source = EventToHandle->peTarget;
        Element* From;
        Element* To;
        NavReference Reference;

        From = (Source == this) ? this : GetImmediateChild(Source);
        Reference.Init(Source, NULL);
        To = GetAdjacent(From, NavigateEvent->iNavDir, &Reference, ROSUI_GA_KEYBOARD_ONLY);
        if (To)
        {
            if (NavigateEvent->fSetFocus)
                To->SetKeyFocus();
            EventToHandle->fHandled = true;
            return;
        }
    }

    RosuiListenerList Listeners = RosuiGetListenerTable().Snapshot(this);

    for (IElementListener* Listener : Listeners)
    {
        Listener->OnListenedEvent(this, EventToHandle);
        if (EventToHandle->fHandled)
            break;
    }
}

/* Cached system DPI; "rp" units and font points scale by it like the original */
int
WINAPI
RosuiGetSystemDPI()
{
    static int s_SystemDpi = 0;

    if (s_SystemDpi)
        return s_SystemDpi;

    HDC ScreenDc = GetDC(NULL);
    if (ScreenDc)
    {
        s_SystemDpi = GetDeviceCaps(ScreenDc, LOGPIXELSY);
        ReleaseDC(NULL, ScreenDc);
    }

    if (s_SystemDpi <= 0)
        s_SystemDpi = ROSUI_DEFAULT_DPI;

    return s_SystemDpi;
}

/* Creates the element font from its FontSize (points), Segoe UI 9pt by default. Caller frees it. */
static
HFONT
RosuiCreateElementFont(
    _In_ Element* Target)
{
    int PointSize = ROSUI_DEFAULT_FONT_POINT_SIZE;
    Value* SizeValue = Target->GetValue(Element::FontSizeProp, ROSUI_PROPERTY_VALUE_SPECIFIED,
                                        NULL);
    if (SizeValue->GetType() == (int)ValueType::Int && SizeValue->GetInt() > 0)
        PointSize = SizeValue->GetInt();

    SizeValue->Release();

    int PixelHeight = MulDiv(PointSize, RosuiGetSystemDPI(), ROSUI_POINTS_PER_INCH);
    return CreateFontW(-PixelHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_DONTCARE, L"Segoe UI");
}

/* The solid color of a system or standard color index or a solid fill, with its alpha */
static
bool
RosuiGetSolidColor(
    _In_ Value* ColorValue,
    _Out_ COLORREF* Color,
    _Out_ BYTE* Alpha)
{
    if (ColorValue->GetType() == (int)ValueType::Int)
    {
        *Color = ColorFromEnumI(ColorValue->GetInt()) & 0x00FFFFFF;
        *Alpha = 0xFF;
        return true;
    }

    const Fill* ColorFill = ColorValue->GetFill();
    if (!ColorFill || ColorFill->dType != ROSUI_FILL_SOLID)
        return false;

    *Color = ColorFill->ref.cr & 0x00FFFFFF;
    *Alpha = (BYTE)(ColorFill->ref.cr >> 24);
    return true;
}

/**
 * @brief Reads the specified color of a property as a COLORREF.
 * @return false when only the property default applies or the color is fully transparent.
 */
static
bool
RosuiGetSpecifiedColor(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _Out_ COLORREF* Color)
{
    const PropertyInfo* Property = PropertyGetter();
    Value* DefaultValue = NULL;
    if (Property && Property->Data)
        DefaultValue = Property->Data->DefaultValue;

    Value* ColorValue = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    BYTE Alpha = 0;
    bool HasColor = ColorValue != DefaultValue && RosuiGetSolidColor(ColorValue, Color, &Alpha) &&
                    Alpha != 0;

    ColorValue->Release();
    return HasColor;
}

static
TRIVERTEX
RosuiMakeVertex(
    _In_ LONG X,
    _In_ LONG Y,
    _In_ COLORREF Color)
{
    TRIVERTEX Vertex;

    Vertex.x = X;
    Vertex.y = Y;
    Vertex.Red = (COLOR16)(GetRValue(Color) << 8);
    Vertex.Green = (COLOR16)(GetGValue(Color) << 8);
    Vertex.Blue = (COLOR16)(GetBValue(Color) << 8);
    Vertex.Alpha = (COLOR16)((Color >> 24) << 8);
    return Vertex;
}

/* Two or three color gradients; three colors meet in the middle of the box */
static
void
RosuiPaintGradient(
    _In_ HDC Dc,
    _In_ const Fill& GradientFill,
    _In_ const RECT& Box)
{
    bool IsVertical = GradientFill.dType == ROSUI_FILL_VGRADIENT ||
                      GradientFill.dType == ROSUI_FILL_TRIVGRADIENT;
    bool IsTriple = GradientFill.dType == ROSUI_FILL_TRIHGRADIENT ||
                    GradientFill.dType == ROSUI_FILL_TRIVGRADIENT;
    ULONG Mode = IsVertical ? GRADIENT_FILL_RECT_V : GRADIENT_FILL_RECT_H;
    TRIVERTEX Vertices[4];
    GRADIENT_RECT Rects[2] = { { 0, 1 }, { 2, 3 } };

    if (!IsTriple)
    {
        Vertices[0] = RosuiMakeVertex(Box.left, Box.top, GradientFill.ref.cr);
        Vertices[1] = RosuiMakeVertex(Box.right, Box.bottom, GradientFill.ref.cr2);
        ::GradientFill(Dc, Vertices, 2, Rects, 1, Mode);
        return;
    }

    LONG MidX = (Box.left + Box.right) / 2;
    LONG MidY = (Box.top + Box.bottom) / 2;
    Vertices[0] = RosuiMakeVertex(Box.left, Box.top, GradientFill.ref.cr);
    Vertices[1] = RosuiMakeVertex(IsVertical ? Box.right : MidX, IsVertical ? MidY : Box.bottom,
                                  GradientFill.ref.cr2);
    Vertices[2] = RosuiMakeVertex(IsVertical ? Box.left : MidX, IsVertical ? MidY : Box.top,
                                  GradientFill.ref.cr2);
    Vertices[3] = RosuiMakeVertex(Box.right, Box.bottom, GradientFill.ref.cr3);
    ::GradientFill(Dc, Vertices, 4, Rects, 2, Mode);
}

/* Solid colors below full opacity are blended through a one pixel bitmap */
static
void
RosuiFillAlpha(
    _In_ HDC Dc,
    _In_ const RECT& Box,
    _In_ COLORREF Color,
    _In_ BYTE Alpha)
{
    HDC MemoryDc = CreateCompatibleDC(Dc);
    HBITMAP Pixel = CreateCompatibleBitmap(Dc, 1, 1);

    if (MemoryDc && Pixel)
    {
        HGDIOBJ OldBitmap = SelectObject(MemoryDc, Pixel);
        BLENDFUNCTION Blend = { AC_SRC_OVER, 0, Alpha, 0 };

        SetPixelV(MemoryDc, 0, 0, Color);
        AlphaBlend(Dc, Box.left, Box.top, Box.right - Box.left, Box.bottom - Box.top,
                   MemoryDc, 0, 0, 1, 1, Blend);
        SelectObject(MemoryDc, OldBitmap);
    }

    if (Pixel)
        DeleteObject(Pixel);
    if (MemoryDc)
        DeleteDC(MemoryDc);
}

/* Paints a background value: a color index, a solid or gradient fill, a frame control or a theme part */
static
void
RosuiPaintFill(
    _In_ HDC Dc,
    _In_ Value* Background,
    _In_ const RECT& Box,
    _In_opt_ HWND ThemeWindow)
{
    if (IsRectEmpty(&Box))
        return;

    COLORREF Color;
    BYTE Alpha;
    if (RosuiGetSolidColor(Background, &Color, &Alpha))
    {
        if (Alpha == 0)
            return;

        if (Alpha < 0xFA)
        {
            RosuiFillAlpha(Dc, Box, Color, Alpha);
            return;
        }

        HBRUSH Brush = CreateSolidBrush(Color);
        FillRect(Dc, &Box, Brush);
        DeleteObject(Brush);
        return;
    }

    const Fill* BackgroundFill = Background->GetFill();
    if (!BackgroundFill)
        return;

    switch (BackgroundFill->dType)
    {
        case ROSUI_FILL_HGRADIENT:
        case ROSUI_FILL_VGRADIENT:
        case ROSUI_FILL_TRIHGRADIENT:
        case ROSUI_FILL_TRIVGRADIENT:
            RosuiPaintGradient(Dc, *BackgroundFill, Box);
            break;

        case ROSUI_FILL_DFC:
        {
            RECT FrameBox = Box;
            DrawFrameControl(Dc, &FrameBox, BackgroundFill->fillDFC.uType, BackgroundFill->fillDFC.uState);
            break;
        }

        case ROSUI_FILL_DTB:
        {
            HTHEME Theme;
            if (SUCCEEDED(RosuiGetThemeHandle(ThemeWindow, BackgroundFill->fillDTB.pszClassName, &Theme)))
            {
                DrawThemeBackground(Theme, Dc, BackgroundFill->fillDTB.iPartId,
                                    BackgroundFill->fillDTB.iStateId, &Box, NULL);
            }
            break;
        }
    }
}

/* Size of a theme part used as content, or zero when the theme has no such part */
static
SIZE
RosuiGetThemePartContentSize(
    _In_ const Fill* ContentFill,
    _In_opt_ HWND ThemeWindow)
{
    SIZE PartSize = { 0, 0 };
    HTHEME Theme;

    if (SUCCEEDED(RosuiGetThemeHandle(ThemeWindow, ContentFill->fillDTB.pszClassName, &Theme)))
    {
        HDC ScreenDc = GetDC(NULL);

        if (FAILED(GetThemePartSize(Theme, ScreenDc, ContentFill->fillDTB.iPartId,
                                    ContentFill->fillDTB.iStateId, NULL, TS_TRUE, &PartSize)))
        {
            PartSize.cx = 0;
            PartSize.cy = 0;
        }

        ReleaseDC(NULL, ScreenDc);
    }

    return PartSize;
}

/* Location in the parent: LayoutPos absolute and roots use X and Y, the rest sit in the content box */
static
void
RosuiGetLayoutLocation(
    _In_ Element* Target,
    _Out_ POINT* Location)
{
    RosuiLayoutState* State = RosuiGetLayoutState(Target);
    Element* Parent = Target->GetParent();
    RECT Border;
    RECT Padding;

    if (!Parent || Target->GetLayoutPos() == ROSUI_LP_ABSOLUTE)
    {
        Location->x = Target->GetX();
        Location->y = Target->GetY();
        return;
    }

    Parent->GetRenderBorderThickness(&Border);
    Parent->GetRenderPadding(&Padding);

    if (Target->IsRTL())
        Location->x = State->Position.x + Border.right + Padding.right;
    else
        Location->x = State->Position.x + Border.left + Padding.left;

    Location->y = State->Position.y + Border.top + Padding.top;
}

/* Moves the element's gadget to the rect its parent's layout gave it and keeps Extent in step */
static
void
RosuiApplyLayoutRect(
    _In_ Element* Target)
{
    RosuiLayoutState* State = RosuiGetLayoutState(Target);
    POINT Location;
    RECT Applied;

    RosuiSetExtent(Target, State->Size.cx, State->Size.cy);

    /* A root's gadget follows its window */
    if (!Target->GetParent() || !Target->m_Gadget)
        return;

    RosuiGetLayoutLocation(Target, &Location);
    SetRect(&Applied, Location.x, Location.y, Location.x + State->Size.cx,
            Location.y + State->Size.cy);
    if (State->HasAppliedRect && EqualRect(&Applied, &State->AppliedRect))
        return;

    State->AppliedRect = Applied;
    State->HasAppliedRect = true;
    SetGadgetRect(Target->m_Gadget, Location.x, Location.y, State->Size.cx, State->Size.cy, 0);
}

/* What is left of Width x Height inside the border and padding */
static
void
RosuiGetContentBox(
    _In_ Element* Target,
    _In_ int Width,
    _In_ int Height,
    _Out_ int* ContentWidth,
    _Out_ int* ContentHeight)
{
    RECT Border;
    RECT Padding;

    Target->GetRenderBorderThickness(&Border);
    Target->GetRenderPadding(&Padding);

    *ContentWidth = Width - (Border.left + Border.right + Padding.left + Padding.right);
    *ContentHeight = Height - (Border.top + Border.bottom + Padding.top + Padding.bottom);
    if (*ContentWidth < 0)
        *ContentWidth = 0;

    if (*ContentHeight < 0)
        *ContentHeight = 0;
}

/* Desired size of an element no parent layout measures: its own Width and Height, or unbounded */
static
SIZE
RosuiMeasureOwnSize(
    _In_ Element* Target)
{
    int Width = Target->GetWidth();
    int Height = Target->GetHeight();

    return Target->_UpdateDesiredSize((Width >= 0) ? Width : ROSUI_UNCONSTRAINED,
                                      (Height >= 0) ? Height : ROSUI_UNCONSTRAINED,
                                      NULL);
}

/* Records the LayoutPos a layout object has just been told about */
static
void
RosuiNoteLayoutPos(
    _In_ Element* Child)
{
    RosuiLayoutState* State = RosuiGetLayoutState(Child);

    State->AnnouncedLayoutPos = Child->GetLayoutPos();
    State->IsLayoutPosAnnounced = true;
}

/*
 * LayoutPos can also come from a style sheet, which announces nothing when it starts to
 * match; tell the layout object about any child whose position moved since it last heard.
 */
static
void
RosuiSyncLayoutPos(
    _In_ Element* Container,
    _In_ Layout* ContainerLayout)
{
    std::vector<Element*> Children(Container->m_Children.begin(), Container->m_Children.end());

    for (Element* Child : Children)
    {
        RosuiLayoutState* State;
        int LayoutPos;
        int OldLayoutPos;

        if (!Child)
            continue;

        State = RosuiGetLayoutState(Child);
        LayoutPos = Child->GetLayoutPos();

        if (!State->IsLayoutPosAnnounced)
        {
            RosuiNoteLayoutPos(Child);
            ContainerLayout->OnAdd(Container, &Child, 1);
            continue;
        }

        if (State->AnnouncedLayoutPos == LayoutPos)
            continue;

        OldLayoutPos = State->AnnouncedLayoutPos;
        State->AnnouncedLayoutPos = LayoutPos;
        ContainerLayout->OnLayoutPosChanged(Container, Child, OldLayoutPos, LayoutPos);
    }
}

/* Root entry: the element is Width x Height, measure the tree under it, then place it */
void
Element::PerformLayout(
    _In_ int Width,
    _In_ int Height)
{
    RosuiLayoutState* State = RosuiGetLayoutState(this);

    InterlockedIncrement(&s_LayoutGeneration);
    InterlockedIncrement(&s_LayoutPassDepth);

    State->Size.cx = Width;
    State->Size.cy = Height;
    RosuiApplyLayoutRect(this);

    _UpdateDesiredSize(Width, Height, NULL);
    _FlushLayout(this, NULL);

    InterlockedDecrement(&s_LayoutPassDepth);
}

/**
 * @brief Draws the modern progress ring: same-colored dots chase each other around
 *        the circle with sinusoidal easing, bunching into an arc and spreading out.
 */
static
void
RosuiPaintSpinner(
    _In_ HDC Dc,
    _In_ const RECT& Area)
{
    int CenterX = (Area.left + Area.right) / 2;
    int CenterY = (Area.top + Area.bottom) / 2;
    int Radius = ((std::min)(Area.right - Area.left, Area.bottom - Area.top) / 2) -
                 ROSUI_SPINNER_INSET;
    if (Radius < ROSUI_SPINNER_MIN_RADIUS)
        return;

    int DotRadius = (std::max)(ROSUI_SPINNER_MIN_DOT_RADIUS,
                               Radius / ROSUI_SPINNER_DOT_RADIUS_DIVISOR);
    double BasePhase = (double)(GetTickCount() % ROSUI_SPINNER_PERIOD_MS) /
                       (double)ROSUI_SPINNER_PERIOD_MS;

    HBRUSH Brush = CreateSolidBrush(ROSUI_SPINNER_COLOR);
    HGDIOBJ OldBrush = SelectObject(Dc, Brush);
    HGDIOBJ OldPen = SelectObject(Dc, GetStockObject(NULL_PEN));
    for (int DotIndex = 0; DotIndex < ROSUI_SPINNER_DOT_COUNT; DotIndex++)
    {
        double Phase = BasePhase - DotIndex * ROSUI_SPINNER_DOT_SPACING;
        Phase -= floor(Phase);

        // Easing amplitude stays below 1/(2*pi) so the dots never move backward
        double Angle = ROSUI_TWO_PI * (Phase + ROSUI_SPINNER_EASING * sin(ROSUI_TWO_PI * Phase)) -
                       ROSUI_HALF_PI;
        int DotX = CenterX + (int)(cos(Angle) * Radius);
        int DotY = CenterY + (int)(sin(Angle) * Radius);
        Ellipse(Dc, DotX - DotRadius, DotY - DotRadius, DotX + DotRadius, DotY + DotRadius);
    }

    SelectObject(Dc, OldPen);
    SelectObject(Dc, OldBrush);
    DeleteObject(Brush);
}

/* Prints a subtree once for bring-up diagnostics, at most Budget elements */
static
void
RosuiDumpTree(
    _In_ Element* Target,
    _In_ int Depth,
    _Inout_ int& Budget)
{
    if (Budget <= 0)
        return;

    Budget--;

    RECT Bounds = { 0, 0, 0, 0 };
    if (Target->m_Gadget)
        GetGadgetRect(Target->m_Gadget, &Bounds, 0);

    Value* ContentValue = NULL;
    const wchar_t* Text = Target->GetContentString(&ContentValue);
    wchar_t GraphicText[64] = L"";
    if (ContentValue && ContentValue->GetType() == (int)ValueType::Graphic)
    {
        HBITMAP Bitmap = ContentValue->GetBitmap();
        BITMAP BitmapInfo = {};
        if (Bitmap)
            GetObjectW(Bitmap, sizeof(BitmapInfo), &BitmapInfo);

        swprintf_s(GraphicText, _countof(GraphicText), L"[graphic %s %ldx%ld mode=%u]",
                   Bitmap ? L"bmp" : L"icon", BitmapInfo.bmWidth, BitmapInfo.bmHeight,
                   ContentValue->GetGraphicMode());
    }

    const SIZE* Desired = Target->GetDesiredSize();
    Layout* TargetLayout = Target->GetLayout(NULL);

    DPRINT1("%*s%ws rect=(%ld,%ld %ldx%ld) ds=%ldx%ld vis=%d lp=%d lo=%d id=%u %ws%ws\n",
            Depth * 2, "",
            Target->m_TypeName ? (const wchar_t*)Target->m_TypeName :
                (Target->GetClassInfoW() ? Target->GetClassInfoW()->GetName() : L"?"),
            Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top,
            Desired->cx, Desired->cy, Target->GetVisible() ? 1 : 0, Target->GetLayoutPos(),
            TargetLayout ? 1 : 0, Target->GetID(), Text ? Text : L"",
            (const wchar_t*)GraphicText);

    if (ContentValue)
        ContentValue->Release();

    for (Element* Child : Target->m_Children)
    {
        if (Child)
            RosuiDumpTree(Child, Depth + 1, Budget);
    }
}

/* Stretches a Graphic value's bitmap into Box, alpha blending in the per-pixel alpha mode */
static
void
RosuiDrawBitmapValue(
    _In_ HDC Dc,
    _In_ Value* GraphicValue,
    _In_ const RECT& Box)
{
    HBITMAP Bitmap = GraphicValue->GetBitmap();
    if (!Bitmap)
        return;

    BITMAP BitmapInfo = {};
    GetObjectW(Bitmap, sizeof(BitmapInfo), &BitmapInfo);

    int DestWidth = Box.right - Box.left;
    int DestHeight = Box.bottom - Box.top;
    if (DestWidth <= 0 || DestHeight <= 0 || BitmapInfo.bmWidth <= 0 || BitmapInfo.bmHeight <= 0)
        return;

    HDC MemoryDc = CreateCompatibleDC(Dc);
    HGDIOBJ OldBitmap = SelectObject(MemoryDc, Bitmap);
    if (GraphicValue->GetGraphicMode() == ROSUI_GRAPHIC_MODE_PER_PIXEL_ALPHA &&
        BitmapInfo.bmBitsPixel == 32)
    {
        BLENDFUNCTION Blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        AlphaBlend(Dc, Box.left, Box.top, DestWidth, DestHeight,
                   MemoryDc, 0, 0, BitmapInfo.bmWidth, BitmapInfo.bmHeight, Blend);
    }
    else
    {
        SetStretchBltMode(Dc, HALFTONE);
        StretchBlt(Dc, Box.left, Box.top, DestWidth, DestHeight,
                   MemoryDc, 0, 0, BitmapInfo.bmWidth, BitmapInfo.bmHeight, SRCCOPY);
    }

    SelectObject(MemoryDc, OldBitmap);
    DeleteDC(MemoryDc);
}

/* Fills the top, bottom, left and right edges of Area that have a nonzero thickness */
static
void
RosuiFillEdges(
    _In_ HDC Dc,
    _In_ const RECT& Area,
    _In_ const RECT& Thickness,
    _In_ HBRUSH Brush)
{
    RECT Edge;

    if (Thickness.top)
    {
        Edge = { Area.left, Area.top, Area.right, Area.top + Thickness.top };
        FillRect(Dc, &Edge, Brush);
    }

    if (Thickness.bottom)
    {
        Edge = { Area.left, Area.bottom - Thickness.bottom, Area.right, Area.bottom };
        FillRect(Dc, &Edge, Brush);
    }

    if (Thickness.left)
    {
        Edge = { Area.left, Area.top, Area.left + Thickness.left, Area.bottom };
        FillRect(Dc, &Edge, Brush);
    }

    if (Thickness.right)
    {
        Edge = { Area.right - Thickness.right, Area.top, Area.right, Area.bottom };
        FillRect(Dc, &Edge, Brush);
    }
}

static
void
RosuiPaintEdit(
    _In_ HDC Dc,
    _In_ const RECT& Area)
{
    static const RECT FrameThickness = { 1, 1, 1, 1 };

    HBRUSH FillBrush = CreateSolidBrush(ROSUI_EDIT_FILL_COLOR);
    FillRect(Dc, &Area, FillBrush);
    DeleteObject(FillBrush);

    HBRUSH FrameBrush = CreateSolidBrush(ROSUI_EDIT_FRAME_COLOR);
    RosuiFillEdges(Dc, Area, FrameThickness, FrameBrush);
    DeleteObject(FrameBrush);
}

/*
 * DrawText prefix handling for an element's text. Without a Shortcut '&' is plain text;
 * with one it marks the access key, underlined only while the window shows access keys.
 */
static
UINT
RosuiGetPrefixFormat(
    _In_ Element* Target)
{
    Element* Root;

    if (!Target->GetShortcut())
        return DT_NOPREFIX;

    Root = Target->GetRoot();
    if (Root && Root->GetClassInfoW() &&
        Root->GetClassInfoW()->IsSubclassOf(HWNDElement::GetClassInfoPtr()) &&
        !((HWNDElement*)Root)->ShowAccel())
    {
        return DT_HIDEPREFIX;
    }

    return 0;
}

/*
 * For a Shortcut given as a character: Text with literal '&' doubled and a '&' put before
 * the first match of the key, or " (K)" added when the text does not contain it.
 * The caller frees the result with HeapFree.
 */
static
wchar_t*
RosuiBuildShortcutText(
    _In_ const wchar_t* Text,
    _In_ wchar_t Shortcut)
{
    size_t Length = wcslen(Text);
    size_t Size = 2 * Length + 8;
    wchar_t* Result = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, Size * sizeof(*Result));
    size_t Out = 0;

    if (!Result)
        return NULL;

    for (; *Text; Text++)
    {
        if (*Text == L'&')
        {
            Result[Out++] = L'&';
        }
        else if (Shortcut &&
                 CompareStringW(GetThreadLocale(), NORM_IGNORECASE, &Shortcut, 1, Text, 1) ==
                 CSTR_EQUAL)
        {
            Result[Out++] = L'&';
            Shortcut = 0;
        }

        Result[Out++] = *Text;
    }

    if (Shortcut)
    {
        Result[Out++] = L' ';
        Result[Out++] = L'(';
        Result[Out++] = (wchar_t)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)Shortcut);
        Result[Out++] = L')';
    }

    Result[Out] = L'\0';
    return Result;
}

/* Draws Text with the element font, transparent background and the given color */
static
void
RosuiDrawElementText(
    _In_ Element* Target,
    _In_ HDC Dc,
    _In_ const wchar_t* Text,
    _Inout_ RECT* TextRect,
    _In_ UINT Format,
    _In_ COLORREF TextColor)
{
    HFONT Font = RosuiCreateElementFont(Target);
    HGDIOBJ OldFont = SelectObject(Dc, Font);
    int OldBkMode = SetBkMode(Dc, TRANSPARENT);
    COLORREF OldColor = SetTextColor(Dc, TextColor);
    int Shortcut = Target->GetShortcut();
    wchar_t* Rendered = (Shortcut > 0) ? RosuiBuildShortcutText(Text, (wchar_t)Shortcut) : NULL;

    DrawTextW(Dc, Rendered ? Rendered : Text, -1, TextRect, Format | RosuiGetPrefixFormat(Target));

    if (Rendered)
        HeapFree(GetProcessHeap(), 0, Rendered);
    SetTextColor(Dc, OldColor);
    SetBkMode(Dc, OldBkMode);
    SelectObject(Dc, OldFont);
    if (Font)
        DeleteObject(Font);
}

static
void
RosuiPaintTouchButton(
    _In_ Element* Target,
    _In_ HDC Dc,
    _In_ const RECT& Area)
{
    bool IsDefault = false;
    Value* ClassValue = Target->GetValue(Element::ClassProp, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    if (ClassValue->GetType() == (int)ValueType::String && ClassValue->GetString())
        IsDefault = wcsstr((const wchar_t*)ClassValue->GetString(), L"default") != NULL;

    ClassValue->Release();

    // Interaction states come from the TouchButton/Button input handling
    bool IsPressed = RosuiGetLocalBool(Target, TouchButton::PressedProp(), false) ||
                     RosuiGetLocalBool(Target, Button::PressedProp(), false);
    bool IsHover = Target->GetMouseFocused();

    COLORREF FillColor;
    COLORREF TextColor;
    if (IsDefault)
    {
        FillColor = IsPressed ? ROSUI_DEFAULT_BUTTON_PRESSED_COLOR :
                    IsHover ? ROSUI_DEFAULT_BUTTON_HOVER_COLOR : ROSUI_DEFAULT_BUTTON_COLOR;
        TextColor = ROSUI_DEFAULT_BUTTON_TEXT_COLOR;
    }
    else
    {
        FillColor = IsPressed ? ROSUI_BUTTON_PRESSED_COLOR :
                    IsHover ? ROSUI_BUTTON_HOVER_COLOR : ROSUI_BUTTON_COLOR;
        TextColor = ROSUI_BUTTON_TEXT_COLOR;
    }

    bool IsKeyFocused = Target->GetKeyFocused();

    HBRUSH FillBrush = CreateSolidBrush(FillColor);
    FillRect(Dc, &Area, FillBrush);
    DeleteObject(FillBrush);

    // Two pixel black frame, like the keyfocused border rules of the wizard buttons
    if (IsKeyFocused)
    {
        HBRUSH FrameBrush = CreateSolidBrush(ROSUI_FOCUS_FRAME_COLOR);
        RECT Frame = Area;
        FrameRect(Dc, &Frame, FrameBrush);
        InflateRect(&Frame, -1, -1);
        FrameRect(Dc, &Frame, FrameBrush);
        DeleteObject(FrameBrush);
    }

    Value* ContentValue = NULL;
    const wchar_t* Label = Target->GetContentString(&ContentValue);
    if (Label && *Label)
    {
        RECT TextRect = Area;
        RosuiDrawElementText(Target, Dc, Label, &TextRect,
                             DT_CENTER | DT_VCENTER | DT_SINGLELINE, TextColor);
    }

    if (ContentValue)
        ContentValue->Release();
}

/* GDI+ rendering is not implemented; every element paints through the HDC overload */
void
Element::Paint(
    _In_ Gdiplus::Graphics* Context,
    _In_ Gdiplus::RectF const* Bounds,
    _In_opt_ Gdiplus::RectF const* Invalid,
    _Out_opt_ Gdiplus::RectF* SkipBorder,
    _Out_opt_ Gdiplus::RectF* SkipContent)
{
}

void
Element::Paint(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_opt_ RECT const* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
    RECT Area = *Bounds;

    /* Control looks for elements that fell back to UnknownElement */
    if (m_TypeName)
    {
        if (!_wcsicmp((const wchar_t*)m_TypeName, L"modernprogressring"))
        {
            // Keep the gadget animating so the ring keeps moving
            if (m_Gadget)
                SetGadgetAnimating(m_Gadget, TRUE);

            RosuiPaintSpinner(Dc, Area);
            return;
        }

        if (!_wcsicmp((const wchar_t*)m_TypeName, L"edit"))
        {
            RosuiPaintEdit(Dc, Area);
            return;
        }

        if (!_wcsicmp((const wchar_t*)m_TypeName, L"TouchButton"))
        {
            RosuiPaintTouchButton(this, Dc, Area);
            return;
        }
    }

    /* Background: an image fill, or a solid fill for an explicit (local or sheet) color */
    Value* BackgroundValue = GetValue(BackgroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (BackgroundValue->GetType() == (int)ValueType::Graphic)
        RosuiDrawBitmapValue(Dc, BackgroundValue, Area);

    BackgroundValue->Release();

    /* Only a background set on the element or by a sheet is painted, never the default */
    const PropertyInfo* Background = BackgroundProp();
    BackgroundValue = GetValue(BackgroundProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    if (!Background->Data || BackgroundValue != Background->Data->DefaultValue)
        RosuiPaintFill(Dc, BackgroundValue, Area, RosuiGetThemeWindow(this));

    BackgroundValue->Release();

    /* Border: drawn when both a color and a nonzero thickness are specified */
    COLORREF BorderColor;
    RECT Inner = Area;
    if (RosuiGetSpecifiedColor(this, BorderColorProp, &BorderColor))
    {
        Value* ThicknessValue = GetValue(BorderThicknessProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
        RECT Border = { 0, 0, 0, 0 };
        if (ThicknessValue->GetType() == (int)ValueType::Rect)
            Border = *ThicknessValue->GetRect();

        ThicknessValue->Release();

        if (Border.left || Border.top || Border.right || Border.bottom)
        {
            /* A caller asking for the border rect paints the border itself */
            if (!SkipBorder)
            {
                HBRUSH BorderBrush = CreateSolidBrush(BorderColor);
                RosuiFillEdges(Dc, Area, Border, BorderBrush);
                DeleteObject(BorderBrush);
            }

            Inner.left = (std::min)(Inner.left + Border.left, Inner.right);
            Inner.top = (std::min)(Inner.top + Border.top, Inner.bottom);
            Inner.right = (std::max)(Inner.right - Border.right, Inner.left);
            Inner.bottom = (std::max)(Inner.bottom - Border.bottom, Inner.top);
        }
    }

    if (SkipBorder)
        *SkipBorder = Inner;

    /* A caller asking for the content rect draws the content itself */
    if (SkipContent)
    {
        Value* PaddingValue = NULL;
        RECT Padding = *GetPadding(&PaddingValue);
        if (PaddingValue)
            PaddingValue->Release();

        SkipContent->left = (std::min)(Inner.left + Padding.left, Inner.right);
        SkipContent->top = (std::min)(Inner.top + Padding.top, Inner.bottom);
        SkipContent->right = (std::max)(Inner.right - Padding.right, SkipContent->left);
        SkipContent->bottom = (std::max)(Inner.bottom - Padding.bottom, SkipContent->top);
        return;
    }

    /* Content: text, or an icon or bitmap graphic */
    Value* ContentValue = NULL;
    const wchar_t* Text = GetContentString(&ContentValue);
    if (Text && *Text)
    {
        Value* PaddingValue = NULL;
        RECT Padding = *GetPadding(&PaddingValue);
        if (PaddingValue)
            PaddingValue->Release();

        RECT TextRect = { Area.left + Padding.left, Area.top + Padding.top,
                          Area.right - Padding.right, Area.bottom - Padding.bottom };

        UINT Format = (UINT)GetContentAlign();
        if (Format == 0)
            Format = DT_LEFT | DT_TOP | DT_WORDBREAK;

        COLORREF TextColor = ROSUI_DEFAULT_TEXT_COLOR;
        RosuiGetSpecifiedColor(this, ForegroundProp, &TextColor);

        RosuiDrawElementText(this, Dc, Text, &TextRect, Format, TextColor);
    }
    else if (ContentValue && ContentValue->GetType() == (int)ValueType::Graphic)
    {
        Value* PaddingValue = NULL;
        RECT Padding = *GetPadding(&PaddingValue);
        if (PaddingValue)
            PaddingValue->Release();

        HICON Icon = ContentValue->GetIcon();
        HBITMAP Bitmap = ContentValue->GetBitmap();
        if (Icon)
        {
            // Small icon, vertically centered in the content box
            int IconWidth = GetSystemMetrics(SM_CXSMICON);
            int IconHeight = GetSystemMetrics(SM_CYSMICON);
            int ContentTop = Area.top + Padding.top;
            int ContentHeight = (Area.bottom - Padding.bottom) - ContentTop;
            int IconY = ContentTop;
            if (ContentHeight > IconHeight)
                IconY += (ContentHeight - IconHeight) / 2;

            DrawIconEx(Dc, Area.left + Padding.left, IconY, Icon, IconWidth, IconHeight,
                       0, NULL, DI_NORMAL);
        }
        else if (Bitmap)
        {
            /* Bitmap content keeps its own size and is placed by the content alignment */
            RECT Box = { Area.left + Padding.left, Area.top + Padding.top,
                         Area.right - Padding.right, Area.bottom - Padding.bottom };
            BITMAP BitmapInfo = {};
            UINT Align = (UINT)GetContentAlign();
            RECT BitmapBox;

            GetObjectW(Bitmap, sizeof(BitmapInfo), &BitmapInfo);

            BitmapBox.left = Box.left;
            if (Align & DT_CENTER)
                BitmapBox.left = Box.left + ((Box.right - Box.left) - BitmapInfo.bmWidth) / 2;
            else if (Align & DT_RIGHT)
                BitmapBox.left = Box.right - BitmapInfo.bmWidth;

            BitmapBox.top = Box.top;
            if (Align & DT_VCENTER)
                BitmapBox.top = Box.top + ((Box.bottom - Box.top) - BitmapInfo.bmHeight) / 2;
            else if (Align & DT_BOTTOM)
                BitmapBox.top = Box.bottom - BitmapInfo.bmHeight;

            BitmapBox.right = BitmapBox.left + BitmapInfo.bmWidth;
            BitmapBox.bottom = BitmapBox.top + BitmapInfo.bmHeight;
            RosuiDrawBitmapValue(Dc, ContentValue, BitmapBox);
        }
    }
    else if (ContentValue && ContentValue->GetFill() &&
             ContentValue->GetFill()->dType == ROSUI_FILL_DTB)
    {
        /* A theme part as content: drawn at its own size, placed by the content alignment */
        Value* PaddingValue = NULL;
        RECT Padding = *GetPadding(&PaddingValue);
        SIZE PartSize = RosuiGetThemePartContentSize(ContentValue->GetFill(), RosuiGetThemeWindow(this));
        UINT Align = (UINT)GetContentAlign();
        RECT Box = { Area.left + Padding.left, Area.top + Padding.top,
                     Area.right - Padding.right, Area.bottom - Padding.bottom };
        RECT PartBox;

        if (PaddingValue)
            PaddingValue->Release();

        PartBox.left = Box.left;
        if (Align & DT_CENTER)
            PartBox.left = Box.left + ((Box.right - Box.left) - PartSize.cx) / 2;
        else if (Align & DT_RIGHT)
            PartBox.left = Box.right - PartSize.cx;

        PartBox.top = Box.top;
        if (Align & DT_VCENTER)
            PartBox.top = Box.top + ((Box.bottom - Box.top) - PartSize.cy) / 2;
        else if (Align & DT_BOTTOM)
            PartBox.top = Box.bottom - PartSize.cy;

        PartBox.right = PartBox.left + PartSize.cx;
        PartBox.bottom = PartBox.top + PartSize.cy;
        RosuiPaintFill(Dc, ContentValue, PartBox, RosuiGetThemeWindow(this));
    }

    if (ContentValue)
        ContentValue->Release();
}

/* Text extent, graphic size or theme part size of the content, within the constraint */
SIZE
Element::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    SIZE Result = { 0, 0 };
    Value* ContentValue = NULL;
    const wchar_t* Text = GetContentString(&ContentValue);

    if (Text && *Text)
    {
        HDC ScreenDc = GetDC(NULL);
        HFONT Font = RosuiCreateElementFont(this);
        HGDIOBJ OldFont = SelectObject(ScreenDc, Font);
        bool IsWrapping = (GetContentAlign() & DT_WORDBREAK) != 0;
        RECT Measure = { 0, 0, ROSUI_UNBOUNDED_TEXT_WIDTH, 0 };

        if (IsWrapping)
            Measure.right = (std::max)(ConstraintWidth, 1);

        int Shortcut = GetShortcut();
        wchar_t* Rendered = (Shortcut > 0) ? RosuiBuildShortcutText(Text, (wchar_t)Shortcut) : NULL;

        DrawTextW(ScreenDc, Rendered ? Rendered : Text, -1, &Measure,
                  DT_CALCRECT | (IsWrapping ? DT_WORDBREAK : DT_SINGLELINE) |
                  RosuiGetPrefixFormat(this));
        if (Rendered)
            HeapFree(GetProcessHeap(), 0, Rendered);
        Result.cx = Measure.right - Measure.left;
        Result.cy = Measure.bottom - Measure.top;

        SelectObject(ScreenDc, OldFont);
        if (Font)
            DeleteObject(Font);

        ReleaseDC(NULL, ScreenDc);
    }
    else if (ContentValue && ContentValue->GetType() == (int)ValueType::Graphic)
    {
        HBITMAP Bitmap = ContentValue->GetBitmap();

        if (Bitmap)
        {
            BITMAP BitmapInfo = {};

            GetObjectW(Bitmap, sizeof(BitmapInfo), &BitmapInfo);
            Result.cx = BitmapInfo.bmWidth;
            Result.cy = BitmapInfo.bmHeight;
        }
        else
        {
            /* Icons are painted at the small icon size */
            Result.cx = GetSystemMetrics(SM_CXSMICON);
            Result.cy = GetSystemMetrics(SM_CYSMICON);
        }
    }
    else if (ContentValue && ContentValue->GetFill() &&
             ContentValue->GetFill()->dType == ROSUI_FILL_DTB)
    {
        Result = RosuiGetThemePartContentSize(ContentValue->GetFill(), RosuiGetThemeWindow(this));
    }

    if (ContentValue)
        ContentValue->Release();

    if (Result.cx > ConstraintWidth)
        Result.cx = ConstraintWidth;

    if (Result.cy > ConstraintHeight)
        Result.cy = ConstraintHeight;

    return Result;
}

long
Element::Add(
    _In_reads_(Count) Element** Children,
    _In_ unsigned int Count)
{
    return Insert(Children, Count, (unsigned int)m_Children.size());
}

long
Element::Add(
    _In_ Element* Child)
{
    return Add(&Child, 1);
}

long
Element::Add(
    _In_ Element* Child,
    _In_opt_ int(__cdecl* Compare)(const void*, const void*))
{
    if (!Child)
        return E_INVALIDARG;
    if (!Compare)
        return Add(Child);

    unsigned int Index = 0;
    for (Element* Sibling : m_Children)
    {
        if (Sibling == Child)
            continue;
        if (Compare(&Child, &Sibling) < 0)
            break;
        Index++;
    }
    return Insert(Child, Index);
}

long
Element::AddListener(
    _In_ IElementListener* Listener)
{
    if (!RosuiGetListenerTable().Add(this, Listener))
        return E_OUTOFMEMORY;

    Listener->OnListenerAttach(this);
    return S_OK;
}

unsigned long
WINAPI
Element::AddRef()
{
    return 0;
}

UID
WINAPI
Element::AnimationChange()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

void
Element::BroadcastEvent(
    _In_ Event* EventToSend)
{
    EventToSend->peTarget = this;
    EventToSend->nStage = ROSUI_BROADCAST_STAGE;
    _BroadcastEventWorker(EventToSend);
}

void
Element::Detach(
    _In_opt_ DeferCycle* Cycle)
{
}

long
Element::Insert(
    _In_reads_(Count) Element** Children,
    _In_ unsigned int Count,
    _In_ unsigned int Index)
{
    if (Index > m_Children.size() || (!Children && Count))
        return E_INVALIDARG;
    if (!Count)
        return S_OK;

    /* Detaching a child can release the caller's child list. */
    std::vector<Element*> Pending(Children, Children + Count);
    for (auto Item = Pending.begin(); Item != Pending.end(); Item++)
    {
        if (!*Item || std::find(Pending.begin(), Item, *Item) != Item)
            return E_INVALIDARG;

        for (Element* Ancestor = this; Ancestor; Ancestor = Ancestor->GetParent())
        {
            if (*Item == Ancestor)
                return E_INVALIDARG;
        }
    }

    for (Element* Child : Pending)
    {
        if (Child->m_Parent)
            Child->m_Parent->Remove(Child);
    }

    auto Position = m_Children.end();
    if (Index < m_Children.size())
    {
        Position = m_Children.begin();
        std::advance(Position, Index);
    }

    HGADGET Anchor = NULL;
    for (auto Next = Position; Next != m_Children.end() && !Anchor; Next++)
        Anchor = (*Next)->m_Gadget;

    m_Children.insert(Position, Pending.begin(), Pending.end());
    RosuiInvalidateChildren(this);
    for (Element* Child : Pending)
        Child->m_Parent = this;

    for (Element* Child : Pending)
    {
        if (Child->m_Gadget && m_Gadget)
        {
            SetGadgetParent(Child->m_Gadget, m_Gadget, NULL, 0);
            if (Anchor)
                SetGadgetOrder(Child->m_Gadget, Anchor, GORDER_BEHIND);
        }
    }

    RosuiMarkLayoutDirty(this);
    Layout* ContainerLayout = GetLayout(NULL);
    if (ContainerLayout)
    {
        for (Element* Child : Pending)
            RosuiNoteLayoutPos(Child);
        ContainerLayout->OnAdd(this, Pending.data(), Count);
    }

    if (IsHosted())
    {
        Element* Root = GetRoot();
        for (Element* Child : Pending)
            Child->OnHosted(Root);
    }
    return S_OK;
}

long
Element::Remove(
    _In_reads_(Count) Element** Children,
    _In_ unsigned int Count)
{
    if (!Children)
        return E_INVALIDARG;

    for (unsigned int i = 0; i < Count; i++)
        Remove(Children[i]);

    return S_OK;
}

/* Enabled is inherited, so the nearest local value up the tree decides */
bool
RosuiIsEnabledInTree(
    _In_ Element* Target)
{
    for (Element* Item = Target; Item; Item = Item->m_Parent)
    {
        auto Found = Item->m_PropertyValues.find(Element::EnabledProp());

        if (Found != Item->m_PropertyValues.end() && Found->second &&
            Found->second->GetType() == (int)ValueType::Bool)
        {
            return Found->second->GetBool();
        }
    }

    return true;
}

/*
 * Walks the children for GetAdjacent when the layout leaves it to the element: from the
 * child after (or before) From for relative moves, else from the first (or last) child.
 */
static
Element*
RosuiGetAdjacentChild(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ bool IsRelative,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ unsigned long Flags)
{
    std::vector<Element*> Children(Container->m_Children.begin(), Container->m_Children.end());
    bool IsForward = (Direction & ROSUI_NAV_FORWARD) != 0;
    int Count = (int)Children.size();
    int Step = IsForward ? 1 : -1;
    int Index;

    if (!IsRelative)
        Index = IsForward ? 0 : Count - 1;
    else if (From == Container)
        Index = IsForward ? 0 : -1;
    else
        Index = From->GetIndex() + Step;

    for (; Index >= 0 && Index < Count; Index += Step)
    {
        Element* Result = Children[Index]->GetAdjacent(NULL, Direction, Reference, Flags);

        if (Result)
            return Result;
    }

    return NULL;
}

/*
 * Finds the next element in Direction starting at From (a child of this, this itself, or
 * NULL to enter this element). Hidden, empty and unfocusable elements are passed over.
 */
Element*
Element::GetAdjacent(
    _In_opt_ Element* From,
    _In_ int Direction,
    _In_opt_ const NavReference* Reference,
    _In_ unsigned long Flags)
{
    bool IsForward = (Direction & ROSUI_NAV_FORWARD) != 0;
    bool IsLogical = (Direction & ROSUI_NAV_LOGICAL) != 0;
    Layout* ElementLayout;
    bool IsFocusable;
    Element* Result;

    if (!GetVisible() || GetLayoutPos() == ROSUI_LP_NONE)
        return NULL;

    if (!(Flags & ROSUI_GA_ALLOW_EMPTY))
    {
        Value* ExtentValue;
        const SIZE* Extent = GetExtent(&ExtentValue);
        bool IsEmpty = !Extent || !Extent->cx || !Extent->cy;

        ExtentValue->Release();
        if (IsEmpty)
            return NULL;
    }

    IsFocusable = !(Flags & ROSUI_GA_KEYBOARD_ONLY) ||
                  ((GetActive() & ROSUI_NAV_ACTIVE_KEYBOARD) && RosuiIsEnabledInTree(this));

    /* Entering a focusable element stops on it, except backwards in tab order */
    if (!From && IsFocusable && (IsForward || !IsLogical))
        return this;

    Result = ROSUI_GA_NOT_HANDLED;
    ElementLayout = GetLayout(NULL);
    if (ElementLayout)
        Result = ElementLayout->GetAdjacent(this, From, Direction, Reference, Flags);

    if (Result == ROSUI_GA_NOT_HANDLED)
    {
        bool IsRelative = From && (Direction & ROSUI_NAV_RELATIVE);

        Result = RosuiGetAdjacentChild(this, From, IsRelative, Direction, Reference, Flags);
    }

    /* Backwards in tab order an element comes after its children */
    if (IsLogical && !Result && From != this && !IsForward && IsFocusable)
        return this;

    return Result;
}

bool
Element::EnsureVisible(
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height)
{
    return false;
}

/* The old focus and its ancestors hear about the move first, then the new ones, once each */
static
void
RosuiNotifyKeyFocusMoved(
    _In_opt_ Element* From,
    _In_ Element* To)
{
    std::vector<Element*> Notified;
    Element* Item;

    for (Item = From; Item; Item = Item->m_Parent)
        Notified.push_back(Item);

    for (Item = To; Item; Item = Item->m_Parent)
    {
        if (std::find(Notified.begin(), Notified.end(), Item) == Notified.end())
            Notified.push_back(Item);
    }

    for (Element* Target : Notified)
        Target->OnKeyFocusMoved(From, To);
}

void
Element::SetKeyFocus()
{
    Element* Root = RosuiGetTreeRoot(this);

    Element* OldFocus = Root->m_KeyFocusHolder;
    if (OldFocus == this)
    {
        /* The host window may have lost Win32 focus since, so it is asked for again */
        if (m_Gadget)
            SetGadgetFocus(m_Gadget);
        return;
    }

    Root->m_KeyFocusHolder = this;

    if (OldFocus)
    {
        OldFocus->_RemoveLocalValue(KeyFocusedProp(), false);
        if (OldFocus->m_Gadget)
            InvalidateGadget(OldFocus->m_Gadget);
    }

    SetValue(KeyFocusedProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(true));
    RosuiNotifyKeyFocusMoved(OldFocus, this);

    if (m_Gadget)
    {
        // Route further keyboard input to this gadget
        SetGadgetFocus(m_Gadget);
        InvalidateGadget(m_Gadget);
    }
}

unsigned int
Element::MessageCallback(
    _In_ GMSG* Message)
{
    return DUSER_RESULT_UNHANDLED;
}

long
Element::QueryInterface(
    _In_ GUID const& InterfaceId,
    _Outptr_ void** Object)
{
    return S_OK;
}

void
Element::_SelfLayoutDoLayout(
    _In_ int Width,
    _In_ int Height)
{
}

SIZE
Element::_SelfLayoutUpdateDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

long
Element::Destroy(
    _In_ bool IsDelayed)
{
    long hr = S_OK;

    if (!m_Gadget)
    {
        if (m_Parent)
            m_Parent->Remove(this);
        if (!m_IsDestroyed)
            OnDestroy();
        HDelete(this);
        return S_OK;
    }

    if (m_Parent)
        hr = m_Parent->Remove(this);

    /* Delayed destruction waits for the message loop, so callers up the stack stay safe */
    if (IsDelayed)
    {
        EventMsg Message = {};

        HandleUiaDestroyListener();
        Message.Size = sizeof(Message);
        Message.Message = ROSUI_ASYNC_DESTROY_MSG;
        Message.Gadget = m_Gadget;
        DUserPostEvent(&Message, 0);
    }
    else if (!m_IsDestroyed)
    {
        DeleteHandle(m_Gadget);
    }
    return hr;
}

long
Element::DestroyAll(
    _In_ bool IsDelayed)
{
    while (!m_Children.empty())
        m_Children.back()->Destroy(IsDelayed);

    return S_OK;
}

void
Element::DoubleBuffered(
    _In_ bool IsDoubleBuffered)
{
}

void
Element::EnableUiaEvents(
    _In_ bool IsEnabled)
{
}

void
Element::EndDefer(
    _In_ unsigned long DeferCookie)
{
}

bool
Element::EnsureVisible(
    _In_ unsigned int Flags)
{
    return false;
}

bool
Element::EnsureVisible()
{
    return false;
}

Element*
Element::FindDescendent(
    _In_ ATOM Id)
{
    // No special case for id 0: like the reference, it matches the first element without an
    // ID (usually the root itself), and apps rely on unknown names giving a non-NULL result
    if (GetID() == Id)
        return this;

    for (Element* Child : m_Children)
    {
        if (!Child)
            continue;

        Element* Found = Child->FindDescendent(Id);
        if (Found)
            return Found;
    }

    return NULL;
}

void
Element::FireEvent(
    _In_ Event* EventToFire,
    _In_ bool IsFullRoute,
    _In_ bool UseSpecifiedTarget)
{
    std::vector<Element*> Ancestors;

    if (!UseSpecifiedTarget)
        EventToFire->peTarget = this;
    EventToFire->fHandled = false;
    EventToFire->fUIAHandled = false;

    if (IsFullRoute)
    {
        for (Element* Ancestor = GetParent(); Ancestor; Ancestor = Ancestor->GetParent())
            Ancestors.push_back(Ancestor);

        /* Ancestors get a look on the way down, outermost first */
        for (auto Ancestor = Ancestors.rbegin(); Ancestor != Ancestors.rend(); ++Ancestor)
        {
            EventToFire->nStage = GMF_ROUTED;
            (*Ancestor)->OnEvent(EventToFire);
            if (EventToFire->fHandled)
                return;
        }
    }

    EventToFire->nStage = GMF_DIRECT;
    OnEvent(EventToFire);
    if (EventToFire->fHandled || !IsFullRoute)
        return;

    for (Element* Ancestor : Ancestors)
    {
        EventToFire->nStage = GMF_BUBBLED;
        Ancestor->OnEvent(EventToFire);
        if (EventToFire->fHandled)
            return;
    }
}

bool
Element::GetAbsorbsShortcut()
{
    return RosuiGetSpecifiedBool(this, AbsorbsShortcutProp, false);
}

const wchar_t*
Element::GetAccDefAction(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedString(this, AccDefActionProp, Result);
}

const wchar_t*
Element::GetAccDesc(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedString(this, AccDescProp, Result);
}

const wchar_t*
Element::GetAccHelp(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedString(this, AccHelpProp, Result);
}

const wchar_t*
Element::GetAccItemStatus(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedString(this, AccItemStatusProp, Result);
}

const wchar_t*
Element::GetAccItemType(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedString(this, AccItemTypeProp, Result);
}

const wchar_t*
Element::GetAccName(
    _Outptr_opt_ Value** Result)
{
    Value* NameValue = GetValue(AccNameProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const wchar_t* Name = NULL;
    if (NameValue->GetType() == (int)ValueType::String)
        Name = NameValue->GetString();

    if (Result)
        *Result = NameValue;
    else
        NameValue->Release();

    return Name;
}

const wchar_t*
Element::GetAccNameAsDisplayed(
    _Outptr_opt_ Value** Result)
{
    Value* NameValue = NULL;
    const wchar_t* AccName = GetAccName(&NameValue);
    unsigned short* Name = AccName ? RemoveShortcutFromName(AccName) : NULL;

    NameValue->Release();
    return RosuiReturnDisplayedName(this, false, Name, Result);
}

const wchar_t*
Element::GetAccValue(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedString(this, AccValueProp, Result);
}

int
Element::GetAccRole()
{
    return RosuiGetSpecifiedInt(this, AccRoleProp, 0);
}

int
Element::GetAccState()
{
    return RosuiGetSpecifiedInt(this, AccStateProp, 0);
}

bool
Element::GetAccessible()
{
    Value* AccessibleValue = GetValue(AccessibleProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool IsAccessible = false;
    if (AccessibleValue->GetType() == (int)ValueType::Bool)
        IsAccessible = AccessibleValue->GetBool();

    AccessibleValue->Release();
    return IsAccessible;
}

int
Element::GetActive()
{
    Value* ActiveValue = GetValue(ActiveProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Active = 0;
    if (ActiveValue->GetType() == (int)ValueType::Int)
        Active = ActiveValue->GetInt();

    ActiveValue->Release();
    return Active;
}

Element*
Element::GetRoot()
{
    return RosuiGetTreeRoot(this);
}

const PropertyInfo*
Element::AbsorbsShortcutProp()
{
    static PropertyInfoData s_Data = {};
    static PropCapability s_Type = { ValueType::Bool, 0, UINT_MAX };
    static PropertyInfo s_Property = { L"AbsorbsShortcut", 6, 0, &s_Type, NULL,
                                       Value::GetBoolFalse, &s_Data };
    return &s_Property;
}

const PropertyInfo*
Element::ChildrenProp()
{
    static PropertyInfoData Data = {};
    static PropCapability Type = { ValueType::Ellist, 0, UINT_MAX };
    static PropertyInfo Property = { L"Children", ROSUI_PROPERTY_STORAGE_LOCAL_ONLY, 0,
                                     &Type, NULL, Value::GetElListNull, &Data };
    return &Property;
}

const PropertyInfo*
Element::CustomProp()
{
    return NULL;
}

const PropertyInfo*
Element::DPIProp()
{
    return NULL;
}

const PropertyInfo*
Element::DesiredSizeProp()
{
    return NULL;
}

const PropertyInfo*
Element::LastDSConstProp()
{
    return NULL;
}

const PropertyInfo*
Element::LocationProp()
{
    return NULL;
}

int
Element::GetAlpha()
{
    Value* AlphaValue = GetValue(AlphaProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Alpha = 255;
    if (AlphaValue->GetType() == (int)ValueType::Int)
        Alpha = AlphaValue->GetInt();

    AlphaValue->Release();
    return Alpha;
}

int
Element::GetAnimation()
{
    return RosuiGetSpecifiedInt(this, AnimationProp, 0);
}

Fill const*
Element::GetBackgroundColor(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedFill(this, BackgroundProp, Result);
}

int
Element::GetBackgroundStdColor()
{
    return RosuiGetSpecifiedInt(this, BackgroundProp, ROSUI_NO_STD_COLOR);
}

Fill const*
Element::GetBorderColor(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedFill(this, BorderColorProp, Result);
}

const PropertyInfo*
Element::HighDPIProp()
{
    return NULL;
}

const PropertyInfo*
Element::ParentProp()
{
    return NULL;
}

const PropertyInfo*
Element::PosInLayoutProp()
{
    return NULL;
}

static
Value*
WINAPI
RosuiDefaultShadowIntensity()
{
    static RosuiStaticValue s_Intensity(ValueType::Int, ROSUI_DEFAULT_SHADOW_INTENSITY);
    return &s_Intensity;
}

const PropertyInfo*
Element::ShadowIntensityProp()
{
    static PropertyInfoData s_Data = {};
    static PropCapability s_Type = { ValueType::Int, 0, UINT_MAX };
    static PropertyInfo s_Property = { L"ShadowIntensity", 6, 0x20000, &s_Type, NULL,
                                       RosuiDefaultShadowIntensity, &s_Data };
    return &s_Property;
}

const PropertyInfo*
Element::SizeInLayoutProp()
{
    return NULL;
}

long
Element::GetRootRelativeBounds(
    _Out_ LPRECT Bounds)
{
    RECT RootBounds;
    Element* Root = RosuiGetTreeRoot(this);

    SetRectEmpty(Bounds);
    if (!m_Gadget || !Root->m_Gadget)
        return E_FAIL;

    /* Gadget rects are in host window coordinates; the root may sit anywhere in that window */
    GetGadgetRect(m_Gadget, Bounds, 0);
    GetGadgetRect(Root->m_Gadget, &RootBounds, 0);
    OffsetRect(Bounds, -RootBounds.left, -RootBounds.top);
    return S_OK;
}

bool
Element::GetSelected()
{
    return RosuiGetLocalBool(this, SelectedProp(), false);
}

int
Element::GetShadowIntensity()
{
    return RosuiGetSpecifiedInt(this, ShadowIntensityProp, 0);
}

StyleSheet*
Element::GetSheet()
{
    // A local sheet wins, otherwise the parent's; only local values are read to avoid
    // recursing back through the sheet machinery
    auto Found = m_PropertyValues.find(SheetProp());
    if (Found != m_PropertyValues.end() && Found->second &&
        Found->second->GetType() == (int)ValueType::Sheet)
    {
        StyleSheet* Sheet = Found->second->GetStyleSheet();
        if (Sheet)
            return Sheet;
    }

    if (m_Parent)
        return m_Parent->GetSheet();

    return NULL;
}

int
Element::GetShortcut()
{
    return RosuiGetSpecifiedInt(this, ShortcutProp, 0);
}

/* The access key: Shortcut itself, or for -1 the character after a lone '&' in the content */
wchar_t
Element::GetShortcutChar()
{
    int Shortcut = GetShortcut();
    Value* ContentValue;
    const wchar_t* Text;
    wchar_t Result = 0;

    if (Shortcut != ROSUI_SHORTCUT_STRIP)
        return (wchar_t)Shortcut;

    ContentValue = GetValue(ContentProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    Text = (ContentValue->GetType() == (int)ValueType::String) ? ContentValue->GetString() : NULL;
    for (; Text && *Text; Text++)
    {
        if (Text[0] != L'&')
            continue;

        /* "&&" is a literal ampersand */
        Text++;
        if (*Text != L'&')
        {
            Result = *Text;
            break;
        }
    }

    ContentValue->Release();
    return Result;
}

int
Element::GetTextGlowSize()
{
    return RosuiGetSpecifiedInt(this, TextGlowSizeProp, 0);
}

bool
Element::GetTooltip()
{
    return RosuiGetSpecifiedBool(this, TooltipProp, false);
}

int
Element::GetTooltipMaxWidth()
{
    return RosuiGetSpecifiedInt(this, TooltipMaxWidthProp, 0);
}

Element*
Element::GetTopLevel()
{
    return NULL;
}

float
Element::GetTreeAlphaLevel()
{
    return 0.0f;
}

Value*
Element::GetValue(
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ int Store,
    _In_opt_ UpdateCache* Cache)
{
    return GetValue(PropertyGetter(), Store, Cache);
}

Value*
Element::GetValue(
    _In_opt_ const PropertyInfo* Property,
    _In_ int Store,
    _In_opt_ UpdateCache* Cache)
{
    switch (Store)
    {
        case ROSUI_PROPERTY_VALUE_LOCAL:
            return _GetLocalValue(Property);

        case ROSUI_PROPERTY_VALUE_SPECIFIED:
            return _GetSpecifiedValue(Property, Cache);

        case ROSUI_PROPERTY_VALUE_COMPUTED:
            return _GetComputedValue(Property, Cache);

        default:
            return Value::GetUnset();
    }
}

bool
Element::GetVisible()
{
    Value* VisibleValue = GetValue(VisibleProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    bool IsVisible = true;
    if (VisibleValue->GetType() == (int)ValueType::Bool)
        IsVisible = VisibleValue->GetBool();

    VisibleValue->Release();

    /* Computed visibility: hidden ancestors hide the whole subtree */
    if (IsVisible && m_Parent)
        IsVisible = m_Parent->GetVisible();
    return IsVisible;
}

/* Reads a specified Int property, returning DefaultValue when it holds another type */
static
int
RosuiGetSpecifiedInt(
    _In_ Element* Target,
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ int DefaultValue)
{
    Value* IntValue = Target->GetValue(PropertyGetter, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    int Result = DefaultValue;
    if (IntValue->GetType() == (int)ValueType::Int)
        Result = IntValue->GetInt();

    IntValue->Release();
    return Result;
}

int
Element::GetWidth()
{
    return RosuiGetSpecifiedInt(this, WidthProp, -1);
}

bool
Element::GetWindowActive()
{
    return RosuiGetSpecifiedBool(this, WindowActiveProp, false);
}

int
Element::GetX()
{
    return RosuiGetSpecifiedInt(this, XProp, 0);
}

int
Element::GetY()
{
    return RosuiGetSpecifiedInt(this, YProp, 0);
}

bool
Element::HasAnimation()
{
    return false;
}

bool
Element::HasBorder()
{
    return false;
}

bool
Element::HasChildren()
{
    return false;
}

bool
Element::HasContent()
{
    return false;
}

bool
Element::HasLayout()
{
    return GetLayout(NULL) != NULL;
}

bool
Element::HasMargin()
{
    return false;
}

bool
Element::HasPadding()
{
    return false;
}

void
WINAPI
Element::InitDefaultFontSize()
{
}

UID
WINAPI
Element::KeyboardNavigate()
{
    static BYTE s_EventId;
    UID EventId;

    EventId.m_Value = &s_EventId;
    return EventId;
}

long
Element::Insert(
    _In_opt_ Element* Child,
    _In_ unsigned int Index)
{
    return Insert(&Child, 1, Index);
}

void
Element::InvokeAnimation(
    _In_ int AnimationType,
    _In_ unsigned int Flags)
{
}

void
Element::InvokeAnimation(
    _In_ unsigned int AnimationType,
    _In_ unsigned int Flags,
    _In_ float Duration,
    _In_ float Delay,
    _In_ bool IsPushed)
{
}

bool
Element::IsCompositedText()
{
    return false;
}

bool
Element::IsDefaultCAlign()
{
    return false;
}

bool
Element::IsDefaultCursor()
{
    return false;
}

bool
Element::IsDescendent(
    _In_opt_ Element* Other)
{
    return false;
}

bool
Element::IsDestroyed()
{
    return m_IsDestroyed;
}

bool
Element::IsHosted()
{
    return m_IsHosted;
}

bool
Element::IsRTL()
{
    return GetDirection() == 1;
}

int
Element::IsRoot()
{
    return 0;
}

bool
Element::IsSelfLayout()
{
    return RosuiGetLayoutState(this)->IsSelfLayout;
}

bool
Element::IsValidAccessor(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ bool IsSet)
{
    return false;
}

bool
WINAPI
Element::IsValidValue(
    _In_ const PropertyInfo* Property,
    _In_ Value* CheckValue)
{
    return false;
}

bool
Element::IsWordWrap()
{
    return false;
}

/* Converts Point from From's coordinates into this element's */
void
Element::MapElementPoint(
    _In_ Element* From,
    _In_ POINT const* Point,
    _Out_ LPPOINT Result)
{
    *Result = *Point;
    if (From && From != this && From->m_Gadget && m_Gadget)
        MapGadgetPoints(From->m_Gadget, m_Gadget, Result, 1);
}

void
Element::MarkNeedsDSUpdate()
{
}

bool
Element::NeedsDSUpdate()
{
    return false;
}

void
Element::PaintBackground(
    _In_ HDC Dc,
    _In_ Value* Background,
    _In_ RECT const& Bounds,
    _In_ RECT const& Invalid,
    _In_ RECT const& Border,
    _In_ RECT const& Padding)
{
    RosuiPaintFill(Dc, Background, Bounds, RosuiGetThemeWindow(this));
}

void
Element::PaintBorder(
    _In_ HDC Dc,
    _In_ Value* BorderColor,
    _Inout_ RECT* Bounds,
    _In_ RECT const& Border)
{
}

void
Element::PaintContent(
    _In_ HDC Dc,
    _In_ RECT const* Bounds)
{
}

void
Element::PaintFocusRect(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_ RECT const* Invalid)
{
}

void
Element::PaintStringContent(
    _In_ HDC Dc,
    _In_ RECT const* Bounds,
    _In_ Value* Content,
    _In_ int Flags)
{
}

/* The event must come from the process heap; it reaches OnEvent from the message loop */
void
Element::PostEvent(
    _In_ Event* EventToPost)
{
    _PostEvent(EventToPost, ROSUI_POSTED_EVENT_MSG);
}

void
Element::_PostEvent(
    _In_ Event* EventToPost,
    _In_ int MessageId)
{
    RosuiPostedEventMsg Message = {};

    EventToPost->peTarget = this;
    EventToPost->fHandled = false;
    EventToPost->fUIAHandled = false;

    Message.Size = sizeof(Message);
    Message.Message = MessageId;
    Message.Gadget = m_Gadget;
    Message.PostedEvent = EventToPost;
    DUserPostEvent(&Message, 0);
}

long
Element::QueueDefaultAction()
{
    EventMsg Message = {};

    Message.Size = sizeof(Message);
    Message.Message = ROSUI_DEFAULT_ACTION_MSG;
    Message.Gadget = m_Gadget;
    return DUserPostEvent(&Message, 0);
}

long
WINAPI
Element::Register()
{
    return ElementClassInfo::Register(elementPropInfo, _countof(elementPropInfo));
}

unsigned long
WINAPI
Element::Release()
{
    return 0;
}

long
Element::Remove(
    _In_ Element* Child)
{
    Element* Root;
    Element* Holder;
    Layout* ContainerLayout;
    RosuiLayoutState* ChildState;

    if (!Child)
        return E_INVALIDARG;

    if (Child->m_Parent != this)
        return S_OK;

    /* Key focus cannot stay with an element that leaves the tree */
    Root = GetRoot();
    for (Holder = Root->m_KeyFocusHolder; Holder; Holder = Holder->m_Parent)
    {
        if (Holder == Child)
        {
            Root->m_KeyFocusHolder = NULL;
            break;
        }
    }

    m_Children.remove(Child);
    RosuiInvalidateChildren(this);
    Child->m_Parent = NULL;

    /* A gadget duser is already deleting stays where it is */
    if (Child->m_Gadget && !Child->m_IsDestroyed)
        SetGadgetParent(Child->m_Gadget, NULL, NULL, 0);

    ContainerLayout = GetLayout(NULL);
    if (ContainerLayout)
        ContainerLayout->OnRemove(this, &Child, 1);

    /* A new parent places it from scratch */
    ChildState = RosuiGetLayoutState(Child);
    ChildState->IsLayoutPosAnnounced = false;
    ChildState->HasAppliedRect = false;

    if (Child->IsHosted())
        Child->OnUnHosted(Root);

    RosuiMarkLayoutDirty(this);
    return S_OK;
}

long
Element::RemoveAll()
{
    while (!m_Children.empty())
        Remove(m_Children.back());

    return S_OK;
}

void
Element::RemoveListener(
    _In_ IElementListener* Listener)
{
    if (RosuiGetListenerTable().Remove(this, Listener))
        Listener->OnListenerDetach(this);
}

long
Element::RemoveLocalValue(
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)())
{
    return _RemoveLocalValue(PropertyGetter(), true);
}

long
Element::RemoveLocalValue(
    _In_ const PropertyInfo* Property)
{
    return _RemoveLocalValue(Property, true);
}

long
Element::SetAbsorbsShortcut(
    _In_ bool IsAbsorbing)
{
    return RosuiSetLocalValue(this, AbsorbsShortcutProp, Value::CreateBool(IsAbsorbing));
}

long
Element::SetAccDefAction(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccDefActionProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccDesc(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccDescProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccHelp(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccHelpProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccItemStatus(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccItemStatusProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccItemType(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccItemTypeProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccName(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccNameProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccRole(
    _In_ int Role)
{
    return RosuiSetLocalValue(this, AccRoleProp, Value::CreateInt(Role));
}

long
Element::SetAccState(
    _In_ int State)
{
    return RosuiSetLocalValue(this, AccStateProp, Value::CreateInt(State));
}

long
Element::SetAccValue(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, AccValueProp, Value::CreateString(Text, NULL));
}

long
Element::SetAccessible(
    _In_ bool IsAccessible)
{
    return RosuiSetLocalValue(this, AccessibleProp, Value::CreateBool(IsAccessible));
}

long
Element::SetActive(
    _In_ int Active)
{
    return RosuiSetLocalValue(this, ActiveProp, Value::CreateInt(Active));
}

long
Element::SetAlpha(
    _In_ int Alpha)
{
    return RosuiSetLocalValue(this, AlphaProp, Value::CreateInt(Alpha));
}

long
Element::SetAnimation(
    _In_ int Animation)
{
    return RosuiSetLocalValue(this, AnimationProp, Value::CreateInt(Animation));
}

long
Element::SetBackgroundColor(
    _In_ Fill const& Color)
{
    return RosuiSetLocalValue(this, BackgroundProp, Value::CreateFill(Color));
}

long
Element::SetBackgroundColor(
    _In_ unsigned long Color)
{
    return RosuiSetLocalValue(this, BackgroundProp, Value::CreateColor(Color));
}

long
Element::SetBackgroundColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned char GradientType)
{
    return RosuiSetLocalValue(this, BackgroundProp, Value::CreateColor(Color0, Color1, GradientType));
}

long
Element::SetBackgroundColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned long Color2,
    _In_ unsigned char GradientType)
{
    return RosuiSetLocalValue(this,
                              BackgroundProp,
                              Value::CreateColor(Color0, Color1, Color2, GradientType));
}

long
Element::SetBackgroundColor(
    _In_opt_ const wchar_t* ThemeClass,
    _In_ int Part,
    _In_ int State)
{
    return RosuiSetLocalValue(this, BackgroundProp, Value::CreateDTBFill(ThemeClass, Part, State));
}

long
Element::SetBackgroundStdColor(
    _In_ int StdColor)
{
    return RosuiSetLocalValue(this, BackgroundProp, Value::CreateInt(StdColor));
}

long
Element::SetBorderColor(
    _In_ unsigned long Color)
{
    return RosuiSetLocalValue(this, BorderColorProp, Value::CreateColor(Color));
}

long
Element::SetBorderGradientColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned char GradientType)
{
    return RosuiSetLocalValue(this, BorderColorProp, Value::CreateColor(Color0, Color1, GradientType));
}

long
Element::SetBorderStdColor(
    _In_ int StdColor)
{
    return RosuiSetLocalValue(this, BorderColorProp, Value::CreateInt(StdColor));
}

long
Element::SetBorderStyle(
    _In_ int Style)
{
    return RosuiSetLocalValue(this, BorderStyleProp, Value::CreateInt(Style));
}

long
Element::SetBorderThickness(
    _In_ int Left,
    _In_ int Top,
    _In_ int Right,
    _In_ int Bottom)
{
    return RosuiSetLocalValue(this, BorderThicknessProp, Value::CreateRect(Left, Top, Right, Bottom));
}

long
Element::SetClass(
    _In_opt_ const wchar_t* ClassName)
{
    return RosuiSetLocalValue(this, ClassProp, Value::CreateString(ClassName, NULL));
}

void
WINAPI
Element::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

long
Element::SetCompositedText(
    _In_ bool IsComposited)
{
    return RosuiSetLocalValue(this, CompositedTextProp, Value::CreateBool(IsComposited));
}

long
Element::SetContentAlign(
    _In_ int Align)
{
    return RosuiSetLocalValue(this, ContentAlignProp, Value::CreateInt(Align));
}

long
Element::SetContentGraphic(
    _In_opt_ const wchar_t* Resource,
    _In_ unsigned char BlendMode,
    _In_ unsigned int BlendValue)
{
    /* Without a module the resource is a bitmap file path */
    Value* Graphic = Value::CreateGraphic(Resource, BlendMode, BlendValue, 0, 0, NULL, false, false);
    return RosuiSetLocalValue(this, ContentProp, Graphic);
}

long
Element::SetContentGraphic(
    _In_opt_ const wchar_t* Resource,
    _In_ unsigned short Width,
    _In_ unsigned short Height)
{
    /* Without a module the resource is an icon file path */
    Value* Graphic = Value::CreateGraphic(Resource, Width, Height, NULL, false, false);
    return RosuiSetLocalValue(this, ContentProp, Graphic);
}

long
Element::SetContentString(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, ContentProp, Value::CreateString(Text, NULL));
}

long
Element::SetCursor(
    _In_opt_ const wchar_t* CursorName)
{
    return RosuiSetLocalValue(this, CursorProp, Value::CreateCursor(CursorName));
}

long
Element::SetCursorHandle(
    _In_opt_ HICON Cursor)
{
    return RosuiSetLocalValue(this, CursorProp, Value::CreateCursor(Cursor));
}

long
Element::SetDirection(
    _In_ int Direction)
{
    return RosuiSetLocalValue(this, DirectionProp, Value::CreateInt(Direction));
}

long
Element::SetEnabled(
    _In_ bool IsEnabled)
{
    return RosuiSetLocalValue(this, EnabledProp, Value::CreateBool(IsEnabled));
}

long
Element::SetEncodedContentString(
    _In_opt_ const wchar_t* Text)
{
    return RosuiSetLocalValue(this, ContentProp, Value::CreateEncodedString(Text));
}

long
Element::SetFont(
    _In_opt_ const wchar_t* Font)
{
    return RosuiSetLocalValue(this, FontProp, Value::CreateString(Font, NULL));
}

long
Element::SetFontFace(
    _In_opt_ const wchar_t* FontFace)
{
    return RosuiSetLocalValue(this, FontFaceProp, Value::CreateString(FontFace, NULL));
}

long
Element::SetFontQuality(
    _In_ int Quality)
{
    return RosuiSetLocalValue(this, FontQualityProp, Value::CreateInt(Quality));
}

long
Element::SetFontSize(
    _In_ int Size)
{
    return RosuiSetLocalValue(this, FontSizeProp, Value::CreateInt(Size));
}

long
Element::SetFontStyle(
    _In_ int Style)
{
    return RosuiSetLocalValue(this, FontStyleProp, Value::CreateInt(Style));
}

long
Element::SetFontWeight(
    _In_ int Weight)
{
    return RosuiSetLocalValue(this, FontWeightProp, Value::CreateInt(Weight));
}

long
Element::SetForegroundColor(
    _In_ unsigned long Color)
{
    return RosuiSetLocalValue(this, ForegroundProp, Value::CreateColor(Color));
}

long
Element::SetForegroundColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned char GradientType)
{
    return RosuiSetLocalValue(this, ForegroundProp, Value::CreateColor(Color0, Color1, GradientType));
}

long
Element::SetForegroundColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned long Color2,
    _In_ unsigned char GradientType)
{
    return RosuiSetLocalValue(this,
                              ForegroundProp,
                              Value::CreateColor(Color0, Color1, Color2, GradientType));
}

long
Element::SetForegroundStdColor(
    _In_ int StdColor)
{
    return RosuiSetLocalValue(this, ForegroundProp, Value::CreateInt(StdColor));
}

long
Element::SetHeight(
    _In_ int Height)
{
    return RosuiSetLocalValue(this, HeightProp, Value::CreateInt(Height));
}

long
Element::SetID(
    _In_opt_ const wchar_t* Id)
{
    /* IDs are atoms; no name clears the ID */
    Value* IdValue = Id ? Value::CreateAtom(Id) : NULL;
    if (!IdValue)
        return _RemoveLocalValue(IDProp(), false);

    return RosuiSetLocalValue(this, IDProp, IdValue);
}

long
Element::SetLayout(
    _In_opt_ Layout* NewLayout)
{
    if (NewLayout && GetLayout(NULL) == NewLayout)
        return S_OK;

    return RosuiSetLocalValue(this, LayoutProp, Value::CreateLayout(NewLayout));
}

long
Element::SetLayoutPos(
    _In_ int LayoutPos)
{
    return RosuiSetLocalValue(this, LayoutPosProp, Value::CreateInt(LayoutPos));
}

long
Element::SetMargin(
    _In_ int Left,
    _In_ int Top,
    _In_ int Right,
    _In_ int Bottom)
{
    return RosuiSetLocalValue(this, MarginProp, Value::CreateRect(Left, Top, Right, Bottom));
}

long
Element::SetMinSize(
    _In_ int Width,
    _In_ int Height)
{
    return RosuiSetLocalValue(this, MinSizeProp, Value::CreateSize(Width, Height));
}

long
Element::SetOverhang(
    _In_ bool IsOverhang)
{
    return RosuiSetLocalValue(this, OverhangProp, Value::CreateBool(IsOverhang));
}

long
Element::SetPadding(
    _In_ int Left,
    _In_ int Top,
    _In_ int Right,
    _In_ int Bottom)
{
    return RosuiSetLocalValue(this, PaddingProp, Value::CreateRect(Left, Top, Right, Bottom));
}

long
Element::SetSelected(
    _In_ bool IsSelected)
{
    return RosuiSetLocalValue(this, SelectedProp, Value::CreateBool(IsSelected));
}

long
Element::SetShadowIntensity(
    _In_ int Intensity)
{
    return RosuiSetLocalValue(this, ShadowIntensityProp, Value::CreateInt(Intensity));
}

long
Element::SetSheet(
    _In_opt_ StyleSheet* Sheet)
{
    return RosuiSetLocalValue(this, SheetProp, Value::CreateStyleSheet(Sheet));
}

long
Element::SetShortcut(
    _In_ int Shortcut)
{
    return RosuiSetLocalValue(this, ShortcutProp, Value::CreateInt(Shortcut));
}

long
Element::SetStdCursor(
    _In_ int StdCursor)
{
    return RosuiSetLocalValue(this, CursorProp, Value::CreateInt(StdCursor));
}

long
Element::SetTextGlowSize(
    _In_ int Size)
{
    return RosuiSetLocalValue(this, TextGlowSizeProp, Value::CreateInt(Size));
}

long
Element::SetTooltip(
    _In_ bool HasTooltip)
{
    return RosuiSetLocalValue(this, TooltipProp, Value::CreateBool(HasTooltip));
}

long
Element::SetTooltipMaxWidth(
    _In_ int Width)
{
    return RosuiSetLocalValue(this, TooltipMaxWidthProp, Value::CreateInt(Width));
}

long
Element::SetValue(
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ int Store,
    _In_ Value* NewValue)
{
    return _SetValue(PropertyGetter, Store, NewValue, false);
}

long
Element::SetValue(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* NewValue)
{
    return _SetValue(Property, Store, NewValue, false);
}

long
Element::SetVisible(
    _In_ bool IsVisible)
{
    return SetValue(VisibleProp, ROSUI_PROPERTY_VALUE_LOCAL, Value::CreateBool(IsVisible));
}

long
Element::SetWidth(
    _In_ int Width)
{
    return RosuiSetLocalValue(this, WidthProp, Value::CreateInt(Width));
}

long
Element::SetRelPixWidth(
    _In_ int RelPixWidth)
{
    return SetWidth(MulDiv(RelPixWidth, RosuiGetSystemDPI(), ROSUI_DEFAULT_DPI));
}

long
Element::SetRelPixHeight(
    _In_ int RelPixHeight)
{
    return SetHeight(MulDiv(RelPixHeight, RosuiGetSystemDPI(), ROSUI_DEFAULT_DPI));
}

void
Element::GetRenderPadding(
    _Out_opt_ RECT* Padding)
{
    if (!Padding)
        return;

    Value* PaddingValue = NULL;
    *Padding = *GetPadding(&PaddingValue);
    if (PaddingValue)
        PaddingValue->Release();
}

void
Element::GetRenderBorderThickness(
    _Out_opt_ RECT* Border)
{
    if (!Border)
        return;

    Value* BorderValue = NULL;
    const RECT* Thickness = GetBorderThickness(&BorderValue);
    if (Thickness)
        *Border = *Thickness;
    else
        *Border = { 0, 0, 0, 0 };

    if (BorderValue)
        BorderValue->Release();
}

long
Element::SetWindowActive(
    _In_ bool IsActive)
{
    Value* ActiveValue = Value::CreateBool(IsActive);
    SetValue(WindowActiveProp, ROSUI_PROPERTY_VALUE_LOCAL, ActiveValue);
    ActiveValue->Release();
    return S_OK;
}

long
Element::SetX(
    _In_ int X)
{
    return RosuiSetLocalValue(this, XProp, Value::CreateInt(X));
}

long
Element::SetY(
    _In_ int Y)
{
    return RosuiSetLocalValue(this, YProp, Value::CreateInt(Y));
}

long
Element::SortChildren(
    _In_ int (*Compare)(void const*, void const*))
{
    return S_OK;
}

void
Element::StartDefer(
    _Out_opt_ unsigned long* DeferCookie)
{
}

void
Element::StopAnimation(
    _In_ unsigned int AnimationType)
{
}

DeferCycle*
Element::TestDeferObject()
{
    return NULL;
}

bool
Element::UiaEvents()
{
    return false;
}

/* Lays the tree out now instead of on the next paint */
void
Element::UpdateLayout()
{
    Element* Root = RosuiGetTreeRoot(this);
    RosuiLayoutState* RootState = RosuiGetLayoutState(Root);

    if (s_LayoutPassDepth || !RootState->Size.cx || !RootState->Size.cy)
        return;

    Root->PerformLayout(RootState->Size.cx, RootState->Size.cy);
    Root->m_IsLayoutDirty = false;
}

void
WINAPI
Element::_AddDependency(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _Inout_ DepRecs* Records,
    _In_opt_ DeferCycle* Cycle,
    _Out_opt_ long* Result)
{
}

void
Element::_ClearNeedsLayout()
{
}

/* Re-runs a dirty root's layout and paints the element; also hosts the DUI_DUMPTREE dump */
static
void
RosuiOnPaintMessage(
    _In_ Element* Target,
    _In_ PaintMsg* Message)
{
    // The root paints before its children, so its relayout happens first
    bool WasRelaidOut = false;
    if (Target->m_IsLayoutDirty && Message->Area)
    {
        int LayoutWidth = Message->Area->right - Message->Area->left;
        int LayoutHeight = Message->Area->bottom - Message->Area->top;
        if (LayoutWidth > 0 && LayoutHeight > 0)
        {
            Target->PerformLayout(LayoutWidth, LayoutHeight);
            WasRelaidOut = true;
        }

        Target->m_IsLayoutDirty = false;
    }

    /* A tree root is dumped after each of its first few relayouts */
    static Element* s_DumpedRoots[16];
    static int s_DumpCounts[16];
    static int s_DumpedRootCount = 0;
    if (WasRelaidOut && !Target->GetParent() && GetEnvironmentVariableW(L"DUI_DUMPTREE", NULL, 0))
    {
        int Slot = (int)(std::find(s_DumpedRoots, s_DumpedRoots + s_DumpedRootCount, Target) - s_DumpedRoots);
        if (Slot == s_DumpedRootCount && s_DumpedRootCount < (int)_countof(s_DumpedRoots))
        {
            s_DumpedRoots[s_DumpedRootCount] = Target;
            s_DumpCounts[s_DumpedRootCount++] = 0;
        }

        if (Slot < s_DumpedRootCount && s_DumpCounts[Slot] < ROSUI_DUMP_TREE_MAX_PER_ROOT)
        {
            s_DumpCounts[Slot]++;
            int Budget = ROSUI_DUMP_TREE_MAX_ELEMENTS;
            RosuiDumpTree(Target, 0, Budget);
        }
    }

    Target->Paint(Message->Dc, Message->Area, Message->AreaToDraw, NULL, NULL);
}

/*
 * Ancestors preview the input outermost first (routed stage), then the target gets it
 * (direct stage) and it bubbles back up until one of them handles it.
 */
static
void
RosuiRouteInput(
    _In_ Element* Target,
    _Inout_ InputEvent* Input)
{
    std::vector<Element*> Ancestors;

    for (Element* Ancestor = Target->GetParent(); Ancestor; Ancestor = Ancestor->GetParent())
        Ancestors.push_back(Ancestor);

    for (auto Ancestor = Ancestors.rbegin(); Ancestor != Ancestors.rend(); ++Ancestor)
    {
        Input->nStage = GMF_ROUTED;
        (*Ancestor)->OnInput(Input);
        if (Input->fHandled)
            return;
    }

    Input->nStage = GMF_DIRECT;
    Target->OnInput(Input);

    for (Element* Ancestor = Target->GetParent();
         Ancestor && !Input->fHandled;
         Ancestor = Ancestor->GetParent())
    {
        Input->nStage = GMF_BUBBLED;
        Ancestor->OnInput(Input);
    }
}

/* Turns a gadget input message into a keyboard or mouse event and routes it */
static
void
RosuiOnInputMessage(
    _In_ Element* Target,
    _In_ InputMsg* Message)
{
    if (Message->Device == GINPUT_KEYBOARD)
    {
        KeyboardMsg* KeyMessage = (KeyboardMsg*)Message;
        KeyboardEvent KeyEvent = {};
        KeyEvent.peTarget = Target;
        KeyEvent.fHandled = false;
        KeyEvent.nStage = GMF_DIRECT;
        KeyEvent.nDevice = GINPUT_KEYBOARD;
        KeyEvent.nCode = KeyMessage->Code;
        KeyEvent.uModifiers = KeyMessage->Modifiers;
        KeyEvent.ch = KeyMessage->Character;
        KeyEvent.cRep = KeyMessage->RepeatCount;
        KeyEvent.wFlags = KeyMessage->KeyFlags;

        RosuiRouteInput(Target, &KeyEvent);
        return;
    }

    MouseMsg* MouseMessage = (MouseMsg*)Message;

    /* Every mouse event is a drag event, so receivers can read the drag fields for GMOUSE_DRAG */
    MouseDragEvent MouseInput = {};

    /* A press gives key focus to the nearest element that takes it, unless the target opts out */
    if (MouseMessage->Code == GMOUSE_DOWN && !(Target->GetActive() & ROSUI_ACTIVE_NO_SYNC_FOCUS))
    {
        for (Element* Item = Target; Item; Item = Item->GetParent())
        {
            if ((Item->GetActive() & ROSUI_ACTIVE_KEYBOARD) && Item->GetEnabled())
            {
                Item->SetKeyFocus();
                break;
            }
        }
    }

    MouseInput.peTarget = Target;
    MouseInput.fHandled = false;
    MouseInput.nStage = GMF_DIRECT;
    MouseInput.nDevice = GINPUT_MOUSE;
    MouseInput.nCode = MouseMessage->Code;
    MouseInput.uModifiers = MouseMessage->Modifiers;
    MouseInput.ptClientPxl = MouseMessage->ClientPoint;
    MouseInput.bButton = MouseMessage->Button;
    MouseInput.nFlags = MouseMessage->MessageFlags;

    if (MouseMessage->Code == GMOUSE_DRAG && MouseMessage->Size >= sizeof(MouseDragMsg))
    {
        MouseInput.sizeDelta = ((MouseDragMsg*)MouseMessage)->Delta;
        MouseInput.fWithin = (MouseMessage->MessageFlags != 0);
    }

    RosuiRouteInput(Target, &MouseInput);
}

/* True when Gadget is Ancestor or lies below it */
static
bool
RosuiIsGadgetWithin(
    _In_opt_ HGADGET Gadget,
    _In_ HGADGET Ancestor)
{
    for (; Gadget; Gadget = GetGadget(Gadget, GGET_PARENT))
    {
        if (Gadget == Ancestor)
            return true;
    }
    return false;
}

/*
 * Mirrors mouse focus into MouseFocused, and into MouseWithin on the element and its ancestors,
 * so stylesheet state rules re-match. The losing element hears first; ancestors it shares with
 * the new one keep MouseWithin.
 */
static
void
RosuiOnChangeStateMessage(
    _In_ Element* Target,
    _In_ ChangeStateMsg* Message)
{
    if (Message->Command != DUSER_STATE_MOUSEFOCUS)
        return;

    bool IsGained = (Message->GadgetSet == Message->Gadget);
    if (IsGained)
    {
        Target->SetValue(Element::MouseFocusedProp,
                         ROSUI_PROPERTY_VALUE_LOCAL,
                         Value::CreateBool(true));
    }
    else
    {
        Target->RemoveLocalValue(Element::MouseFocusedProp);
    }

    for (Element* Item = Target; Item; Item = Item->GetParent())
    {
        if (IsGained)
        {
            Item->SetValue(Element::MouseWithinProp,
                           ROSUI_PROPERTY_VALUE_LOCAL,
                           Value::CreateBool(true));
            continue;
        }

        if (Item->m_Gadget && RosuiIsGadgetWithin(Message->GadgetSet, Item->m_Gadget))
            break;
        Item->RemoveLocalValue(Element::MouseWithinProp);
    }

    // TODO: pass the old and new elements
    Target->OnMouseFocusMoved(NULL, NULL);

    if (Target->m_Gadget)
        InvalidateGadget(Target->m_Gadget);
}

long
WINAPI
Element::_DisplayNodeCallback(
    _In_ HGADGET Gadget,
    _In_ void* Context,
    _In_ EventMsg* Message)
{
    Element* Target = (Element*)Context;

    // The element's own result is not used yet: every message reports handled
    Target->MessageCallback(Message);

    switch (Message->Message)
    {
        case DUSER_DESTROY:
            if (((DestroyMsg*)Message)->Code == ROSUI_DESTROY_START)
            {
                Target->OnDestroy();

                /* Overrides that skip the base handler still leave the parent's child list */
                Target->m_IsDestroyed = true;
                RosuiDetachDestroyed(Target);
                Target->HandleUiaDestroyListener();
            }
            else if (((DestroyMsg*)Message)->Code == ROSUI_DESTROY_FINAL)
            {
                /* duser tore the children down already, anything left goes with the gadget */
                while (!Target->m_Children.empty())
                    Target->m_Children.back()->Destroy(false);

                Target->m_Gadget = NULL;
                HDelete(Target);
            }
            return DUSER_RESULT_HANDLED;

        case ROSUI_ASYNC_DESTROY_MSG:
            DeleteHandle(Gadget);
            return DUSER_RESULT_HANDLED;

        case ROSUI_POSTED_EVENT_MSG:
        {
            RosuiPostedEventMsg* Posted = (RosuiPostedEventMsg*)Message;
            Event* PostedEvent = Posted->PostedEvent;

            if (PostedEvent)
            {
                Posted->PostedEvent = NULL;
                PostedEvent->nStage = Message->Flags & GMF_EVENT;
                Target->HandleUiaEventListener(PostedEvent);
                Target->OnEvent(PostedEvent);
                HeapFree(GetProcessHeap(), 0, PostedEvent);
            }
            return DUSER_RESULT_HANDLED;
        }

        case ROSUI_DEFAULT_ACTION_MSG:
            Target->DefaultAction();
            return DUSER_RESULT_HANDLED;

        case DUSER_GETPADDING:
            // TODO: answer the padding request
            Target->GetValue(ContentProp(), ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
            break;

        case DUSER_PAINT:
            RosuiOnPaintMessage(Target, (PaintMsg*)Message);
            break;

        case DUSER_MOUSE:
            RosuiOnInputMessage(Target, (InputMsg*)Message);
            break;

        case DUSER_CHANGESTATE:
            RosuiOnChangeStateMessage(Target, (ChangeStateMsg*)Message);
            break;
    }

    return DUSER_RESULT_HANDLED;
}

void
Element::_EndOptimizedLayoutQ()
{
}

int
Element::_GetChangesUpdatePass()
{
    return 0;
}

unsigned int
Element::_GetNeedsLayout()
{
    return 0;
}

int
WINAPI
Element::_MarkElementForDS(
    _In_ Element* Target)
{
    return 0;
}

int
WINAPI
Element::_MarkElementForLayout(
    _In_ Element* Target,
    _In_ unsigned int Flags)
{
    return 0;
}

bool
WINAPI
Element::_SetGroupChanges(
    _In_ Element* Target,
    _In_ int Groups,
    _In_opt_ DeferCycle* Cycle)
{
    return false;
}

int
Element::_SetNeedsLayout(
    _In_ unsigned int Flags)
{
    return 0;
}

void
Element::_StartOptimizedLayoutQ()
{
}

void
WINAPI
Element::_TransferGroupFlags(
    _In_ Element* Target,
    _In_ int Groups)
{
}

/*
 * Width and Height win over the content; otherwise the layout object, the element's own
 * layout or its content decides, plus border and padding, grown to MinSize. The result never
 * exceeds the constraint and is kept for the rest of the layout pass.
 */
SIZE
Element::_UpdateDesiredSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    RosuiLayoutState* State = RosuiGetLayoutState(this);
    Layout* ElementLayout;
    Value* MinSizeValue = NULL;
    const SIZE* MinSize;
    SIZE Desired;
    SIZE Content;
    RECT Border;
    RECT Padding;
    int Width;
    int Height;
    int EdgeWidth;
    int EdgeHeight;
    int InnerWidth;
    int InnerHeight;

    if (ConstraintWidth < 0)
        ConstraintWidth = 0;

    if (ConstraintHeight < 0)
        ConstraintHeight = 0;

    if (State->Generation == s_LayoutGeneration &&
        State->LastConstraint.cx == ConstraintWidth &&
        State->LastConstraint.cy == ConstraintHeight)
    {
        return State->Desired;
    }

    Width = (std::min)(GetWidth(), ConstraintWidth);
    Height = (std::min)(GetHeight(), ConstraintHeight);
    Desired.cx = (Width < 0) ? ConstraintWidth : Width;
    Desired.cy = (Height < 0) ? ConstraintHeight : Height;

    GetRenderBorderThickness(&Border);
    GetRenderPadding(&Padding);
    EdgeWidth = Border.left + Border.right + Padding.left + Padding.right;
    EdgeHeight = Border.top + Border.bottom + Padding.top + Padding.bottom;

    /* Border and padding can take at most the whole size */
    InnerWidth = Desired.cx - EdgeWidth;
    if (InnerWidth < 0)
    {
        EdgeWidth = Desired.cx;
        InnerWidth = 0;
    }

    InnerHeight = Desired.cy - EdgeHeight;
    if (InnerHeight < 0)
    {
        EdgeHeight = Desired.cy;
        InnerHeight = 0;
    }

    ElementLayout = GetLayout(NULL);
    if (State->IsSelfLayout)
    {
        Content = _SelfLayoutUpdateDesiredSize(InnerWidth, InnerHeight, TargetSurface);
    }
    else if (ElementLayout)
    {
        RosuiSyncLayoutPos(this, ElementLayout);
        Content = ElementLayout->UpdateDesiredSize(this, InnerWidth, InnerHeight, TargetSurface);
    }
    else
    {
        Content = GetContentSize(InnerWidth, InnerHeight, TargetSurface);
    }

    Content.cx = (std::max)(0, (std::min)((int)Content.cx, InnerWidth));
    Content.cy = (std::max)(0, (std::min)((int)Content.cy, InnerHeight));

    if (Width < 0 && EdgeWidth + Content.cx < Desired.cx)
        Desired.cx = EdgeWidth + Content.cx;

    if (Height < 0 && EdgeHeight + Content.cy < Desired.cy)
        Desired.cy = EdgeHeight + Content.cy;

    MinSize = GetMinSize(&MinSizeValue);
    if (Desired.cx < MinSize->cx)
        Desired.cx = (std::min)((int)MinSize->cx, ConstraintWidth);

    if (Desired.cy < MinSize->cy)
        Desired.cy = (std::min)((int)MinSize->cy, ConstraintHeight);

    if (MinSizeValue)
        MinSizeValue->Release();

    State->Desired = Desired;
    State->LastConstraint.cx = ConstraintWidth;
    State->LastConstraint.cy = ConstraintHeight;
    State->Generation = s_LayoutGeneration;
    return Desired;
}

void
Element::_UpdateLayoutPosition(
    _In_ int X,
    _In_ int Y)
{
    RosuiLayoutState* State = RosuiGetLayoutState(this);

    State->Position.x = X;
    State->Position.y = Y;
    RosuiApplyLayoutRect(this);
}

void
Element::_UpdateLayoutSize(
    _In_ int Width,
    _In_ int Height)
{
    RosuiLayoutState* State = RosuiGetLayoutState(this);

    State->Size.cx = Width;
    State->Size.cy = Height;
    RosuiApplyLayoutRect(this);
}

void
Element::OnHosted(
    _In_ Element* NewHost)
{
    /* The root is marked by its window, everything below it inherits the state here */
    if (!m_Parent)
        return;

    m_IsHosted = true;
    for (Element* Item : m_Children)
        Item->OnHosted(NewHost);
}

void
Element::OnUnHosted(
    _In_ Element* OldHost)
{
    m_IsHosted = false;
    for (Element* Item : m_Children)
        Item->OnUnHosted(OldHost);
}

void
Element::UpdateTooltip(
    _In_ Element* Target)
{
}

void
Element::ActivateTooltip(
    _In_ Element* Target,
    _In_ unsigned long Flags)
{
}

void
Element::RemoveTooltip(
    _In_ Element* Target)
{
}

bool
Element::GetKeyFocused()
{
    return RosuiGetLocalBool(this, KeyFocusedProp(), false);
}

int
Element::GetIndex()
{
    int Index = 0;

    if (!m_Parent)
        return -1;

    for (Element* Sibling : m_Parent->m_Children)
    {
        if (Sibling == this)
            return Index;

        Index++;
    }

    return -1;
}

/* The child of this element on the way up from Descendant, NULL when it is not below */
Element*
Element::GetImmediateChild(
    _In_opt_ Element* Descendant)
{
    for (Element* Item = Descendant; Item; Item = Item->m_Parent)
    {
        if (Item->m_Parent == this)
            return Item;
    }

    return NULL;
}

unsigned short
Element::GetID()
{
    Value* IdValue = GetValue(IDProp, ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    unsigned short Id = 0;
    if (IdValue->GetType() == (int)ValueType::Atom)
        Id = IdValue->GetAtom();

    IdValue->Release();
    return Id;
}

bool
Element::GetHighDPI()
{
    return false;
}

int
Element::GetHeight()
{
    return RosuiGetSpecifiedInt(this, HeightProp, -1);
}

int
Element::GetForegroundStdColor()
{
    return RosuiGetSpecifiedInt(this, ForegroundProp, ROSUI_NO_STD_COLOR);
}

Fill const*
Element::GetForegroundColor(
    _Outptr_opt_ Value** Result)
{
    return RosuiGetSpecifiedFill(this, ForegroundProp, Result);
}

int
Element::GetFontWeight()
{
    return RosuiGetSpecifiedInt(this, FontWeightProp, FW_NORMAL);
}

int
Element::GetFontStyle()
{
    return RosuiGetSpecifiedInt(this, FontStyleProp, 0);
}

/* Font height for a LOGFONT: FontSize is in points, as for the element text */
int
Element::GetFontSize()
{
    int PointSize = RosuiGetSpecifiedInt(this, FontSizeProp, ROSUI_DEFAULT_FONT_POINT_SIZE);

    if (PointSize <= 0)
        PointSize = ROSUI_DEFAULT_FONT_POINT_SIZE;
    return -MulDiv(PointSize, RosuiGetSystemDPI(), ROSUI_POINTS_PER_INCH);
}

int
Element::GetFontQuality()
{
    return RosuiGetSpecifiedInt(this, FontQualityProp, CLEARTYPE_QUALITY);
}

unsigned short const*
Element::GetFontFace(
    _Outptr_opt_ Value** Result)
{
    Value* FaceValue = GetValue(FontFaceProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);

    if (FaceValue->GetType() == (int)ValueType::String && FaceValue->GetString())
    {
        if (Result)
        {
            *Result = FaceValue;
            return (unsigned short const*)FaceValue->GetString();
        }
    }
    FaceValue->Release();
    if (Result)
        *Result = NULL;

    /* Same face the element text is drawn with */
    return (unsigned short const*)L"Segoe UI";
}

unsigned short const*
Element::GetFont(
    _Outptr_opt_ Value** Result)
{
    return (unsigned short const*)RosuiGetSpecifiedString(this, FontProp, Result);
}

CRITICAL_SECTION*
__stdcall
Element::GetFactoryLock()
{
    if (!m_criticalSection.DebugInfo)
        InitializeCriticalSection(&m_criticalSection);

    return &m_criticalSection;
}

SIZE const*
Element::GetExtent(
    _Outptr_ Value** Result)
{
    *Result = GetValue(ExtentProp(), ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    return (*Result)->GetSize();
}

long
Element::GetEncodedContentString(
    _Out_writes_(BufferLength) unsigned short* Buffer,
    _In_ UINT_PTR BufferLength)
{
    if (!Buffer || !BufferLength)
        return E_FAIL;

    Value* ContentValue = GetValue(ContentProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    HRESULT hr = E_FAIL;
    if (ContentValue->GetType() == (int)ValueType::EncodedString)
        hr = ContentValue->GetEncodedString((wchar_t*)Buffer, (unsigned int)BufferLength);

    ContentValue->Release();
    return hr;
}

bool
Element::GetEnabled()
{
    return RosuiGetLocalBool(this, EnabledProp(), true);
}

int
Element::GetDPI()
{
    return 0;
}

HGADGET
Element::GetDisplayNode()
{
    return m_Gadget;
}

int
Element::GetDirection()
{
    return RosuiGetSpecifiedInt(this, DirectionProp, 0);
}

SIZE const*
Element::GetDesiredSize()
{
    return &RosuiGetLayoutState(this)->Desired;
}

DeferCycle*
Element::GetDeferObject()
{
    return NULL;
}

const wchar_t*
Element::GetContentString(
    _Outptr_opt_ Value** Result)
{
    Value* ContentValue = GetValue(ContentProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    const wchar_t* Text = NULL;
    if (ContentValue->GetType() == (int)ValueType::String)
        Text = ContentValue->GetString();

    if (Result)
        *Result = ContentValue;
    else
        ContentValue->Release();

    return Text;
}

int
Element::GetContentAlign()
{
    return RosuiGetSpecifiedInt(this, ContentAlignProp, 0);
}

int
Element::GetColorize()
{
    return 0;
}

bool
Element::GetClickablePoint(
    _Out_ POINT* Point)
{
    return false;
}

IClassInfo*
__stdcall
Element::GetClassInfoPtr()
{
    return s_pClassInfo;
}

unsigned short const*
Element::GetClass(
    _Outptr_opt_ Value** Result)
{
    return (unsigned short const*)RosuiGetSpecifiedString(this, ClassProp, Result);
}

DynamicArray<Element*, 0>*
Element::GetChildren(
    _Outptr_opt_ Value** Result)
{
    Value* Snapshot = GetValue(ChildrenProp(), ROSUI_PROPERTY_VALUE_LOCAL, NULL);
    DynamicArray<Element*, 0>* List = Snapshot->GetElementList();
    if (Result)
        *Result = Snapshot;
    else
        Snapshot->Release();
    return List;
}

int
Element::GetBorderStyle()
{
    return RosuiGetSpecifiedInt(this, BorderStyleProp, 0);
}

int
Element::GetBorderStdColor()
{
    return RosuiGetSpecifiedInt(this, BorderColorProp, ROSUI_NO_STD_COLOR);
}

long
Element::GetAccessibleImpl(
    _Outptr_ IAccessible** Accessible)
{
    return S_OK;
}

long
Element::DefaultAction()
{
    return S_OK;
}

HRESULT
Element::GetElementProviderImpl(
    _In_opt_ InvokeHelper* Helper,
    _Outptr_ ElementProvider** Provider)
{
    return E_NOTIMPL;
}

void
Element::HandleUiaDestroyListener()
{
}

void
Element::HandleUiaPropertyListener(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
}

void
Element::HandleUiaPropertyChangingListener(
    _In_ const PropertyInfo* Property)
{
}

void
Element::HandleUiaEventListener(
    _In_ Event* EventToHandle)
{
}

void
Element::MarkHosted()
{
    m_IsHosted = true;
}

void
Element::MarkSelfLayout()
{
    RosuiGetLayoutState(this)->IsSelfLayout = true;
}

/* Windows exports this as protected; keep the public name for in-tree callers too */
#if defined(_MSC_VER) && defined(_WIN64)
#pragma comment(linker, "/EXPORT:?_FlushLayout@Element@DirectUI@@KAXPEAV12@PEAVDeferCycle@2@@Z=?_FlushLayout@Element@DirectUI@@SAXPEAV12@PEAVDeferCycle@2@@Z")
#endif

/*
 * Places Target's children inside its content box, then does the same for each of them.
 * Without a layout object children keep their X and Y at their desired size.
 */
void
WINAPI
Element::_FlushLayout(
    _In_ Element* Target,
    _In_opt_ DeferCycle* Cycle)
{
    RosuiLayoutState* State = RosuiGetLayoutState(Target);
    Layout* TargetLayout = Target->GetLayout(NULL);
    std::vector<Element*> Children(Target->m_Children.begin(), Target->m_Children.end());
    int ContentWidth;
    int ContentHeight;

    RosuiGetContentBox(Target, State->Size.cx, State->Size.cy, &ContentWidth, &ContentHeight);

    if (State->IsSelfLayout)
    {
        Target->_SelfLayoutDoLayout(ContentWidth, ContentHeight);
    }
    else if (TargetLayout)
    {
        RosuiSyncLayoutPos(Target, TargetLayout);
        TargetLayout->DoLayout(Target, ContentWidth, ContentHeight);
    }
    else
    {
        for (Element* Child : Children)
        {
            int LayoutPos;
            SIZE Desired;

            if (!Child)
                continue;

            LayoutPos = Child->GetLayoutPos();
            if (LayoutPos == ROSUI_LP_NONE || LayoutPos == ROSUI_LP_ABSOLUTE)
                continue;

            Desired = RosuiMeasureOwnSize(Child);
            Child->_UpdateLayoutPosition(Child->GetX(), Child->GetY());
            Child->_UpdateLayoutSize(Desired.cx, Desired.cy);
        }
    }

    for (Element* Child : Children)
    {
        int LayoutPos;

        if (!Child)
            continue;

        LayoutPos = Child->GetLayoutPos();
        if (LayoutPos == ROSUI_LP_NONE)
        {
            /* Out of the layout: collapsed, and nothing under it is placed */
            Child->_UpdateLayoutPosition(0, 0);
            Child->_UpdateLayoutSize(0, 0);
            continue;
        }

        if (LayoutPos == ROSUI_LP_ABSOLUTE)
        {
            SIZE Desired = RosuiMeasureOwnSize(Child);

            Child->_UpdateLayoutSize(Desired.cx, Desired.cy);
        }

        /* The parent's border or padding may have moved it */
        RosuiApplyLayoutRect(Child);
        _FlushLayout(Child, Cycle);
    }
}

void
WINAPI
Element::_InvalidateCachedDSConstraints(
    _In_ Element* Target)
{
}

void
Element::_OnFontPropChanged(
    _In_opt_ Value* NewValue)
{
}

/* Moves the element from the old layout object to the new one, which learns of the children */
static
void
RosuiSwapLayoutObject(
    _In_ Element* Target,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    Layout* OldLayout = (OldValue && OldValue->GetType() == (int)ValueType::Layout) ? OldValue->GetLayout() : NULL;
    Layout* NewLayout = (NewValue && NewValue->GetType() == (int)ValueType::Layout) ? NewValue->GetLayout() : NULL;

    std::vector<Element*> Children(Target->m_Children.begin(), Target->m_Children.end());

    if (OldLayout == NewLayout)
        return;

    if (OldLayout)
    {
        if (!Children.empty())
            OldLayout->OnRemove(Target, &Children[0], (unsigned int)Children.size());

        OldLayout->Detach(Target);
    }

    if (!NewLayout)
        return;

    NewLayout->Attach(Target);
    if (!Children.empty())
    {
        for (Element* Child : Children)
            RosuiNoteLayoutPos(Child);

        NewLayout->OnAdd(Target, &Children[0], (unsigned int)Children.size());
    }
}

/* Only enabled gadgets take input; Active picks mouse and keyboard focus for them */
static
void
RosuiSyncInputStyle(
    _In_ Element* Target)
{
    UINT Style = 0;
    int Active;

    if (!Target->m_Gadget)
        return;

    if (Target->GetEnabled())
    {
        Active = Target->GetActive();
        Style = GS_ENABLED;
        if (Active & ROSUI_ACTIVE_MOUSE)
            Style |= GS_MOUSEFOCUS;
        if (Active & ROSUI_ACTIVE_KEYBOARD)
            Style |= GS_KEYBOARDFOCUS;
    }

    SetGadgetStyle(Target->m_Gadget, Style, GS_ENABLED | GS_MOUSEFOCUS | GS_KEYBOARDFOCUS);
}

/* Announces a stored change; visibility is computed, so descendants that follow it hear too */
static
void
RosuiNotifyPropertyChanged(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* OldValue,
    _In_ Value* NewValue)
{
    if (Property == Element::LayoutProp())
        RosuiSwapLayoutObject(Target, OldValue, NewValue);

    /* The parent's layout object keeps lists by position, such as the border client */
    if (Property == Element::LayoutPosProp() && Target->GetParent())
    {
        Layout* ParentLayout = Target->GetParent()->GetLayout(NULL);

        if (ParentLayout)
            RosuiSyncLayoutPos(Target->GetParent(), ParentLayout);
    }

    Target->OnPropertyChanged(Property, Store, OldValue, NewValue);

    if (Property != Element::VisibleProp())
        return;

    for (Element* Item : Target->m_Children)
    {
        Value* ItemValue = Item->GetValue(Element::VisibleProp, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);

        /* An element hidden on its own stays hidden whatever its ancestors do */
        if (ItemValue->GetType() != (int)ValueType::Bool || ItemValue->GetBool())
            RosuiNotifyPropertyChanged(Item, Property, Store, OldValue, NewValue);
        ItemValue->Release();
    }
}

long
Element::_RemoveLocalValue(
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ bool IsInternalCall)
{
    return _RemoveLocalValue(PropertyGetter(), IsInternalCall);
}

long
Element::_RemoveLocalValue(
    _In_ const PropertyInfo* Property,
    _In_ bool IsInternalCall)
{
    auto Found = m_PropertyValues.find(Property);
    Value* OldValue;
    Value* NewValue;
    int Store;

    if (Found == m_PropertyValues.end())
        return S_OK;

    OldValue = Found->second;
    m_PropertyValues.erase(Found);

    if (Property == ActiveProp() || Property == EnabledProp())
        RosuiSyncInputStyle(this);

    if (OldValue)
    {
        Store = ((Property->Flags & ROSUI_PROPERTY_STORAGE_MASK) == ROSUI_PROPERTY_STORAGE_LOCAL_ONLY) ?
                ROSUI_PROPERTY_VALUE_LOCAL : ROSUI_PROPERTY_VALUE_SPECIFIED;
        NewValue = GetValue(Property, Store, NULL);
        if (!OldValue->IsEqual(NewValue))
        {
            RosuiListenerList Listeners = RosuiGetListenerTable().Snapshot(this);

            RosuiNotifyPropertyChanged(this, Property, Store, OldValue, NewValue);
            for (IElementListener* Listener : Listeners)
                Listener->OnListenedPropertyChanged(this, Property, Store, OldValue, NewValue);
        }
        NewValue->Release();
    }

    if (OldValue)
        OldValue->Release();
    return S_OK;
}

long
Element::_SetValue(
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ int Store,
    _In_ Value* NewValue,
    _In_ bool IsInternalCall)
{
    return _SetValue(PropertyGetter(), Store, NewValue, IsInternalCall);
}

/* Keeps the gadget and the layout in step with a newly stored property value */
static
void
RosuiOnValueStored(
    _In_ Element* Target,
    _In_ const PropertyInfo* Property,
    _In_ Value* NewValue)
{
    if (Property == Element::ActiveProp() || Property == Element::EnabledProp())
        RosuiSyncInputStyle(Target);

    // Hidden subtrees neither paint nor hit-test
    if (Property == Element::VisibleProp() && Target->m_Gadget &&
        NewValue && NewValue->GetType() == (int)ValueType::Bool)
    {
        SetGadgetVisible(Target->m_Gadget, NewValue->GetBool());
    }

    if (Property == Element::WidthProp() || Property == Element::HeightProp() ||
        Property == Element::XProp() || Property == Element::YProp() ||
        Property == Element::LayoutPosProp() || Property == Element::MinSizeProp() ||
        Property == Element::MarginProp() || Property == Element::PaddingProp() ||
        Property == Element::VisibleProp() || Property == Element::ContentProp())
    {
        RosuiMarkLayoutDirty(Target);
        return;
    }

    // Sheets, classes and fonts can change the size of anything they style
    if (Property == Element::SheetProp() || Property == Element::ClassProp() ||
        Property == Element::LayoutProp() || Property == Element::BorderThicknessProp() ||
        Property == Element::FontProp() || Property == Element::FontFaceProp() ||
        Property == Element::FontSizeProp() || Property == Element::FontWeightProp() ||
        Property == Element::FontStyleProp())
    {
        RosuiMarkLayoutDirty(Target);
        return;
    }

    /* Looks only: repaint the element, and with it its children */
    if (Target->m_Gadget &&
        (Property == Element::BackgroundProp() || Property == Element::ForegroundProp() ||
         Property == Element::BorderColorProp() || Property == Element::BorderStyleProp() ||
         Property == Element::ContentAlignProp() || Property == Element::AlphaProp() ||
         Property == Element::SelectedProp() || Property == Element::EnabledProp() ||
         Property == Element::FontQualityProp() || Property == Element::TextGlowSizeProp()))
    {
        InvalidateGadget(Target->m_Gadget);
    }
}

long
Element::_SetValue(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_ Value* NewValue,
    _In_ bool IsInternalCall)
{
    RosuiListenerList Listeners;
    Value* OldValue;

    if (!GetClassInfoW())
        return E_FAIL;

    if (!NewValue)
        return E_INVALIDARG;

    if (NewValue == Value::GetUnset() && Store == ROSUI_PROPERTY_VALUE_LOCAL)
        return _RemoveLocalValue(Property, IsInternalCall);

    OldValue = GetValue(Property, Store, NULL);
    if (OldValue->IsEqual(NewValue))
        goto Cleanup;

    // Unless the property is local only, compare against the specified value instead
    if (Store == ROSUI_PROPERTY_VALUE_LOCAL &&
        (Property->Flags & ROSUI_PROPERTY_STORAGE_MASK) != ROSUI_PROPERTY_STORAGE_LOCAL_ONLY)
    {
        Store = ROSUI_PROPERTY_VALUE_SPECIFIED;
        OldValue->Release();
        OldValue = GetValue(Property, ROSUI_PROPERTY_VALUE_SPECIFIED, NULL);
    }

    /* Internal calls skip the veto; the change is announced either way */
    if (!IsInternalCall && !OnPropertyChanging(Property, Store, OldValue, NewValue))
        goto Cleanup;

    Listeners = RosuiGetListenerTable().Snapshot(this);
    for (IElementListener* Listener : Listeners)
    {
        if (!Listener->OnListenedPropertyChanging(this, Property, Store, OldValue, NewValue) && !IsInternalCall)
            goto Cleanup;
    }

    HandleUiaPropertyChangingListener(Property);
    _PreSourceChange(Property, Store, OldValue, NewValue);

    {
        Value*& Local = m_PropertyValues[Property];
        Value* Previous = Local;
        NewValue->AddRef();
        Local = NewValue;
        if (Previous)
            Previous->Release();
    }
    _PostSourceChange();

    RosuiOnValueStored(this, Property, NewValue);
    RosuiNotifyPropertyChanged(this, Property, Store, OldValue, NewValue);

    for (IElementListener* Listener : Listeners)
        Listener->OnListenedPropertyChanged(this, Property, Store, OldValue, NewValue);

Cleanup:
    OldValue->Release();
    return S_OK;
}

Element*
Element::FindDescendentWorker(
    _In_ unsigned short Id)
{
    return NULL;
}

void
Element::_SyncBackground()
{
}

void
Element::_SyncRedrawStyle()
{
}

void
Element::_SyncVisible()
{
}

bool
Element::IsPointValid(
    _In_ double X,
    _In_ double Y)
{
    return false;
}

/* Returns a process heap copy of Name; '&' markers are dropped when Shortcut asks for it */
unsigned short*
Element::RemoveShortcutFromName(
    _In_opt_ const wchar_t* Name)
{
    if (!Name)
        return NULL;

    size_t Length = wcslen(Name);
    wchar_t* Copy = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (Length + 1) * sizeof(*Copy));
    if (!Copy)
        return NULL;

    if (GetShortcut() != ROSUI_SHORTCUT_STRIP)
    {
        memcpy(Copy, Name, (Length + 1) * sizeof(*Copy));
        return (unsigned short*)Copy;
    }

    /* A lone '&' marks the shortcut; in "&&" only the second one is dropped */
    wchar_t* Out = Copy;
    for (const wchar_t* In = Name; *In; In++)
    {
        if (In[0] == L'&' && In[1] != L'&')
            continue;

        *Out++ = *In;
    }
    *Out = L'\0';
    return (unsigned short*)Copy;
}

bool
Element::TryLinePattern(
    _Out_ LPPOINT Point,
    _In_ const RECT& Bounds)
{
    return false;
}

bool
Element::TryPattern(
    _In_ double X,
    _In_ double Y,
    _Out_ LPPOINT Point,
    _In_ const RECT& Bounds)
{
    return false;
}

bool
Element::TrySparsePattern(
    _Out_ LPPOINT Point,
    _In_ const RECT& Bounds)
{
    return false;
}

void
Element::_BroadcastEventWorker(
    _In_ Event* EventToSend)
{
    DynamicArray<Element*, 0>* Children;
    Value* ChildrenValue = NULL;
    UINT Index;

    /* A handled event stops at this element; its subtree is skipped */
    EventToSend->fHandled = false;
    OnEvent(EventToSend);
    if (EventToSend->fHandled)
        return;

    Children = GetChildren(&ChildrenValue);
    for (Index = 0; Children && Index < Children->GetSize(); Index++)
        Children->GetItem(Index)->_BroadcastEventWorker(EventToSend);

    if (ChildrenValue)
        ChildrenValue->Release();
}

int
Element::_CachedValueIsEqual(
    _In_ const PropertyInfo* Property,
    _In_ Element* Other)
{
    return 0;
}

void
Element::_GetBuriedSheetDependencies(
    _In_ const PropertyInfo* Property,
    _In_ Element* Target,
    _Inout_ DepRecs* Records,
    _In_opt_ DeferCycle* Cycle,
    _Out_opt_ long* Result)
{
}

void
Element::_UpdatePropertyInCache(
    _In_ const PropertyInfo* Property)
{
}

void
WINAPI
Element::_VoidPCNotifyTree(
    _In_ int Index,
    _In_opt_ DeferCycle* Cycle)
{
}

void
Element::_FlushDS(
    _In_opt_ DeferCycle* Cycle)
{
}

Value*
Element::_GetComputedValue(
    _In_opt_ const PropertyInfo* Property,
    _In_opt_ UpdateCache* Cache)
{
    // TODO: inheritance and animation; computed is the specified value for now
    return _GetSpecifiedValue(Property, Cache);
}

long
Element::_GetDependencies(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _Inout_ DepRecs* Records,
    _In_ int Index,
    _In_opt_ Value* NewValue,
    _In_opt_ DeferCycle* Cycle)
{
    return S_OK;
}

static
Value*
RosuiCreateChildList(
    _In_ Element* Parent)
{
    DynamicArray<Element*, 0>* List = NULL;
    if (Parent->m_Children.empty())
        return Value::GetElListNull();

    UINT Count = (UINT)Parent->m_Children.size();
    HRESULT hr = DynamicArray<Element*, 0>::Create(Count, false, &List);
    if (FAILED(hr))
        return Value::GetElListNull();

    for (Element* Child : Parent->m_Children)
        List->Add(Child);

    Value* Snapshot = Value::CreateElementList(List);
    if (!Snapshot)
    {
        List->Destroy();
        return Value::GetElListNull();
    }
    Parent->m_PropertyValues[Element::ChildrenProp()] = Snapshot;
    Snapshot->AddRef();
    return Snapshot;
}

Value*
Element::_GetLocalValue(
    _In_opt_ const PropertyInfo* Property)
{
    auto Found = m_PropertyValues.find(Property);
    if (Found == m_PropertyValues.end() || !Found->second)
        return Property == ChildrenProp() ? RosuiCreateChildList(this) : Value::GetUnset();

    Found->second->AddRef();
    return Found->second;
}

Value*
Element::_GetLocalValueFromVM(
    _In_ const PropertyInfo* Property)
{
    return NULL;
}

Value*
Element::_GetSpecifiedValue(
    _In_opt_ const PropertyInfo* Property,
    _In_opt_ UpdateCache* Cache)
{
    // A local value wins, then a matching stylesheet rule, then the default
    auto Found = m_PropertyValues.find(Property);
    if (Found != m_PropertyValues.end() && Found->second)
    {
        Found->second->AddRef();
        return Found->second;
    }

    if (!Property)
        return Value::GetUnset();
    if (Property == ChildrenProp())
        return RosuiCreateChildList(this);

    // Class and Sheet are what sheet matching reads, so asking the sheet for them would recurse
    if (Property != ClassProp() && Property != SheetProp())
    {
        StyleSheet* Sheet = GetSheet();
        if (Sheet)
        {
            Value* SheetValue = Sheet->GetSheetValue(this, Property, NULL, NULL, NULL);
            if (SheetValue)
                return SheetValue;
        }
    }

    if (Property->Data && Property->Data->DefaultValue)
    {
        Property->Data->DefaultValue->AddRef();
        return Property->Data->DefaultValue;
    }

    if (Property->GetDefaultValue)
    {
        Value* DefaultValue = Property->GetDefaultValue();
        if (DefaultValue)
        {
            DefaultValue->AddRef();
            return DefaultValue;
        }
    }

    return Value::GetUnset();
}

Value*
Element::_GetSpecifiedValueIgnoreCache(
    _In_ const PropertyInfo* Property)
{
    return NULL;
}

void
Element::_InheritProperties()
{
}

long
Element::_PostSourceChange()
{
    return S_OK;
}

long
Element::_PreSourceChange(
    _In_ const PropertyInfo* (WINAPI* PropertyGetter)(),
    _In_ int Store,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

long
Element::_PreSourceChange(
    _In_ const PropertyInfo* Property,
    _In_ int Store,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return S_OK;
}

unsigned int
Element::GetCommonDrawTextFlags(
    _In_ int ContentAlign)
{
    return 0;
}

} // namespace DirectUI
