/*
 * PROJECT:     ReactUI Project
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     The DirectComposition interfaces duser presents through
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#pragma once

/*
 * The PSDK has no dcomp.h. Declaration order matches the Windows SDK because
 * MSVC lays out overloaded virtuals by it.
 */

#include <dxgi1_2.h>
#include <dcommon.h>

struct DCOMPOSITION_FRAME_STATISTICS;
struct IDCompositionAnimation;
struct IDCompositionClip;
struct IDCompositionEffect;
struct IDCompositionEffectGroup;
struct IDCompositionMatrixTransform;
struct IDCompositionMatrixTransform3D;
struct IDCompositionRectangleClip;
struct IDCompositionRotateTransform;
struct IDCompositionRotateTransform3D;
struct IDCompositionScaleTransform;
struct IDCompositionScaleTransform3D;
struct IDCompositionSkewTransform;
struct IDCompositionTransform;
struct IDCompositionTransform3D;
struct IDCompositionTranslateTransform;
struct IDCompositionTranslateTransform3D;
struct IDCompositionVirtualSurface;
struct IDCompositionTarget;
struct IDCompositionVisual;
struct IDCompositionSurface;

struct __declspec(uuid("C37EA93A-E7AA-450D-B16F-9746CB0407F3")) __declspec(novtable)
IDCompositionDevice : public IUnknown
{
    STDMETHOD(Commit)() PURE;
    STDMETHOD(WaitForCommitCompletion)() PURE;
    STDMETHOD(GetFrameStatistics)(_Out_ DCOMPOSITION_FRAME_STATISTICS* Statistics) PURE;
    STDMETHOD(CreateTargetForHwnd)(_In_ HWND Hwnd, _In_ BOOL Topmost,
                                   _Outptr_ IDCompositionTarget** Target) PURE;
    STDMETHOD(CreateVisual)(_Outptr_ IDCompositionVisual** Visual) PURE;
    STDMETHOD(CreateSurface)(_In_ UINT Width, _In_ UINT Height, _In_ DXGI_FORMAT PixelFormat,
                             _In_ DXGI_ALPHA_MODE AlphaMode,
                             _Outptr_ IDCompositionSurface** Surface) PURE;
    STDMETHOD(CreateVirtualSurface)(_In_ UINT InitialWidth, _In_ UINT InitialHeight,
                                    _In_ DXGI_FORMAT PixelFormat, _In_ DXGI_ALPHA_MODE AlphaMode,
                                    _Outptr_ IDCompositionVirtualSurface** VirtualSurface) PURE;
    STDMETHOD(CreateSurfaceFromHandle)(_In_ HANDLE Handle, _Outptr_ IUnknown** Surface) PURE;
    STDMETHOD(CreateSurfaceFromHwnd)(_In_ HWND Hwnd, _Outptr_ IUnknown** Surface) PURE;
    STDMETHOD(CreateTranslateTransform)(_Outptr_ IDCompositionTranslateTransform** Transform) PURE;
    STDMETHOD(CreateScaleTransform)(_Outptr_ IDCompositionScaleTransform** Transform) PURE;
    STDMETHOD(CreateRotateTransform)(_Outptr_ IDCompositionRotateTransform** Transform) PURE;
    STDMETHOD(CreateSkewTransform)(_Outptr_ IDCompositionSkewTransform** Transform) PURE;
    STDMETHOD(CreateMatrixTransform)(_Outptr_ IDCompositionMatrixTransform** Transform) PURE;
    STDMETHOD(CreateTransformGroup)(_In_reads_(Elements) IDCompositionTransform** Transforms,
                                    _In_ UINT Elements,
                                    _Outptr_ IDCompositionTransform** TransformGroup) PURE;
    STDMETHOD(CreateTranslateTransform3D)(
        _Outptr_ IDCompositionTranslateTransform3D** Transform) PURE;
    STDMETHOD(CreateScaleTransform3D)(_Outptr_ IDCompositionScaleTransform3D** Transform) PURE;
    STDMETHOD(CreateRotateTransform3D)(_Outptr_ IDCompositionRotateTransform3D** Transform) PURE;
    STDMETHOD(CreateMatrixTransform3D)(_Outptr_ IDCompositionMatrixTransform3D** Transform) PURE;
    STDMETHOD(CreateTransform3DGroup)(_In_reads_(Elements) IDCompositionTransform3D** Transforms,
                                      _In_ UINT Elements,
                                      _Outptr_ IDCompositionTransform3D** TransformGroup) PURE;
    STDMETHOD(CreateEffectGroup)(_Outptr_ IDCompositionEffectGroup** EffectGroup) PURE;
    STDMETHOD(CreateRectangleClip)(_Outptr_ IDCompositionRectangleClip** Clip) PURE;
    STDMETHOD(CreateAnimation)(_Outptr_ IDCompositionAnimation** Animation) PURE;
    STDMETHOD(CheckDeviceState)(_Out_ BOOL* IsValid) PURE;
};

