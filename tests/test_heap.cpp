// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstring>
#include <limits>
#include <mnemosyne/heap.hpp>
int main()
{
    alignas(256) std::array<std::byte, 4096> memory{};
    mnemosyne::first_fit_heap<128> heap(memory);
    auto initial = heap.stats();
    assert(initial.free_bytes == memory.size());
    assert(!heap.allocate(0));
    assert(!heap.allocate(8, 3));
    assert(!heap.allocate(std::numeric_limits<std::size_t>::max()));
    auto a = heap.allocate(100, 64);
    auto b = heap.allocate(300, 256);
    assert(a && b);
    assert(reinterpret_cast<std::uintptr_t>(b.value.data) % 256 == 0);
    std::memset(a.value.data, 0xa5, 100);
    assert(heap.release(a.value.data + 1) == mnemosyne::error::invalid_pointer);
    assert(heap.release(memory.data() + 4095) == mnemosyne::error::invalid_pointer);
    auto fail = heap.reallocate(a.value.data, 8192);
    assert(!fail);
    for (int i = 0; i < 100; ++i)
        assert(a.value.data[i] == std::byte{0xa5});
    auto grown = heap.reallocate(a.value.data, 200);
    assert(grown);
    for (int i = 0; i < 100; ++i)
        assert(grown.value.data[i] == std::byte{0xa5});
    assert(heap.release(grown.value.data) == mnemosyne::error::none);
    assert(heap.release(b.value.data) == mnemosyne::error::none);
    assert(heap.verify() == mnemosyne::error::none);
    assert(heap.stats().free_bytes == initial.free_bytes);
    auto c = heap.callocate(32, 16);
    assert(c);
    for (int i = 0; i < 512; ++i)
        assert(c.value.data[i] == std::byte{});
    assert(!heap.callocate(std::numeric_limits<std::size_t>::max(), 2));
    assert(heap.release(c.value.data) == mnemosyne::error::none);
    assert(heap.release(c.value.data) != mnemosyne::error::none);
    auto whole = heap.allocate(memory.size(), 1);
    assert(whole);
    assert(!heap.allocate(1));
    assert(heap.release(whole.value.data) == mnemosyne::error::none);
    mnemosyne::first_fit_heap<1> minimal(memory);
    auto one = minimal.allocate(10);
    assert(one);
    assert(!minimal.allocate(1));
    assert(minimal.release(one.value.data) == mnemosyne::error::none);
}
