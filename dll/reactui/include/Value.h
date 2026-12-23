/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Reference counted property values
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/* Graphic value kinds returned by Value::GetGraphicKind */
#define ROSUI_GRAPHIC_KIND_ICON   0
#define ROSUI_GRAPHIC_KIND_BITMAP 1

/* Blend modes returned by Value::GetGraphicMode for bitmaps */
#define ROSUI_GRAPHIC_MODE_OPAQUE          2
#define ROSUI_GRAPHIC_MODE_PER_PIXEL_ALPHA 7

/*
 * Win11 dui70 added this to several Value factories. It marks values in relative
 * pixels that rescale with DPI. Global scope for ABI parity.
 */
enum DynamicScaleValue
{
    DynamicScaleValue_None = 0,
    DynamicScaleValue_RelativePixels = 1,
};

/* Fill::dType */
#define ROSUI_FILL_HGRADIENT    0
#define ROSUI_FILL_VGRADIENT    1
#define ROSUI_FILL_SOLID        2
#define ROSUI_FILL_TRIHGRADIENT 3
#define ROSUI_FILL_TRIVGRADIENT 4
#define ROSUI_FILL_DFC          5
#define ROSUI_FILL_DTB          6

/* Int color values at or above this are system colors (GetSysColor index added) */
#define ROSUI_SYSCOLOR_BASE 10000

namespace DirectUI
{

struct Fill
{
    BYTE dType;
    union
    {
        struct
        {
            COLORREF cr;
            COLORREF cr2;
            COLORREF cr3;
        } ref;
        struct
        {
            UINT uType;
            UINT uState;
        } fillDFC;
        struct
        {
            wchar_t* pszClassName;
            int iPartId;
            int iStateId;
        } fillDTB;
    };
};

enum class ValueType : int
{
    Unavailable = -2,
    Unset = -1,
    Null = 0,
    Int = 1,
    Bool = 2,
    Element = 3,
    Ellist = 4,
    String = 5,
    Point = 6,
    Size = 7,
    Rect = 8,
    Color = 9,
    Layout = 10,
    Graphic = 11,
    Sheet = 12,
    Expr = 13,
    Atom = 14,
    Cursor = 15,
    EncodedString = 16,
    Float = 18,
    DblList = 19,
};

class UILIB_API Value
{
public:
    inline Value(_In_ ValueType Type);
    inline Value(_In_ ValueType Type, _In_ int Number);
    inline Value(_In_ int Id)
    {
        m_Type = (int)ValueType::Null;
        m_WeakRef = 0;
        m_RefCount = 1;
        m_Int = Id;
        m_GraphicKind = ROSUI_GRAPHIC_KIND_ICON;
        m_GraphicMode = 0;
    }
    void AddRef();

