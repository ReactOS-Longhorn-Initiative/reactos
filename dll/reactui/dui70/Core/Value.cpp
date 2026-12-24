/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Reference counted property values
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "precomp.h"
#include <new>
#include <strsafe.h>

#define ROSUI_PIXEL_ALPHA_MASK 0xFF000000

/* Encoded strings: memory protection works on 16 byte blocks, keyed to this process */
#define ROSUI_ENCODED_BLOCK_SIZE   16
#define ROSUI_ENCODED_SAME_PROCESS 0

/* Blend modes 2, 3, 6 and 7 load their bitmap as a DIB section */
#define ROSUI_DIB_BLEND_MODES ((1u << 2) | (1u << 3) | (1u << 6) | (1u << 7))

namespace DirectUI
{

Value::Value(
    _In_ ValueType Type)
{
    m_Type = (int)Type;
    m_WeakRef = 0;
    m_RefCount = 1;
    ZeroMemory(&m_Fill, sizeof(m_Fill));
    m_GraphicKind = ROSUI_GRAPHIC_KIND_ICON;
    m_GraphicMode = 0;
}

Value::Value(
    _In_ ValueType Type,
    _In_ int Number)
{
    m_Type = (int)Type;
    ZeroMemory(&m_Fill, sizeof(m_Fill));
    m_Int = Number;
    m_WeakRef = 0;
    m_RefCount = 1;
    m_GraphicKind = ROSUI_GRAPHIC_KIND_ICON;
    m_GraphicMode = 0;
}

void
Value::AddRef()
{
    if (m_RefCount != ROSUI_VALUE_STATIC_REFCOUNT)
        m_RefCount++;
}

Value*
WINAPI
Value::CreateAtom(
    _In_ unsigned short Atom)
{
    Value* NewValue = new Value(ValueType::Atom);
    if (!NewValue)
        return NULL;
    NewValue->m_Atom = Atom;
    NewValue->m_WeakRef = -1;
    return NewValue;
}

/* Uses the process local atom table, which StrToID searches with FindAtomW */
Value*
WINAPI
Value::CreateAtom(
    _In_opt_z_ const wchar_t* Name)
{
    if (!Name || !*Name)
        return NULL;

    ATOM Atom = AddAtomW(Name);
    if (!Atom)
        return NULL;

    Value* Result = CreateAtom(Atom);
    if (Result)
        Result->m_WeakRef = 0;
    else
        DeleteAtom(Atom);
    return Result;
}

Value*
WINAPI
Value::CreateBool(
    _In_ bool IsTrue)
{
    if (IsTrue)
        return GetBoolTrue();

    return GetBoolFalse();
}

Value*
WINAPI
Value::CreateColor(
    _In_ unsigned long Color)
{
    Value* NewValue = new Value(ValueType::Color);
    NewValue->m_Fill.dType = ROSUI_FILL_SOLID;
    NewValue->m_Fill.ref.cr = Color;
    return NewValue;
}

Value*
WINAPI
Value::CreateColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned char GradientType)
{
    Value* NewValue = new Value(ValueType::Color);
    NewValue->m_Fill.dType = GradientType;
    NewValue->m_Fill.ref.cr = Color0;
    NewValue->m_Fill.ref.cr2 = Color1;
    return NewValue;
}

Value*
WINAPI
Value::CreateColor(
    _In_ unsigned long Color0,
    _In_ unsigned long Color1,
    _In_ unsigned long Color2,
    _In_ unsigned char GradientType)
{
    Value* NewValue = new Value(ValueType::Color);
    NewValue->m_Fill.dType = GradientType;
    NewValue->m_Fill.ref.cr = Color0;
    NewValue->m_Fill.ref.cr2 = Color1;
    NewValue->m_Fill.ref.cr3 = Color2;
    return NewValue;
}

Value*
WINAPI
Value::CreateCursor(
    _In_opt_ HICON Cursor)
{
    Value* NewValue = new Value(ValueType::Cursor);
    NewValue->m_Icon = Cursor;
    return NewValue;
}

Value*
WINAPI
Value::CreateCursor(
    _In_opt_ const wchar_t* CursorName)
{
    return CreateCursor((HICON)LoadCursorFromFileW(CursorName));
}

