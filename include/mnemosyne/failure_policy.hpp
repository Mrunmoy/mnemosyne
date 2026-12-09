// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file failure_policy.hpp
 * @brief Non-returning failure policy for exception-disabled adapters.
 * @details Configure the handler before concurrent clients. A handler must not allocate or return;
 * allocation_fatal aborts if a handler returns, or if none is installed. This policy is separate
 * from the exception-enabled global-new replacement.
 * @see docs/runtime-qualification.md
 */
#pragma once
#include <cstddef>
namespace mnemosyne::runtime
{
/** @brief Failure reason; follows the ownership and failure contract of this module. */
enum class failure_reason
{
    allocation_failure,
    size_overflow,
    release_failure
};
/** @brief Failure info; follows the ownership and failure contract of this module. */
struct failure_info
{
    failure_reason reason;
    std::size_t size;
    std::size_t alignment;
};
using failure_handler = void (*)(failure_info) noexcept;
// Configure before starting concurrent clients. A handler must not allocate or
// return. A returning handler is followed by abort; null selects abort directly.
/** @brief Set the startup failure callback; return the previous callback without invoking it. */
failure_handler set_failure_handler(failure_handler) noexcept;
/** @brief Invoke the configured callback and abort if it returns; never return to the caller. */
[[noreturn]] void allocation_fatal(failure_info) noexcept;
} // namespace mnemosyne::runtime
