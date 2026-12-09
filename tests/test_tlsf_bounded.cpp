// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mnemosyne/tlsf_bounded.hpp>

template <bool Checked>
void campaign()
{
    using namespace mnemosyne;
    alignas(4096) std::array<std::byte, 65536> memory{};
    tlsf_bounded<Checked> heap;
    assert(heap.initialize(memory) == error::none);
    assert(!heap.allocate(0));
    assert(!heap.allocate(1, 3));
    assert(!heap.allocate(std::numeric_limits<std::size_t>::max()));
    const auto initial = heap.stats().free_bytes;
    for (std::size_t size = 1; size <= 4096; ++size)
    {
        auto a = heap.allocate(size, 16);
        assert(a);
        assert(a.value.size == size);
        auto guard = heap.allocate(13, 16);
        assert(guard);
        assert(heap.release(a.value.data) == error::none);
        auto same = heap.allocate(size, 16);
        assert(same && same.value.data == a.value.data);
        assert(heap.release(same.value.data) == error::none);
        assert(heap.release(guard.value.data) == error::none);
    }
    for (unsigned power = 0; power <= 12; ++power)
    {
        auto align = std::size_t{1} << power;
        auto a = heap.allocate(71, align);
        assert(a);
        assert(reinterpret_cast<std::uintptr_t>(a.value.data) % align == 0);
        assert(heap.verify() == error::none);
        assert(heap.release(a.value.data) == error::none);
        assert(heap.stats().free_bytes == initial);
    }
    struct live
    {
        allocation a{};
        unsigned char pattern{};
    };
    std::array<live, 64> slots{};
    unsigned seed = 0x913284;
    auto next = [&]
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    };
    auto check = [](live s)
    {
        for (std::size_t i = 0; i < s.a.size; ++i)
            assert(static_cast<unsigned char>(s.a.data[i]) == s.pattern);
    };
    std::size_t ok = 0, released = 0, failures = 0;
    for (unsigned operation = 0; operation < 100000; ++operation)
    {
        auto& s = slots[next() % slots.size()];
        if (s.a.data)
        {
            check(s);
            if (next() % 4 == 0)
            {
                auto size = next() % 2048 + 1;
                auto r = heap.reallocate(s.a.data, size, 32);
                if (r)
                {
                    for (std::size_t i = 0; i < (size < s.a.size ? size : s.a.size); ++i)
                        assert(static_cast<unsigned char>(r.value.data[i]) == s.pattern);
                    s.a = r.value;
                    std::memset(s.a.data, s.pattern, s.a.size);
                    ++ok;
                    ++released;
                }
                else
                {
                    ++failures;
                    check(s);
                }
            }
            else
            {
                assert(heap.release(s.a.data) == error::none);
                ++released;
                s = {};
            }
        }
        else
        {
            auto size = next() % 2048 + 1;
            auto align = std::size_t{1} << (next() % 10);
            auto r = heap.allocate(size, align);
            if (r)
            {
                auto address = reinterpret_cast<std::uintptr_t>(r.value.data);
                assert(address % align == 0);
                assert(r.value.data >= memory.data() &&
                       r.value.data + size <= memory.data() + memory.size());
                for (const auto& t : slots)
                    if (t.a.data)
                    {
                        auto other = reinterpret_cast<std::uintptr_t>(t.a.data);
                        assert(address + size <= other || other + t.a.size <= address);
                    }
                s = {r.value, static_cast<unsigned char>(next())};
                std::memset(s.a.data, s.pattern, s.a.size);
                ++ok;
            }
            else
            {
                assert(r.status == error::exhausted);
                ++failures;
            }
        }
        assert(heap.verify() == error::none);
        if (operation % 256 == 0)
            for (auto t : slots)
                check(t);
    }
    for (auto s : slots)
        if (s.a.data)
        {
            check(s);
            assert(heap.release(s.a.data) == error::none);
            ++released;
        }
    assert(ok == released);
    assert(heap.stats().free_bytes == initial);
    assert(heap.verify() == error::none);
    auto a = heap.allocate(128);
    assert(a);
    std::memset(a.value.data, 0xa7, 128);
    assert(heap.initialize(memory) == error::busy);
    assert(!heap.reallocate(a.value.data, memory.size()));
    for (unsigned i = 0; i < 128; ++i)
        assert(a.value.data[i] == std::byte{0xa7});
    if constexpr (Checked)
        assert(heap.release(a.value.data + 16) == error::invalid_pointer);
    assert(heap.release(a.value.data) == error::none);
    if constexpr (Checked)
        assert(heap.release(a.value.data) == error::invalid_pointer);
    auto c = heap.callocate(3, 17);
    assert(c);
    for (unsigned i = 0; i < 51; ++i)
        assert(c.value.data[i] == std::byte{0});
    assert(heap.release(c.value.data) == error::none);
    std::printf("tlsf checked=%d selections=100000 allocations=%zu releases=%zu exhaustion=%zu "
                "object=%zu\n",
                Checked, ok, released, failures, sizeof(heap));
}
int main()
{
    campaign<false>();
    campaign<true>();
}