Value*
WINAPI
Value::CreateDFCFill(
    _In_ unsigned int Type,
    _In_ unsigned int State)
{
    Value* NewValue = new Value(ValueType::Color);
    NewValue->m_Fill.dType = ROSUI_FILL_DFC;
    NewValue->m_Fill.fillDFC.uType = Type;
    NewValue->m_Fill.fillDFC.uState = State;
    return NewValue;
}

Value*
WINAPI
Value::CreateDTBFill(
    _In_opt_ const wchar_t* ClassName,
    _In_ int PartId,
    _In_ int StateId)
{
    wchar_t* ClassCopy = NULL;
    if (FAILED(StrDupW(ClassName, &ClassCopy)) || !ClassCopy)
        return NULL;

    Value* NewValue = new Value(ValueType::Color);
    NewValue->m_Fill.dType = ROSUI_FILL_DTB;
    NewValue->m_Fill.fillDTB.pszClassName = ClassCopy;
    NewValue->m_Fill.fillDTB.iPartId = PartId;
    NewValue->m_Fill.fillDTB.iStateId = StateId;
    return NewValue;
}

Value*
WINAPI
Value::CreateElementList(
    _In_opt_ DynamicArray<class Element*, 0>* List)
{
    Value* NewValue = new Value(ValueType::Ellist);
    NewValue->m_ElementList = List;
    return NewValue;
}

Value*
WINAPI
Value::CreateElementRef(
    _In_opt_ Element* Target)
{
    Value* NewValue = new Value(ValueType::Element);
    NewValue->m_Element = Target;
    return NewValue;
}

typedef BOOL (WINAPI* ROSUI_MEMORY_PROTECTOR)(LPVOID Data, DWORD Size, DWORD Flags);

/* Encrypts or decrypts in place with crypt32, which is only loaded once encoded text shows up */
static
bool
RosuiProtectMemory(
    _Inout_updates_bytes_(Size) void* Data,
    _In_ DWORD Size,
    _In_ bool IsEncrypt)
{
    static ROSUI_MEMORY_PROTECTOR s_Encrypt;
    static ROSUI_MEMORY_PROTECTOR s_Decrypt;

    if (!s_Encrypt || !s_Decrypt)
    {
        HMODULE Crypt32 = LoadLibraryW(L"crypt32.dll");
        if (!Crypt32)
            return false;

        s_Decrypt = (ROSUI_MEMORY_PROTECTOR)GetProcAddress(Crypt32, "CryptUnprotectMemory");
        s_Encrypt = (ROSUI_MEMORY_PROTECTOR)GetProcAddress(Crypt32, "CryptProtectMemory");
        if (!s_Encrypt || !s_Decrypt)
            return false;
    }

    if (IsEncrypt)
        return s_Encrypt(Data, Size, ROSUI_ENCODED_SAME_PROCESS) != FALSE;

    return s_Decrypt(Data, Size, ROSUI_ENCODED_SAME_PROCESS) != FALSE;
}

/* Wipes and frees an encoded text buffer */
static
void
RosuiFreeEncodedBuffer(
    _In_ _Post_invalid_ wchar_t* Buffer,
    _In_ SIZE_T Size)
{
    SecureZeroMemory(Buffer, Size);
    HeapFree(GetProcessHeap(), 0, Buffer);
}

/* The text is kept encrypted for this process; Value::GetEncodedString hands it back */
Value*
WINAPI
Value::CreateEncodedString(
    _In_opt_ const wchar_t* Encoded)
{
    if (!Encoded)
        return NULL;

    SIZE_T TextSize = (wcslen(Encoded) + 1) * sizeof(*Encoded);
    SIZE_T Size = (TextSize + ROSUI_ENCODED_BLOCK_SIZE - 1) & ~(SIZE_T)(ROSUI_ENCODED_BLOCK_SIZE - 1);
    wchar_t* Buffer = (wchar_t*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, Size);
    if (!Buffer)
        return NULL;

    memcpy(Buffer, Encoded, TextSize);
    if (!RosuiProtectMemory(Buffer, (DWORD)Size, true))
    {
        RosuiFreeEncodedBuffer(Buffer, Size);
        return NULL;
    }

    Value* NewValue = new Value(ValueType::EncodedString);
    NewValue->m_Encoded.Size = (UINT)Size;
    NewValue->m_Encoded.Buffer = Buffer;
    return NewValue;
}

