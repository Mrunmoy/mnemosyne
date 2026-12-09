// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/tlsf_bounded.hpp>
int main()
{
    using configured = mnemosyne::tlsf_bounded<true, 65536, 4>;
    static_assert(sizeof(configured) < sizeof(mnemosyne::tlsf_bounded<true>));
    alignas(4096) std::array<std::byte, 65536> memory{};
    configured heap;
    assert(heap.initialize(memory) == mnemosyne::error::none);
    auto a = heap.allocate(123, 256);
    assert(a);
    assert(heap.release(a.value.data) == mnemosyne::error::none);
    assert(!heap.allocate(SIZE_MAX));
    assert(!heap.allocate(65536));
    assert(heap.verify() == mnemosyne::error::none);
    auto whole = heap.allocate(memory.size() - configured::header_bytes(), 1);
    assert(whole);
    assert(!heap.allocate(1));
    assert(heap.release(whole.value.data) == mnemosyne::error::none);
    alignas(16) std::array<std::byte, 65552> too_large{};
    assert(heap.initialize(too_large) == mnemosyne::error::invalid_argument);
    assert(heap.stats().capacity == memory.size() && heap.verify() == mnemosyne::error::none);
    alignas(4096) std::array<std::byte, 10000> irregular{};
    mnemosyne::tlsf_bounded<true, 10000, 4, 1, 8> small_alignment;
    assert(small_alignment.initialize(irregular) == mnemosyne::error::none);
    auto boundary = small_alignment.allocate(8192 - small_alignment.header_bytes(), 1);
    assert(boundary);
    assert(small_alignment.release(boundary.value.data) == mnemosyne::error::none);
    assert(small_alignment.verify() == mnemosyne::error::none);
    mnemosyne::tlsf_bounded<true, 10000, 4, 1, 64> large_alignment;
    assert(large_alignment.initialize(irregular) == mnemosyne::error::none);
    assert(large_alignment.stats().capacity == 9984);
    boundary = large_alignment.allocate(8192 - large_alignment.header_bytes(), 64);
    assert(boundary);
    assert(reinterpret_cast<std::uintptr_t>(boundary.value.data) % 64 == 0);
    assert(large_alignment.release(boundary.value.data) == mnemosyne::error::none);
    assert(large_alignment.verify() == mnemosyne::error::none);
    alignas(64) std::array<std::byte, 10016> too_large_irregular{};
    assert(large_alignment.initialize(too_large_irregular) == mnemosyne::error::invalid_argument);
    assert(large_alignment.stats().capacity == 9984 &&
           large_alignment.verify() == mnemosyne::error::none);
}
