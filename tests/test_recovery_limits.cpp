// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/recovery.hpp>
using namespace mnemosyne;
int main()
{
    alignas(64) std::array<std::byte, 128> memory{};
    unsigned releases = 0;
    resource owner{&releases, nullptr, [](void* p, void*) noexcept
                   {
                       ++*static_cast<unsigned*>(p);
                       return error::none;
                   }};
    std::array<buffer_record, 1> records{};
    buffer_registry registry(records, {2, 2, 2});
    auto h = registry.adopt(owner, {memory.data(), 64});
    assert(h);
    assert(!registry.adopt(owner, {memory.data() + 64, 64}));
    auto first = recoverable_shared_lease::acquire(registry, h.value);
    assert(first);
    auto second = first.value.share();
    assert(second);
    assert(first.value.share().status == error::exhausted);
    assert(registry.inspect(h.value).value.references == 2);
    assert(second.value.reset() == error::none);
    assert(first.value.reset() == error::none);
    auto h2 = registry.adopt(owner, {memory.data(), 64});
    assert(h2);
    assert(registry.release(h.value) == error::stale_handle);
    dma_hooks hooks{nullptr,
                    [](void*, allocation, dma_direction) noexcept -> result<std::uint64_t>
                    { return {4096}; },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void*) noexcept { return true; },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void*, std::uint64_t, std::size_t) noexcept {}};
    dma_constraints constraints;
    constraints.cache_line = 64;
    assert(registry.configure_dma(h2.value, hooks, constraints) == error::none);
    auto t1 = registry.submit(h2.value, dma_direction::to_device);
    assert(t1);
    assert(registry.complete(t1.value, dma_outcome::success) == error::none);
    auto t2 = registry.submit(h2.value, dma_direction::to_device);
    assert(t2);
    assert(registry.complete(t1.value, dma_outcome::success) == error::stale_handle);
    assert(registry.complete(t2.value, dma_outcome::failed) == error::none);
    assert(registry.submit(h2.value, dma_direction::to_device).status == error::exhausted);
    assert(registry.release(h2.value) == error::none);
    assert(registry.stats().retired_records == 1);
    assert(registry.adopt(owner, {memory.data(), 64}).status == error::exhausted);
    assert(releases == 2);
    // Invalid handles never address metadata or caller memory.
    assert(registry.release({&registry, SIZE_MAX, 1}) == error::stale_handle);
    assert(registry.inspect({nullptr, 0, 1}).status == error::stale_handle);
    assert(registry.verify() == error::none);
}
