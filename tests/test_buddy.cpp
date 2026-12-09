// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <mnemosyne/buddy.hpp>
#include <vector>
using namespace mnemosyne;
struct operation
{
    bool allocate;
    unsigned value;
};
std::size_t sequences{}, allocations{}, releases{};
void replay(const std::vector<operation>& ops)
{
    std::array<buddy_node, 15> nodes{};
    buddy_allocator b;
    assert(b.initialize(0x100000000ULL, 4096, 8, nodes) == error::none);
    std::array<bool, 8> used{};
    std::array<buddy_allocation, 8> live{};
    for (auto op : ops)
    {
        if (op.allocate)
        {
            auto count = std::size_t{1} << op.value;
            std::size_t expected = 8;
            for (std::size_t start = 0; start + count <= 8; start += count)
            {
                bool available = true;
                for (std::size_t j = 0; j < count; ++j)
                    available = available && !used[start + j];
                if (available)
                {
                    expected = start;
                    break;
                }
            }
            auto a = b.allocate(op.value);
            assert(static_cast<bool>(a) == (expected != 8));
            if (a)
            {
                assert(a.value.address == 0x100000000ULL + expected * 4096);
                for (std::size_t j = 0; j < count; ++j)
                {
                    assert(!used[expected + j]);
                    used[expected + j] = true;
                }
                live[expected] = a.value;
                ++allocations;
            }
        }
        else if (live[op.value].owner)
        {
            auto h = live[op.value];
            auto count = std::size_t{1} << h.order;
            assert(b.release(h) == error::none);
            assert(b.release(h) == error::stale_handle);
            for (std::size_t j = 0; j < count; ++j)
            {
                assert(used[op.value + j]);
                used[op.value + j] = false;
            }
            live[op.value] = {};
            ++releases;
        }
        std::size_t free = 0;
        for (bool u : used)
            free += !u;
        assert(b.free_pages() == free);
        assert(b.verify() == error::none);
    }
    for (auto h : live)
        if (h.owner)
        {
            assert(b.release(h) == error::none);
            ++releases;
        }
    assert(b.free_pages() == 8 && b.largest_free_order() == 3 && b.verify() == error::none);
    ++sequences;
}
void explore(std::vector<operation>& ops, unsigned depth)
{
    replay(ops);
    if (!depth)
        return;
    for (unsigned order = 0; order < 4; ++order)
    {
        ops.push_back({true, order});
        explore(ops, depth - 1);
        ops.pop_back();
    }
    for (unsigned index = 0; index < 8; ++index)
    {
        ops.push_back({false, index});
        explore(ops, depth - 1);
        ops.pop_back();
    }
}
int main()
{
    std::array<buddy_node, 31> nodes{};
    buddy_allocator b;
    assert(b.initialize(0x100000000ULL, 4096, 16, nodes) == error::none);
    assert(b.reserve(0x100003000ULL, 2) == error::none);
    assert(b.free_pages() == 14);
    assert(b.reserve(0x100002000ULL, 2) == error::busy);
    assert(b.free_pages() == 14);
    auto a = b.allocate(2);
    assert(a && a.value.address == 0x100008000ULL);
    assert(b.reserve(a.value.address, 1) == error::busy);
    auto forged = a.value;
    forged.order = 1;
    assert(b.release(forged) == error::stale_handle);
    assert(b.release(a.value) == error::none);
    assert(b.release(a.value) == error::stale_handle);
    auto reused = b.allocate(2);
    assert(reused && reused.value.address == a.value.address);
    assert(b.release(a.value) == error::stale_handle);
    assert(b.release(reused.value) == error::none);
    auto parent = b.allocate(3);
    assert(parent && parent.value.address == a.value.address);
    assert(b.release(reused.value) == error::stale_handle);
    assert(b.release(parent.value) == error::none);
    assert(b.allocate(5).status == error::exhausted);
    assert(b.verify() == error::none);
    buddy_allocator bad;
    assert(bad.initialize(UINT64_MAX - 4095, 4096, 16, nodes) == error::overflow);
    std::array<buddy_node, 1> leaf_metadata{};
    buddy_allocator leaf;
    assert(leaf.initialize(0, 4096, 1, leaf_metadata) == error::none);
    auto only = leaf.allocate(0);
    assert(only && only.value.address == 0);
    assert(!leaf.allocate(0));
    assert(leaf.release(only.value) == error::none);
    leaf_metadata[0].state =
        buddy_state::split; // Controlled corrupt leaf cannot descend outside metadata.
    assert(leaf.allocate(0).status == error::corrupt);
    assert(leaf.verify() == error::corrupt);
    std::vector<operation> ops;
    explore(ops, 5);
    assert(allocations == releases);
    std::printf("buddy: %zu exhaustive sequences, %zu allocations, %zu releases\n", sequences,
                allocations, releases);
}
