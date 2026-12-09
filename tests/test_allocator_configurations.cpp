// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
namespace
{
struct live
{
    std::byte* pointer{};
    std::size_t size{}, alignment{1};
    unsigned tag{};
};
unsigned char pattern(const live& x, std::size_t n)
{
    return static_cast<unsigned char>((n * 131u) ^ (n >> 8) ^ x.tag);
}
template <class Heap, std::size_t Bytes>
void exercise(const char* label, std::size_t selections = 100000)
{
    alignas(4096) std::array<std::byte, Bytes> memory{};
    Heap heap;
    assert(heap.initialize(memory) == mnemosyne::error::none);
    std::array<live, 64> items{};
    std::uint64_t random = 1984;
    auto next = [&]
    {
        random ^= random << 13;
        random ^= random >> 7;
        random ^= random << 17;
        return random;
    };
    auto check = [](const live& x)
    {
        for (std::size_t i = 0; i < x.size; ++i)
            assert(std::to_integer<unsigned char>(x.pointer[i]) == pattern(x, i));
    };
    auto fill = [](const live& x)
    {
        for (std::size_t i = 0; i < x.size; ++i)
            x.pointer[i] = std::byte{pattern(x, i)};
    };
    std::size_t allocations = 0, releases = 0, reallocations = 0, failures = 0;
    for (std::size_t step = 0; step < selections; ++step)
    {
        auto& x = items[next() % items.size()];
        if (x.pointer)
        {
            check(x);
            if (next() % 4 == 0)
            {
                auto n = std::size_t{1} + next() % 2048;
                auto p = heap.reallocate(x.pointer, n, x.alignment);
                if (p)
                {
                    live replacement{p.value.data, n, x.alignment, x.tag};
                    for (std::size_t i = 0; i < (n < x.size ? n : x.size); ++i)
                        assert(std::to_integer<unsigned char>(replacement.pointer[i]) ==
                               pattern(x, i));
                    x = replacement;
                    fill(x);
                    ++reallocations;
                }
                else
                {
                    ++failures;
                    check(x);
                }
            }
            else
            {
                assert(heap.release(x.pointer) == mnemosyne::error::none);
                x = {};
                ++releases;
            }
        }
        else
        {
            auto n = std::size_t{1} + next() % 1024;
            auto alignment = std::size_t{1} << (next() % 10);
            auto p = heap.allocate(n, alignment);
            if (p)
            {
                x = {p.value.data, n, alignment, static_cast<unsigned>(next())};
                fill(x);
                ++allocations;
            }
            else
                ++failures;
        }
        if (x.pointer)
        {
            const auto address = reinterpret_cast<std::uintptr_t>(x.pointer),
                       base = reinterpret_cast<std::uintptr_t>(memory.data());
            assert(address >= base && address - base < Bytes && x.size <= Bytes - (address - base));
            assert(address % x.alignment == 0);
            for (const auto& y : items)
                if (y.pointer && &y != &x)
                    assert(x.pointer + x.size <= y.pointer || y.pointer + y.size <= x.pointer);
        }
        assert(heap.verify() == mnemosyne::error::none);
        std::size_t live_bytes = 0, live_count = 0;
        for (const auto& y : items)
            if (y.pointer)
            {
                live_bytes += y.size;
                ++live_count;
                if (step % 128 == 0)
                    check(y);
            }
        const auto stats = heap.stats();
        assert(stats.requested_bytes == live_bytes && stats.live_allocations == live_count);
        assert(stats.allocated_bytes + stats.free_bytes == Bytes);
    }
    for (auto& x : items)
        if (x.pointer)
        {
            check(x);
            assert(heap.release(x.pointer) == mnemosyne::error::none);
            ++releases;
            x = {};
        }
    assert(heap.verify() == mnemosyne::error::none && heap.stats().free_bytes == Bytes);
    std::printf("%s bytes=%zu object=%zu selections=%zu allocations=%zu releases=%zu "
                "reallocations=%zu expected_failures=%zu recovery=%zu\n",
                label, Bytes, sizeof(Heap), selections, allocations, releases, reallocations,
                failures, heap.stats().free_bytes);
}
template <class Heap>
void boundaries()
{
    alignas(4096) std::array<std::byte, 65536> memory{};
    Heap heap;
    assert(heap.initialize(memory) == mnemosyne::error::none);
    for (std::size_t size = 1; size <= 8192; ++size)
    {
        auto a = heap.allocate(size, 1);
        assert(a);
        auto guard = heap.allocate(1, 1);
        assert(guard);
        assert(heap.release(a.value.data) == mnemosyne::error::none);
        auto again = heap.allocate(size, 1);
        assert(again);
        assert(heap.release(again.value.data) == mnemosyne::error::none);
        assert(heap.release(guard.value.data) == mnemosyne::error::none);
        assert(heap.verify() == mnemosyne::error::none);
    }
    for (unsigned bit = 0; bit < std::numeric_limits<std::size_t>::digits; ++bit)
    {
        auto request = std::size_t{1} << bit;
        auto a = heap.allocate(request, request);
        if (a)
        {
            assert(reinterpret_cast<std::uintptr_t>(a.value.data) % request == 0);
            assert(heap.release(a.value.data) == mnemosyne::error::none);
        }
        assert(heap.verify() == mnemosyne::error::none);
    }
}
} // namespace
int main()
{
    using namespace mnemosyne;
    boundaries<compact_heap>();
    boundaries<tlsf_bounded<true, 65536, 1>>();
    boundaries<tlsf_bounded<true, 65536, 2>>();
    boundaries<tlsf_bounded<true, 65536, 4>>();
    boundaries<tlsf_bounded<true, 65536, 8>>();
    boundaries<tlsf_bounded<true, 65536, 16>>();
    exercise<compact_heap, 4096>("compact");
    exercise<compact_heap, 65536>("compact");
    exercise<tlsf_bounded<true, 4096, 1>, 4096>("tlsf-S1");
    exercise<tlsf_bounded<true, 8192, 2>, 8192>("tlsf-S2");
    exercise<tlsf_bounded<true, 16384, 4>, 16384>("tlsf-S4");
    exercise<tlsf_bounded<false, 65536, 4>, 65536>("tlsf-fast-S4");
    exercise<tlsf_bounded<true, 32768, 8, 32>, 32768>("tlsf-S8-min32");
    exercise<tlsf_bounded<true, 65536, 16, 64, 64>, 65536>("tlsf-S16-min64-align64");
    exercise<tlsf_bounded<true, 65536, 4, 1, 8>, 65536>("tlsf-S4-align8");
}
