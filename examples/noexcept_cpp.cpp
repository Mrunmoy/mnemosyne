// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/failure_policy.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
#include <vector>
[[noreturn]] void fatal_allocation(mnemosyne::runtime::failure_info) noexcept
{
    std::abort(); // Replace with the application's non-returning fault/reset handler.
}
int main()
{
    static std::array<std::byte, 16384> memory{};
    static mnemosyne::first_fit_heap<64> heap(memory);
    mnemosyne::runtime::set_failure_handler(fatal_allocation);
    example::check(mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)),
                   "register before clients");
    {
        std::vector<int> values(64, 42);
        example::check(values.back() == 42, "exception-disabled vector");
        example::check(::operator new(memory.size() * 2, std::nothrow) == nullptr,
                       "nothrow exhaustion");
    }
    example::check(mnemosyne::runtime::live_allocations() == 0, "noexcept recovery");
    return example::passed("noexcept_cpp");
}
