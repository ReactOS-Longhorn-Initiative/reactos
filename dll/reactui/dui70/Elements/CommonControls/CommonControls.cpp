/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Win32 common control wrappers hosted through HWNDHost (stubs)
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"

namespace DirectUI
{

/* Active property value for mouse and keyboard input */
static const UINT s_ActiveMouseKeyboard = 0x3;

/* HWNDHost creation flags of the hosted controls */
static const UINT s_ScrollBarHostFlags = ROSUI_HHC_CACHEFONT | ROSUI_HHC_NOMOUSEFORWARD |
                                         ROSUI_HHC_SYNCTEXT | ROSUI_HHC_SYNCPAINT;
static const UINT s_ListViewHostFlags = ROSUI_HHC_CACHEFONT | ROSUI_HHC_NOMOUSEFORWARD;

/* CCAVI ************************************************************************************/

CCAVI::CCAVI(
    _In_ const CCAVI& Other) :
    CCBase(0, NULL)
{
}

CCAVI::CCAVI() :
    CCBase(0, NULL)
{
}

CCAVI&
CCAVI::operator=(
    _In_ const CCAVI& Other)
{
    return *this;
}

CCAVI::~CCAVI()
{
}

HRESULT
WINAPI
CCAVI::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCAVI::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
CCAVI::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCAVI::Register()
{
    return S_OK;
}

void
WINAPI
CCAVI::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

void
CCAVI::Play(
    _In_ HWND Control)
{
}

void
CCAVI::Stop()
{
}

IClassInfo*
CCAVI::GetClassInfoW()
{
    return s_pClassInfo;
}

void
CCAVI::PostCreate(
    _In_ HWND Control)
{
}

void
CCAVI::OpenAnimation(
    _In_ HWND Control)
{
}

IClassInfo* CCAVI::s_pClassInfo;

/* CCBaseCheckRadioButton *******************************************************************/

CCBaseCheckRadioButton::CCBaseCheckRadioButton(
    _In_ const CCBaseCheckRadioButton& Other) :
    CCPushButton(0)
{
}

CCBaseCheckRadioButton::CCBaseCheckRadioButton(
    _In_ DWORD ButtonStyle) :
    CCPushButton(0)
{
}

CCBaseCheckRadioButton&
CCBaseCheckRadioButton::operator=(
    _In_ const CCBaseCheckRadioButton& Other)
{
    return *this;
}

CCBaseCheckRadioButton::~CCBaseCheckRadioButton()
{
}

IClassInfo*
WINAPI
CCBaseCheckRadioButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCBaseCheckRadioButton::Register()
{
    return S_OK;
}

void
WINAPI
CCBaseCheckRadioButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
CCBaseCheckRadioButton::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCBaseCheckRadioButton::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

bool
CCBaseCheckRadioButton::OnLostDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

void
CCBaseCheckRadioButton::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

bool
CCBaseCheckRadioButton::OnReceivedDialogFocus(
    _In_opt_ IDialogElement* Dialog)
{
    return false;
}

void
CCBaseCheckRadioButton::PostCreate(
    _In_ HWND Control)
{
}

IClassInfo* CCBaseCheckRadioButton::s_pClassInfo;

/* CCBaseScrollBar **************************************************************************/

CCBaseScrollBar::CCBaseScrollBar(
    _In_ const CCBaseScrollBar& Other) :
    CCBase(0, NULL)
{
}

CCBaseScrollBar::CCBaseScrollBar(
    _In_ DWORD ScrollBarStyle) :
    CCBase(ScrollBarStyle, WC_SCROLLBARW)
{
}

CCBaseScrollBar&
CCBaseScrollBar::operator=(
    _In_ const CCBaseScrollBar& Other)
{
    return *this;
}

CCBaseScrollBar::~CCBaseScrollBar()
{
}

IClassInfo*
WINAPI
CCBaseScrollBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
CCBaseScrollBar::LineProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCBaseScrollBar::MaximumProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCBaseScrollBar::MinimumProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCBaseScrollBar::PageProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCBaseScrollBar::PositionProp()
{
    return NULL;
}

HRESULT
WINAPI
CCBaseScrollBar::Register()
{
    return S_OK;
}

void
WINAPI
CCBaseScrollBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
CCBaseScrollBar::TrackingProp()
{
    return NULL;
}

bool
CCBaseScrollBar::GetTracking()
{
    return false;
}

HRESULT
CCBaseScrollBar::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    SetPinned(false);