    static Value* WINAPI CreateAtom(_In_ unsigned short Atom);
    static Value* WINAPI CreateAtom(_In_opt_z_ const wchar_t* Name);
    static Value* WINAPI CreateBool(_In_ bool IsTrue);
    static Value* WINAPI CreateColor(_In_ unsigned long Color);
    static Value* WINAPI CreateColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                                     _In_ unsigned char GradientType);
    static Value* WINAPI CreateColor(_In_ unsigned long Color0, _In_ unsigned long Color1,
                                     _In_ unsigned long Color2, _In_ unsigned char GradientType);
    static Value* WINAPI CreateCursor(_In_opt_ HICON Cursor);
    static Value* WINAPI CreateCursor(_In_opt_ const wchar_t* CursorName);
    static Value* WINAPI CreateDFCFill(_In_ unsigned int Type, _In_ unsigned int State);
    static Value* WINAPI CreateDTBFill(_In_opt_ const wchar_t* ClassName, _In_ int PartId,
                                       _In_ int StateId);
    static Value* WINAPI CreateElementList(_In_opt_ DynamicArray<class Element*, 0>* List);
    static Value* WINAPI CreateElementRef(_In_opt_ class Element* Target);
    static Value* WINAPI CreateEncodedString(_In_opt_ const wchar_t* Encoded);
    static Value* WINAPI CreateExpression(_In_opt_ Expression* Expr);
    static Value* WINAPI CreateFill(_In_ const struct Fill& FillInfo);
    static Value* WINAPI CreateGraphic(_In_opt_ HBITMAP Bitmap, _In_ unsigned char BlendMode,
                                       _In_ unsigned int BlendValue, _In_ bool Flip,
                                       _In_ bool IsRTL, _In_ bool IsPremultiplied);
    static Value* WINAPI CreateGraphic(_In_opt_ HENHMETAFILE MetaFile,
                                       _In_opt_ HENHMETAFILE AltMetaFile);
    static Value* WINAPI CreateGraphic(_In_opt_ HICON Icon, _In_ bool Flip, _In_ bool IsRTL,
                                       _In_ bool IsShared);
    static Value* WINAPI CreateGraphic(_In_opt_ const wchar_t* BitmapName,
                                       _In_ unsigned char BlendMode, _In_ unsigned int BlendValue,
                                       _In_ unsigned short Width, _In_ unsigned short Height,
                                       _In_opt_ HINSTANCE Module, _In_ bool Flip, _In_ bool IsRTL);
    static Value* WINAPI CreateGraphic(_In_opt_ const wchar_t* IconName,
                                       _In_ unsigned short Width, _In_ unsigned short Height,
                                       _In_opt_ HINSTANCE Module, _In_ bool Flip, _In_ bool IsRTL);
    static Value* WINAPI CreateInt(_In_ int Number);
    static Value* WINAPI CreateInt(_In_ int Number, _In_ DynamicScaleValue Scale);
    static Value* WINAPI CreateLayout(_In_opt_ class Layout* LayoutObject);
    static Value* WINAPI CreatePoint(_In_ int X, _In_ int Y);
    static Value* WINAPI CreatePoint(_In_ int X, _In_ int Y, _In_ DynamicScaleValue Scale);
    static Value* WINAPI CreateRect(_In_ int Left, _In_ int Top, _In_ int Right, _In_ int Bottom);
    static Value* WINAPI CreateRect(_In_ int Left, _In_ int Top, _In_ int Right, _In_ int Bottom,
                                    _In_ DynamicScaleValue Scale);
    static Value* WINAPI CreateSize(_In_ int Width, _In_ int Height);
    static Value* WINAPI CreateSize(_In_ int Width, _In_ int Height, _In_ DynamicScaleValue Scale);
    static Value* WINAPI CreateString(_In_opt_ const wchar_t* String, _In_opt_ HINSTANCE Module);
    static Value* WINAPI CreateStyleSheet(_In_opt_ StyleSheet* Sheet);

    bool GetBool();
    struct Cursor* GetCursor();
    class Element* GetElement();
    DynamicArray<class Element*, 0>* GetElementList();
    class Expression* GetExpression();
    const Fill* GetFill();
    struct Graphic* GetGraphic();
    HICON GetIcon();
    void* GetImage(_In_ bool GetRTL);
    int GetInt();
    class Layout* GetLayout();
    POINT const* GetPoint();
    RECT const* GetRect();
    int GetRefCount() const;
    SIZE const* GetSize();
    const wchar_t* GetString();
    StyleSheet* GetStyleSheet();
    int GetType() const;

    unsigned short GetAtom();
    static Value* WINAPI GetAtomZero();
    static Value* WINAPI GetBoolFalse();
    static Value* WINAPI GetBoolTrue();
    static Value* WINAPI GetColorTrans();
    static Value* WINAPI GetCursorNull();
    static Value* WINAPI GetElListNull();
    static Value* WINAPI GetElementNull();
    static Value* WINAPI GetExprNull();
    static Value* WINAPI GetIntMinusOne();
    static Value* WINAPI GetIntZero();
    static Value* WINAPI GetLayoutNull();
    static Value* WINAPI GetNull();
    static Value* WINAPI GetPointZero();
    static Value* WINAPI GetRectZero();
    static Value* WINAPI GetSheetNull();
    static Value* WINAPI GetSizeZero();
    static Value* WINAPI GetStringNull();
    static Value* WINAPI GetUnavailable();
    static Value* WINAPI GetUnset();

