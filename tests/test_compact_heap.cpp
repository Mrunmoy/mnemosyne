// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstring>
#include <limits>
#include <mnemosyne/compact_heap.hpp>
int main()
{
    using namespace mnemosyne;
    alignas(4096) std::array<std::byte, 8192> storage{};
    compact_heap heap;
    assert(heap.initialize(storage) == error::none);
    auto initial = heap.stats();
    assert(initial.free_bytes == storage.size());
    assert(!heap.allocate(0));
    assert(!heap.allocate(1, 3));
    assert(!heap.allocate(SIZE_MAX));
    auto a = heap.allocate(13, 256);
    auto b = heap.allocate(128, 64);
    assert(a && b);
    assert(reinterpret_cast<std::uintptr_t>(a.value.data) % 256 == 0);
    std::memset(a.value.data, 0x5a, 13);
    assert(heap.release(a.value.data + 1) == error::invalid_pointer);
    assert(heap.initialize(storage) == error::busy);
    assert(!heap.reallocate(a.value.data, SIZE_MAX, 256));
    for (unsigned i = 0; i < 13; ++i)
        assert(a.value.data[i] == std::byte{0x5a});
    auto grown = heap.reallocate(a.value.data, 300, 256);
    assert(grown);
    for (unsigned i = 0; i < 13; ++i)
        assert(grown.value.data[i] == std::byte{0x5a});
    assert(heap.release(b.value.data) == error::none);
    assert(heap.release(grown.value.data) == error::none);
    assert(heap.verify() == error::none && heap.stats().free_bytes == initial.free_bytes);
    assert(heap.release(grown.value.data) == error::invalid_pointer);
    auto zero = heap.callocate(32, 8);
    assert(zero);
    for (unsigned i = 0; i < 256; ++i)
        assert(zero.value.data[i] == std::byte{});
    assert(heap.release(zero.value.data) == error::none);
    assert(heap.allocate(storage.size() - heap.header_bytes(), 1));
    assert(!heap.allocate(1));
}