    /* The bar keeps its own mouse input instead of forwarding it */
    return HWNDHost::Initialize(s_ScrollBarHostFlags, ActiveFlags, Parent, DeferCookie);
}

HRESULT
CCBaseScrollBar::SetTracking(
    _In_ bool Tracking)
{
    return S_OK;
}

void
CCBaseScrollBar::SyncScrollBar()
{
}

HWND
CCBaseScrollBar::CreateHWND(
    _In_ HWND Parent)
{
    return NULL;
}

IClassInfo*
CCBaseScrollBar::GetClassInfoW()
{
    return s_pClassInfo;
}

Element*
CCBaseScrollBar::GetElement()
{
    return NULL;
}

int
CCBaseScrollBar::GetLine()
{
    return 0;
}

int
CCBaseScrollBar::GetMaximum()
{
    return 0;
}

int
CCBaseScrollBar::GetMinimum()
{
    return 0;
}

int
CCBaseScrollBar::GetPage()
{
    return 0;
}

int
CCBaseScrollBar::GetPosition()
{
    return 0;
}

bool
CCBaseScrollBar::GetProportional()
{
    return false;
}

bool
CCBaseScrollBar::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

void
CCBaseScrollBar::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

bool
CCBaseScrollBar::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return false;
}

HRESULT
CCBaseScrollBar::SetLine(
    _In_ int Line)
{
    return S_OK;
}

HRESULT
CCBaseScrollBar::SetMaximum(
    _In_ int Maximum)
{
    return S_OK;
}

HRESULT
CCBaseScrollBar::SetMinimum(
    _In_ int Minimum)
{
    return S_OK;
}

HRESULT
CCBaseScrollBar::SetPage(
    _In_ int Page)
{
    return S_OK;
}

HRESULT
CCBaseScrollBar::SetPosition(
    _In_ int Position)
{
    return S_OK;
}

IClassInfo* CCBaseScrollBar::s_pClassInfo;

/* CCCheckBox *******************************************************************************/

CCCheckBox::CCCheckBox(
    _In_ const CCCheckBox& Other) :
    CCBaseCheckRadioButton(0)
{
}

CCCheckBox::CCCheckBox(
    _In_ DWORD ButtonStyle) :
    CCBaseCheckRadioButton(0)
{
}

CCCheckBox&
CCCheckBox::operator=(
    _In_ const CCCheckBox& Other)
{
    return *this;
}

CCCheckBox::~CCCheckBox()
{
}

HRESULT
WINAPI
CCCheckBox::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCCheckBox::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCCheckBox::Register()
{
    return S_OK;
}

void
WINAPI
CCCheckBox::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
WINAPI
CCCheckBox::GetClassInfoPtr()
{
    return s_pClassInfo;
}

IClassInfo*
CCCheckBox::GetClassInfoW()
{
    return s_pClassInfo;
}

void
CCCheckBox::OnInput(
    _Inout_ InputEvent* Input)
{
    CCBaseCheckRadioButton::OnInput(Input);
}

bool
CCCheckBox::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

IClassInfo* CCCheckBox::s_pClassInfo;

/* CCCommandLink ****************************************************************************/

CCCommandLink::CCCommandLink(
    _In_ const CCCommandLink& Other) :
    CCPushButton(0)
{
}

CCCommandLink::CCCommandLink(
    _In_ DWORD ButtonStyle) :
    CCPushButton(0)
{
}

CCCommandLink::~CCCommandLink()
{
}

CCCommandLink&
CCCommandLink::operator=(
    _In_ const CCCommandLink& Other)
{
    return *this;
}

