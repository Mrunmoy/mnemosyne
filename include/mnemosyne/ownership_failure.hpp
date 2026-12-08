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
