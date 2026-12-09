// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/heap.hpp>
#include <vector>
int main()
{
    std::array<std::byte, 8192> storage{};
    mnemosyne::first_fit_heap<32> heap(storage);
    {
        mnemosyne::memory_resource resource(mnemosyne::as_resource(heap));
        std::pmr::vector<int> values(&resource);
        values.assign(128, 42);
        if (values[127] != 42)
            return 1;
    }
    return heap.stats().live_allocations ? 2 : 0;
}
