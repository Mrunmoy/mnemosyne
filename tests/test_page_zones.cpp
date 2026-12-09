// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/page_zones.hpp>
int main()
{
    using namespace mnemosyne;
    std::array<std::uint64_t, 1> a_bits{}, b_bits{};
    std::array<page_record, 4> a_meta{}, b_meta{};
    page_allocator a, b;
    assert(a.initialize(0x100000, 4096, 4, a_bits, a_meta) == error::none);
    assert(b.initialize(0x100000000ULL, 4096, 3, b_bits, b_meta) == error::none);
    std::array<page_zone, 2> zones{{{&a, 1}, {&b, 3}}};
    page_zone_manager manager;
    assert(manager.initialize(zones) == error::none);
    auto dma = manager.allocate(2, 1, 2);
    assert(dma && dma.value.zone_index == 1);
    assert(manager.allocate(1, 1, 4).status == error::incompatible);
    assert(manager.initialize(zones) == error::busy);
    assert(manager.release(dma.value) == error::none);
    auto full = manager.allocate(4, 1, 1);
    assert(full && full.value.zone_index == 0);
    assert(manager.allocate(1, 1, 1).status == error::exhausted);
    auto fallback = manager.allocate(1, 1, 1, true);
    assert(fallback && fallback.value.zone_index == 1);
    assert(manager.release(fallback.value) == error::none);
    assert(manager.release(full.value) == error::none);
    assert(a.free_pages() == 4 && b.free_pages() == 3);
}
