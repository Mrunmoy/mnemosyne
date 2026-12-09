// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstring>
#include <limits>
#include <mnemosyne/stack.hpp>

int main()
{
    using namespace mnemosyne;
    alignas(256) std::array<std::byte, 1024> memory{};
    std::array<stack_record, 8> records{};
    stack_allocator stack;
    assert(stack.initialize(memory, records) == error::none);
    auto a = stack.allocate(3, 1);
    auto b = stack.allocate(19, 256);
    assert(a && b);
    assert(reinterpret_cast<std::uintptr_t>(b.value.data) % 256 == 0);
    std::memset(a.value.data, 0x7a, 3);
    std::memset(b.value.data, 0x3c, 19);
    assert(stack.release(a.value.data) == error::busy);
    assert(stack.release(b.value.data + 1) == error::invalid_pointer);
    assert(stack.initialize(memory, records) == error::busy);
    assert(stack.release(b.value.data) == error::none);
    assert(stack.stats().allocated_bytes == 3);
    assert(stack.release(b.value.data) == error::invalid_pointer);
    for (std::size_t i = 0; i < 3; ++i)
        assert(a.value.data[i] == std::byte{0x7a});
    assert(stack.release(a.value.data) == error::none);
    assert(stack.stats().free_bytes == memory.size());
    assert(!stack.allocate(0));
    assert(!stack.allocate(1, 0));
    assert(!stack.allocate(1, 3));
    assert(!stack.allocate(std::numeric_limits<std::size_t>::max()));
    assert(stack.stats().free_bytes == memory.size());
    std::array<allocation, 8> allocations{};
    for (auto& x : allocations)
    {
        auto r = stack.allocate(1, 1);
        assert(r);
        x = r.value;
    }
    assert(stack.allocate(1, 1).status == error::exhausted);
    for (auto it = allocations.rbegin(); it != allocations.rend(); ++it)
        assert(stack.release(it->data) == error::none);
    unsigned seed = 0x331142;
    auto next = [&]
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    };
    std::size_t depth = 0;
    std::array<unsigned char, 8> patterns{};
    for (unsigned operation = 0; operation < 20000; ++operation)
    {
        if (depth && next() % 2)
        {
            auto top = allocations[depth - 1];
            for (std::size_t i = 0; i < top.size; ++i)
                assert(static_cast<unsigned char>(top.data[i]) == patterns[depth - 1]);
            assert(stack.release(top.data) == error::none);
            --depth;
        }
        else
        {
            auto r = stack.allocate(next() % 257 + 1, std::size_t{1} << (next() % 9));
            if (r)
            {
                assert(depth < allocations.size());
                allocations[depth] = r.value;
                patterns[depth] = static_cast<unsigned char>(next());
                std::memset(r.value.data, patterns[depth], r.value.size);
                ++depth;
            }
            else
                assert(r.status == error::exhausted);
        }
        for (std::size_t j = 0; j < depth; ++j)
            for (std::size_t i = 0; i < allocations[j].size; ++i)
                assert(static_cast<unsigned char>(allocations[j].data[i]) == patterns[j]);
    }
    while (depth)
        assert(stack.release(allocations[--depth].data) == error::none);
    assert(stack.stats().free_bytes == 1024 && stack.stats().requested_bytes == 0);
    assert(stack.release(nullptr) == error::none);
}