long
Value::GetEncodedString(
    _Out_writes_z_(BufferLength) wchar_t* Buffer,
    _In_ unsigned int BufferLength)
{
    if (m_Type != (int)ValueType::EncodedString)
        return E_FAIL;

    SIZE_T Size = m_Encoded.Size;
    wchar_t* Plain = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, Size);
    if (!Plain)
        return E_OUTOFMEMORY;

    memcpy(Plain, m_Encoded.Buffer, Size);

    HRESULT hr = S_OK;
    if (!RosuiProtectMemory(Plain, (DWORD)Size, false))
        hr = HRESULT_FROM_WIN32(GetLastError());

    if (SUCCEEDED(hr))
        hr = StringCchCopyW(Buffer, BufferLength, Plain);

    RosuiFreeEncodedBuffer(Plain, Size);
    return hr;
}

Value*
WINAPI
Value::CreateExpression(
    _In_opt_ Expression* Expr)
{
    return NULL;
}

Value*
WINAPI
Value::CreateFill(
    _In_ const Fill& FillInfo)
{
    switch (FillInfo.dType)
    {
        case ROSUI_FILL_DFC:
            return CreateDFCFill(FillInfo.fillDFC.uType, FillInfo.fillDFC.uState);

        case ROSUI_FILL_DTB:
            return CreateDTBFill(FillInfo.fillDTB.pszClassName, FillInfo.fillDTB.iPartId,
                                 FillInfo.fillDTB.iStateId);

        default:
            return CreateColor(FillInfo.ref.cr, FillInfo.ref.cr2, FillInfo.ref.cr3, FillInfo.dType);
    }
}

/* GDI text rendered into a 32bpp DIB leaves alpha at 0, so AlphaBlend would draw nothing */
static bool
RosuiBitmapHasAlpha(
    _In_ HBITMAP Bitmap)
{
    BITMAP Info = {};
    if (!GetObjectW(Bitmap, sizeof(Info), &Info) || Info.bmBitsPixel != 32)
        return false;

    BITMAPINFO DibInfo = {};
    DibInfo.bmiHeader.biSize = sizeof(DibInfo.bmiHeader);
    DibInfo.bmiHeader.biWidth = Info.bmWidth;
    DibInfo.bmiHeader.biHeight = -Info.bmHeight;
    DibInfo.bmiHeader.biPlanes = 1;
    DibInfo.bmiHeader.biBitCount = 32;
    DibInfo.bmiHeader.biCompression = BI_RGB;

    int PixelCount = Info.bmWidth * Info.bmHeight;
    if (PixelCount <= 0)
        return false;

    DWORD* Pixels = new DWORD[PixelCount];
    HDC ScreenDc = GetDC(NULL);
    int LinesCopied = GetDIBits(ScreenDc, Bitmap, 0, Info.bmHeight, Pixels, &DibInfo,
                                DIB_RGB_COLORS);
    ReleaseDC(NULL, ScreenDc);

    bool HasAlpha = false;
    if (LinesCopied > 0)
    {
        for (int i = 0; i < PixelCount; i++)
        {
            if (Pixels[i] & ROSUI_PIXEL_ALPHA_MASK)
            {
                HasAlpha = true;
                break;
            }
        }
    }

    delete[] Pixels;
    return HasAlpha;
}

