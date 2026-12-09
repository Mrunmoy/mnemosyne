// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstring>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/slab.hpp>

int main()
{
    using namespace mnemosyne;
    static_pool<16, 2, 16> small;
    static_pool<64, 2, 64> big;
    std::array<slab_class, 2> classes{{{64, 64, as_resource(big)}, {16, 16, as_resource(small)}}};
    std::array<slab_record, 4> records{};
    slab_allocator slab;
    assert(slab.initialize(classes, records) == error::none);
    assert(!slab.allocate(0));
    assert(!slab.allocate(8, 3));
    auto a = slab.allocate(8, 8);
    auto b = slab.allocate(16, 16);
    assert(a && b);
    assert(small.stats().live_allocations == 2 && big.stats().live_allocations == 0);
    assert(slab.allocate(8, 8).status == error::exhausted);
    assert(slab.initialize(classes, records) == error::busy);
    assert(slab.release(a.value.data + 1) == error::invalid_pointer);
    assert(slab.release(a.value.data) == error::none);
    assert(slab.release(a.value.data) == error::invalid_pointer);
    auto c = slab.allocate(17, 16);
    assert(c);
    auto d = slab.allocate(8, 64);
    assert(d);
    assert(big.stats().live_allocations == 2);
    assert(slab.allocate(65, 16).status == error::incompatible);
    assert(slab.release(b.value.data) == error::none);
    assert(slab.release(c.value.data) == error::none);
    assert(slab.release(d.value.data) == error::none);
    assert(slab.stats().live_allocations == 0);
    assert(slab.initialize(classes, records, true) == error::none);
    std::array<allocation, 4> all{};
    for (auto& x : all)
    {
        auto r = slab.allocate(8, 8);
        assert(r);
        x = r.value;
    }
    assert(slab.allocate(8, 8).status == error::exhausted);
    for (auto x : all)
        assert(slab.release(x.data) == error::none);
    std::array<slab_record, 1> one{};
    assert(slab.initialize(classes, one) == error::none);
    a = slab.allocate(8, 8);
    assert(a);
    assert(slab.allocate(8, 8).status == error::exhausted);
    assert(small.stats().live_allocations == 1);
    assert(slab.release(a.value.data) == error::none);
    assert(slab.initialize(classes, records, true) == error::none);
    unsigned seed = 0x811223;
    auto next = [&]
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    };
    struct live
    {
        allocation a{};
        unsigned char pattern{};
    };
    std::array<live, 4> slots{};
    for (unsigned i = 0; i < 20000; ++i)
    {
        auto& s = slots[next() % slots.size()];
        if (s.a.data)
        {
            for (std::size_t n = 0; n < s.a.size; ++n)
                assert(static_cast<unsigned char>(s.a.data[n]) == s.pattern);
            assert(slab.release(s.a.data) == error::none);
            s = {};
        }
        else
        {
            auto result = slab.allocate(next() % 64 + 1, 8);
            if (result)
            {
                for (const auto& t : slots)
                    if (t.a.data)
                        assert(t.a.data != result.value.data);
                s = {result.value, static_cast<unsigned char>(next())};
                std::memset(s.a.data, s.pattern, s.a.size);
            }
            else
                assert(result.status == error::exhausted);
        }
    }
    for (auto s : slots)
        if (s.a.data)
            assert(slab.release(s.a.data) == error::none);
    assert(slab.stats().requested_bytes == 0 && slab.stats().allocated_bytes == 0);
    assert(small.stats().free_bytes == 32 && big.stats().free_bytes == 128);
    assert(slab.release(nullptr) == error::none);
    std::array<slab_class, 1> invalid{{{16, 3, as_resource(small)}}};
    assert(slab.initialize(invalid, records) == error::invalid_argument);
    a = slab.allocate(8, 8);
    assert(a);
    assert(slab.release(a.value.data) == error::none);
    struct gate
    {
        static_pool<16, 1, 16> backing;
        bool busy = true;
        result<allocation> allocate(std::size_t n, std::size_t alignment) noexcept
        {
            return backing.allocate(n, alignment);
        }
        error release(void* p) noexcept
        {
            return busy ? error::busy : backing.release(p);
        }
    } gated;
    std::array<slab_class, 1> gated_class{{{16, 16, as_resource(gated)}}};
    assert(slab.initialize(gated_class, records) == error::none);
    a = slab.allocate(8, 8);
    assert(a);
    assert(slab.release(a.value.data) == error::busy);
    assert(slab.stats().live_allocations == 1);
    gated.busy = false;
    assert(slab.release(a.value.data) == error::none);
    static_pool<16, 1, 16> tied;
    std::array<slab_class, 2> ties{{{16, 16, as_resource(tied)}, {16, 16, as_resource(small)}}};
    assert(slab.initialize(ties, records, true) == error::none);
    a = slab.allocate(8, 8);
    b = slab.allocate(8, 8);
    assert(a && b);
    assert(tied.stats().live_allocations == 1 && small.stats().live_allocations == 1);
    assert(slab.release(a.value.data) == error::none);
    assert(slab.release(b.value.data) == error::none);
}
