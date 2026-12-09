// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <cstdlib>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
int main()
{
    static std::array<std::byte, 16384> memory{};
    static mnemosyne::first_fit_heap<64> heap(memory);
    example::check(mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)),
                   "register before C clients");
    void* pointer = std::calloc(32, 4);
    example::check(pointer != nullptr, "actual calloc");
    void* replacement = std::realloc(pointer, 256);
    if (!replacement)
    {
        std::free(pointer);
        example::check(false, "realloc; old allocation remained owned");
    }
    const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(replacement);
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(memory.data());
    example::check(address >= begin && address - begin < memory.size(),
                   "Mnemosyne-backed libc allocation");
    std::free(replacement);
    example::check(mnemosyne::runtime::live_allocations() == 0, "C recovery");
    return example::passed("standard_c");
}
