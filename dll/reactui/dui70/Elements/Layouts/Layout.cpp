/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Layout base class
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include "LayoutData.h"
#include <map>

namespace DirectUI
{

/* State table for the layout objects, shared by every thread that runs layouts */
class RosuiLayoutDataTable
{
public:
    RosuiLayoutDataTable()
    {
        InitializeCriticalSection(&m_Lock);
    }

    RosuiLayoutData*
    Find(
        _In_ const Layout* Owner)
    {
        RosuiLayoutData* Data = NULL;

        EnterCriticalSection(&m_Lock);
        auto Found = m_Entries.find(Owner);
        if (Found != m_Entries.end())
            Data = Found->second;
        LeaveCriticalSection(&m_Lock);
        return Data;
    }

    void
    Store(
        _In_ const Layout* Owner,
        _In_ RosuiLayoutData* Data)
    {
        RosuiLayoutData* Old = NULL;

        EnterCriticalSection(&m_Lock);
        auto Found = m_Entries.find(Owner);
        if (Found != m_Entries.end())
        {
            Old = Found->second;
            Found->second = Data;
        }
        else
        {
            m_Entries[Owner] = Data;
        }
        LeaveCriticalSection(&m_Lock);

        delete Old;
    }

    void
    Forget(
        _In_ const Layout* Owner)
    {
        RosuiLayoutData* Old = NULL;

        EnterCriticalSection(&m_Lock);
        auto Found = m_Entries.find(Owner);
        if (Found != m_Entries.end())
        {
            Old = Found->second;
            m_Entries.erase(Found);
        }
        LeaveCriticalSection(&m_Lock);

        delete Old;
    }

private:
    CRITICAL_SECTION m_Lock;
    std::map<const Layout*, RosuiLayoutData*> m_Entries;
};

static
RosuiLayoutDataTable&
RosuiGetLayoutDataTable()
{
    static RosuiLayoutDataTable s_Table;
    return s_Table;
}

RosuiLayoutData*
RosuiFindLayoutData(
    _In_ const Layout* Owner)
{
    return RosuiGetLayoutDataTable().Find(Owner);
}

void
RosuiStoreLayoutData(
    _In_ const Layout* Owner,
    _In_ RosuiLayoutData* Data)
{
    RosuiGetLayoutDataTable().Store(Owner, Data);
}

void
RosuiForgetLayoutData(
    _In_ const Layout* Owner)
{
    RosuiGetLayoutDataTable().Forget(Owner);
}

void
RosuiLayoutGetMargin(
    _In_ Element* Target,
    _Out_ RECT* Margin)
{
    Value* MarginValue = NULL;

    *Margin = *Target->GetMargin(&MarginValue);
    if (MarginValue)
        MarginValue->Release();
}

int
RosuiLayoutShare(
    _In_ int Total,
    _In_ int Count,
    _In_ int Index)
{
    LONGLONG Start;
    LONGLONG End;

    if (Count <= 0)
        return 0;

    Start = (LONGLONG)Total * Index / Count;
    End = (LONGLONG)Total * (Index + 1) / Count;
    return (int)(End - Start);
}

/* Keeps the ignore list in child index order */
static
int
__cdecl
RosuiLayoutIndexCompare(
    _In_ const void* First,
    _In_ const void* Second)
{
    return (*(Element* const*)First)->GetIndex() - (*(Element* const*)Second)->GetIndex();
}

static
bool
RosuiIsLayoutIgnored(
    _In_ int LayoutPos)
{
    return LayoutPos == ROSUI_LP_NONE || LayoutPos == ROSUI_LP_ABSOLUTE;
}

Layout::Layout(
    _In_ const Layout& Other)
    : _peClient(NULL),
      _pdaIgnore(NULL),
      _fCacheDirty(true)
{
}

Layout::Layout()
    : _pdaIgnore(NULL)
{
}

Layout&
Layout::operator=(
    _In_ const Layout& Other)
{
    return *this;
}

HRESULT
WINAPI
Layout::Create(
    _Outptr_ Layout** Result)
{
    Layout* NewLayout;

    *Result = NULL;

    NewLayout = HNew<Layout>();
    if (!NewLayout)
        return E_OUTOFMEMORY;

    NewLayout->Initialize();
    *Result = NewLayout;
    return S_OK;
}

void
WINAPI
Layout::UpdateLayoutRect(
    _In_ Element* Container,
    _In_ int ContainerWidth,
    _In_ int ContainerHeight,
    _In_ Element* Child,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height)
{
    /* Right to left containers mirror the child across their width */
    if (Container->IsRTL())
        X = ContainerWidth - Width - X;

    Child->_UpdateLayoutPosition(X, Y);
    Child->_UpdateLayoutSize(Width, Height);
}

void
Layout::Destroy()
{
    HDelete(this);
}

Element*
Layout::GetChildFromLayoutIndex(
    _In_ Element* Container,
    _In_ int LayoutIndex,
    _In_opt_ DynamicArray<Element*, 0>* Children)
{
    Value* ChildrenValue = NULL;
    Element* Child = NULL;
    int ChildIndex = LayoutIndex;
    UINT i;

    if (!Children && Container)
        Children = Container->GetChildren(&ChildrenValue);

    /* Ignored children are sorted by index, each one before the slot pushes the slot along */
    for (i = 0; _pdaIgnore && i < _pdaIgnore->GetSize(); i++)
    {
        if (_pdaIgnore->GetItem(i)->GetIndex() > ChildIndex)
            break;

        ChildIndex++;
    }

    if (Children && ChildIndex >= 0 && (UINT)ChildIndex < Children->GetSize())
        Child = Children->GetItem(ChildIndex);

    if (ChildrenValue)
        ChildrenValue->Release();

    return Child;
}

unsigned int
Layout::GetLayoutChildCount(
    _In_ Element* Container)
{
    Value* ChildrenValue = NULL;
    DynamicArray<Element*, 0>* Children = Container->GetChildren(&ChildrenValue);
    UINT Count = Children ? Children->GetSize() : 0;
    UINT IgnoredCount = _pdaIgnore ? _pdaIgnore->GetSize() : 0;

    if (ChildrenValue)
        ChildrenValue->Release();

    return (Count > IgnoredCount) ? Count - IgnoredCount : 0;
}

int
Layout::GetLayoutIndexFromChild(
    _In_ Element* Container,
    _In_ Element* Child)
{
    int ChildIndex = Child->GetIndex();
    int Skipped = 0;
    UINT i;

    for (i = 0; _pdaIgnore && i < _pdaIgnore->GetSize(); i++)
    {
        if (_pdaIgnore->GetItem(i)->GetIndex() > ChildIndex)
            break;

        Skipped++;
    }

    return ChildIndex - Skipped;
}

void
Layout::Initialize()
{
    _peClient = NULL;
    _pdaIgnore = NULL;
    _fCacheDirty = true;
}

void
Layout::DoLayout(
    _In_ Element* Container,
    _In_ int Width,
    _In_ int Height)
{
}

SIZE
Layout::UpdateDesiredSize(
    _In_ Element* Container,
    _In_ int ConstraintWidth,
    _In_ int ConstraintHeight,
    _In_ Surface* RenderSurface)
{
    SIZE Result = { 0, 0 };
    return Result;
}

void
Layout::OnAdd(
    _In_ Element* Container,
    _In_reads_(Count) Element** Added,
    _In_ unsigned int Count)
{
    bool IsChanged = false;
    unsigned int i;

    for (i = 0; i < Count; i++)
    {
        if (!Added[i] || !RosuiIsLayoutIgnored(Added[i]->GetLayoutPos()))
            continue;

        if (!_pdaIgnore)
            DynamicArray<Element*, 0>::Create(0, false, &_pdaIgnore);

        if (_pdaIgnore && _pdaIgnore->GetIndexOf(Added[i]) == -1)
        {
            _pdaIgnore->Add(Added[i]);
            IsChanged = true;
        }
    }

    if (IsChanged)
        _pdaIgnore->Sort(RosuiLayoutIndexCompare);

    _fCacheDirty = true;
}

void
Layout::OnRemove(
    _In_ Element* Container,
    _In_reads_(Count) Element** Removed,
    _In_ unsigned int Count)
{
    bool IsChanged = false;
    unsigned int i;
    int Index;

    for (i = 0; i < Count && _pdaIgnore; i++)
    {
        Index = _pdaIgnore->GetIndexOf(Removed[i]);
        if (Index != -1)
        {
            _pdaIgnore->Remove(Index, 1);
            IsChanged = true;
        }
    }

    if (IsChanged)
        _pdaIgnore->Sort(RosuiLayoutIndexCompare);

    _fCacheDirty = true;
}

void
Layout::OnLayoutPosChanged(
    _In_ Element* Container,
    _In_ Element* Changed,
    _In_ int OldLayoutPos,
    _In_ int NewLayoutPos)
{
    bool IsChanged = false;
    int Index;

    if (RosuiIsLayoutIgnored(OldLayoutPos) && _pdaIgnore)
    {
        Index = _pdaIgnore->GetIndexOf(Changed);
        if (Index != -1)
        {
            _pdaIgnore->Remove(Index, 1);
            IsChanged = true;
        }
    }

    if (RosuiIsLayoutIgnored(NewLayoutPos))
    {
        if (!_pdaIgnore)
            DynamicArray<Element*, 0>::Create(0, false, &_pdaIgnore);

        if (_pdaIgnore && _pdaIgnore->GetIndexOf(Changed) == -1)
        {
            _pdaIgnore->Add(Changed);
            IsChanged = true;
        }
    }

    if (IsChanged)
        _pdaIgnore->Sort(RosuiLayoutIndexCompare);

    _fCacheDirty = true;
}

void
Layout::Attach(
    _In_ Element* Container)
{
    _peClient = Container;
    _fCacheDirty = true;
}

void
Layout::Detach(
    _In_ Element* Container)
{
    _peClient = NULL;
    if (_pdaIgnore)
        _pdaIgnore->Reset();

    _fCacheDirty = true;
}

Element*
Layout::GetAdjacent(
    _In_ Element* Container,
    _In_opt_ Element* From,
    _In_ int NavigateDirection,
    _In_opt_ NavReference const* Reference,
    _In_ unsigned long Flags)
{
    /* The element walks its children itself */
    return ROSUI_GA_NOT_HANDLED;
}

Layout::~Layout()
{
    RosuiForgetLayoutData(this);

    if (_pdaIgnore)
        _pdaIgnore->Destroy();
}

void
Layout::ClearCacheDirty()
{
    _fCacheDirty = false;
}

bool
Layout::IsCacheDirty()
{
    return _fCacheDirty;
}

void
Layout::SetCacheDirty()
{
    _fCacheDirty = true;
}

} // namespace DirectUI
