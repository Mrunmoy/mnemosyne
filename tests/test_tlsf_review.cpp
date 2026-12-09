// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mnemosyne/tlsf_bounded.hpp>

template <bool Checked>
void arithmetic_edges()
{
    alignas(4096) std::array<std::byte, 8192> memory;
    mnemosyne::tlsf_bounded<Checked> heap;
    assert(heap.initialize(memory) == mnemosyne::error::none);
    for (unsigned bit = 1; bit < std::numeric_limits<std::size_t>::digits; ++bit)
    {
        const auto power = std::size_t{1} << bit;
        for (std::size_t request : {power - 1, power, power + 1})
        {
            auto a = heap.allocate(request, 16);
            if (a)
            {
                assert(request <= memory.size());
                std::memset(a.value.data, 0x73, request);
                assert(heap.release(a.value.data) == mnemosyne::error::none);
            }
            else
                assert(a.status == mnemosyne::error::exhausted ||
                       a.status == mnemosyne::error::overflow);
            auto aligned = heap.allocate(17, power);
            if (aligned)
            {
                assert(reinterpret_cast<std::uintptr_t>(aligned.value.data) % power == 0);
                assert(heap.release(aligned.value.data) == mnemosyne::error::none);
            }
            else
                assert(aligned.status == mnemosyne::error::exhausted ||
                       aligned.status == mnemosyne::error::overflow);
            assert(heap.verify() == mnemosyne::error::none);
            assert(heap.stats().free_bytes == memory.size());
        }
    }
    assert(heap.allocate(17, std::numeric_limits<std::size_t>::max()).status ==
           mnemosyne::error::invalid_argument);
}
int main()
{
    arithmetic_edges<false>();
    arithmetic_edges<true>();
    using namespace mnemosyne;
    alignas(4096) std::array<std::byte, 8192> backing;
    std::size_t successes = 0, exhausted = 0;
    for (std::size_t capacity : {128u, 256u, 512u, 1024u, 4096u})
    {
        for (std::size_t alignment : {1u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u})
        {
            for (std::size_t size = 1; size <= 512; ++size)
            {
                backing.fill(std::byte{0x6d});
                tlsf_bounded<true> heap;
                assert(heap.initialize(std::span<std::byte>{backing}.subspan(64, capacity)) ==
                       error::none);
                auto a = heap.allocate(size, alignment);
                if (a)
                {
                    auto start = reinterpret_cast<std::uintptr_t>(backing.data() + 64);
                    auto address = reinterpret_cast<std::uintptr_t>(a.value.data);
                    assert(address >= start && address - start < capacity);
                    assert(size <= capacity - (address - start));
                    assert(address % alignment == 0);
                    std::memset(a.value.data, 0x3a, size);
                    assert(heap.verify() == error::none);
                    auto failed = heap.reallocate(a.value.data, capacity * 2, alignment);
                    assert(!failed);
                    for (std::size_t i = 0; i < size; ++i)
                        assert(a.value.data[i] == std::byte{0x3a});
                    assert(heap.release(a.value.data) == error::none);
                    ++successes;
                }
                else
                {
                    assert(a.status == error::exhausted);
                    ++exhausted;
                }
                assert(heap.verify() == error::none);
                assert(heap.stats().free_bytes == capacity);
                for (std::size_t i = 0; i < 64; ++i)
                    assert(backing[i] == std::byte{0x6d});
                for (std::size_t i = 64 + capacity; i < backing.size(); ++i)
                    assert(backing[i] == std::byte{0x6d});
            }
        }
    }
    // A bounded TLSF live header must have the fixed header-to-payload offset.
    // Modify the size_t field's representation without creating an invalid pointer value.
    {
        tlsf_bounded<true> heap;
        assert(heap.initialize(backing) == error::none);
        auto a = heap.allocate(200);
        assert(a);
        std::size_t offset{};
        std::memcpy(&offset, backing.data() + 2 * sizeof(std::size_t), sizeof(offset));
        assert(offset == static_cast<std::size_t>(a.value.data - backing.data()));
        ++offset;
        std::memcpy(backing.data() + 2 * sizeof(std::size_t), &offset, sizeof(offset));
        assert(heap.verify() == error::corrupt);
        assert(heap.release(a.value.data + 1) == error::corrupt);
        --offset;
        std::memcpy(backing.data() + 2 * sizeof(std::size_t), &offset, sizeof(offset));
        assert(heap.release(a.value.data) == error::none);
    }
    std::printf("tlsf independent boundary review: successes=%zu exhaustion=%zu cases=%zu\n",
                successes, exhausted, successes + exhausted);
}
