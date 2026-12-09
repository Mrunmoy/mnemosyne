// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cstdlib>
#include <mnemosyne/failure_policy.hpp>
namespace mnemosyne::runtime
{
namespace
{
constinit failure_handler handler{};
}
failure_handler set_failure_handler(failure_handler next) noexcept
{
    auto previous = handler;
    handler = next;
    return previous;
}
[[noreturn]] void allocation_fatal(failure_info info) noexcept
{
    if (handler)
        handler(info);
    std::abort();
}
} // namespace mnemosyne::runtime
