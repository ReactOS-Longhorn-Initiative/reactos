/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Process heap helpers and the growable array templates
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

#include <windows.h>
#include <intsafe.h>
#include <new>
#include <stdlib.h>
#include <string.h>

namespace DirectUI
{

inline
void*
WINAPI
HAlloc(
    _In_ SIZE_T Size)
{
    return HeapAlloc(GetProcessHeap(), 0, Size);
}

inline
void*
WINAPI
HAllocAndZero(
    _In_ SIZE_T Size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
}

inline
void*
WINAPI
HReAlloc(
    _In_ void* Block,
    _In_ SIZE_T Size)
{
    return HeapReAlloc(GetProcessHeap(), 0, Block, Size);
}

inline
void
WINAPI
HFree(
    _In_opt_ void* Block)
{
    HeapFree(GetProcessHeap(), 0, Block);
}

/* The accessibility allocators are separate entry points in Windows; they share the heap */
inline
void*
WINAPI
AccHAllocAndZero(
    _In_ SIZE_T Size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
}

/* Objects come from zeroed process heap blocks, so members the constructor skips read as 0 */
template <class T>
T*
WINAPI
HNew()
{
    void* Block = HAllocAndZero(sizeof(T));

    if (!Block)
        return NULL;

    return new (Block) T;
}

template <class T>
T*
WINAPI
HNewAndZero()
{
    void* Block = HAllocAndZero(sizeof(T));

    if (!Block)
        return NULL;

    return new (Block) T;
}

template <class T>
void
WINAPI
HDelete(
    _In_ T* Object)
{
    Object->~T();
    HFree(Object);
}

template <class T>
T*
WINAPI
AccHNew()
{
    void* Block = AccHAllocAndZero(sizeof(T));

    if (!Block)
        return NULL;

    return new (Block) T;
}

template <class T>
void
WINAPI
AccHDelete(
    _In_ T* Object)
{
    Object->~T();
    HFree(Object);
}

/* Heap buffers double their capacity, or grow to the requested size when that is larger */
template <class T>
class DoubleAllocationPolicy
{
public:
    struct HeapT
    {
        T* _pData;
        UINT _uCapacity;
    };

    static
    UINT
    WINAPI
    NewCapacity(
        _In_ const HeapT& Heap,
        _In_ UINT MinCapacity)
    {
        UINT Capacity;

        if (FAILED(ULongLongToUInt(2ULL * Heap._uCapacity, &Capacity)) || Capacity < MinCapacity)
            Capacity = MinCapacity;

        return Capacity;
    }
};

/*
 * Array that keeps up to InplaceCount items (or as many as fit in the heap descriptor) inside
 * the object and moves to the process heap past that.
 */
template <class T, class AllocationPolicy, int InplaceCount, int Reserved>
class DynamicArrayBase
{
public:
    enum
    {
        c_uMaxSize = 0x0FFFFFFF,
        c_uInplaceCapacity = (sizeof(typename AllocationPolicy::HeapT) / sizeof(T) >
                              (UINT)InplaceCount)
                                 ? sizeof(typename AllocationPolicy::HeapT) / sizeof(T)
                                 : InplaceCount
    };

    HRESULT
    Initialize(
        _In_ UINT Capacity,
        _In_ bool IsZeroData)
    {
        _uSize = 0;
        _fHeapBuffer = 0;
        _fZeroData = IsZeroData;
        _fImmutable = 0;
        _Heap._pData = NULL;
        _Heap._uCapacity = 0;

        if (Capacity > c_uMaxSize)
            return E_INVALIDARG;

        if (Capacity <= c_uInplaceCapacity)
            return S_OK;

        return SwitchToHeap(Capacity);
    }

    void
    Release()
    {
        BufferMgr().Release(this);
        _uSize = 0;
        _fHeapBuffer = 0;
    }

    UINT GetSize() const
    {
        return _uSize;
    }

    UINT GetCapacity() const
    {
        return BufferMgr().GetCapacity(this);
    }

    bool IsZeroData() const
    {
        return _fZeroData != 0;
    }

    T*
    GetItemPtr(
        _In_ UINT Index)
    {
        return &GetData()[Index];
    }

    const T*
    GetItemPtr(
        _In_ UINT Index) const
    {
        return &GetData()[Index];
    }

    T
    GetItem(
        _In_ UINT Index) const
    {
        return GetData()[Index];
    }

    void
    SetItem(
        _In_ UINT Index,
        _In_ T Item)
    {
        GetData()[Index] = Item;
    }

    HRESULT
    SizeIncrement(
        _In_ UINT Size,
        _Out_ UINT* NewSize)
    {
        UINT Next = Size + 1;

        if (Next < Size || Next > c_uMaxSize)
        {
            *NewSize = (UINT)-1;
            return INTSAFE_E_ARITHMETIC_OVERFLOW;
        }

        *NewSize = Next;
        return S_OK;
    }

