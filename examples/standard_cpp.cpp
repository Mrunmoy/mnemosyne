// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
#include <vector>
int main()
{
    static std::array<std::byte, 16384> memory{};
    static mnemosyne::first_fit_heap<64> heap(memory);
    example::check(mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)),
                   "register before C++ clients");
    try
    {
        std::vector<int> values(64, 42);
        const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(values.data());
        const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(memory.data());
        example::check(address >= begin && address - begin < memory.size(),
                       "Mnemosyne-backed vector");
        example::check(::operator new(memory.size() * 2, std::nothrow) == nullptr,
                       "nothrow exhaustion");
    }
    catch (const std::bad_alloc&)
    {
        example::check(false, "unexpected container exhaustion");
    }
    example::check(mnemosyne::runtime::live_allocations() == 0, "C++ recovery");
    return example::passed("standard_cpp");
}
