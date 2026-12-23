/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Animated movie element
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 *              Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* TODO: find a better home for this class */
class UILIB_API Movie : public Element
{
public:
    Movie(_In_ const Movie& Other);
    Movie();
    virtual ~Movie();
    Movie& operator=(_In_ const Movie& Other);

    static HRESULT WINAPI Create(_In_ UINT ActiveFlags, _In_ Element* Parent,
                                 _Inout_opt_ DWORD* DeferCookie, _Outptr_ Element** Result);
    static HRESULT WINAPI Create(_In_ Element* Parent, _Inout_opt_ DWORD* DeferCookie,
                                 _Outptr_ Element** Result);
    static UID WINAPI AdvanceFrame();
    static void WINAPI SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);
    static void WINAPI RawActionProc(_In_ GMA_ACTIONINFO* ActionInfo);
    static HRESULT WINAPI Register();
    static IClassInfo* WINAPI GetClassInfoPtr();
    static const PropertyInfo* WINAPI AutoStartProp();
    static const PropertyInfo* WINAPI AutoStopProp();
    static const PropertyInfo* WINAPI CompositingQualityProp();
    static const PropertyInfo* WINAPI DrawOutlinesProp();
    static const PropertyInfo* WINAPI InterpolationModeProp();
    static const PropertyInfo* WINAPI PathProp();
    static const PropertyInfo* WINAPI PixelOffsetModeProp();
    static const PropertyInfo* WINAPI PlayAllFramesModeProp();
    static const PropertyInfo* WINAPI RepeatProp();
    static const PropertyInfo* WINAPI SmoothingModeProp();

    void Forward();
    bool GetAutoStart();
    bool GetAutoStop();
    int GetCompositingQuality();
    bool GetDrawOutlines();
    int GetInterpolationMode();
    LPCWSTR GetPath(_Outptr_ Value** ValueOut);
    int GetPixelOffsetMode();
    bool GetPlayAllFramesMode();
    bool GetRepeat();
    int GetSmoothingMode();
    HRESULT LoadFromPath(_In_z_ LPCWSTR Path);
    HRESULT LoadFromResource(_In_ HINSTANCE Instance, _In_ int ResourceId);
    void Pause();
    void Play();
    void Resume();
    void Rewind();
    HRESULT SetAutoStart(_In_ bool AutoStart);
    HRESULT SetAutoStop(_In_ bool AutoStop);
    HRESULT SetCompositingQuality(_In_ int CompositingQuality);
    HRESULT SetDrawOutlines(_In_ bool DrawOutlines);
    HRESULT SetInterpolationMode(_In_ int InterpolationMode);
    HRESULT SetPath(_In_z_ LPCWSTR Path);
    HRESULT SetPixelOffsetMode(_In_ int PixelOffsetMode);
    HRESULT SetPlayAllFramesMode(_In_ bool PlayAllFramesMode);
    HRESULT SetRepeat(_In_ bool Repeat);
    HRESULT SetSmoothingMode(_In_ int SmoothingMode);
    void doAction(_In_ GMA_ACTIONINFO* ActionInfo);

    virtual IClassInfo* GetClassInfoW();

    virtual void OnDestroy();
    virtual void OnEvent(_In_ Event* EventData);
    virtual void OnHosted(_In_ Element* NewHost);
    virtual void Paint(_In_ HDC DeviceContext, _In_ const RECT* Bounds,
                       _In_opt_ const RECT* Invalid, _Out_opt_ RECT* SkipBorder,
                       _Out_opt_ RECT* SkipContent);

private:
    static IClassInfo* s_pClassInfo;
    void advanceFrameActionStart();
    void advanceFrameActionStop();
};

} // namespace DirectUI
