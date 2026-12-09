// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cstdlib>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <vector>
int main()
{
    static std::array<std::byte, 65536> storage{};
    static mnemosyne::first_fit_heap<128> heap(storage);
    if (mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)) !=
        mnemosyne::error::none)
        return 1;
    {
        auto* p = std::malloc(128);
        if (!p)
            return 2;
        const auto address = reinterpret_cast<std::uintptr_t>(p),
                   base = reinterpret_cast<std::uintptr_t>(storage.data());
        if (address < base || address - base >= storage.size())
            return 3;
        std::free(p);
        std::vector<int> values;
        values.assign(128, 17);
        if (values[127] != 17)
            return 4;
    }
    return heap.stats().live_allocations ? 5 : 0;
}
