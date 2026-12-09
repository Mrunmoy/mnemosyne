// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/recovery.hpp>
using namespace mnemosyne;
struct simulation
{
    bool done{}, refuse{}, finish_fail{};
    unsigned releases{}, maps{}, unmaps{}, prepares{}, finishes{};
    std::uint64_t address{0x10000};
};
resource owner(simulation& s)
{
    return {&s, nullptr, [](void* p, void*) noexcept
            {
                auto& s = *static_cast<simulation*>(p);
                if (s.refuse)
                    return error::busy;
                ++s.releases;
                return error::none;
            }};
}
dma_hooks hooks(simulation& s)
{
    return {&s,
            [](void* p, allocation, dma_direction) noexcept -> result<std::uint64_t>
            {
                auto& s = *static_cast<simulation*>(p);
                ++s.maps;
                return {s.address};
            },
            [](void* p, allocation, dma_direction) noexcept
            {
                ++static_cast<simulation*>(p)->prepares;
                return error::none;
            },
            [](void* p) noexcept { return static_cast<simulation*>(p)->done; },
            [](void* p, allocation, dma_direction) noexcept
            {
                auto& s = *static_cast<simulation*>(p);
                ++s.finishes;
                return s.finish_fail ? error::busy : error::none;
            },
            [](void* p, std::uint64_t, std::size_t) noexcept
            { ++static_cast<simulation*>(p)->unmaps; }};
}
int main()
{
    alignas(64) std::array<std::byte, 256> bytes{};
    std::array<buffer_record, 2> records{};
    buffer_registry registry(records);
    simulation sim;
    auto h = registry.adopt(owner(sim), {bytes.data(), 128});
    assert(h);
    assert(registry.adopt(owner(sim), {bytes.data() + 64, 128}).status == error::invalid_argument);
    {
        auto lease = recoverable_exclusive_lease::acquire(registry, h.value);
        assert(lease);
        assert(registry.release(h.value) == error::busy);
        lease.value.view().value.data[0] = std::byte{17};
        sim.refuse = true;
    }
    assert(sim.releases == 0);
    assert(registry.inspect(h.value).value.state == buffer_state::release_pending);
    assert(registry.inspect(h.value).value.references == 0);
    assert(registry.recovery_handle(h.value.index));
    assert(registry.release(h.value) == error::busy);
    sim.refuse = false;
    assert(registry.release(h.value) == error::none);
    assert(registry.inspect(h.value).status == error::stale_handle);
    auto next = registry.adopt(owner(sim), {bytes.data(), 128});
    assert(next);
    assert(next.value.generation != h.value.generation);
    {
        auto first = recoverable_shared_lease::acquire(registry, next.value);
        assert(first);
        auto second = first.value.share();
        assert(second);
        assert(registry.view(next.value).status == error::busy);
        assert(first.value.reset() == error::none);
        sim.refuse = true;
    }
    assert(registry.inspect(next.value).value.references == 0);
    sim.refuse = false;
    assert(registry.release(next.value) == error::none);
    auto dma = registry.adopt(owner(sim), {bytes.data(), 128});
    assert(dma);
    dma_constraints constraints;
    constraints.cache_line = 64;
    constraints.device_alignment = 64;
    constraints.device_begin = 0x10000;
    constraints.device_end = 0x10100;
    assert(registry.configure_dma(dma.value, hooks(sim), constraints) == error::none);
    dma_transfer_token old_token;
    {
        auto transfer = dma_transfer::start(registry, dma.value, dma_direction::from_device);
        assert(transfer);
        old_token = transfer.value.token();
        assert(registry.view(dma.value).status == error::busy);
        assert(transfer.value.timeout() == error::none);
        assert(registry.inspect(dma.value).value.state == buffer_state::ownership_uncertain);
        assert(transfer.value.complete(dma_outcome::cancelled) == error::busy);
        assert(registry.release(dma.value) == error::busy);
    }
    assert(registry.inspect(dma.value).value.state == buffer_state::quarantined);
    assert(registry.stats().pinned_allocations == 1);
    assert(sim.unmaps == 0);
    sim.done = true;
    sim.finish_fail = true;
    assert(registry.complete(old_token, dma_outcome::failed) == error::busy);
    assert(registry.release(dma.value) == error::busy);
    sim.finish_fail = false;
    assert(registry.complete(old_token, dma_outcome::cancelled) == error::none);
    assert(registry.inspect(dma.value).value.state == buffer_state::cancelled_quiesced);
    assert(registry.stats().pinned_allocations == 0);
    assert(sim.unmaps == 1);
    auto again = registry.submit(dma.value, dma_direction::to_device);
    assert(again);
    assert(registry.complete(old_token, dma_outcome::success) == error::stale_handle);
    assert(registry.complete(again.value, dma_outcome::success) == error::none);
    assert(registry.release(dma.value) == error::none);
    assert(registry.stats().live_allocations == 0);
    auto incompatible = registry.adopt(owner(sim), {bytes.data(), 64});
    assert(incompatible);
    constraints.device_end = 0x10020;
    assert(registry.configure_dma(incompatible.value, hooks(sim), constraints) == error::none);
    auto before = sim.prepares;
    assert(registry.submit(incompatible.value, dma_direction::from_device).status ==
           error::incompatible);
    assert(sim.prepares == before);
    assert(registry.view(incompatible.value));
    assert(registry.release(incompatible.value) == error::none);
    assert(registry.verify() == error::none);
}
