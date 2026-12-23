/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     duser gadget API test, without dui70
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <windows.h>
#include <gdiplus.h>
#include <stdio.h>
#include <string.h>

#include "DUser.h"

/* CreateGadget kinds */
#define TEST_GADGET_HWND_HOST       1
#define TEST_GADGET_SIMPLE          5

#define TEST_MAX_LOG                64
#define TEST_HANDLED_RESULT         42
#define TEST_ATTACH_MESSAGE         (WM_USER + 1)

struct LoggedMessage
{
    HGADGET Gadget;
    int Message;
    UINT Code;
};

static LoggedMessage s_Log[TEST_MAX_LOG];
static int s_LogCount = 0;
static int s_FailureCount = 0;

static const GUID s_TestMessageId =
    { 0x6d3b2c51, 0x8a3e, 0x4f2a, { 0x9c, 0x11, 0x2e, 0x47, 0x5a, 0x10, 0x33, 0x01 } };
static const GUID s_OtherMessageId =
    { 0x6d3b2c51, 0x8a3e, 0x4f2a, { 0x9c, 0x11, 0x2e, 0x47, 0x5a, 0x10, 0x33, 0x02 } };
static const GUID s_TestPropertyId =
    { 0x6d3b2c51, 0x8a3e, 0x4f2a, { 0x9c, 0x11, 0x2e, 0x47, 0x5a, 0x10, 0x33, 0x03 } };

static
VOID
Check(
    _In_z_ const char* Name,
    _In_ bool Condition,
    _In_z_ const char* Detail)
{
    if (Condition)
    {
        printf("PASS %s\n", Name);
        return;
    }

    printf("FAIL %s: %s\n", Name, Detail);
    s_FailureCount++;
}

static
HRESULT
CALLBACK
TestGadgetProc(
    _In_ HGADGET Gadget,
    _In_opt_ void* GadgetData,
    _Inout_ EventMsg* Message)
{
    if (s_LogCount < TEST_MAX_LOG)
    {
        s_Log[s_LogCount].Gadget = Gadget;
        s_Log[s_LogCount].Message = Message->Message;
        s_Log[s_LogCount].Code = 0;
        if (Message->Message == DUSER_DESTROY)
            s_Log[s_LogCount].Code = ((DestroyMsg*)Message)->Code;
        s_LogCount++;
    }

    return DUSER_RESULT_UNHANDLED;
}

static
int
CountLogged(
    _In_opt_ HGADGET Gadget,
    _In_ int Message)
{
    int Count = 0;
    int i;

    for (i = 0; i < s_LogCount; i++)
    {
        if (s_Log[i].Gadget == Gadget && s_Log[i].Message == Message)
            Count++;
    }

    return Count;
}

static
BOOL
CALLBACK
CountGadgets(
    _In_ HGADGET Gadget,
    _In_opt_ void* Data)
{
    (*(int*)Data)++;
    return TRUE;
}

static
BOOL
CALLBACK
TestAttachedProc(
    _In_opt_ void* Context,
    _In_ HWND Hwnd,
    _In_ UINT Message,
    _In_ WPARAM WParam,
    _In_ LPARAM LParam,
    _Out_ LRESULT* Result)
{
    *Result = 0;
    if (Message != TEST_ATTACH_MESSAGE)
        return FALSE;

    (*(int*)Context)++;
    *Result = TEST_HANDLED_RESULT;
    return TRUE;
}

static
HGADGET
CreateChild(
    _In_ HGADGET Parent,
    _In_ int X,
    _In_ int Y,
    _In_ int Width,
    _In_ int Height)
{
    HGADGET Gadget = CreateGadget(NULL, TEST_GADGET_SIMPLE, TestGadgetProc, NULL);

    SetGadgetParent(Gadget, Parent, NULL, GORDER_ANY);
    SetGadgetRect(Gadget, X, Y, Width, Height, 0);
    return Gadget;
}