    bool IsEqual(_In_opt_ Value* Other);
    void Release();
    wchar_t* ToString(_Out_writes_opt_(BufferLength) wchar_t* Buffer,
                      _In_ unsigned int BufferLength) const;

private:
    void _ZeroRelease();
    static long WINAPI StrDupW(_In_opt_ const wchar_t* Source, _Outptr_ wchar_t** Result);

    /* Same header as the Windows Value; the data that follows starts pointer aligned */
    int m_Type : 6;
    int m_WeakRef : 1;
    int m_RefCount : 25;

    union
    {
        BOOL m_Bool;
        int m_Int;
        ATOM m_Atom;
        Element* m_Element;
        HICON m_Icon;
        HBITMAP m_Bitmap;
        Layout* m_Layout;
        POINT m_Point;
        RECT m_Rect;
        SIZE m_Size;
        const wchar_t* m_String;
        StyleSheet* m_Sheet;
        DynamicArray<class Element*, 0>* m_ElementList;
        Fill m_Fill;

        /* Encrypted text; Size is in bytes, a multiple of the protection block size */
        struct
        {
            UINT Size;
            wchar_t* Buffer;
        } m_Encoded;
    };

    /* Values are only allocated by this module, so extending the layout is safe */
    BYTE m_GraphicKind;
    BYTE m_GraphicMode;

public:
    HBITMAP GetBitmap();
    BYTE GetGraphicKind();
    BYTE GetGraphicMode();
    long GetEncodedString(_Out_writes_z_(BufferLength) wchar_t* Buffer,
                          _In_ unsigned int BufferLength);
};

/* Constant values laid out in read-only data by callers, never freed (reference count -1) */
#ifdef _WIN64
#define ROSUI_VALUE_DATA_ALIGN DECLSPEC_ALIGN(8)
#else
#define ROSUI_VALUE_DATA_ALIGN
#endif

struct _StaticValue
{
    int _dType : 6;
    int _fWeakRef : 1;
    int _cRef : 25;
    ROSUI_VALUE_DATA_ALIGN int _val0;
    int _val1;
    int _val2;
    int _val3;
};

struct _StaticValuePtr
{
    int _dType : 6;
    int _fWeakRef : 1;
    int _cRef : 25;
    void* _ptr;
};

class UILIB_API ValueProvider :
    public PatternProvider<ValueProvider, IValueProvider, 12>,
    public IValueProvider
{
public:
    ValueProvider();
    virtual ~ValueProvider();
    virtual unsigned long __stdcall AddRef();
    virtual ProviderProxyCall GetProxyCreator();
    virtual long __stdcall QueryInterface(_In_ const GUID& InterfaceId, _Outptr_ void** Object);
    virtual unsigned long __stdcall Release();
    virtual long __stdcall SetValue(_In_ const unsigned short* NewValue);
    virtual long __stdcall get_IsReadOnly(_Out_ int* IsReadOnly);
    virtual long __stdcall get_Value(_Outptr_ unsigned short** Result);
};

class UILIB_API ValueProxy : IProxy
{
public:
    ValueProxy(_In_ const ValueProxy& Other);
    ValueProxy();
    ValueProxy& operator=(_In_ const ValueProxy& Other);
    static ValueProxy* __stdcall Create(_In_ Element* Target);
    static bool __stdcall IsPatternSupported(_In_ Element* Target);

    virtual long DoMethod(_In_ int MethodId, _In_ char* Arguments);

protected:
    virtual void Init(_In_ Element* Target);

private:
    long GetIsReadOnly(_Out_ int* IsReadOnly);
    long GetValue(_Outptr_ unsigned short** Result);
    long SetValue(_In_ const unsigned short* NewValue);
};

} // namespace DirectUI
