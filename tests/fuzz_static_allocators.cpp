// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <mnemosyne/arena.hpp>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/slab.hpp>
#include <mnemosyne/stack.hpp>
using namespace mnemosyne;
namespace
{
struct live
{
    allocation a{};
    unsigned char pattern{};
    std::size_t charged{};
};
void check(const live& x)
{
    for (std::size_t j = 0; j < x.a.size; ++j)
        assert(static_cast<unsigned char>(x.a.data[j]) == x.pattern);
}
void paint(live& x, allocation a, unsigned char pattern, std::size_t charged)
{
    x = {a, pattern, charged};
    std::memset(a.data, pattern, a.size);
}
} // namespace
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t length)
{
    static_pool<32, 8, 16> small;
    static_pool<64, 8, 32> large;
    std::array<slab_class, 2> classes{{{64, 32, as_resource(large)}, {32, 16, as_resource(small)}}};
    std::array<slab_record, 16> records{};
    slab_allocator slab;
    const bool fallback = length && (data[0] & 1);
    assert(slab.initialize(classes, records, fallback) == error::none);
    std::array<live, 16> leases{};
    std::size_t small_count = 0, large_count = 0, requested = 0;
    alignas(256) std::array<std::byte, 1024> arena_storage{}, stack_storage{};
    arena bump(arena_storage);
    std::array<stack_record, 16> stack_records{};
    stack_allocator stack;
    assert(stack.initialize(stack_storage, stack_records) == error::none);
    std::array<live, 16> frames{};
    std::array<std::size_t, 16> previous{};
    std::size_t depth = 0, stack_used = 0, stack_requested = 0, arena_used = 0;
    auto mark = bump.checkpoint();
    std::size_t mark_offset = 0;
    bool mark_valid = true;
    for (std::size_t i = 1; i + 3 < length && i < 4096; i += 4)
    {
        const auto op = data[i] % 8;
        const std::size_t n = data[i + 1] % 100, alignment = std::size_t{1} << (data[i + 2] % 7),
                          slot = data[i + 3] % 16;
        for (const auto& x : leases)
            if (x.a.data)
                check(x);
        for (std::size_t j = 0; j < depth; ++j)
            check(frames[j]);
        if (op == 0 && !leases[slot].a.data)
        {
            error expected = error::none;
            std::size_t charge = 0;
            if (!n)
                expected = error::invalid_argument;
            else if (small_count + large_count == 16)
                expected = error::exhausted;
            else if (n <= 32 && alignment <= 16)
            {
                if (small_count < 8)
                    charge = 32;
                else if (fallback && large_count < 8)
                    charge = 64;
                else
                    expected = error::exhausted;
            }
            else if (n <= 64 && alignment <= 32)
            {
                if (large_count < 8)
                    charge = 64;
                else
                    expected = error::exhausted;
            }
            else
                expected = error::incompatible;
            auto a = slab.allocate(n, alignment);
            assert(a.status == expected);
            if (a)
            {
                assert(reinterpret_cast<std::uintptr_t>(a.value.data) % alignment == 0);
                paint(leases[slot], a.value, data[i + 3], charge);
                requested += n;
                if (charge == 32)
                    ++small_count;
                else
                    ++large_count;
            }
        }
        else if (op == 1 && leases[slot].a.data)
        {
            auto& x = leases[slot];
            assert(slab.release(x.a.data + 1) == error::invalid_pointer);
            assert(slab.release(x.a.data) == error::none);
            assert(slab.release(x.a.data) == error::invalid_pointer);
            requested -= x.a.size;
            if (x.charged == 32)
                --small_count;
            else
                --large_count;
            x = {};
        }
        else if (op == 2)
        {
            const auto offset = (stack_used + alignment - 1) / alignment * alignment;
            const auto expected =
                !n ? error::invalid_argument
                   : (depth == 16 || offset + n > 1024 ? error::exhausted : error::none);
            auto a = stack.allocate(n, alignment);
            assert(a.status == expected);
            if (a)
            {
                assert(a.value.data == stack_storage.data() + offset);
                previous[depth] = stack_used;
                paint(frames[depth++], a.value, data[i + 3], 0);
                stack_used = offset + n;
                stack_requested += n;
            }
        }
        else if (op == 3 && depth)
        {
            const auto index = slot % depth;
            assert(stack.release(frames[index].a.data) ==
                   (index + 1 == depth ? error::none : error::busy));
            if (index + 1 == depth)
            {
                --depth;
                stack_used = previous[depth];
                stack_requested -= frames[depth].a.size;
                frames[depth] = {};
            }
        }
        else if (op == 4)
        {
            const auto offset = (arena_used + alignment - 1) / alignment * alignment;
            auto a = bump.allocate(n, alignment);
            assert(a.status == (!n ? error::invalid_argument
                                   : (offset + n > 1024 ? error::exhausted : error::none)));
            if (a)
            {
                assert(a.value.data == arena_storage.data() + offset);
                arena_used = offset + n;
            }
        }
        else if (op == 5)
        {
            mark = bump.checkpoint();
            mark_offset = arena_used;
            mark_valid = true;
        }
        else if (op == 6)
        {
            assert(bump.rollback(mark) == (mark_valid ? error::none : error::stale_handle));
            if (mark_valid)
            {
                arena_used = mark_offset;
                mark_valid = false;
            }
        }
        else if (op == 7)
        {
            assert(bump.reset() == error::none);
            arena_used = 0;
            mark_valid = false;
        }
        assert(bump.used() == arena_used);
        assert(stack.stats().allocated_bytes == stack_used);
        assert(stack.stats().requested_bytes == stack_requested);
        assert(stack.stats().live_allocations == depth);
        assert(slab.stats().live_allocations == small_count + large_count);
        assert(slab.stats().requested_bytes == requested);
        assert(slab.stats().allocated_bytes == 32 * small_count + 64 * large_count);
        assert(small.stats().live_allocations == small_count);
        assert(large.stats().live_allocations == large_count);
    }
    for (auto& x : leases)
        if (x.a.data)
        {
            check(x);
            assert(slab.release(x.a.data) == error::none);
        }
    while (depth)
    {
        check(frames[depth - 1]);
        assert(stack.release(frames[--depth].a.data) == error::none);
    }
    assert(small.stats().free_bytes == 256 && large.stats().free_bytes == 512 &&
           stack.stats().free_bytes == 1024);
    return 0;
}
