// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <limits>
#include <mnemosyne/arena.hpp>
#include <mnemosyne/pool.hpp>
using namespace mnemosyne;
struct tracked
{
    static inline int live = 0;
    int value;
    explicit tracked(int v) noexcept
        : value(v)
    {
        ++live;
    }
    ~tracked() noexcept
    {
        --live;
    }
};
int main()
{
    alignas(64) std::array<std::byte, 256> storage{};
    std::array<pool_slot, 8> metadata{};
    fixed_pool p;
    assert(p.initialize(storage, metadata, 32, 32) == error::none);
    assert(!p.allocate(0, 1));
    assert(!p.allocate(33, 1));
    assert(!p.allocate(1, 64));
    assert(!p.allocate(1, 3));
    std::array<void*, 8> pointers{};
    for (std::size_t i = 0; i < 8; ++i)
    {
        auto a = p.allocate(i + 1, 32);
        assert(a);
        pointers[i] = a.value.data;
        assert(reinterpret_cast<std::uintptr_t>(a.value.data) % 32 == 0);
        for (std::size_t j = 0; j < i; ++j)
            assert(pointers[j] != pointers[i]);
    }
    assert(p.stats().requested_bytes == 36);
    assert(p.stats().allocated_bytes == 256);
    assert(!p.allocate(1, 1));
    assert(p.initialize(storage, metadata, 32, 32) == error::busy);
    assert(p.release(storage.data() + 1) == error::invalid_pointer);
    for (auto q : pointers)
        assert(p.release(q) == error::none);
    assert(p.release(pointers[0]) == error::double_free);
    assert(p.release(nullptr) == error::none);
    assert(p.stats().free_bytes == 256);
    assert(p.stats().requested_bytes == 0);
    for (unsigned mask = 0; mask < 256; ++mask)
    {
        for (auto& q : pointers)
        {
            auto a = p.allocate(32, 32);
            assert(a);
            q = a.value.data;
        }
        std::array<void*, 8> second{};
        std::size_t count = 0;
        for (unsigned i = 0; i < 8; ++i)
            if (mask & (1u << i))
                assert(p.release(pointers[i]) == error::none);
        for (unsigned i = 0; i < 8; ++i)
            if (mask & (1u << i))
            {
                auto a = p.allocate(32, 32);
                assert(a);
                second[count++] = a.value.data;
                for (unsigned j = 0; j < 8; ++j)
                    if (!(mask & (1u << j)))
                        assert(a.value.data != pointers[j]);
            }
        assert(!p.allocate(1, 1));
        for (unsigned i = 0; i < 8; ++i)
            if (!(mask & (1u << i)))
                assert(p.release(pointers[i]) == error::none);
        for (std::size_t i = 0; i < count; ++i)
            assert(p.release(second[i]) == error::none);
    }
    fixed_pool bad;
    assert(bad.initialize(storage, metadata, std::numeric_limits<std::size_t>::max(), 32) ==
           error::overflow);
    assert(bad.initialize(std::span<std::byte>{storage}.subspan(1), metadata, 32, 32) ==
           error::invalid_argument);
    assert(bad.initialize(std::as_writable_bytes(std::span{metadata}), metadata, 8, 8) ==
           error::invalid_argument);
    static_pool<17, 4, 64> aligned_pool;
    auto aligned_block = aligned_pool.allocate(17);
    assert(aligned_block);
    assert(reinterpret_cast<std::uintptr_t>(aligned_block.value.data) % 64 == 0);
    assert(aligned_pool.release(aligned_block.value.data) == error::none);
    {
        object_pool<tracked, 2> objects;
        auto a = objects.create(7);
        auto b = objects.create(8);
        assert(a && b);
        assert(tracked::live == 2);
        assert(!objects.create(9));
        assert(objects.get(a.value).value->value == 7);
        object_pool<tracked, 2> other;
        assert(other.get(a.value).status == error::stale_handle);
        assert(objects.destroy(a.value) == error::none);
        auto c = objects.create(9);
        assert(c);
        assert(objects.get(a.value).status == error::stale_handle);
        assert(objects.destroy(a.value) == error::stale_handle);
        assert(objects.get(c.value).value->value == 9);
    }
    assert(tracked::live == 0);
    arena a(storage);
    auto start = a.checkpoint();
    auto x = a.allocate(3, 1);
    assert(x);
    auto checkpoint = a.checkpoint();
    auto y = a.allocate(33, 64);
    assert(y);
    assert(reinterpret_cast<std::uintptr_t>(y.value.data) % 64 == 0);
    assert(a.used() >= 36);
    const auto used = a.used();
    assert(!a.allocate(std::numeric_limits<std::size_t>::max(), 64));
    assert(a.used() == used);
    assert(a.rollback(checkpoint) == error::none);
    assert(a.used() == 3);
    assert(a.rollback(checkpoint) == error::stale_handle);
    assert(a.rollback(start) == error::stale_handle);
    arena another(storage);
    assert(another.rollback(a.checkpoint()) == error::stale_handle);
    assert(a.reset() == error::none);
    assert(a.used() == 0);
    assert(a.release(nullptr) == error::none);
    assert(a.release(x.value.data) == error::incompatible);
    assert(a.allocate(256, 1));
    assert(!a.allocate(1, 1));
    std::puts("static allocators: 256 pool occupancy transitions and ownership regressions passed");
}
