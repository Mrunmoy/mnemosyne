// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/heap.hpp>
#include <vector>
int main()
{
    alignas(64) std::array<std::byte, 8192> memory{};
    mnemosyne::first_fit_heap<64> heap(memory);
    try
    {
        mnemosyne::memory_resource resource(mnemosyne::as_resource(heap));
        std::pmr::vector<int> pmr(&resource);
        pmr.assign(64, 42);
        std::vector<int, mnemosyne::allocator<int>> native{
            mnemosyne::allocator<int>(mnemosyne::as_resource(heap))};
        native.assign(pmr.begin(), pmr.end());
        example::check(native.back() == 42, "STL and PMR containers");
    }
    catch (const std::bad_alloc&)
    {
        example::check(false, "unexpected container exhaustion");
    }
    example::check(heap.stats().live_allocations == 0, "resources outlive containers");
    return example::passed("standard_adapters");
}
