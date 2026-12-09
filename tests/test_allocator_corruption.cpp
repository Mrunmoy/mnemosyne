// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
// Fault-injection offsets follow the implementation's standard-layout prefix;
// the behavioral oracle is rejection without changing the live allocation.
int main()
{
    using namespace mnemosyne;
    alignas(64) std::array<std::byte, 4096> memory{};
    compact_heap compact;
    assert(compact.initialize(memory) == error::none);
    auto a = compact.allocate(16);
    assert(a);
    std::memset(a.value.data, 0x51, 16);
    std::uint32_t original;
    std::memcpy(&original, memory.data(), sizeof(original));
    std::uint32_t broken = UINT32_MAX;
    std::memcpy(memory.data(), &broken, sizeof(broken));
    assert(compact.verify() == error::corrupt);
    assert(compact.release(a.value.data) == error::corrupt);
    assert(compact.allocate(1).status == error::corrupt);
    std::memcpy(memory.data(), &original, sizeof(original));
    for (unsigned i = 0; i < 16; ++i)
        assert(a.value.data[i] == std::byte{0x51});
    assert(compact.release(a.value.data) == error::none);
    // Reviewer regression: a live payload offset must remain a block-quantum
    // multiple even when the forged offset still fits inside its block.
    a = compact.allocate(1);
    assert(a);
    a.value.data[0] = std::byte{0x53};
    std::uint32_t payload;
    std::memcpy(&payload, memory.data() + 12, sizeof(payload));
    const auto bad_payload = payload + 1;
    std::memcpy(memory.data() + 12, &bad_payload, sizeof(bad_payload));
    assert(compact.verify() == error::corrupt);
    assert(compact.release(a.value.data) == error::corrupt);
    assert(compact.release(a.value.data + 1) == error::corrupt);
    assert(compact.allocate(1).status == error::corrupt);
    assert(compact.reallocate(a.value.data, 2).status == error::corrupt);
    assert(a.value.data[0] == std::byte{0x53});
    std::memcpy(memory.data() + 12, &payload, sizeof(payload));
    assert(compact.verify() == error::none);
    assert(compact.release(a.value.data) == error::none);
    using heap = tlsf_bounded<true, 4096, 4>;
    heap tlsf;
    assert(tlsf.initialize(memory) == error::none);
    a = tlsf.allocate(16);
    assert(a);
    std::memset(a.value.data, 0x52, 16);
    auto* representation = reinterpret_cast<std::byte*>(&tlsf);
    const auto second_start = heap::first_level_count * heap::second_level_count * sizeof(void*);
    const auto second_offset =
        second_start +
        (std::bit_width(tlsf.stats().largest_free_block) - 1) * sizeof(std::uint16_t);
    std::uint16_t second;
    std::memcpy(&second, representation + second_offset, 2);
    const auto invalid_second = static_cast<std::uint16_t>(second | (1u << 4));
    std::memcpy(representation + second_offset, &invalid_second, 2);
    assert(tlsf.verify() == error::corrupt);
    assert(tlsf.allocate(1).status == error::corrupt);
    assert(tlsf.release(a.value.data) == error::corrupt);
    std::memcpy(representation + second_offset, &second, 2);
    const auto first_offset = (second_start + heap::first_level_count * sizeof(std::uint16_t) +
                               alignof(std::uint64_t) - 1) &
                              ~(alignof(std::uint64_t) - 1);
    std::uint64_t first;
    std::memcpy(&first, representation + first_offset, 8);
    auto invalid_first = first | (std::uint64_t{1} << heap::first_level_count);
    std::memcpy(representation + first_offset, &invalid_first, 8);
    assert(tlsf.verify() == error::corrupt);
    assert(tlsf.allocate(1).status == error::corrupt);
    std::memcpy(representation + first_offset, &first, 8);
    for (unsigned i = 0; i < 16; ++i)
        assert(a.value.data[i] == std::byte{0x52});
    assert(tlsf.release(a.value.data) == error::none);
    assert(tlsf.verify() == error::none);
}