HRESULT
WINAPI
CCCommandLink::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCCommandLink::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
CCCommandLink::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCCommandLink::Register()
{
    return S_OK;
}

void
WINAPI
CCCommandLink::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

const PropertyInfo*
WINAPI
CCCommandLink::NoteProp()
{
    return NULL;
}

LPCWSTR
CCCommandLink::GetNote(
    _Outptr_opt_ Value** NoteValue)
{
    return NULL;
}

HRESULT
CCCommandLink::SetNote(
    _In_opt_z_ LPCWSTR Note)
{
    return S_OK;
}

IClassInfo*
CCCommandLink::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCCommandLink::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

void
CCCommandLink::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

void
CCCommandLink::OnSelectedPropertyChanged()
{
}

void
CCCommandLink::SyncNoteAndGlyph(
    _In_ HWND Control)
{
}

void
CCCommandLink::PostCreate(
    _In_ HWND Control)
{
}

IClassInfo* CCCommandLink::s_pClassInfo;

/* CCHScrollBar *****************************************************************************/

CCHScrollBar::CCHScrollBar(
    _In_ const CCHScrollBar& Other) :
    CCBaseScrollBar(0)
{
}

CCHScrollBar::CCHScrollBar() :
    CCBaseScrollBar(SBS_HORZ)
{
}

CCHScrollBar&
CCHScrollBar::operator=(
    _In_ const CCHScrollBar& Other)
{
    return *this;
}

CCHScrollBar::~CCHScrollBar()
{
}

HRESULT
WINAPI
CCHScrollBar::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<CCHScrollBar, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CCHScrollBar::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
CCHScrollBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCHScrollBar::Register()
{
    return S_OK;
}

void
WINAPI
CCHScrollBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
CCHScrollBar::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCHScrollBar::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

IClassInfo* CCHScrollBar::s_pClassInfo;

/* CCListBox ********************************************************************************/

CCListBox::CCListBox(
    _In_ const CCListBox& Other) :
    CCBase(0, NULL)
{
}

CCListBox::CCListBox() :
    CCBase(0, NULL)
{
}

CCListBox::~CCListBox()
{
}

CCListBox&
CCListBox::operator=(
    _In_ const CCListBox& Other)
{
    return *this;
}

HRESULT
WINAPI
CCListBox::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCListBox::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
CCListBox::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCListBox::Register()
{
    return S_OK;
}

void
WINAPI
CCListBox::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

int
CCListBox::DeleteString(
    _In_ int Index)
{
    return 0;
}

int
CCListBox::AddString(
    _In_z_ LPCWSTR String)
{
    return 0;
}

int
CCListBox::GetCount()
{
    return 0;
}

IClassInfo*
CCListBox::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCListBox::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

IClassInfo* CCListBox::s_pClassInfo;

/* CCListView *******************************************************************************/

CCListView::CCListView(
    _In_ const CCListView& Other) :
    CCBase(0, NULL)
{
}

CCListView::CCListView() :
    CCBase(0, WC_LISTVIEWW)
{
}

CCListView::~CCListView()
{
}

CCListView&
CCListView::operator=(
    _In_ const CCListView& Other)
{
    return *this;
}

HRESULT
WINAPI
CCListView::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<CCListView, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CCListView::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
CCListView::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCListView::Register()
{
    return S_OK;
}

void
WINAPI
CCListView::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
CCListView::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    return HWNDHost::Initialize(s_ListViewHostFlags, ActiveFlags, Parent, DeferCookie);
}

IClassInfo*
CCListView::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCListView::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

IClassInfo* CCListView::s_pClassInfo;

/* CCProgressBar ****************************************************************************/

CCProgressBar::CCProgressBar(
    _In_ const CCProgressBar& Other) :
    CCBase(0, NULL)
{
}

CCProgressBar::CCProgressBar() :
    CCBase(0, PROGRESS_CLASSW)
{
}

CCProgressBar::~CCProgressBar()
{
}

