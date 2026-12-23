/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Throw helpers for optional, variant, any and function
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <any>
#include <functional>
#include <optional>
#include <variant>
#include <rtcpp/throw.h>

void
std::_Rt_throw_bad_optional_access()
{
    throw bad_optional_access();
}

void
std::_Rt_throw_bad_variant_access()
{
    throw bad_variant_access();
}

void
std::_Rt_throw_bad_any_cast()
{
    throw bad_any_cast();
}

void
std::_Rt_throw_bad_function_call()
{
    throw bad_function_call();
}
