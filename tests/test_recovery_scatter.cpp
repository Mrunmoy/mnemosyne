// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/recovery.hpp>
using namespace mnemosyne;
int main()
{
    alignas(64) std::array<std::byte, 256> bytes{};
    std::array<buffer_record, 2> records{};
    buffer_registry registry(records);
    std::uint64_t address = 4096;
    resource owner{nullptr, nullptr, [](void*, void*) noexcept { return error::none; }};
    dma_hooks hooks{&address,
                    [](void* context, allocation, dma_direction) noexcept -> result<std::uint64_t>
                    { return {*static_cast<std::uint64_t*>(context)}; },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void*) noexcept { return true; },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void*, std::uint64_t, std::size_t) noexcept {}};
    auto a = registry.adopt(owner, {bytes.data(), 128});
    auto b = registry.adopt(owner, {bytes.data() + 128, 128});
    assert(a && b);
    dma_constraints c;
    c.cache_line = 64;
    assert(registry.configure_dma(a.value, hooks, c) == error::none);
    assert(registry.configure_dma(b.value, hooks, c) == error::none);
    auto first = registry.submit(a.value, dma_direction::to_device);
    assert(first);
    address += 128;
    auto second = registry.submit(b.value, dma_direction::to_device);
    assert(second);
    std::array<dma_transfer_token, 2> tokens{first.value, second.value};
    std::array<dma_segment, 2> segments{};
    auto described = registry.describe_scatter(tokens, segments);
    assert(described && described.value == 2);
    assert(segments[0].address == 4096 && segments[1].address == 4224 && segments[0].size == 128 &&
           segments[1].size == 128);
    auto saved = segments;
    tokens[1] = first.value;
    assert(registry.describe_scatter(tokens, segments).status == error::invalid_argument);
    assert(segments[0].address == saved[0].address && segments[1].address == saved[1].address);
    tokens[1] = second.value;
    assert(registry.complete(first.value, dma_outcome::success) == error::none);
    assert(registry.describe_scatter(tokens, segments).status == error::stale_handle);
    assert(segments[1].address == saved[1].address);
    assert(registry.complete(second.value, dma_outcome::success) == error::none);
    assert(registry.release(a.value) == error::none && registry.release(b.value) == error::none);
}