static
VOID
TestTree(
    _In_ HGADGET Root,
    _In_ HGADGET First,
    _In_ HGADGET Second,
    _In_ HGADGET Third,
    _In_ HGADGET Nested)
{
    Check("tree.topchild", GetGadget(Root, GGET_TOPCHILD) == Third, "last added is not on top");
    Check("tree.bottomchild", GetGadget(Root, GGET_BOTTOMCHILD) == First, "wrong bottom child");
    Check("tree.next", GetGadget(Third, GGET_NEXT) == Second, "next does not walk down");
    Check("tree.prev", GetGadget(First, GGET_PREV) == Second, "prev does not walk up");
    Check("tree.next.end", GetGadget(First, GGET_NEXT) == NULL, "bottom child has a next");
    Check("tree.parent", GetGadget(Nested, GGET_PARENT) == First, "wrong parent");
    Check("tree.root", GetGadget(Nested, GGET_ROOT) == Root, "wrong root");
    Check("tree.badcommand", GetGadget(Root, 99) == NULL, "invalid command accepted");

    /* Order front to back: Second, Third, First */
    SetGadgetOrder(First, NULL, GORDER_TOP);
    Check("order.top", GetGadget(Root, GGET_TOPCHILD) == First, "GORDER_TOP failed");

    /* One step down puts First below Third */
    SetGadgetOrder(First, NULL, GORDER_BACKWARD);
    Check("order.backward", GetGadget(Root, GGET_TOPCHILD) == Third &&
          GetGadget(Third, GGET_NEXT) == First, "GORDER_BACKWARD failed");

    SetGadgetOrder(First, NULL, GORDER_BOTTOM);
    Check("order.bottom", GetGadget(Root, GGET_BOTTOMCHILD) == First, "GORDER_BOTTOM failed");

    SetGadgetOrder(First, Second, GORDER_BEFORE);
    Check("order.before", GetGadget(Second, GGET_PREV) == First, "GORDER_BEFORE failed");

    SetGadgetOrder(First, Second, GORDER_BEHIND);
    Check("order.behind", GetGadget(Second, GGET_NEXT) == First, "GORDER_BEHIND failed");

    SetGadgetOrder(First, NULL, GORDER_FORWARD);
    Check("order.forward", GetGadget(Second, GGET_PREV) == First, "GORDER_FORWARD failed");

    /* Back to the creation order for the hit tests */
    SetGadgetOrder(First, NULL, GORDER_BOTTOM);
    Check("order.restore", GetGadget(Root, GGET_BOTTOMCHILD) == First &&
          GetGadget(Root, GGET_TOPCHILD) == Third, "order not restored");
}

static
VOID
TestGeometry(
    _In_ HGADGET Root,
    _In_ HGADGET First,
    _In_ HGADGET Second,
    _In_ HGADGET Nested)
{
    POINT Points[2] = { { 1, 1 }, { 0, 0 } };
    POINT ClientPoint = {};
    POINT Probe;
    SIZE Size = {};
    int Count = 0;

    Check("map.points", MapGadgetPoints(Nested, Root, Points, 2) && Points[0].x == 16 &&
          Points[0].y == 26 && Points[1].x == 15 && Points[1].y == 25, "wrong mapping");

    Points[0].x = 16;
    Points[0].y = 26;
    Check("map.back", MapGadgetPoints(Root, Nested, Points, 1) && Points[0].x == 1 &&
          Points[0].y == 1, "wrong reverse mapping");

    Check("size", GetGadgetSize(Nested, &Size) && Size.cx == 20 && Size.cy == 20, "wrong size");

    Probe.x = 16;
    Probe.y = 26;
    Check("hit.nested", FindGadgetFromPoint(Root, Probe, 0, &ClientPoint) == Nested &&
          ClientPoint.x == 1 && ClientPoint.y == 1, "nested gadget not hit");

    Probe.x = 160;
    Probe.y = 110;
    Check("hit.sibling", FindGadgetFromPoint(Root, Probe, 0, NULL) == Second,
          "sibling not hit");

    Probe.x = 290;
    Probe.y = 190;
    Check("hit.root", FindGadgetFromPoint(Root, Probe, 0, NULL) == Root, "root not hit");

    EnumGadgets(Root, CountGadgets, &Count, ROSUI_GENUM_CURRENT | ROSUI_GENUM_DEEPCHILDREN);
    Check("enum.deep", Count == 5, "deep walk did not visit five gadgets");

    Count = 0;
    EnumGadgets(Root, CountGadgets, &Count, ROSUI_GENUM_SHALLOWCHILDREN);
    Check("enum.shallow", Count == 3, "shallow walk did not visit three children");

    Check("enum.badflags", !EnumGadgets(Root, CountGadgets, &Count, 0x100),
          "invalid flags accepted");
}

