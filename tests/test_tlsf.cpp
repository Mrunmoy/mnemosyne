// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mnemosyne/tlsf.hpp>

int main()
{
    using namespace mnemosyne;
    alignas(4096) std::array<std::byte, 65536> memory{};
    segregated_heap heap;
    assert(heap.initialize(memory) == error::none);
    assert(!heap.allocate(0));
    assert(!heap.allocate(std::numeric_limits<std::size_t>::max()));
    auto initial = heap.stats();
    struct live
    {
        allocation a{};
        unsigned char pattern{};
    };
    std::array<live, 64> slots{};
    unsigned random = 0xabc81237;
    auto next = [&]
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    };
    auto verify_payload = [](const live& s)
    {
        for (std::size_t j = 0; j < s.a.size; ++j)
            assert(static_cast<unsigned char>(s.a.data[j]) == s.pattern);
    };
    std::size_t successful = 0, releases = 0;
    for (unsigned operation = 0; operation < 20000; ++operation)
    {
        auto& slot = slots[next() % slots.size()];
        if (slot.a.data)
        {
            verify_payload(slot);
            if (next() % 3 == 0)
            {
                auto size = std::size_t(next() % 2048 + 1);
                auto a = heap.reallocate(slot.a.data, size, 32);
                if (a)
                {
                    for (std::size_t j = 0; j < (size < slot.a.size ? size : slot.a.size); ++j)
                        assert(static_cast<unsigned char>(a.value.data[j]) == slot.pattern);
                    ++successful;
                    ++releases;
                    slot.a = a.value;
                    std::memset(slot.a.data, slot.pattern, slot.a.size);
                }
                else
                    verify_payload(slot);
            }
            else
            {
                assert(heap.release(slot.a.data) == error::none);
                ++releases;
                slot = {};
            }
        }
        else
        {
            auto size = std::size_t(next() % 2048 + 1);
            auto alignment = std::size_t{1} << (next() % 9);
            auto a = heap.allocate(size, alignment);
            if (a)
            {
                ++successful;
                auto begin = reinterpret_cast<std::uintptr_t>(a.value.data);
                assert(begin % alignment == 0);
                assert(a.value.data >= memory.data() &&
                       a.value.data + size <= memory.data() + memory.size());
                for (const auto& other : slots)
                    if (other.a.data)
                    {
                        auto ob = reinterpret_cast<std::uintptr_t>(other.a.data);
                        assert(begin + size <= ob || ob + other.a.size <= begin);
                    }
                slot = {a.value, static_cast<unsigned char>(next())};
                std::memset(slot.a.data, slot.pattern, size);
            }
        }
        assert(heap.verify() == error::none);
        if (operation % 100 == 0)
            for (const auto& s : slots)
                verify_payload(s);
    }
    for (auto& s : slots)
        if (s.a.data)
        {
            verify_payload(s);
            assert(heap.release(s.a.data) == error::none);
            ++releases;
        }
    assert(successful == releases);
    std::printf(
        "segregated operations=20000 successful_allocations=%zu releases=%zu object_bytes=%zu\n",
        successful, releases, sizeof(segregated_heap));
    assert(heap.stats().free_bytes == initial.free_bytes);
    assert(heap.stats().largest_free_block == initial.largest_free_block);
    auto a = heap.allocate(256, 256);
    assert(a);
    std::memset(a.value.data, 0x5a, 256);
    assert(heap.initialize(memory) == error::busy);
    assert(heap.release(a.value.data + 1) == error::invalid_pointer);
    assert(!heap.reallocate(a.value.data, memory.size()));
    for (std::size_t i = 0; i < 256; ++i)
        assert(a.value.data[i] == std::byte{0x5a});
    assert(heap.release(a.value.data) == error::none);
    assert(heap.release(a.value.data) == error::invalid_pointer);
    assert(heap.verify() == error::none);
    alignas(std::max_align_t) std::array<std::byte, 1024> other{};
    segregated_heap second;
    assert(second.initialize(other) == error::none);
    auto b = second.allocate(16);
    assert(b);
    assert(heap.release(b.value.data) == error::invalid_pointer);
    assert(second.release(b.value.data) == error::none);
    assert(!heap.callocate(std::numeric_limits<std::size_t>::max(), 2));
    auto zeroed = heap.callocate(17, 3);
    assert(zeroed);
    for (std::size_t i = 0; i < 51; ++i)
        assert(zeroed.value.data[i] == std::byte{0});
    assert(heap.release(zeroed.value.data) == error::none);
    std::memset(memory.data(), 0, sizeof(std::size_t));
    assert(heap.verify() == error::corrupt);
    assert(heap.allocate(8).status == error::corrupt);
}