/* The bitmap is copied because callers delete their handle right after this call */
Value*
WINAPI
Value::CreateGraphic(
    _In_opt_ HBITMAP Bitmap,
    _In_ unsigned char BlendMode,
    _In_ unsigned int BlendValue,
    _In_ bool Flip,
    _In_ bool IsRTL,
    _In_ bool IsPremultiplied)
{
    if (!Bitmap)
        return NULL;

    HBITMAP OwnedBitmap = (HBITMAP)CopyImage(Bitmap, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    if (!OwnedBitmap)
        return NULL;

    Value* NewValue = new Value(ValueType::Graphic);
    NewValue->m_Bitmap = OwnedBitmap;
    NewValue->m_GraphicKind = ROSUI_GRAPHIC_KIND_BITMAP;

    /* The requested blend mode is ignored; it is picked from the pixel data instead */
    if (RosuiBitmapHasAlpha(OwnedBitmap))
        NewValue->m_GraphicMode = ROSUI_GRAPHIC_MODE_PER_PIXEL_ALPHA;
    else
        NewValue->m_GraphicMode = ROSUI_GRAPHIC_MODE_OPAQUE;

    return NewValue;
}

Value*
WINAPI
Value::CreateGraphic(
    _In_opt_ HENHMETAFILE MetaFile,
    _In_opt_ HENHMETAFILE AltMetaFile)
{
    return NULL;
}

Value*
WINAPI
Value::CreateGraphic(
    _In_opt_ HICON Icon,
    _In_ bool Flip,
    _In_ bool IsRTL,
    _In_ bool IsShared)
{
    Value* NewValue = new Value(ValueType::Graphic);
    NewValue->m_Icon = Icon;
    NewValue->m_GraphicKind = ROSUI_GRAPHIC_KIND_ICON;
    NewValue->m_WeakRef = IsShared ? -1 : 0;
    return NewValue;
}

HICON
Value::GetIcon()
{
    if (m_GraphicKind != ROSUI_GRAPHIC_KIND_ICON)
        return NULL;

    return m_Icon;
}

HBITMAP
Value::GetBitmap()
{
    if (m_GraphicKind != ROSUI_GRAPHIC_KIND_BITMAP)
        return NULL;

    return m_Bitmap;
}

BYTE
Value::GetGraphicKind()
{
    return m_GraphicKind;
}

BYTE
Value::GetGraphicMode()
{
    return m_GraphicMode;
}

Value*
WINAPI
Value::CreateGraphic(
    _In_opt_ const wchar_t* BitmapName,
    _In_ unsigned char BlendMode,
    _In_ unsigned int BlendValue,
    _In_ unsigned short Width,
    _In_ unsigned short Height,
    _In_opt_ HINSTANCE Module,
    _In_ bool Flip,
    _In_ bool IsRTL)
{
    if (!BitmapName)
        return NULL;

    /* Without a module the name is a file path; the alpha modes want a DIB section */
    UINT LoadFlags = Module ? 0 : LR_LOADFROMFILE;
    if (BlendMode < 32 && (ROSUI_DIB_BLEND_MODES & (1u << BlendMode)))
        LoadFlags |= LR_CREATEDIBSECTION;

    HBITMAP Bitmap = (HBITMAP)LoadImageW(Module, BitmapName, IMAGE_BITMAP, Width, Height, LoadFlags);
    if (!Bitmap)
        return NULL;

    /* The bitmap value keeps its own copy */
    Value* NewValue = CreateGraphic(Bitmap, BlendMode, BlendValue, Flip, IsRTL, false);
    DeleteObject(Bitmap);
    return NewValue;
}

Value*
WINAPI
Value::CreateGraphic(
    _In_opt_ const wchar_t* IconName,
    _In_ unsigned short Width,
    _In_ unsigned short Height,
    _In_opt_ HINSTANCE Module,
    _In_ bool Flip,
    _In_ bool IsRTL)
{
    if (!IconName)
        return NULL;

    HICON Icon = (HICON)LoadImageW(Module, IconName, IMAGE_ICON, Width, Height,
                                   Module ? 0 : LR_LOADFROMFILE);
    if (!Icon)
        return NULL;

    return CreateGraphic(Icon, Flip, IsRTL, false);
}

Value*
WINAPI
Value::CreateInt(
    _In_ int Number)
{
    Value* NewValue = new Value(ValueType::Int);
    NewValue->m_Int = Number;
    return NewValue;
}

/* Relative pixels are scaled at parse time, so the scale flag is accepted but unused */
Value*
WINAPI
Value::CreateInt(
    _In_ int Number,
    _In_ DynamicScaleValue Scale)
{
    return CreateInt(Number);
}

Value*
WINAPI
Value::CreateLayout(
    _In_opt_ Layout* LayoutObject)
{
    Value* NewValue = new Value(ValueType::Layout);
    NewValue->m_Layout = LayoutObject;
    return NewValue;
}

Value*
WINAPI
Value::CreatePoint(
    _In_ int X,
    _In_ int Y)
{
    Value* NewValue = new Value(ValueType::Point);
    NewValue->m_Point.x = X;
    NewValue->m_Point.y = Y;
    return NewValue;
}

Value*
WINAPI
Value::CreatePoint(
    _In_ int X,
    _In_ int Y,
    _In_ DynamicScaleValue Scale)
{
    return CreatePoint(X, Y);
}

Value*
WINAPI
Value::CreateRect(
    _In_ int Left,
    _In_ int Top,
    _In_ int Right,
    _In_ int Bottom)
{
    Value* NewValue = new Value(ValueType::Rect);
    NewValue->m_Rect.left = Left;
    NewValue->m_Rect.right = Right;
    NewValue->m_Rect.top = Top;
    NewValue->m_Rect.bottom = Bottom;
    return NewValue;
}

Value*
WINAPI
Value::CreateRect(
    _In_ int Left,
    _In_ int Top,
    _In_ int Right,
    _In_ int Bottom,
    _In_ DynamicScaleValue Scale)
{
    return CreateRect(Left, Top, Right, Bottom);
}

Value*
WINAPI
Value::CreateSize(
    _In_ int Width,
    _In_ int Height)
{
    Value* NewValue = new Value(ValueType::Size);
    NewValue->m_Size.cx = Width;
    NewValue->m_Size.cy = Height;
    return NewValue;
}

Value*
WINAPI
Value::CreateSize(
    _In_ int Width,
    _In_ int Height,
    _In_ DynamicScaleValue Scale)
{
    return CreateSize(Width, Height);
}

Value*
WINAPI
Value::CreateString(
    _In_opt_ const wchar_t* String,
    _In_opt_ HINSTANCE Module)
{
    if (!String && !Module)
        return NULL;
    const wchar_t* Source = String;
    int Length = 0;

    /* With a module, String is a string table ID; a missing entry gives an empty string */
    if (Module)
    {
        Length = LoadStringW(Module, LOWORD((UINT_PTR)String), (LPWSTR)&Source, 0);
        if (Length <= 0)
        {
            Source = L"";
            Length = 0;
        }
    }
    else if (Source)
    {
        Length = lstrlenW(Source);
    }

    Value* NewValue = new Value(ValueType::String);
    if (!NewValue)
        return NULL;

    wchar_t* Copy = new (std::nothrow) wchar_t[(SIZE_T)Length + 1];
    if (!Copy)
    {
        delete NewValue;
        return NULL;
    }

    memcpy(Copy, Source, (SIZE_T)Length * sizeof(*Copy));
    Copy[Length] = L'\0';
    NewValue->m_String = Copy;
    return NewValue;
}

/* Distinct values can wrap the same sheet, including sheets supplied by the caller. */
static std::map<StyleSheet*, UINT> s_SheetReferences;

static
void
RosuiReleaseSheet(
    _In_ StyleSheet* Sheet)
{
    {
        CritSecLock Lock(Element::GetFactoryLock());
        auto Entry = s_SheetReferences.find(Sheet);
        Entry->second -= 1;
        if (Entry->second)
            return;
        s_SheetReferences.erase(Entry);
    }
    Sheet->Destroy();
}

Value*
WINAPI
Value::CreateStyleSheet(
    _In_opt_ StyleSheet* Sheet)
{
    Value* NewValue = new Value(ValueType::Sheet);
    if (!NewValue)
        return NULL;

    if (Sheet)
    {
        Sheet->MakeImmutable();
        CritSecLock Lock(Element::GetFactoryLock());
        ++s_SheetReferences[Sheet];
    }

    NewValue->m_Sheet = Sheet;
    return NewValue;
}

bool
Value::GetBool()
{
    return m_Bool;
}

Cursor*
Value::GetCursor()
{
    return NULL;
}

Element*
Value::GetElement()
{
    return NULL;
}

DynamicArray<class Element*, 0>*
Value::GetElementList()
{
    return (m_Type == (int)ValueType::Ellist) ? m_ElementList : NULL;
}

Expression*
Value::GetExpression()
{
    return NULL;
}

const Fill*
Value::GetFill()
{
    return (m_Type == (int)ValueType::Color) ? &m_Fill : NULL;
}

Graphic*
Value::GetGraphic()
{
    return NULL;
}

void*
Value::GetImage(
    _In_ bool GetRTL)
{
    return NULL;
}

int
Value::GetInt()
{
    return m_Int;
}

Layout*
Value::GetLayout()
{
    return m_Layout;
}

POINT const*
Value::GetPoint()
{
    return &m_Point;
}

RECT const*
Value::GetRect()
{
    return &m_Rect;
}

int
Value::GetRefCount() const
{
    return m_RefCount;
}

SIZE const*
Value::GetSize()
{
    return &m_Size;
}

const wchar_t*
Value::GetString()
{
    return m_String;
}

StyleSheet*
Value::GetStyleSheet()
{
    return m_Sheet;
}

int
Value::GetType() const
{
    return m_Type;
}

unsigned short
Value::GetAtom()
{
    return m_Atom;
}

Value*
WINAPI
Value::GetAtomZero()
{
    static RosuiStaticValue AtomZero(ValueType::Atom);
    return &AtomZero;
}

Value*
WINAPI
Value::GetBoolFalse()
{
    static RosuiStaticValue BoolFalse(ValueType::Bool, FALSE);
    return &BoolFalse;
}

Value*
WINAPI
Value::GetBoolTrue()
{
    static RosuiStaticValue BoolTrue(ValueType::Bool, TRUE);
    return &BoolTrue;
}

Value*
WINAPI
Value::GetColorTrans()
{
    static RosuiStaticValue ColorTransparent(ValueType::Color, 2);
    return &ColorTransparent;
}

Value*
WINAPI
Value::GetCursorNull()
{
    static RosuiStaticValue CursorNull(ValueType::Cursor, 0);
    return &CursorNull;
}

Value*
WINAPI
Value::GetElListNull()
{
    static RosuiStaticValue ElementListNull(ValueType::Ellist, 0);
    return &ElementListNull;
}

Value*
WINAPI
Value::GetElementNull()
{
    static RosuiStaticValue ElementNull(ValueType::Element, 0);
    return &ElementNull;
}

Value*
WINAPI
Value::GetExprNull()
{
    static RosuiStaticValue ExpressionNull(ValueType::Expr, 0);
    return &ExpressionNull;
}

Value*
WINAPI
Value::GetIntMinusOne()
{
    static RosuiStaticValue IntMinusOne(ValueType::Int, -1);
    return &IntMinusOne;
}

Value*
WINAPI
Value::GetIntZero()
{
    static RosuiStaticValue IntZero(ValueType::Int, 0);
    return &IntZero;
}

Value*
WINAPI
Value::GetLayoutNull()
{
    static RosuiStaticValue LayoutNull(ValueType::Layout, 0);
    return &LayoutNull;
}

Value*
WINAPI
Value::GetNull()
{
    static RosuiStaticValue NullValue(ValueType::Null, 0);
    return &NullValue;
}

Value*
WINAPI
Value::GetPointZero()
{
    static RosuiStaticValue PointZero(ValueType::Point, 0);
    return &PointZero;
}

Value*
WINAPI
Value::GetRectZero()
{
    static RosuiStaticValue RectZero(ValueType::Rect, 0);
    return &RectZero;
}

Value*
WINAPI
Value::GetSheetNull()
{
    static RosuiStaticValue SheetNull(ValueType::Sheet, 0);
    return &SheetNull;
}

Value*
WINAPI
Value::GetSizeZero()
{
    static RosuiStaticValue SizeZero(ValueType::Size, 0);
    return &SizeZero;
}

Value*
WINAPI
Value::GetStringNull()
{
    static RosuiStaticValue StringNull(ValueType::String, 0);
    return &StringNull;
}

Value*
WINAPI
Value::GetUnavailable()
{
    static RosuiStaticValue Unavailable(ValueType::Unavailable);
    return &Unavailable;
}

Value*
WINAPI
Value::GetUnset()
{
    static RosuiStaticValue Unset(ValueType::Unset);
    return &Unset;
}

/* Two fills match when their kind and the fields that kind uses match */
static
bool
RosuiFillIsEqual(
    _In_ const Fill& First,
    _In_ const Fill& Second)
{
    if (First.dType != Second.dType)
        return false;

    switch (First.dType)
    {
        case ROSUI_FILL_TRIHGRADIENT:
        case ROSUI_FILL_TRIVGRADIENT:
            if (First.ref.cr3 != Second.ref.cr3)
                return false;
            break;

        case ROSUI_FILL_DFC:
            return First.fillDFC.uType == Second.fillDFC.uType &&
                   First.fillDFC.uState == Second.fillDFC.uState;

        case ROSUI_FILL_DTB:
            if (First.fillDTB.iPartId != Second.fillDTB.iPartId ||
                First.fillDTB.iStateId != Second.fillDTB.iStateId)
            {
                return false;
            }
            if (!First.fillDTB.pszClassName || !Second.fillDTB.pszClassName)
                return First.fillDTB.pszClassName == Second.fillDTB.pszClassName;
            return wcscmp(First.fillDTB.pszClassName, Second.fillDTB.pszClassName) == 0;
    }

    return First.ref.cr == Second.ref.cr && First.ref.cr2 == Second.ref.cr2;
}

bool
Value::IsEqual(
    _In_opt_ Value* Other)
{
    if (Other == this)
        return true;

    if (!Other || m_Type != Other->m_Type)
        return false;

    switch ((ValueType)m_Type)
    {
        case ValueType::Int:
            return m_Int == Other->m_Int;

        case ValueType::Bool:
            return !m_Bool == !Other->m_Bool;

        case ValueType::Element:
            return m_Element == Other->m_Element;

        case ValueType::Layout:
            return m_Layout == Other->m_Layout;

        case ValueType::Sheet:
            return m_Sheet == Other->m_Sheet;

        case ValueType::Ellist:
            if (!m_ElementList)
                return !Other->m_ElementList;
            return m_ElementList->IsEqual(Other->m_ElementList);

        case ValueType::String:
            if (!m_String)
                return !Other->m_String;
            if (!Other->m_String)
                return false;
            return wcscmp(m_String, Other->m_String) == 0;

        case ValueType::Point:
            return m_Point.x == Other->m_Point.x && m_Point.y == Other->m_Point.y;

        case ValueType::Size:
            return m_Size.cx == Other->m_Size.cx && m_Size.cy == Other->m_Size.cy;

        case ValueType::Rect:
            return EqualRect(&m_Rect, &Other->m_Rect) != FALSE;

        case ValueType::Color:
            return RosuiFillIsEqual(m_Fill, Other->m_Fill);

        case ValueType::Graphic:
            return m_Icon == Other->m_Icon &&
                   m_GraphicKind == Other->m_GraphicKind &&
                   m_GraphicMode == Other->m_GraphicMode;

        case ValueType::Expr:
        case ValueType::Cursor:
            return m_Icon == Other->m_Icon;

        case ValueType::Atom:
            return m_Atom == Other->m_Atom;

        /* Encrypted text is never compared */
        case ValueType::EncodedString:
            return false;

        default:
            return true;
    }
}

void
Value::Release()
{
    if (m_RefCount == ROSUI_VALUE_STATIC_REFCOUNT)
        return;

    m_RefCount -= 1;
    if (m_RefCount == 0)
        _ZeroRelease();
}

wchar_t*
Value::ToString(
    _Out_writes_opt_(BufferLength) wchar_t* Buffer,
    _In_ unsigned int BufferLength) const
{
    return NULL;
}

void
Value::_ZeroRelease()
{
    switch ((ValueType)m_Type)
    {
        case ValueType::String:
            delete[] m_String;
            break;
        case ValueType::EncodedString:
            RosuiFreeEncodedBuffer(m_Encoded.Buffer, m_Encoded.Size);
            break;
        case ValueType::Color:
            if (m_Fill.dType == ROSUI_FILL_DTB)
                delete[] m_Fill.fillDTB.pszClassName;
            break;
        case ValueType::Atom:
            if (!m_WeakRef && m_Atom)
                DeleteAtom(m_Atom);
            break;
        case ValueType::Graphic:
            if (m_GraphicKind == ROSUI_GRAPHIC_KIND_BITMAP)
                DeleteObject(m_Bitmap);
            else if (!m_WeakRef && m_Icon)
                DestroyIcon(m_Icon);
            break;
        case ValueType::Sheet:
            if (m_Sheet)
                RosuiReleaseSheet(m_Sheet);
            break;
        case ValueType::Layout:
            if (m_Layout)
                m_Layout->Destroy();
            break;
        case ValueType::Ellist:
            if (m_ElementList)
                m_ElementList->Destroy();
            break;
        default:
            break;
    }
    delete this;
}

long
WINAPI
Value::StrDupW(
    _In_opt_ const wchar_t* Source,
    _Outptr_ wchar_t** Result)
{
    *Result = NULL;
    if (!Source)
        return E_INVALIDARG;

    size_t Length = wcslen(Source) + 1;
    *Result = new (std::nothrow) wchar_t[Length];
    if (!*Result)
        return E_OUTOFMEMORY;

    memcpy(*Result, Source, Length * sizeof(wchar_t));
    return S_OK;
}

} // namespace DirectUI