static
VOID
TestState(
    _In_ HGADGET Root,
    _In_ HGADGET First,
    _In_ HGADGET Second)
{
    ROOT_INFO RootInfo = {};
    BOOL IsChainStyle = FALSE;
    DWORD FirstTicket;
    DWORD SecondTicket;
    float ScaleX = 0.0f;
    float ScaleY = 0.0f;

    Check("style.default", (GetGadgetStyle(First) & GS_VISIBLE) != 0, "new gadget not visible");

    SetGadgetStyle(First, GS_OPAQUE, GS_OPAQUE);
    Check("style.set", (GetGadgetStyle(First) & GS_OPAQUE) != 0, "style not stored");

    SetGadgetVisible(First, FALSE);
    Check("style.visible.off", (GetGadgetStyle(First) & GS_VISIBLE) == 0, "visible bit kept");
    SetGadgetVisible(First, TRUE);
    Check("style.visible.on", (GetGadgetStyle(First) & GS_VISIBLE) != 0, "visible bit lost");

    Check("style.chain", IsGadgetParentChainStyle(First, GS_VISIBLE, &IsChainStyle, 0) &&
          IsChainStyle, "parent chain not visible");

    Check("flags", SetGadgetFlags(First, 0x5, 0x7) && GetGadgetFlags(First) == 0x5,
          "flags not stored");
    Check("flags.mask", SetGadgetFlags(First, 0x2, 0x3) && GetGadgetFlags(First) == 0x6,
          "flag mask not honored");

    SetGadgetMessageFilter(Second, NULL, 0x11, 0x7F);
    Check("filter.set", GetGadgetMessageFilter(Second, NULL) == 0x11, "filter not stored");
    SetGadgetMessageFilter(Second, NULL, 0, 0x1);
    Check("filter.mask", GetGadgetMessageFilter(Second, NULL) == 0x10, "filter mask ignored");

    Check("scale", SetGadgetScale(First, 2.0f, 3.0f) && GetGadgetScale(First, &ScaleX, &ScaleY) &&
          ScaleX == 2.0f && ScaleY == 3.0f, "scale not stored");
    Check("scale.invalid", !SetGadgetScale(First, 0.0f, 1.0f), "zero scale accepted");
    Check("rotation.root", !SetGadgetRotation(Root, 1.0f), "root rotation accepted");

    FirstTicket = GetGadgetTicket(First);
    SecondTicket = GetGadgetTicket(Second);
    Check("ticket.nonzero", FirstTicket != 0 && SecondTicket != 0, "zero ticket");
    Check("ticket.unique", FirstTicket != SecondTicket, "tickets collide");
    Check("ticket.stable", GetGadgetTicket(First) == FirstTicket, "ticket changed");
    Check("ticket.lookup", LookupGadgetTicket(FirstTicket) == First, "lookup failed");

    RootInfo.Size = sizeof(RootInfo);
    RootInfo.Mask = ROSUI_RIM_PALETTE;
    RootInfo.Palette = (HPALETTE)GetStockObject(DEFAULT_PALETTE);
    SetGadgetRootInfo(Root, &RootInfo);

    RootInfo.Palette = NULL;
    Check("rootinfo", GetGadgetRootInfo(Root, &RootInfo) &&
          RootInfo.Palette == (HPALETTE)GetStockObject(DEFAULT_PALETTE), "palette not stored");
    Check("rootinfo.child", !GetGadgetRootInfo(First, &RootInfo), "child gave root info");
}

