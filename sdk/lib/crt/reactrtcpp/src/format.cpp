/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     The format string walker for char and wchar_t, compiled once
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <format>

void
std::_Rt_throw_format_error(
    const char *Message)
{
    throw format_error(Message);
}

void
std::_Rt_vformat(
    _Rt_fmt_buffer<char> &Buffer,
    string_view Format,
    format_args Args,
    const locale *Locale)
{
    _Rt_vformat_impl(Buffer, Format, Args, Locale);
}

void
std::_Rt_vformat(
    _Rt_fmt_buffer<wchar_t> &Buffer,
    wstring_view Format,
    wformat_args Args,
    const locale *Locale)
{
    _Rt_vformat_impl(Buffer, Format, Args, Locale);
}

std::string
std::vformat(
    string_view Format,
    format_args Args)
{
    _Rt_fmt_string_buffer<char> Buffer;

    _Rt_vformat_impl(Buffer, Format, Args, nullptr);
    return Buffer._Rt_take();
}

std::wstring
std::vformat(
    wstring_view Format,
    wformat_args Args)
{
    _Rt_fmt_string_buffer<wchar_t> Buffer;

    _Rt_vformat_impl(Buffer, Format, Args, nullptr);
    return Buffer._Rt_take();
}

std::string
std::vformat(
    const locale &Locale,
    string_view Format,
    format_args Args)
{
    _Rt_fmt_string_buffer<char> Buffer;

    _Rt_vformat_impl(Buffer, Format, Args, &Locale);
    return Buffer._Rt_take();
}

std::wstring
std::vformat(
    const locale &Locale,
    wstring_view Format,
    wformat_args Args)
{
    _Rt_fmt_string_buffer<wchar_t> Buffer;

    _Rt_vformat_impl(Buffer, Format, Args, &Locale);
    return Buffer._Rt_take();
}