    HRESULT
    Reserve(
        _In_ UINT MinCapacity)
    {
        if (!_fHeapBuffer)
        {
            if (MinCapacity <= c_uInplaceCapacity)
                return S_OK;

            return SwitchToHeap(MinCapacity);
        }

        return BufferMgr().Reserve(this, MinCapacity);
    }

    HRESULT
    InsertPtr(
        _In_ UINT Index,
        _Outptr_ T** Slot)
    {
        UINT NewSize;
        T* Insert;
        HRESULT hr;

        hr = SizeIncrement(_uSize, &NewSize);
        if (FAILED(hr))
            return hr;

        if (!_fHeapBuffer && _uSize == c_uInplaceCapacity)
        {
            hr = SwitchToHeap(NewSize);
            if (FAILED(hr))
                return hr;
        }

        hr = BufferMgr().InsertPtr(this, Index, NewSize, &Insert);
        if (FAILED(hr))
            return hr;

        memmove(Insert + 1, Insert, sizeof(T) * (_uSize - Index));
        _uSize = NewSize;

        if (_fZeroData)
            memset(Insert, 0, sizeof(T));

        *Slot = Insert;
        return S_OK;
    }

    HRESULT
    Insert(
        _In_ UINT Index,
        _In_ T Item)
    {
        T* Slot;
        HRESULT hr = InsertPtr(Index, &Slot);

        if (SUCCEEDED(hr))
            *Slot = Item;

        return hr;
    }

    HRESULT
    Add(
        _In_ T Item)
    {
        return Insert(_uSize, Item);
    }

    void
    Remove(
        _In_ UINT Index,
        _In_ UINT Count)
    {
        T* Data = GetData();
        UINT After = _uSize - Index - Count;

        if (After)
            memmove(&Data[Index], &Data[Index + Count], sizeof(T) * After);

        _uSize -= Count;
    }

    void
    Remove(
        _In_ UINT Index)
    {
        Remove(Index, 1);
    }

    void Reset()
    {
        _uSize = 0;
    }

    int
    GetIndexOf(
        _In_ T Item) const
    {
        const T* Data = GetData();
        UINT i;

        for (i = 0; i < _uSize; i++)
        {
            if (Data[i] == Item)
                return (int)i;
        }

        return -1;
    }

    bool
    Find(
        _In_ const T& Item,
        _Out_opt_ UINT* Found) const
    {
        const T* Data = GetData();
        UINT i;

        if (Found)
            *Found = (UINT)-1;

        for (i = 0; i < _uSize; i++)
        {
            if (Data[i] == Item)
            {
                if (Found)
                    *Found = i;
                return true;
            }
        }

        return false;
    }

    void
    Sort(
        _In_ int (__cdecl* Compare)(const void*, const void*))
    {
        if (_uSize)
            qsort(GetData(), _uSize, sizeof(T), Compare);
    }

    bool
    IsEqual(
        _In_opt_ const DynamicArrayBase* Other) const
    {
        if (!Other || _uSize != Other->_uSize)
            return false;

        return !memcmp(GetData(), Other->GetData(), sizeof(T) * _uSize);
    }

protected:
    class CBufferMgr
    {
    public:
        virtual void Release(_In_ DynamicArrayBase* Array) = 0;
        virtual HRESULT Reserve(_In_ DynamicArrayBase* Array, _In_ UINT MinCapacity) = 0;
        virtual HRESULT InsertPtr(_In_ DynamicArrayBase* Array, _In_ UINT Index,
                                  _In_ UINT NewSize, _Outptr_ T** Slot) = 0;
        virtual UINT GetCapacity(_In_ const DynamicArrayBase* Array) const = 0;
    };

    class CHeapBuffer : public CBufferMgr
    {
    public:
        virtual void
        Release(
            _In_ DynamicArrayBase* Array)
        {
            if (Array->_Heap._pData)
            {
                HFree(Array->_Heap._pData);
                Array->_Heap._pData = NULL;
            }

            Array->_Heap._uCapacity = 0;
        }

        virtual HRESULT
        Reserve(
            _In_ DynamicArrayBase* Array,
            _In_ UINT MinCapacity)
        {
            UINT Capacity;
            UINT Size;
            T* Data;
            HRESULT hr = S_OK;

            if (MinCapacity <= Array->_Heap._uCapacity)
                return S_OK;

            Capacity = AllocationPolicy::NewCapacity(Array->_Heap, MinCapacity);
            hr = ULongLongToUInt((ULONGLONG)sizeof(T) * Capacity, &Size);
            if (SUCCEEDED(hr))
            {
                if (Array->_Heap._pData)
                    Data = (T*)HReAlloc(Array->_Heap._pData, Size);
                else
                    Data = (T*)HAlloc(Size);

                if (!Data)
                    return E_OUTOFMEMORY;

                Array->_Heap._pData = Data;
            }

            Array->_Heap._uCapacity = Capacity;
            return hr;
        }

