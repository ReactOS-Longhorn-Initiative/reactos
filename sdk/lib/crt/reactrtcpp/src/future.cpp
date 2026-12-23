/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     future_category and the future_error throw helper
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

#include <future>
#include <rtcpp/throw.h>

namespace
{
    /* Fixed identity, so codes compare equal across modules; 1 and 2 are generic and system */
    constexpr unsigned long long RtcppFutureIdentity = 3;

    class RtcppFutureCategory final : public std::error_category
    {
    public:
        constexpr RtcppFutureCategory() noexcept : error_category(RtcppFutureIdentity)
        {
        }

        const char *
        name() const noexcept override
        {
            return "future";
        }

        std::string
        message(
            int Value) const override
        {
            switch (static_cast<std::future_errc>(Value))
            {
            case std::future_errc::broken_promise:
                return "broken promise";
            case std::future_errc::future_already_retrieved:
                return "future already retrieved";
            case std::future_errc::promise_already_satisfied:
                return "promise already satisfied";
            case std::future_errc::no_state:
                return "no associated state";
            default:
                return "unknown future error";
            }
        }
    };

    constinit RtcppFutureCategory RtcppFuture;
}

const std::error_category &
std::future_category() noexcept
{
    return RtcppFuture;
}

void
std::_Rt_throw_future_error(
    int Code)
{
    throw future_error(static_cast<future_errc>(Code));
}
