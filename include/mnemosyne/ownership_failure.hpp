// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file ownership_failure.hpp
 * @brief Failure policy for violated legacy ownership preconditions.
 * @details The handler reports a failed destructor/cleanup ownership contract; it must not return.
 * The fallback trap prevents silently losing an owned allocation. Use persistent recovery records
 * when a refusal is an expected recoverable event.
 * @see docs/recovery.md
 */
#pragma once
#include "core.hpp"

namespace mnemosyne
{
using ownership_failure_handler = void (*)(error) noexcept;
// A handler may record a fatal ownership-contract violation, but must not return.
// The trap is a fallback for a returning handler; no exception runtime is used.
[[noreturn]] inline void
ownership_contract_failure(error status, ownership_failure_handler handler = nullptr) noexcept
{
    if (handler)
        handler(status);
#if defined(__GNUC__) || defined(__clang__)
    __builtin_trap();
#else
#error "Provide a platform fail-stop implementation of ownership_contract_failure for this compiler"
#endif
}
} // namespace mnemosyne
