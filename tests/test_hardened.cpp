// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/hardened.hpp>
#include <mnemosyne/heap.hpp>
int main()
{
    std::array<std::byte, 4096> bytes{};
    mnemosyne::first_fit_heap<32> heap(bytes);
    mnemosyne::hardened_resource<4> guarded(mnemosyne::as_resource(heap));
    auto a = guarded.allocate(17, 64);
    assert(a);
    assert(reinterpret_cast<std::uintptr_t>(a.value.data) % 64 == 0);
    assert(a.value.data[0] == std::byte{0xcd});
    assert(guarded.release(a.value.data + 1) == mnemosyne::error::invalid_pointer);
    a.value.data[17] = std::byte{};
    assert(guarded.release(a.value.data) == mnemosyne::error::corrupt);
    assert(heap.stats().live_allocations == 1);
    a.value.data[17] = std::byte{0xa7};
    assert(guarded.release(a.value.data) == mnemosyne::error::none);
    assert(guarded.release(a.value.data) == mnemosyne::error::invalid_pointer);
    assert(!guarded.allocate(SIZE_MAX));
    std::array<mnemosyne::allocation, 4> live{};
    for (auto& x : live)
    {
        auto item = guarded.allocate(16);
        assert(item);
        x = item.value;
    }
    assert(!guarded.allocate(16));
    for (auto x : live)
        assert(guarded.release(x.data) == mnemosyne::error::none);
    assert(heap.stats().free_bytes == bytes.size());
}
