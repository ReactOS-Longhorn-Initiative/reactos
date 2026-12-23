/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that plays a horizontal strip of image frames
 * COPYRIGHT:   Copyright 2024 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

namespace DirectUI
{

/* Every virtual here overrides an Element virtual, no new vtable slots */
class UILIB_API AnimationStrip : public Element
{
public:
    AnimationStrip(_In_ const AnimationStrip& Other);
    AnimationStrip();
    AnimationStrip& operator=(_In_ const AnimationStrip& Other);
    virtual ~AnimationStrip();

    static long __stdcall Create(_In_opt_ Element* Parent, _Inout_opt_ unsigned long* DeferCookie,
                                 _Outptr_ Element** Result);
    static const PropertyInfo* __stdcall FrameDurationProp();
    static const PropertyInfo* __stdcall FrameIndexProp();
    static const PropertyInfo* __stdcall FrameWidthProp();
    static IClassInfo* __stdcall GetClassInfoPtr();
    static const PropertyInfo* __stdcall PlayProp();
    static long __stdcall Register();
    static void __stdcall SetClassInfoPtr(_In_opt_ IClassInfo* ClassInfo);

    int GetFrameDuration();
    int GetFrameIndex();
    int GetFrameWidth();
    bool GetPlay();
    long Initialize(_In_ unsigned int CreateFlags, _In_opt_ Element* Parent,
                    _Inout_opt_ unsigned long* DeferCookie);
    long SetFrameDuration(_In_ int Duration);
    long SetFrameIndex(_In_ int Index);
    long SetFrameWidth(_In_ int Width);
    long SetPlay(_In_ bool Play);
    virtual IClassInfo* GetClassInfoW();

protected:
    virtual void OnDestroy();
    virtual void OnPropertyChanged(_In_ const PropertyInfo* Property, _In_ int Index,
                                   _In_opt_ Value* OldValue, _In_opt_ Value* NewValue);
    virtual void Paint(_In_ HDC Dc, _In_ const RECT* Bounds, _In_opt_ const RECT* Invalid,
                       _Out_opt_ RECT* SkipBorder, _Out_opt_ RECT* SkipContent);

    void AdvanceFrame();
    long LoadImagesIntoAnimationStrip();
    void OnAction(_In_ GMA_ACTIONINFO* Action);

    static void __stdcall RawActionProc(_In_ GMA_ACTIONINFO* Action);

private:
    long LoadCommonControlExports();
    long Start();
    void Stop();
    void UnloadCommonControlExports();
    static IClassInfo* s_pClassInfo;
};

} // namespace DirectUI
