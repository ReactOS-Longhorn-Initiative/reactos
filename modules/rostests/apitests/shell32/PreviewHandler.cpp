/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     LGPL-2.1-or-later
 * PURPOSE:     File associations, streams and text preview handler lifetime
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "shelltest.h"
#include <shellutils.h>
#include <strsafe.h>

static const CLSID TextPreviewHandler =
    { 0x1531d583, 0x8375, 0x4d3f, { 0xb5, 0xfb, 0xd2, 0x3b, 0xbd, 0x16, 0x9f, 0x22 } };

static void
ShowText(
    _In_ IPreviewHandler *Handler,
    _In_ HWND Host,
    _In_ IStream *Stream,
    _In_ PCWSTR Expected)
{
    CComPtr<IInitializeWithStream> Init;
    HRESULT hr = Handler->QueryInterface(IID_PPV_ARG(IInitializeWithStream, &Init));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    hr = Init->Initialize(Stream, STGM_READ);
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    RECT Bounds = { 0, 0, 320, 180 };
    ok_hr(Handler->SetWindow(Host, &Bounds), S_OK);
    ok_hr(Handler->DoPreview(), S_OK);
    HWND Child = GetWindow(Host, GW_CHILD);
    ok(Child != NULL, "Missing preview window\n");
    if (Child)
    {
        WCHAR Text[80] = {};
        GetWindowTextW(Child, Text, _countof(Text));
        ok(!lstrcmpW(Text, Expected), "Expected %ls, got %ls\n", Expected, Text);
        ok(GetWindowLongW(Child, GWL_STYLE) & ES_READONLY, "Editable text preview\n");

        RECT Size;
        Bounds.bottom = 95;
        ok_hr(Handler->SetRect(&Bounds), S_OK);
        GetWindowRect(Child, &Size);
        ok_int(Size.bottom - Size.top, Bounds.bottom);
        HWND Focus = NULL;
        ok_hr(Handler->QueryFocus(&Focus), S_OK);
        ok(Focus == GetFocus(), "Unexpected focus window %p\n", Focus);
    }
    ok_hr(Handler->Unload(), S_OK);
    ok(!GetWindow(Host, GW_CHILD), "Preview window still open\n");
}

static void
TestTextHandler(
    _In_ IStream *Stream)
{
    CComPtr<IPreviewHandler> Handler;
    HRESULT hr = Handler.CoCreateInstance(TextPreviewHandler, IID_IPreviewHandler, NULL, CLSCTX_INPROC_SERVER);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        skip("Text preview handler is not installed\n");
        return;
    }
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    HWND Host = CreateWindowW(L"STATIC", NULL, WS_POPUP, 0, 0, 320, 180, NULL, NULL, NULL, NULL);
    ok(Host != NULL, "Could not create preview host\n");
    if (!Host)
        return;

    ok_hr(Handler->DoPreview(), E_FAIL);
    ShowText(Handler, Host, Stream, L"Hello \x03a9");

    const WCHAR Unicode[] = L"\xfeffSecond \x03a9";
    CComPtr<IStream> Memory;
    Memory.Attach(SHCreateMemStream(reinterpret_cast<const BYTE *>(Unicode), sizeof(Unicode) - sizeof(WCHAR)));
    ok(Memory != NULL, "Could not create a UTF-16 stream\n");
    if (Memory)
        ShowText(Handler, Host, Memory, Unicode + 1);
    ok_hr(Handler->Unload(), S_OK);
    DestroyWindow(Host);
}

static void
TestBindings(
    _In_ PCWSTR Path)
{
    CComPtr<IShellItem> Item;
    HRESULT hr = SHCreateItemFromParsingName(Path, NULL, IID_PPV_ARG(IShellItem, &Item));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CComPtr<IQueryAssociations> Assoc;
    hr = Item->BindToHandler(NULL, BHID_AssociationArray, IID_PPV_ARG(IQueryAssociations, &Assoc));
    ok_hr(hr, S_OK);
    if (SUCCEEDED(hr))
    {
        WCHAR Key[39], Value[40];
        StringFromGUID2(IID_IPreviewHandler, Key, _countof(Key));
        DWORD Count = _countof(Value);
        hr = Assoc->GetString(ASSOCF_NOTRUNCATE, ASSOCSTR_SHELLEXTENSION, Key, Value, &Count);
        ok_hr(hr, S_OK);
        if (SUCCEEDED(hr))
        {
            CLSID Class;
            ok_hr(CLSIDFromString(Value, &Class), S_OK);
        }
    }

    CComPtr<IStream> Stream;
    hr = Item->BindToHandler(NULL, BHID_Stream, IID_PPV_ARG(IStream, &Stream));
    ok_hr(hr, S_OK);
    if (FAILED(hr))
        return;

    CHAR Prefix[5];
    ULONG Read = 0;
    ok_hr(Stream->Read(Prefix, sizeof(Prefix), &Read), S_OK);
    ok_int(Read, sizeof(Prefix));
    ok(!memcmp(Prefix, "Hello", sizeof(Prefix)), "Wrong stream contents\n");
    LARGE_INTEGER Start = {};
    ok_hr(Stream->Seek(Start, STREAM_SEEK_SET, NULL), S_OK);
    TestTextHandler(Stream);
}

START_TEST(PreviewHandler)
{
    CCoInit Init;
    WCHAR Temp[MAX_PATH], Path[MAX_PATH];
    DWORD Length = GetTempPathW(_countof(Temp), Temp);
    if (!Length || Length >= _countof(Temp) ||
        FAILED(StringCchPrintfW(Path, _countof(Path), L"%sPreview-%lu.txt", Temp, GetCurrentProcessId())))
    {
        skip("No temporary path\n");
        return;
    }

    HANDLE File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(File != INVALID_HANDLE_VALUE, "Cannot create preview file, error %lu\n", GetLastError());
    if (File == INVALID_HANDLE_VALUE)
        return;
    const char Text[] = "Hello \xce\xa9";
    DWORD Written;
    BOOL Success = WriteFile(File, Text, sizeof(Text) - 1, &Written, NULL);
    CloseHandle(File);
    ok(Success && Written == sizeof(Text) - 1, "Could not write preview file\n");
    if (Success)
        TestBindings(Path);
    ok(DeleteFileW(Path), "Preview file still open, error %lu\n", GetLastError());
}