        virtual HRESULT
        InsertPtr(
            _In_ DynamicArrayBase* Array,
            _In_ UINT Index,
            _In_ UINT NewSize,
            _Outptr_ T** Slot)
        {
            HRESULT hr = Reserve(Array, NewSize);

            if (SUCCEEDED(hr))
                *Slot = &Array->_Heap._pData[Index];

            return hr;
        }

        virtual UINT
        GetCapacity(
            _In_ const DynamicArrayBase* Array) const
        {
            return Array->_Heap._uCapacity;
        }
    };

    class CInplaceBuffer : public CBufferMgr
    {
    public:
        virtual void
        Release(
            _In_ DynamicArrayBase* Array)
        {
        }

        virtual HRESULT
        Reserve(
            _In_ DynamicArrayBase* Array,
            _In_ UINT MinCapacity)
        {
            return (MinCapacity <= c_uInplaceCapacity) ? S_OK : E_OUTOFMEMORY;
        }

        virtual HRESULT
        InsertPtr(
            _In_ DynamicArrayBase* Array,
            _In_ UINT Index,
            _In_ UINT NewSize,
            _Outptr_ T** Slot)
        {
            *Slot = &Array->_Inplace[Index];
            return S_OK;
        }

        virtual UINT
        GetCapacity(
            _In_ const DynamicArrayBase* Array) const
        {
            return c_uInplaceCapacity;
        }
    };

    T* GetData()
    {
        return _fHeapBuffer ? _Heap._pData : _Inplace;
    }

    const T* GetData() const
    {
        return _fHeapBuffer ? _Heap._pData : _Inplace;
    }

private:
    CBufferMgr& BufferMgr() const
    {
        if (_fHeapBuffer)
        {
            static CHeapBuffer HeapBuffer;
            return HeapBuffer;
        }

        static CInplaceBuffer InplaceBuffer;
        return InplaceBuffer;
    }

    HRESULT
    SwitchToHeap(
        _In_ UINT Capacity)
    {
        UINT Size;
        T* Data;
        HRESULT hr;

        hr = ULongLongToUInt((ULONGLONG)sizeof(T) * Capacity, &Size);
        if (FAILED(hr))
            return hr;

        Data = (T*)HAlloc(Size);
        if (!Data)
            return E_OUTOFMEMORY;

        memcpy(Data, GetData(), sizeof(T) * _uSize);
        _fHeapBuffer = 1;
        _Heap._pData = Data;
        _Heap._uCapacity = Capacity;
        return S_OK;
    }

protected:
    UINT _uSize : 28;
    UINT _fHeapBuffer : 1;
    UINT _fZeroData : 1;
    UINT _fImmutable : 1;
    union
    {
        typename AllocationPolicy::HeapT _Heap;
        T _Inplace[c_uInplaceCapacity];
    };
};

template <class T, int Reserved>
class DynamicArray : public DynamicArrayBase<T, DoubleAllocationPolicy<T>, 1, 0>
{
public:
    static
    HRESULT
    WINAPI
    Create(
        _In_ UINT Capacity,
        _In_ bool IsZeroData,
        _Outptr_ DynamicArray** Result)
    {
        DynamicArray* Array;
        HRESULT hr;

        *Result = NULL;

        Array = (DynamicArray*)HAllocAndZero(sizeof(DynamicArray));
        if (!Array)
            return E_OUTOFMEMORY;

        hr = Array->Initialize(Capacity, IsZeroData);
        if (FAILED(hr))
        {
            Array->Release();
            HFree(Array);
            return hr;
        }

        *Result = Array;
        return S_OK;
    }

    void Destroy()
    {
        this->Release();
        HFree(this);
    }
};

template <class T>
class UiaArray : public DynamicArray<T, 0>
{
public:
    UiaArray()
    {
        this->Initialize(0, false);
    }

    bool
    FindRemove(
        _In_ T Item)
    {
        int Index = this->GetIndexOf(Item);

        if (Index < 0)
            return false;

        this->Remove((UINT)Index, 1);
        return true;
    }
};

/* Holds interface pointers and releases each of them when it goes away */
template <class T>
class AutoReleaseArray : public UiaArray<T>
{
public:
    ~AutoReleaseArray()
    {
        UINT i;

        for (i = 0; i < this->GetSize(); i++)
            (*this->GetItemPtr(i))->Release();

        this->Release();
    }
};

} // namespace DirectUI
