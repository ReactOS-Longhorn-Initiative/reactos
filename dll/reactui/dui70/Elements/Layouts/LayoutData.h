/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Per instance state of the layout classes, kept beside the objects
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <new>
#include "RosuiNavigate.h"

namespace DirectUI
{

/* Kinds of state a layout object can carry */
enum RosuiLayoutDataKind
{
    RosuiLayoutData_Border = 1,
    RosuiLayoutData_Fill,
    RosuiLayoutData_Flow,
    RosuiLayoutData_Grid,
    RosuiLayoutData_NineGrid,
    RosuiLayoutData_Row,
    RosuiLayoutData_Table,
};

/* The exported layout classes have no room for their state, so it lives in a table keyed by object */
class RosuiLayoutData
{
public:
    RosuiLayoutData(
        _In_ RosuiLayoutDataKind DataKind)
        : Kind(DataKind)
    {
    }

    virtual ~RosuiLayoutData()
    {
    }

    RosuiLayoutDataKind Kind;
};

RosuiLayoutData*
RosuiFindLayoutData(
    _In_ const Layout* Owner);

void
RosuiStoreLayoutData(
    _In_ const Layout* Owner,
    _In_ RosuiLayoutData* Data);

void
RosuiForgetLayoutData(
    _In_ const Layout* Owner);

/* Returns the owner's state, creating it on first use; subclasses built outside dui70 land here too */
template <class T>
T*
RosuiGetLayoutData(
    _In_ const Layout* Owner)
{
    RosuiLayoutData* Found = RosuiFindLayoutData(Owner);
    T* Data;

    if (Found && Found->Kind == T::DataKind)
        return static_cast<T*>(Found);

    Data = new (std::nothrow) T();
    if (Data)
        RosuiStoreLayoutData(Owner, Data);

    return Data;
}

inline
int
RosuiMin(
    _In_ int First,
    _In_ int Second)
{
    return (First < Second) ? First : Second;
}

inline
int
RosuiMax(
    _In_ int First,
    _In_ int Second)
{
    return (First > Second) ? First : Second;
}

/* Margin property of an element */
void
RosuiLayoutGetMargin(
    _In_ Element* Target,
    _Out_ RECT* Margin);

/* Even share of Total for slot Index out of Count slots; the remainder spreads over the slots */
int
RosuiLayoutShare(
    _In_ int Total,
    _In_ int Count,
    _In_ int Index);

} // namespace DirectUI