static
VOID
TestProperties(
    _In_ HGADGET Gadget)
{
    PRID Property = RegisterGadgetProperty(&s_TestPropertyId);
    void* Value = NULL;

    Check("property.register", Property > 0, "no property id");
    Check("property.same", RegisterGadgetProperty(&s_TestPropertyId) == Property,
          "same GUID gave a new id");
    Check("property.set", SetGadgetProperty(Gadget, Property, (void*)0x1234), "set failed");
    Check("property.get", GetGadgetProperty(Gadget, Property, &Value) && Value == (void*)0x1234,
          "wrong value");
    Check("property.remove", RemoveGadgetProperty(Gadget, Property) &&
          !GetGadgetProperty(Gadget, Property, &Value), "value survived removal");
    Check("property.unregister", UnregisterGadgetProperty(&s_TestPropertyId) &&
          UnregisterGadgetProperty(&s_TestPropertyId) &&
          !UnregisterGadgetProperty(&s_TestPropertyId), "refcount wrong");
    Check("property.builtin", DUserGetAlphaPRID() > 0 && DUserGetAlphaPRID() != DUserGetScalePRID(),
          "built-in property ids");
}

static
VOID
TestMessages(
    _In_ HGADGET Source,
    _In_ HGADGET Handler,
    _In_ HGADGET Target)
{
    MSGID Message = RegisterGadgetMessage(&s_TestMessageId);
    MSGID Named = RegisterGadgetMessageString(L"RosuiTestMessage");
    const GUID* Ids[2] = { &s_TestMessageId, &s_OtherMessageId };
    MSGID Found[2] = { 0, 0 };
    EventMsg Event = {};
    MSG WindowMessage;

    Check("message.register", Message >= DUSER_EVENT_FIRST, "registered id too small");
    Check("message.same", RegisterGadgetMessage(&s_TestMessageId) == Message, "id changed");
    Check("message.string", Named && Named != Message, "string id");
    Check("message.string.case", RegisterGadgetMessageString(L"rosuitestmessage") == Named,
          "names are case sensitive");
    Check("message.find", !FindGadgetMessages(Ids, Found, 2) && Found[0] == Message &&
          Found[1] == 0, "lookup of known and unknown ids");

    Event.Size = sizeof(Event);
    Event.Message = Message;
    Event.Gadget = Source;

    AddGadgetMessageHandler(Source, Message, Handler);
    s_LogCount = 0;
    DUserSendEvent(&Event, 0);
    Check("handler.forward", CountLogged(Source, Message) == 1 &&
          CountLogged(Handler, Message) == 1, "handler did not get the event");

    RemoveGadgetMessageHandler(Source, Message, Handler);
    s_LogCount = 0;
    DUserSendEvent(&Event, 0);
    Check("handler.remove", CountLogged(Handler, Message) == 0, "removed handler still called");

    Event.Gadget = Target;
    s_LogCount = 0;
    Check("post.queue", SUCCEEDED(DUserPostEvent(&Event, 0)) && CountLogged(Target, Message) == 0,
          "post delivered synchronously");
    DUserFlushMessages();
    Check("post.flush", CountLogged(Target, Message) == 1, "flush did not deliver");
    DUserFlushMessages();
    Check("post.once", CountLogged(Target, Message) == 1, "message delivered twice");

    DUserPostEvent(&Event, 0);
    PeekMessageExW(&WindowMessage, NULL, 0, 0, PM_NOREMOVE);
    Check("post.peek", CountLogged(Target, Message) == 2, "PeekMessageEx did not flush");

    Event.Message = DUSER_EVENT_FIRST - 1;
    Check("post.method.rejected", DUserPostEvent(&Event, 0) == E_INVALIDARG,
          "method id accepted as event");

    Check("message.unregister", UnregisterGadgetMessage(&s_TestMessageId) &&
          UnregisterGadgetMessage(&s_TestMessageId) && !UnregisterGadgetMessage(&s_TestMessageId),
          "refcount wrong");
    Check("message.unregister.string", UnregisterGadgetMessageString(L"RosuiTestMessage") &&
          UnregisterGadgetMessageString(L"RosuiTestMessage") &&
          !UnregisterGadgetMessageString(L"RosuiTestMessage"), "string refcount wrong");
}

