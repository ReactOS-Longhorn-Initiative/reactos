/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Element that plays a horizontal strip of image frames
 * COPYRIGHT:   Copyright 2025 Mikhail Tyukin <mishakeys20@gmail.com>
 */

#include "precomp.h"

namespace DirectUI
{

IClassInfo* AnimationStrip::s_pClassInfo;

AnimationStrip::AnimationStrip(
    _In_ const AnimationStrip& Other)
{
}

AnimationStrip::AnimationStrip()
{
}

AnimationStrip&
AnimationStrip::operator=(
    _In_ const AnimationStrip& Other)
{
    return *this;
}

AnimationStrip::~AnimationStrip()
{
}

long
WINAPI
AnimationStrip::Create(
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie,
    _Outptr_ Element** Result)
{
    return CreateAndInit<AnimationStrip, unsigned int>(0, Parent, DeferCookie, Result);
}

const PropertyInfo*
WINAPI
AnimationStrip::FrameDurationProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
AnimationStrip::FrameIndexProp()
{
    return NULL;
}

const PropertyInfo*
WINAPI
AnimationStrip::FrameWidthProp()
{
    return NULL;
}

IClassInfo*
WINAPI
AnimationStrip::GetClassInfoPtr()
{
    return NULL;
}

const PropertyInfo*
WINAPI
AnimationStrip::PlayProp()
{
    return NULL;
}

long
WINAPI
AnimationStrip::Register()
{
    return S_OK;
}

void
WINAPI
AnimationStrip::SetClassInfoPtr(
    _In_opt_ IClassInfo* ClassInfo)
{
    s_pClassInfo = ClassInfo;
}

int
AnimationStrip::GetFrameDuration()
{
    return 0;
}

int
AnimationStrip::GetFrameIndex()
{
    return 0;
}

int
AnimationStrip::GetFrameWidth()
{
    return 0;
}

bool
AnimationStrip::GetPlay()
{
    return false;
}

long
AnimationStrip::Initialize(
    _In_ unsigned int CreateFlags,
    _In_opt_ Element* Parent,
    _Inout_opt_ unsigned long* DeferCookie)
{
    long hr = Element::Initialize(CreateFlags, Parent, DeferCookie);

    if (SUCCEEDED(hr))
        hr = LoadCommonControlExports();

    return hr;
}

long
AnimationStrip::SetFrameDuration(
    _In_ int Duration)
{
    return S_OK;
}

long
AnimationStrip::SetFrameIndex(
    _In_ int Index)
{
    return S_OK;
}

long
AnimationStrip::SetFrameWidth(
    _In_ int Width)
{
    return S_OK;
}

long
AnimationStrip::SetPlay(
    _In_ bool Play)
{
    return S_OK;
}

IClassInfo*
AnimationStrip::GetClassInfoW()
{
    return NULL;
}

void
AnimationStrip::OnDestroy()
{
    Element::OnDestroy();
}

void
AnimationStrip::OnPropertyChanged(
    _In_ const PropertyInfo* Property,
    _In_ int Index,
    _In_opt_ Value* OldValue,
    _In_opt_ Value* NewValue)
{
}

void
AnimationStrip::Paint(
    _In_ HDC Dc,
    _In_ const RECT* Bounds,
    _In_opt_ const RECT* Invalid,
    _Out_opt_ RECT* SkipBorder,
    _Out_opt_ RECT* SkipContent)
{
}

void
AnimationStrip::AdvanceFrame()
{
}

long
AnimationStrip::LoadImagesIntoAnimationStrip()
{
    return S_OK;
}

void
AnimationStrip::OnAction(
    _In_ GMA_ACTIONINFO* Action)
{
}

void
WINAPI
AnimationStrip::RawActionProc(
    _In_ GMA_ACTIONINFO* Action)
{
}

long
AnimationStrip::LoadCommonControlExports()
{
    return S_OK;
}

long
AnimationStrip::Start()
{
    return S_OK;
}

void
AnimationStrip::Stop()
{
}

void
AnimationStrip::UnloadCommonControlExports()
{
}

} // namespace DirectUI
