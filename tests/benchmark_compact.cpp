// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/tlsf.hpp>
#include <mnemosyne/tlsf_bounded.hpp>

namespace
{
constexpr std::size_t budget = 65536, iterations = 20000;
struct live
{
    mnemosyne::allocation a{};
    unsigned char pattern{};
};
void require(bool condition)
{
    if (!condition)
        std::abort();
}
template <class Heap>
void run(const char* name, Heap& heap, std::size_t backing)
{
    std::array<live, 64> slots{};
    std::array<long long, iterations> allocations{}, releases{};
    std::size_t ac = 0, rc = 0, ok = 0, failed = 0;
    double worst_fragmentation = 0;
    unsigned random = 0x40d3218u;
    auto next = [&]
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    };
    auto check = [](live s)
    {
        for (std::size_t j = 0; j < s.a.size; ++j)
            require(static_cast<unsigned char>(s.a.data[j]) == s.pattern);
    };
    auto initial = heap.stats().free_bytes;
    for (std::size_t step = 0; step < iterations; ++step)
    {
        auto& s = slots[next() % slots.size()];
        auto size = std::size_t(next() % 2048 + 1);
        auto pattern = static_cast<unsigned char>(next());
        if (s.a.data)
        {
            check(s);
            auto begin = std::chrono::steady_clock::now();
            auto result = heap.release(s.a.data);
            auto end = std::chrono::steady_clock::now();
            require(result == mnemosyne::error::none);
            releases[rc++] =
                std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
            s = {};
        }
        auto begin = std::chrono::steady_clock::now();
        auto result = heap.allocate(size, 16);
        auto end = std::chrono::steady_clock::now();
        allocations[ac++] =
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
        if (result)
        {
            ++ok;
            auto address = reinterpret_cast<std::uintptr_t>(result.value.data);
            require(address % 16 == 0);
            for (const auto& other : slots)
                if (other.a.data)
                {
                    auto oa = reinterpret_cast<std::uintptr_t>(other.a.data);
                    require(address + size <= oa || oa + other.a.size <= address);
                }
            s = {result.value, pattern};
            std::memset(s.a.data, pattern, size);
        }
        else
        {
            ++failed;
            require(result.status == mnemosyne::error::exhausted);
        }
        if (step % 512 == 0)
        {
            require(heap.verify() == mnemosyne::error::none);
            auto stats = heap.stats();
            if (stats.free_bytes)
                worst_fragmentation =
                    std::max(worst_fragmentation,
                             1.0 - double(stats.largest_free_block) / double(stats.free_bytes));
            for (const auto& slot : slots)
                check(slot);
        }
    }
    std::size_t cleanup = 0;
    for (auto& s : slots)
        if (s.a.data)
        {
            check(s);
            require(heap.release(s.a.data) == mnemosyne::error::none);
            ++cleanup;
        }
    require(heap.verify() == mnemosyne::error::none);
    require(heap.stats().free_bytes == initial);
    require(ok == rc + cleanup);
    auto print = [](const char* operation, auto& values, std::size_t count)
    {
        std::sort(values.begin(), values.begin() + count);
        std::printf(
            "  %s samples=%zu min_ns=%lld p50_ns=%lld p95_ns=%lld p99_ns=%lld max_ns=%lld\n",
            operation, count, values[0], values[count / 2], values[count * 95 / 100],
            values[count * 99 / 100], values[count - 1]);
    };
    std::printf("%s total_budget=%zu object_bytes=%zu backing_bytes=%zu successful_allocations=%zu "
                "releases_including_cleanup=%zu expected_failures=%zu peak_block_bytes=%zu "
                "worst_sampled_external_fragmentation=%.6f recovered_bytes=%zu\n",
                name, budget, sizeof(Heap), backing, ok, rc + cleanup, failed,
                heap.stats().peak_allocated_bytes, worst_fragmentation, heap.stats().free_bytes);
    print("allocate", allocations, ac);
    print("release", releases, rc);
}
} // namespace
int main()
{
    using first_fit = mnemosyne::first_fit_heap<256>;
    constexpr auto first_bytes = (budget - sizeof(first_fit)) & ~std::size_t{15};
    {
        alignas(4096) std::array<std::byte, first_bytes> backing{};
        first_fit heap{std::span<std::byte>{backing.data(), first_bytes}};
        run("first_fit", heap, first_bytes);
    }
    {
        mnemosyne::segregated_heap heap;
        constexpr auto second_bytes = (budget - sizeof(heap)) & ~std::size_t{15};
        alignas(4096) std::array<std::byte, second_bytes> backing{};
        require(heap.initialize(std::span<std::byte>{backing.data(), second_bytes}) ==
                mnemosyne::error::none);
        run("experimental_segregated", heap, second_bytes);
    }
    {
        mnemosyne::tlsf_bounded<> heap;
        constexpr auto bounded_bytes = (budget - sizeof(heap)) & ~std::size_t{15};
        alignas(4096) std::array<std::byte, bounded_bytes> backing{};
        require(heap.initialize(backing) == mnemosyne::error::none);
        run("tlsf_bounded_unchecked", heap, bounded_bytes);
    }

    {
        mnemosyne::compact_heap heap;
        constexpr auto bytes = (budget - sizeof(heap)) & ~std::size_t{15};
        alignas(4096) std::array<std::byte, bytes> backing{};
        require(heap.initialize(backing) == mnemosyne::error::none);
        run("compact_first_fit", heap, bytes);
    }
    {
        mnemosyne::tlsf_bounded<false, 65536, 4> heap;
        constexpr auto bytes = (budget - sizeof(heap)) & ~std::size_t{15};
        alignas(4096) std::array<std::byte, bytes> backing{};
        require(heap.initialize(backing) == mnemosyne::error::none);
        run("tlsf_64k_S4", heap, bytes);
    }
}
