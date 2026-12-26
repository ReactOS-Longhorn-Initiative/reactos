/*
 * PROJECT:     ReactOS Tests
 * LICENSE:     MIT
 * PURPOSE:     File preview and thumbnail provider tests
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include <atlcom.h>
#include <thumbcache.h>
#include <viewframe.h>
#include <thumbnail.h>
#include <filepreview.h>
#include <thumbnailcache.h>
#include "frame.h"

enum TestImage
{
    WithAlpha,
    WithoutAlpha,
    Oversized,
    Blended,
    Legacy,
    FailedLocation,
    Changed,
    Cancelled
};

static HBITMAP
CreateTestImage(
    _In_ LONG Width,
    _In_ DWORD Color,
    _In_ bool Blend = false)
{
    BITMAPINFO Info = {};
    Info.bmiHeader.biSize = sizeof(Info.bmiHeader);
    Info.bmiHeader.biWidth = Width;
    Info.bmiHeader.biHeight = -Width / 2;
    Info.bmiHeader.biPlanes = 1;
    Info.bmiHeader.biBitCount = 32;
    void *Pixels;
    HBITMAP Bitmap = CreateDIBSection(NULL, &Info, DIB_RGB_COLORS, &Pixels, NULL, 0);
    if (Bitmap)
    {
        DWORD *Bits = static_cast<DWORD *>(Pixels);
        for (LONG i = 0; i < Width * Width / 2; ++i)
            Bits[i] = Color;

        if (Blend)
        {
            Bits[0] = 0;
            Bits[1] = 0x80800000;
            Bits[Width] = 0x80008000;
            Bits[Width + 1] = 0xfc0000fc;
        }
    }
    return Bitmap;
}

static BOOL
AppendTestByte(
    _In_ PCWSTR Path)
{
    HANDLE File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return FALSE;

    DWORD Written;
    BOOL Success = SetFilePointer(File, 0, NULL, FILE_END) != INVALID_SET_FILE_POINTER &&
                   WriteFile(File, "*", 1, &Written, NULL) && Written == 1;
    CloseHandle(File);
    return Success;
}

class CTestImage :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IShellItem,
    public IThumbnailProvider,
    public IExtractImage
{
public:
    PCWSTR Path = L"C:\\Test.rosthumb";
    TestImage Kind;
    IFrameWorkItem *Work;
    UINT Requests = 0;
    UINT Locations = 0;
    UINT Extractions = 0;
    HBITMAP Original = NULL;

    BEGIN_COM_MAP(CTestImage)
        COM_INTERFACE_ENTRY_IID(IID_IShellItem, IShellItem)
        COM_INTERFACE_ENTRY_IID(IID_IThumbnailProvider, IThumbnailProvider)
        COM_INTERFACE_ENTRY_IID(IID_IExtractImage, IExtractImage)
    END_COM_MAP()

    STDMETHODIMP
    BindToHandler(
        _In_opt_ IBindCtx *Context,
        _In_ REFGUID Handler,
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override
    {
        *Object = NULL;
        if (Handler != BHID_ThumbnailHandler)
            return E_NOINTERFACE;
        BITMAP Info;
        if (Iid == IID_IExtractImage && (!Requests || GetObjectW(Original, sizeof(Info), &Info)))
            return E_UNEXPECTED;
        return static_cast<IShellItem *>(this)->QueryInterface(Iid, Object);
    }

    STDMETHODIMP
    GetDisplayName(
        _In_ SIGDN Format,
        _Outptr_ PWSTR *Name) override
    {
        return Format == SIGDN_FILESYSPATH ? SHStrDupW(Path, Name) : E_NOTIMPL;
    }

    STDMETHODIMP GetParent(_COM_Outptr_ IShellItem **Parent) override { return E_NOTIMPL; }

    STDMETHODIMP
    GetAttributes(
        _In_ SFGAOF Mask,
        _Out_ SFGAOF *Attributes) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    Compare(
        _In_ IShellItem *Other,
        _In_ SICHINTF Hint,
        _Out_ int *Order) override
    {
        return E_NOTIMPL;
    }

    STDMETHODIMP
    GetThumbnail(
        _In_ UINT Edge,
        _Out_ HBITMAP *Bitmap,
        _Out_ WTS_ALPHATYPE *Alpha) override
    {
        if (Edge != 16)
            return E_INVALIDARG;
        ++Requests;
        *Alpha = Kind == WithoutAlpha ? WTSAT_RGB : WTSAT_ARGB;
        if (Kind == Blended)
            Original = *Bitmap = CreateTestImage(32, 0, true);
        else
            Original = *Bitmap = CreateTestImage(Kind == Oversized ? 64 : 8, 0x80402010);
        if (Kind == Changed && !AppendTestByte(Path))
            return E_FAIL;
        if (Kind == Cancelled)
            Work->SetDispatchable(FALSE);
        return Kind == Legacy || Kind == FailedLocation ? E_FAIL : S_OK;
    }

    STDMETHODIMP
    GetLocation(
        _Out_writes_(Length) PWSTR Path,
        _In_ DWORD Length,
        _Inout_opt_ DWORD *Priority,
        _In_ const SIZE *Size,
        _In_ DWORD Depth,
        _Inout_ DWORD *Flags) override
    {
        if (Size->cx != 16 || Size->cy != 16 || Depth != 32 || !(*Flags & IEIFLAG_OFFLINE))
            return E_INVALIDARG;

        ++Locations;
        Path[0] = UNICODE_NULL;
        return Kind == FailedLocation ? E_FAIL : E_PENDING;
    }

    STDMETHODIMP
    Extract(
        _Out_ HBITMAP *Bitmap) override
    {
        ++Extractions;
        *Bitmap = CreateTestImage(8, 0xff112233);
        return *Bitmap ? S_OK : E_OUTOFMEMORY;
    }
};

static BOOL
TestThumbnailReuse(
    _In_ IFrameWorkItem *Work)
{
    WCHAR Directory[MAX_PATH], Path[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Directory), Directory);
    if (!Length || Length >= _countof(Directory) || !GetTempFileNameW(Directory, L"dui", 0, Path))
        return FALSE;

    CComPtr<CTestImage> Item = new CComObjectNoLock<CTestImage>;
    Item->Path = Path;
    Item->Work = Work;
    Item->Kind = WithAlpha;
    BOOL Success = TRUE;
    bool Disabled = SHRestricted(REST_NOTHUMBNAILCACHE) != 0;

    for (UINT i = 0; i < 66 && Success; ++i)
    {
        if (i == 33)
        {
            Success = AppendTestByte(Path);
            Item->Kind = WithoutAlpha;
        }

        SIZE Size;
        HBITMAP Bitmap = ReadPreviewBitmap(Item, 16, Work, &Size);
        BITMAP Info;
        UINT Expected = Disabled ? i + 1 : (i < 33 ? 1 : 2);
        DWORD Color = i < 33 ? 0x80402010 : 0xff402010;
        Success = Success && Item->Requests == Expected && Bitmap &&
                  GetObjectW(Bitmap, sizeof(Info), &Info) && Info.bmBits &&
                  *static_cast<DWORD *>(Info.bmBits) == Color;
        if (Bitmap)
            DeleteObject(Bitmap);
    }

    DeleteFileW(Path);
    LogEvent(L"Repeated thumbnails and source change  provider calls %u  %s",
             Item->Requests, Success ? L"PASS" : L"FAIL");
    return Success;
}

static BOOL
TestInterruptedThumbnails(
    _In_ IFrameWorkItem *Work)
{
    WCHAR Directory[MAX_PATH], Path[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Directory), Directory);
    if (!Length || Length >= _countof(Directory) || !GetTempFileNameW(Directory, L"dui", 0, Path))
        return FALSE;

    CComPtr<CTestImage> Item = new CComObjectNoLock<CTestImage>;
    Item->Path = Path;
    Item->Work = Work;
    BOOL Success = TRUE;
    const TestImage Cases[] = { Changed, Cancelled };
    for (TestImage Kind : Cases)
    {
        Item->Kind = Kind;
        Item->Original = NULL;
        Thumbnail Image = {};
        HRESULT hr = ReadShellThumbnail(Item, 16, WTS_EXTRACT, Work, Image);
        BITMAP Info;
        BOOL Pass = hr == E_ABORT && !Image.Bitmap && Item->Original &&
                    !GetObjectW(Item->Original, sizeof(Info), &Info);
        if (Image.Bitmap)
            DeleteObject(Image.Bitmap);

        Thumbnail Cached = {};
        HRESULT Lookup = ReadShellThumbnail(Item, 16, WTS_INCACHEONLY, NULL, Cached);
        if (Cached.Bitmap)
            DeleteObject(Cached.Bitmap);
        Pass = Pass && Lookup == STG_E_FILENOTFOUND;
        LogEvent(L"Thumbnail %s during extraction  result %08lx  lookup %08lx  %s",
                 Kind == Changed ? L"changed" : L"canceled", hr, Lookup, Pass ? L"PASS" : L"FAIL");
        Success = Success && Pass;
    }
    DeleteFileW(Path);
    return Success && Item->Requests == 2 && !Item->Locations;
}

BOOL
TestThumbnailProviders(
    _In_ IFrameWorkItem *Work)
{
    static const struct
    {
        TestImage Kind;
        LONG Width;
        DWORD Color;
        UINT Locations;
        UINT Extractions;
    } Cases[] =
    {
        { WithAlpha,       8, 0x80402010, 0, 0 },
        { WithoutAlpha,    8, 0xff402010, 0, 0 },
        { Oversized,      16, 0x80402010, 0, 0 },
        { Blended,       16, 0x7f20203f, 0, 0 },
        { Legacy,          8, 0xff112233, 1, 1 },
        { FailedLocation,  0,          0, 1, 0 }
    };

    BOOL Success = TestThumbnailReuse(Work);
    for (const auto &Test : Cases)
    {
        CComPtr<CTestImage> Item = new CComObjectNoLock<CTestImage>;
        Item->Kind = Test.Kind;
        Item->Work = Work;
        SIZE Dimensions = {};
        HBITMAP Bitmap = ReadPreviewBitmap(Item, 16, Work, &Dimensions);
        BITMAP Info = {};
        DWORD Color = 0;
        if (Bitmap && GetObjectW(Bitmap, sizeof(Info), &Info) && Info.bmBits && Info.bmBitsPixel == 32)
            Color = *static_cast<DWORD *>(Info.bmBits);

        BOOL Pass = Item->Requests == 1 && Item->Locations == Test.Locations &&
                    Item->Extractions == Test.Extractions && !Dimensions.cx && !Dimensions.cy &&
                    !!Bitmap == !!Test.Width && Info.bmWidth == Test.Width &&
                    Info.bmHeight == Test.Width / 2 && Color == Test.Color;
        if (Bitmap)
            DeleteObject(Bitmap);
        if (!Pass || !Item->Original || GetObjectW(Item->Original, sizeof(Info), &Info))
        {
            LogEvent(L"Thumbnail case %d  calls %u/%u/%u  %ld x %ld  pixel %08lx  FAIL",
                     Test.Kind, Item->Requests, Item->Locations, Item->Extractions,
                     Info.bmWidth, Info.bmHeight, Color);
            Success = FALSE;
        }
    }
    Success = TestInterruptedThumbnails(Work) && Success;
    LogEvent(L"Thumbnail providers  %s", Success ? L"PASS" : L"FAIL");
    return Success;
}

class CTestPreviewInit :
    public CComObjectRootEx<CComSingleThreadModel>,
    public IInitializeWithStream,
    public IInitializeWithItem,
    public IInitializeWithFile
{
public:
    enum Method { Stream, Item, File, None };
    Method Accept = None;
    UINT Calls = 0;
    PCWSTR Path = NULL;
    IShellItem *Source = NULL;

    BEGIN_COM_MAP(CTestPreviewInit)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithStream, IInitializeWithStream)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithItem, IInitializeWithItem)
        COM_INTERFACE_ENTRY_IID(IID_IInitializeWithFile, IInitializeWithFile)
    END_COM_MAP()

    STDMETHODIMP
    Initialize(
        _In_ IStream *Input,
        _In_ DWORD Mode) override
    {
        if (Calls != Stream || Mode != STGM_READ || !Input)
            return E_INVALIDARG;
        ++Calls;
        return Accept == Stream ? S_OK : E_FAIL;
    }

    STDMETHODIMP
    Initialize(
        _In_ IShellItem *Input,
        _In_ DWORD Mode) override
    {
        if (Calls != Item || Mode != STGM_READ || Input != Source)
            return E_INVALIDARG;
        ++Calls;
        return Accept == Item ? S_OK : E_FAIL;
    }

    STDMETHODIMP
    Initialize(
        _In_ PCWSTR Input,
        _In_ DWORD Mode) override
    {
        if (Calls != File || Mode != STGM_READ || lstrcmpiW(Input, Path))
            return E_INVALIDARG;
        ++Calls;
        return Accept == File ? S_OK : E_FAIL;
    }
};

BOOL
TestPreviewInitializers(
    _In_ PCWSTR Path)
{
    CComPtr<IShellItem> Item;
    HRESULT hr = SHCreateItemFromParsingName(Path, NULL, IID_IShellItem, reinterpret_cast<void **>(&Item));
    if (FAILED(hr))
        return FALSE;

    const CTestPreviewInit::Method Methods[] =
    {
        CTestPreviewInit::Stream, CTestPreviewInit::Item, CTestPreviewInit::File, CTestPreviewInit::None
    };
    for (auto Method : Methods)
    {
        CComPtr<CComObjectNoLock<CTestPreviewInit>> Handler = new CComObjectNoLock<CTestPreviewInit>;
        Handler->Path = Path;
        Handler->Source = Item;
        Handler->Accept = Method;
        hr = InitializeFilePreview(static_cast<IInitializeWithStream *>(Handler.p), Item);
        bool Reject = Method == CTestPreviewInit::None;
        UINT Expected = Reject ? 3 : Method + 1;
        if (Handler->Calls != Expected || hr != (Reject ? E_FAIL : S_OK))
        {
            LogEvent(L"Preview initialization method %u  calls %u  result 0x%08lX  FAIL", Method, Handler->Calls, hr);
            return FALSE;
        }
    }
    LogEvent(L"Preview initialization by stream, item and file  PASS");
    return TRUE;
}