static
VOID
TestColors()
{
    Gdiplus::Color Red = GetStdColorF(ROSUI_STDCOLOR_RED);

    Check("color.aliceblue", GetStdColorI(ROSUI_STDCOLOR_ALICEBLUE) == RGB(240, 248, 255),
          "AliceBlue value");
    Check("color.yellowgreen", GetStdColorI(ROSUI_STDCOLOR_YELLOWGREEN) == RGB(154, 205, 50),
          "YellowGreen value");
    Check("color.name", !wcscmp(GetStdColorName(ROSUI_STDCOLOR_ALICEBLUE), L"AliceBlue"),
          "first name");
    Check("color.find", FindStdColor(L"yellowgreen") == ROSUI_STDCOLOR_YELLOWGREEN &&
          ROSUI_STDCOLOR_YELLOWGREEN == 139, "case-insensitive lookup");
    Check("color.find.missing", FindStdColor(L"NotAColor") == (UINT)-1, "unknown name found");
    Check("color.black", FindStdColor(L"Black") == 7 && GetStdColorI(7) == RGB(0, 0, 0),
          "Black index");

    SetLastError(0);
    Check("color.range", GetStdColorI(ROSUI_STDCOLOR_COUNT) == 0 &&
          GetLastError() == (DWORD)E_INVALIDARG, "out of range index");

    Check("color.brush.cached", GetStdColorBrushI(ROSUI_STDCOLOR_TEAL) &&
          GetStdColorBrushI(ROSUI_STDCOLOR_TEAL) == GetStdColorBrushI(ROSUI_STDCOLOR_TEAL),
          "brush not cached");
    Check("color.pen", GetStdColorPenI(ROSUI_STDCOLOR_RED) != NULL, "no pen");
    Check("color.f", Red.GetValue() == 0xFFFF0000, "GDI+ color");
}

static
VOID
TestPainting(
    _In_ HGADGET Gadget)
{
    POINT Pixel = { 1, 1 };
    HBITMAP Bitmap = NULL;
    RECT BitmapRect = {};

    SetGadgetFillI(Gadget, GetStdColorBrushI(ROSUI_STDCOLOR_RED), 255, 0, 0);
    Check("bitmap", GetGadgetBitmap(Gadget, &Bitmap, &BitmapRect) && Bitmap &&
          BitmapRect.right - BitmapRect.left == 50, "no snapshot");

    if (Bitmap)
    {
        Check("bitmap.fill", UtilGetColor(Bitmap, &Pixel) == RGB(255, 0, 0), "fill not painted");
        DeleteObject(Bitmap);
    }

    SetGadgetFillI(Gadget, NULL, 255, 0, 0);
}

static
VOID
TestWindowProcs(
    _In_ HWND Hwnd)
{
    LONG_PTR OriginalProc = GetWindowLongPtrW(Hwnd, GWLP_WNDPROC);
    int CallCount = 0;
    LRESULT Result;

    Check("attach", AttachWndProcW(Hwnd, TestAttachedProc, &CallCount), "attach failed");
    Result = SendMessageW(Hwnd, TEST_ATTACH_MESSAGE, 0, 0);
    Check("attach.handled", Result == TEST_HANDLED_RESULT && CallCount == 1, "not chained");

    Check("detach", DetachWndProc(Hwnd, TestAttachedProc, &CallCount), "detach failed");
    Result = SendMessageW(Hwnd, TEST_ATTACH_MESSAGE, 0, 0);
    Check("detach.removed", Result == 0 && CallCount == 1, "handler still called");
    Check("detach.restored", GetWindowLongPtrW(Hwnd, GWLP_WNDPROC) == OriginalProc,
          "window procedure not restored");
    Check("detach.again", !DetachWndProc(Hwnd, TestAttachedProc, &CallCount),
          "second detach succeeded");
}

static
VOID
TestClasses()
{
    DUser::MessageClassGuts Guts = {};
    HCLASS Class;

    Guts.Size = sizeof(Guts);
    Guts.Version = ROSUI_CLASS_VERSION;
    Guts.ClassName = L"RosuiTestClass";
    Guts.SuperName = L"RosuiTestBase";

    Class = DUserRegisterGuts(&Guts);
    Check("class.register", Class && Guts.NewClass == Class && Guts.SuperClass,
          "guts not registered");
    Check("class.find", DUserFindClass(L"rosuitestclass", ROSUI_CLASS_VERSION) == Class,
          "class not found");
    Check("class.super", DUserFindClass(L"RosuiTestBase", ROSUI_CLASS_VERSION) == Guts.SuperClass,
          "super class not found");
    Check("class.missing", !DUserFindClass(L"RosuiMissing", ROSUI_CLASS_VERSION),
          "missing class found");
}

