/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Intrusive linked list declarations
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

class UILIB_API LinkedListNode
{
public:
    LinkedListNode& operator=(_In_ const LinkedListNode& Other);
};

class UILIB_API LinkedList
{
public:
    LinkedList();
    ~LinkedList();
    LinkedList& operator=(_In_ const LinkedList& Other);
    void Add(_In_ LinkedListNode* Node);
    void Remove(_In_ LinkedListNode* Node);
    LinkedListNode* RemoveTail();
};

} // namespace DirectUI