CCProgressBar&
CCProgressBar::operator=(
    _In_ const CCProgressBar& Other)
{
    return *this;
}

HRESULT
WINAPI
CCProgressBar::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<CCProgressBar, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CCProgressBar::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
CCProgressBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCProgressBar::Register()
{
    return S_OK;
}

void
WINAPI
CCProgressBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HRESULT
CCProgressBar::Initialize(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie)
{
    HRESULT hr = CCBase::Initialize(ActiveFlags, Parent, DeferCookie);

    /* Moves repaint the bar instead of scrolling its old bits */
    if (SUCCEEDED(hr))
        SetOptimizeMove(false);

    return hr;
}

IClassInfo*
CCProgressBar::GetClassInfoW()
{
    return s_pClassInfo;
}

void
CCProgressBar::OnInput(
    _Inout_ InputEvent* Input)
{
    CCBase::OnInput(Input);
}

IClassInfo* CCProgressBar::s_pClassInfo;

/* CCRadioButton ****************************************************************************/

CCRadioButton::CCRadioButton(
    _In_ const CCRadioButton& Other) :
    CCBaseCheckRadioButton(0)
{
}

CCRadioButton::CCRadioButton() :
    CCBaseCheckRadioButton(0)
{
}

CCRadioButton::~CCRadioButton()
{
}

CCRadioButton&
CCRadioButton::operator=(
    _In_ const CCRadioButton& Other)
{
    return *this;
}

const PropertyInfo*
WINAPI
CCRadioButton::AutoGroupingProp()
{
    return NULL;
}

HRESULT
WINAPI
CCRadioButton::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCRadioButton::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

void
WINAPI
CCRadioButton::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
WINAPI
CCRadioButton::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCRadioButton::Register()
{
    return S_OK;
}

bool
CCRadioButton::GetAutoGrouping()
{
    return false;
}

HRESULT
CCRadioButton::SetAutoGrouping(
    _In_ bool AutoGrouping)
{
    return S_OK;
}

IClassInfo*
CCRadioButton::GetClassInfoW()
{
    return s_pClassInfo;
}

void
CCRadioButton::OnInput(
    _Inout_ InputEvent* Input)
{
    CCBaseCheckRadioButton::OnInput(Input);
}

bool
CCRadioButton::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

IClassInfo* CCRadioButton::s_pClassInfo;

/* CCTrackBar *******************************************************************************/

CCTrackBar::CCTrackBar(
    _In_ const CCTrackBar& Other) :
    CCBase(0, NULL)
{
}

CCTrackBar::CCTrackBar() :
    CCBase(0, NULL)
{
}

CCTrackBar::~CCTrackBar()
{
}

CCTrackBar&
CCTrackBar::operator=(
    _In_ const CCTrackBar& Other)
{
    return *this;
}

HRESULT
WINAPI
CCTrackBar::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCTrackBar::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
CCTrackBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

const PropertyInfo*
WINAPI
CCTrackBar::LineSizeProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCTrackBar::ThumbPositionProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCTrackBar::RangeMaxProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
CCTrackBar::RangeMinProp()
{
    return NULL;
}

HRESULT
WINAPI
CCTrackBar::Register()
{
    return S_OK;
}

void
WINAPI
CCTrackBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

int
CCTrackBar::GetLineSize()
{
    return 0;
}

int
CCTrackBar::GetRangeMax()
{
    return 0;
}

int
CCTrackBar::GetRangeMin()
{
    return 0;
}

int
CCTrackBar::GetThumbPosition()
{
    return 0;
}

HRESULT
CCTrackBar::SetLineSize(
    _In_ int LineSize)
{
    return S_OK;
}

HRESULT
CCTrackBar::SetRangeMax(
    _In_ int RangeMax)
{
    return S_OK;
}

HRESULT
CCTrackBar::SetRangeMin(
    _In_ int RangeMin)
{
    return S_OK;
}

HRESULT
CCTrackBar::SetThumbPosition(
    _In_ int ThumbPosition)
{
    return S_OK;
}