struct __declspec(uuid("eacdd04c-117e-4e17-88f4-d1b12b0e3d89")) __declspec(novtable)
IDCompositionTarget : public IUnknown
{
    STDMETHOD(SetRoot)(_In_opt_ IDCompositionVisual* Visual) PURE;
};

struct __declspec(uuid("4d93059d-097b-4651-9a60-f0f25116e2f3")) __declspec(novtable)
IDCompositionVisual : public IUnknown
{
    STDMETHOD(SetOffsetX)(_In_ float OffsetX) PURE;
    STDMETHOD(SetOffsetX)(_In_ IDCompositionAnimation* Animation) PURE;
    STDMETHOD(SetOffsetY)(_In_ float OffsetY) PURE;
    STDMETHOD(SetOffsetY)(_In_ IDCompositionAnimation* Animation) PURE;
    STDMETHOD(SetTransform)(_In_ const D2D_MATRIX_3X2_F& Matrix) PURE;
    STDMETHOD(SetTransform)(_In_opt_ IDCompositionTransform* Transform) PURE;
    STDMETHOD(SetTransformParent)(_In_opt_ IDCompositionVisual* Visual) PURE;
    STDMETHOD(SetEffect)(_In_opt_ IDCompositionEffect* Effect) PURE;
    STDMETHOD(SetBitmapInterpolationMode)(_In_ INT InterpolationMode) PURE;
    STDMETHOD(SetBorderMode)(_In_ INT BorderMode) PURE;
    STDMETHOD(SetClip)(_In_ const D2D_RECT_F& Rect) PURE;
    STDMETHOD(SetClip)(_In_opt_ IDCompositionClip* Clip) PURE;
    STDMETHOD(SetContent)(_In_opt_ IUnknown* Content) PURE;
    STDMETHOD(AddVisual)(_In_ IDCompositionVisual* Visual, _In_ BOOL InsertAbove,
                         _In_opt_ IDCompositionVisual* ReferenceVisual) PURE;
    STDMETHOD(RemoveVisual)(_In_ IDCompositionVisual* Visual) PURE;
    STDMETHOD(RemoveAllVisuals)() PURE;
    STDMETHOD(SetCompositeMode)(_In_ INT CompositeMode) PURE;
};

struct __declspec(uuid("BB8A4953-2C99-4F5A-96F5-4819027FA3AC")) __declspec(novtable)
IDCompositionSurface : public IUnknown
{
    STDMETHOD(BeginDraw)(_In_opt_ const RECT* UpdateRect, _In_ REFIID Iid,
                         _Outptr_ void** UpdateObject, _Out_ POINT* UpdateOffset) PURE;
    STDMETHOD(EndDraw)() PURE;
    STDMETHOD(SuspendDraw)() PURE;
    STDMETHOD(ResumeDraw)() PURE;
    STDMETHOD(Scroll)(_In_opt_ const RECT* ScrollRect, _In_opt_ const RECT* ClipRect,
                      _In_ int OffsetX, _In_ int OffsetY) PURE;
};

EXTERN_C
HRESULT
WINAPI
DCompositionCreateDevice(
    _In_opt_ IDXGIDevice* DxgiDevice, _In_ REFIID Iid, _Outptr_ void** Device);
