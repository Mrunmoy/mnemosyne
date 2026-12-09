// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <mnemosyne/compact_heap.hpp>
using namespace mnemosyne;
namespace
{
constexpr std::size_t capacity = 128, slots = 3, depth_limit = 5, operation_count = 17;
struct model_block
{
    bool live{};
    std::size_t begin{}, end{}, payload{}, size{}, alignment{};
    unsigned char pattern{};
};
struct counters
{
    std::size_t sequences{}, allocations{}, releases{}, reallocations{}, failures{},
        zero_reallocations{}, decisions{};
} totals;
std::array<unsigned, depth_limit> path{};
std::size_t current_depth{};
[[noreturn]] void failure(const char* expression, int line)
{
    std::fprintf(stderr, "heap model failure line %d: %s; operation sequence:", line, expression);
    for (std::size_t i = 0; i < current_depth; ++i)
        std::fprintf(stderr, " %u", path[i]);
    std::fputc('\n', stderr);
    std::abort();
}
#define CHECK(expression)                                                                          \
    do                                                                                             \
    {                                                                                              \
        if (!(expression))                                                                         \
            failure(#expression, __LINE__);                                                        \
    } while (false)
struct model
{
    std::array<bool, capacity> occupied{};
    std::array<model_block, slots> blocks{};
    model_block allocate(std::size_t size, std::size_t alignment)
    {
        if (!size || size > capacity)
            return {};
        for (std::size_t begin = 0; begin < capacity;)
        {
            if (occupied[begin])
            {
                ++begin;
                continue;
            }
            std::size_t end = begin;
            while (end < capacity && !occupied[end])
                ++end;
            auto payload = begin + compact_heap::header_bytes();
            while (payload % alignment)
                ++payload;
            if (payload <= end && size <= end - payload)
            {
                auto reserved_end = payload + size;
                while (reserved_end % alignof(std::max_align_t))
                    ++reserved_end;
                if (end - reserved_end < compact_heap::header_bytes() + alignof(std::max_align_t))
                    reserved_end = end;
                for (auto j = begin; j < reserved_end; ++j)
                    occupied[j] = true;
                return {true, begin, reserved_end, payload, size, alignment, 0};
            }
            begin = end;
        }
        return {};
    }
    void release(model_block block)
    {
        for (auto j = block.begin; j < block.end; ++j)
        {
            CHECK(occupied[j]);
            occupied[j] = false;
        }
    }
};
unsigned char byte_pattern(unsigned char id, std::size_t index)
{
    return static_cast<unsigned char>(id + index * 31);
}
void replay(std::size_t depth)
{
    current_depth = depth;
    alignas(64) std::array<std::byte, capacity> storage{};
    compact_heap heap;
    CHECK(heap.initialize(storage) == error::none);
    model reference;
    std::array<allocation, slots> actual{};
    auto check_payloads = [&]
    {
        std::array<bool, capacity> live_payload{};
        std::size_t requested = 0, live = 0, reserved = 0;
        for (std::size_t i = 0; i < slots; ++i)
            if (reference.blocks[i].live)
            {
                auto b = reference.blocks[i];
                auto a = actual[i];
                CHECK(a.data == storage.data() + b.payload && a.size == b.size);
                CHECK(reinterpret_cast<std::uintptr_t>(a.data) % b.alignment == 0);
                CHECK(b.payload + b.size <= storage.size());
                for (std::size_t j = 0; j < b.size; ++j)
                {
                    CHECK(!live_payload[b.payload + j]);
                    live_payload[b.payload + j] = true;
                    CHECK(a.data[j] == std::byte(byte_pattern(b.pattern, j)));
                }
                requested += b.size;
                ++live;
            }
        for (bool used : reference.occupied)
            reserved += used;
        auto stats = heap.stats();
        CHECK(stats.requested_bytes == requested && stats.live_allocations == live);
        CHECK(stats.allocated_bytes == reserved && stats.free_bytes == capacity - reserved);
        CHECK(heap.verify() == error::none);
    };
    for (std::size_t step = 0; step < depth; ++step)
    {
        auto op = path[step];
        ++totals.decisions;
        check_payloads();
        if (op < 5)
        {
            std::size_t slot = 0;
            while (slot < slots && reference.blocks[slot].live)
                ++slot;
            if (slot == slots)
                continue;
            constexpr std::array<std::size_t, 5> sizes{1, 17, 33, 81, 129};
            constexpr std::array<std::size_t, 5> aligns{1, 16, 32, 64, 1};
            auto expected = reference.allocate(sizes[op], aligns[op]);
            auto got = heap.allocate(sizes[op], aligns[op]);
            CHECK(static_cast<bool>(got) == expected.live);
            if (got)
            {
                expected.pattern = static_cast<unsigned char>(step * 17 + slot + 1);
                reference.blocks[slot] = expected;
                actual[slot] = got.value;
                for (std::size_t j = 0; j < got.value.size; ++j)
                    got.value.data[j] = std::byte(byte_pattern(expected.pattern, j));
                ++totals.allocations;
            }
            else
                ++totals.failures;
        }
        else if (op < 8)
        {
            auto slot = op - 5;
            if (reference.blocks[slot].live)
            {
                CHECK(heap.release(actual[slot].data) == error::none);
                reference.release(reference.blocks[slot]);
                reference.blocks[slot] = {};
                actual[slot] = {};
                ++totals.releases;
            }
        }
        else
        {
            auto slot = (op - 8) / 3;
            auto variant = (op - 8) % 3;
            if (!reference.blocks[slot].live)
                continue;
            constexpr std::array<std::size_t, 3> sizes{0, 2, 65};
            auto size = sizes[variant];
            auto old = reference.blocks[slot];
            auto expected = old;
            if (!size)
            {
                expected = {};
            }
            else if (size <= old.end - old.payload)
                expected.size = size;
            else
            {
                expected = reference.allocate(size, old.alignment);
                if (expected.live)
                    reference.release(old);
            }
            auto got = heap.reallocate(actual[slot].data, size, old.alignment);
            if (!size)
            {
                CHECK(!got);
                ++totals.zero_reallocations;
            }
            else if (expected.live)
            {
                CHECK(got);
                auto preserved = size < old.size ? size : old.size;
                for (std::size_t j = 0; j < preserved; ++j)
                    CHECK(got.value.data[j] == std::byte(byte_pattern(old.pattern, j)));
                expected.pattern = static_cast<unsigned char>(step * 17 + slot + 1);
                reference.blocks[slot] = expected;
                actual[slot] = got.value;
                for (std::size_t j = 0; j < size; ++j)
                    got.value.data[j] = std::byte(byte_pattern(expected.pattern, j));
                ++totals.reallocations;
            }
            else
            {
                CHECK(!got);
                ++totals.failures;
            }
        }
        check_payloads();
    }
    check_payloads();
    for (std::size_t slot = 0; slot < slots; ++slot)
        if (reference.blocks[slot].live)
        {
            CHECK(heap.release(actual[slot].data) == error::none);
            ++totals.releases;
        }
    CHECK(heap.verify() == error::none);
    auto final = heap.stats();
    CHECK(final.free_bytes == capacity && final.largest_free_block == capacity &&
          final.live_allocations == 0);
    ++totals.sequences;
}
void explore(std::size_t depth)
{
    replay(depth);
    if (depth == depth_limit)
        return;
    for (unsigned op = 0; op < operation_count; ++op)
    {
        path[depth] = op;
        explore(depth + 1);
    }
}
} // namespace
int main()
{
    explore(0);
    std::printf("compact heap exhaustive: sequences=%zu decisions=%zu allocations=%zu releases=%zu "
                "reallocations=%zu zero_reallocations=%zu expected_failures=%zu\n",
                totals.sequences, totals.decisions, totals.allocations, totals.releases,
                totals.reallocations, totals.zero_reallocations, totals.failures);
}