IClassInfo*
CCTrackBar::GetClassInfoW()
{
    return s_pClassInfo;
}

bool
CCTrackBar::OnMessage(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

void
CCTrackBar::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

bool
CCTrackBar::OnPropertyChanging(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
    return false;
}

void
CCTrackBar::PostCreate(
    _In_ HWND Control)
{
}

IClassInfo* CCTrackBar::s_pClassInfo;

/* CCTreeView *******************************************************************************/

CCTreeView::CCTreeView(
    _In_ const CCTreeView& Other) :
    CCBase(0, NULL)
{
}

CCTreeView::CCTreeView(
    _In_ DWORD TreeStyle) :
    CCBase(0, NULL)
{
}

CCTreeView::~CCTreeView()
{
}

CCTreeView&
CCTreeView::operator=(
    _In_ const CCTreeView& Other)
{
    return *this;
}

HRESULT
WINAPI
CCTreeView::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

HRESULT
WINAPI
CCTreeView::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return S_OK;
}

IClassInfo*
WINAPI
CCTreeView::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCTreeView::Register()
{
    return S_OK;
}

void
WINAPI
CCTreeView::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

HTREEITEM
CCTreeView::InsertItem(
    _In_z_ LPWSTR Text,
    _In_ UINT State,
    _In_opt_ const HTREEITEM ParentItem,
    _In_opt_ const HTREEITEM InsertAfter)
{
    return NULL;
}

HTREEITEM
CCTreeView::InsertItem(
    _In_ const TVINSERTSTRUCTW* InsertStruct)
{
    return NULL;
}

UINT
CCTreeView::GetItemState(
    _In_ const HTREEITEM Item)
{
    return 0;
}

DWORD
CCTreeView::GetStyle()
{
    return 0;
}

void
CCTreeView::SetItemState(
    _In_ HTREEITEM Item,
    _In_ UINT State)
{
}

IClassInfo*
CCTreeView::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCTreeView::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

bool
CCTreeView::OnNotify(
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    return false;
}

DWORD
CCTreeView::SetStyle(
    _In_ DWORD Style)
{
    return 0;
}

HRESULT
CCTreeView::_OnGetInfoTip(
    _In_ const NMTVGETINFOTIPW* InfoTip)
{
    return S_OK;
}

HRESULT
CCTreeView::_OnItemChanged(
    _In_ const NMTVITEMCHANGE* ItemChange)
{
    return S_OK;
}

IClassInfo* CCTreeView::s_pClassInfo;

/* CCVScrollBar *****************************************************************************/

CCVScrollBar::CCVScrollBar(
    _In_ const CCVScrollBar& Other) :
    CCBaseScrollBar(0)
{
}

CCVScrollBar::CCVScrollBar() :
    CCBaseScrollBar(SBS_VERT)
{
}

CCVScrollBar::~CCVScrollBar()
{
}

CCVScrollBar&
CCVScrollBar::operator=(
    _In_ const CCVScrollBar& Other)
{
    return *this;
}

HRESULT
WINAPI
CCVScrollBar::Create(
    _In_ UINT ActiveFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<CCVScrollBar, UINT>(ActiveFlags, Parent, DeferCookie, Result);
}

HRESULT
WINAPI
CCVScrollBar::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ DWORD* DeferCookie,
    _Outptr_ Element** Result)
{
    return Create(s_ActiveMouseKeyboard, Parent, DeferCookie, Result);
}

IClassInfo*
WINAPI
CCVScrollBar::GetClassInfoPtr()
{
    return s_pClassInfo;
}

HRESULT
WINAPI
CCVScrollBar::Register()
{
    return S_OK;
}

void
WINAPI
CCVScrollBar::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

IClassInfo*
CCVScrollBar::GetClassInfoW()
{
    return s_pClassInfo;
}

SIZE
CCVScrollBar::GetContentSize(
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_opt_ Surface* TargetSurface)
{
    return SIZE();
}

IClassInfo* CCVScrollBar::s_pClassInfo;

} // namespace DirectUI
