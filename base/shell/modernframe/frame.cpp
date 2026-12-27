/*
 * PROJECT:     ReactOS Modern Frame
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Opens a real folder window
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include "modernframe.h"

/** Every browser thread holds a reference, and the event is set when the last one is gone */
class WindowTracker final : public IUnknown
{
public:
    explicit WindowTracker(
        _In_ HANDLE Event) :
        m_Event(Event)
    {
    }

    STDMETHODIMP
    QueryInterface(
        _In_ REFIID Iid,
        _COM_Outptr_ void **Object) override
    {
        if (!IsEqualIID(Iid, IID_IUnknown))
        {
            *Object = NULL;
            return E_NOINTERFACE;
        }

        *Object = static_cast<IUnknown *>(this);
        AddRef();
        return S_OK;
    }

    STDMETHODIMP_(ULONG) AddRef() override
    {
        return InterlockedIncrement(&m_References);
    }

    STDMETHODIMP_(ULONG) Release() override
    {
        LONG References = InterlockedDecrement(&m_References);

        if (!References)
            SetEvent(m_Event);

        return References;
    }

private:
    LONG m_References = 1;
    HANDLE m_Event;
};

static
VOID
WINAPI
PumpUntilSet(
    _In_ HANDLE Event)
{
    MSG Message;

    while (MsgWaitForMultipleObjectsEx(1, &Event, INFINITE, QS_ALLINPUT,
                                       MWMO_INPUTAVAILABLE) == WAIT_OBJECT_0 + 1)
    {
        while (PeekMessageW(&Message, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&Message);
            DispatchMessageW(&Message);
        }
    }
}

HRESULT
WINAPI
RunFrame(
    _In_ PCIDLIST_ABSOLUTE Folder,
    _In_ int ShowCommand)
{
    IFolderWindowHost *Host;
    POINT Position = { 0, 0 };
    HANDLE Event;
    HRESULT Result;

    Result = CreateFrameObject(CLSID_FolderWindowHost, IID_IFolderWindowHost, (void **)&Host);
    if (FAILED(Result))
        return Result;

    Event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!Event)
    {
        Result = HRESULT_FROM_WIN32(GetLastError());
        Host->Release();
        return Result;
    }

    WindowTracker Tracker(Event);
    SHSetInstanceExplorer(&Tracker);

    /* The point only selects the monitor */
    GetCursorPos(&Position);
    Result = Host->OpenAtPoint(Folder, 0, Position, ShowCommand);
    Host->Release();

    Tracker.Release();
    PumpUntilSet(Event);

    SHSetInstanceExplorer(NULL);
    CloseHandle(Event);
    return Result;
}
