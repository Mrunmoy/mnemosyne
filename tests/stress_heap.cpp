// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mnemosyne/heap.hpp>
struct live
{
    std::byte* pointer{};
    std::size_t size{};
    unsigned char pattern{};
};
int main(int argc, char** argv)
{
    const auto operations = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 100000;
    std::uint64_t rng = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1984;
    const auto seed = rng;
    auto random = [&]
    {
        rng ^= rng << 13;
        rng ^= rng >> 7;
        rng ^= rng << 17;
        return rng;
    };
    alignas(4096) std::array<std::byte, 32768> storage{};
    mnemosyne::first_fit_heap<256> heap(storage);
    std::array<live, 96> slots{};
    std::size_t allocations = 0, releases = 0, reallocations = 0, failures = 0, peak = 0;
    auto verify = [&](const live& item)
    {
        if (!item.pointer)
            return;
        auto address = reinterpret_cast<std::uintptr_t>(item.pointer),
             base = reinterpret_cast<std::uintptr_t>(storage.data());
        assert(address >= base && address - base <= storage.size() - item.size);
        for (std::size_t j = 0; j < item.size; ++j)
            assert(static_cast<unsigned char>(item.pointer[j]) == item.pattern);
    };
    auto start = std::chrono::steady_clock::now();
    for (std::uint64_t step = 0; step < operations; ++step)
    {
        auto& slot = slots[random() % slots.size()];
        if (slot.pointer)
        {
            verify(slot);
            if (random() % 4 == 0)
            {
                auto n = 1 + random() % 2048;
                auto resized = heap.reallocate(slot.pointer, n);
                if (resized)
                {
                    for (std::size_t j = 0; j < (slot.size < n ? slot.size : n); ++j)
                        assert(static_cast<unsigned char>(resized.value.data[j]) == slot.pattern);
                    slot.pointer = resized.value.data;
                    slot.size = n;
                    std::memset(slot.pointer, slot.pattern, n);
                    ++reallocations;
                }
                else
                {
                    ++failures;
                    verify(slot);
                }
            }
            else
            {
                assert(heap.release(slot.pointer) == mnemosyne::error::none);
                slot = {};
                ++releases;
            }
        }
        else
        {
            auto n = 1 + random() % 1024;
            auto alignment = std::size_t{1} << (random() % 9);
            auto a = heap.allocate(n, alignment);
            if (a)
            {
                assert(reinterpret_cast<std::uintptr_t>(a.value.data) % alignment == 0);
                slot = {a.value.data, n, static_cast<unsigned char>(random())};
                std::memset(slot.pointer, slot.pattern, n);
                ++allocations;
            }
            else
                ++failures;
        }
        // Independent live interval oracle, including after reallocation.
        if (slot.pointer)
            for (const auto& other : slots)
                if (&other != &slot && other.pointer)
                    assert(slot.pointer + slot.size <= other.pointer ||
                           other.pointer + other.size <= slot.pointer);
        assert(heap.verify() == mnemosyne::error::none);
        if (step % 1024 == 0)
            for (const auto& s : slots)
                verify(s);
        auto stats = heap.stats();
        assert(stats.free_bytes + stats.allocated_bytes == storage.size());
        if (stats.allocated_bytes > peak)
            peak = stats.allocated_bytes;
    }
    for (auto& slot : slots)
        if (slot.pointer)
        {
            verify(slot);
            assert(heap.release(slot.pointer) == mnemosyne::error::none);
            ++releases;
        }
    assert(heap.verify() == mnemosyne::error::none && heap.stats().free_bytes == storage.size());
    auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf(
        "seed=%llu attempted=%llu allocations=%zu releases=%zu reallocations=%zu "
        "expected_failures=%zu payload_errors=0 recovered=%zu peak=%zu metadata=%zu seconds=%.6f\n",
        static_cast<unsigned long long>(seed), operations, allocations, releases, reallocations,
        failures, heap.stats().free_bytes, peak, sizeof(heap), seconds);
}