static
VOID
TestDelete(
    _In_ HGADGET Root,
    _In_ HGADGET First,
    _In_ HGADGET Nested)
{
    DWORD Ticket = GetGadgetTicket(First);
    HGADGET Focus;

    SetGadgetFocus(Nested);
    Focus = GetGadgetFocus();
    Check("focus.set", Focus == Nested, "focus not stored");

    s_LogCount = 0;
    Check("delete", DeleteHandle(First), "delete failed");
    Check("delete.order", s_LogCount == 4 &&
          s_Log[0].Gadget == First && s_Log[0].Code == ROSUI_DESTROY_START &&
          s_Log[1].Gadget == Nested && s_Log[1].Code == ROSUI_DESTROY_START &&
          s_Log[2].Gadget == Nested && s_Log[2].Code == ROSUI_DESTROY_FINAL &&
          s_Log[3].Gadget == First && s_Log[3].Code == ROSUI_DESTROY_FINAL,
          "destroy notifications");

    Check("delete.focus", GetGadgetFocus() == NULL, "focus still points at a deleted gadget");

    SetLastError(0);
    Check("delete.handle", GetGadgetStyle(First) == 0 && GetLastError() == (DWORD)E_INVALIDARG,
          "handle still valid");
    Check("delete.nested", !GetGadgetTicket(Nested), "child handle still valid");
    Check("delete.ticket", LookupGadgetTicket(Ticket) == NULL, "ticket still maps");
    Check("delete.unlinked", GetGadget(Root, GGET_BOTTOMCHILD) != First, "still a child");
    Check("delete.again", !DeleteHandle(First), "second delete succeeded");
}

int
main()
{
    WNDCLASSW WindowClass = {};
    HGADGET Root;
    HGADGET First;
    HGADGET Second;
    HGADGET Third;
    HGADGET Nested;
    HWND Hwnd;

    setvbuf(stdout, NULL, _IONBF, 0);

    WindowClass.lpfnWndProc = DefWindowProcW;
    WindowClass.hInstance = GetModuleHandleW(NULL);
    WindowClass.lpszClassName = L"RosuiDuserTest";
    RegisterClassW(&WindowClass);

    /* Never shown */
    Hwnd = CreateWindowExW(0, WindowClass.lpszClassName, L"duser test", WS_OVERLAPPEDWINDOW,
                           0, 0, 320, 240, NULL, NULL, WindowClass.hInstance, NULL);
    Check("window", Hwnd != NULL, "no host window");
    if (!Hwnd)
        return 1;

    TestWindowProcs(Hwnd);

    Root = CreateGadget(Hwnd, TEST_GADGET_HWND_HOST, TestGadgetProc, NULL);
    Check("root", Root != NULL, "no root gadget");
    if (!Root)
        return 1;

    SetGadgetRect(Root, 0, 0, 300, 200, 0);
    First = CreateChild(Root, 10, 20, 100, 50);
    Second = CreateChild(Root, 150, 100, 50, 50);
    Third = CreateChild(Root, 250, 0, 10, 10);
    Nested = CreateChild(First, 5, 5, 20, 20);

    TestTree(Root, First, Second, Third, Nested);
    TestGeometry(Root, First, Second, Nested);
    TestState(Root, First, Second);
    TestProperties(First);
    TestMessages(First, Second, Third);
    TestColors();
    TestPainting(Second);
    TestClasses();
    TestDelete(Root, First, Nested);

    /* The host window goes first, the root must still delete cleanly afterwards */
    DestroyWindow(Hwnd);
    Check("delete.root", DeleteHandle(Root) && !GetGadgetTicket(Second), "root teardown");

    printf("%s: %d failure(s)\n", s_FailureCount ? "FAILED" : "PASSED", s_FailureCount);
    return s_FailureCount ? 1 : 0;
}
