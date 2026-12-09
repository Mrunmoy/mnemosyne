// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#pragma once
#include <array>
#include <cassert>
#include <cstdio>
#include <mnemosyne/recovery.hpp>
#include <optional>
using namespace mnemosyne;
namespace recovery_model
{
struct simulation
{
    bool quiescent{}, refuse{}, finish_fails{};
    std::size_t releases{}, maps{}, unmaps{};
};
struct counts
{
    std::size_t sequences{}, decisions{}, adoptions{}, releases{}, transfers{}, completions{},
        refusals{};
};
inline counts total;
inline void replay(std::span<const unsigned> commands)
{
    const auto length = commands.size();
    alignas(64) std::array<std::byte, 64> bytes{};
    std::array<buffer_record, 1> records{};
    simulation simulation;
    resource owner{&simulation, nullptr, [](void* p, void*) noexcept
                   {
                       auto& s = *static_cast<struct simulation*>(p);
                       if (s.refuse)
                           return error::busy;
                       ++s.releases;
                       return error::none;
                   }};
    dma_hooks hooks{&simulation,
                    [](void* p, allocation, dma_direction) noexcept -> result<std::uint64_t>
                    {
                        ++static_cast<struct simulation*>(p)->maps;
                        return {4096};
                    },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void* p) noexcept { return static_cast<struct simulation*>(p)->quiescent; },
                    [](void* p, allocation, dma_direction) noexcept {
                        return static_cast<struct simulation*>(p)->finish_fails ? error::busy
                                                                                : error::none;
                    },
                    [](void* p, std::uint64_t, std::size_t) noexcept
                    { ++static_cast<struct simulation*>(p)->unmaps; }};
    buffer_registry registry(records);
    buffer_handle handle{};
    dma_transfer_token token{};
    std::optional<recoverable_exclusive_lease> lease;
    bool live = false, pinned = false, reference = false;
    buffer_state state = buffer_state::empty;
    std::size_t releases = 0, generation = 0;
    auto check = [&]
    {
        assert(registry.verify() == error::none);
        const auto stats = registry.stats();
        assert(stats.live_allocations == live && stats.pinned_allocations == pinned);
        assert(stats.live_bytes == (live ? 64u : 0u));
        assert(stats.pinned_bytes == (pinned ? 64u : 0u));
        assert(simulation.releases == releases);
        if (live)
        {
            auto snapshot = registry.inspect(handle);
            assert(snapshot);
            assert(snapshot.value.state == state);
            assert(snapshot.value.references == reference);
            assert(snapshot.value.mapped == pinned);
            for (auto b : bytes)
                assert(b == std::byte{0xa5});
        }
    };
    for (std::size_t i = 0; i < length; ++i)
    {
        ++total.decisions;
        switch (commands[i])
        {
            case 0:
                if (!live)
                {
                    auto adopted = registry.adopt(owner, {bytes.data(), bytes.size()});
                    assert(adopted);
                    handle = adopted.value;
                    assert(handle.generation == ++generation);
                    live = true;
                    state = buffer_state::cpu_owned;
                    bytes.fill(std::byte{0xa5});
                    dma_constraints c;
                    c.cache_line = 64;
                    assert(registry.configure_dma(handle, hooks, c) == error::none);
                    ++total.adoptions;
                }
                break;
            case 1:
                if (live)
                {
                    const auto status = registry.release(handle);
                    if (pinned || reference)
                        assert(status == error::busy);
                    else if (simulation.refuse)
                    {
                        assert(status == error::busy);
                        state = buffer_state::release_pending;
                        ++total.refusals;
                    }
                    else
                    {
                        assert(status == error::none);
                        live = false;
                        state = buffer_state::empty;
                        ++releases;
                        ++total.releases;
                    }
                }
                break;
            case 2:
                if (live)
                {
                    auto submitted = registry.submit(handle, dma_direction::from_device);
                    if (pinned || reference)
                        assert(submitted.status == error::busy);
                    else
                    {
                        assert(submitted);
                        token = submitted.value;
                        pinned = true;
                        state = buffer_state::device_owned;
                        ++total.transfers;
                    }
                }
                break;
            case 3:
                if (pinned)
                {
                    assert(registry.mark_uncertain(token) == error::none);
                    state = buffer_state::ownership_uncertain;
                }
                break;
            case 4:
                if (pinned)
                {
                    assert(registry.quarantine(token) == error::none);
                    state = buffer_state::quarantined;
                }
                break;
            case 5:
            case 6:
            case 7:
                if (pinned)
                {
                    simulation.quiescent = commands[i] != 5;
                    simulation.finish_fails = commands[i] == 6;
                    auto status = registry.complete(token, commands[i] == 7 ? dma_outcome::cancelled
                                                                            : dma_outcome::failed);
                    if (commands[i] == 5)
                    {
                        assert(status == error::busy);
                        state = buffer_state::ownership_uncertain;
                    }
                    else if (commands[i] == 6)
                    {
                        assert(status == error::busy);
                        state = buffer_state::quarantined;
                    }
                    else
                    {
                        assert(status == error::none);
                        pinned = false;
                        state = buffer_state::cancelled_quiesced;
                        ++total.completions;
                    }
                }
                break;
            case 8:
                if (live && !lease)
                {
                    auto acquired = recoverable_exclusive_lease::acquire(registry, handle);
                    if (pinned)
                        assert(acquired.status == error::busy);
                    else
                    {
                        assert(acquired);
                        lease.emplace(static_cast<recoverable_exclusive_lease&&>(acquired.value));
                        reference = true;
                    }
                }
                break;
            case 9:
                if (lease)
                {
                    lease.reset();
                    reference = false;
                    if (simulation.refuse)
                    {
                        state = buffer_state::release_pending;
                        ++total.refusals;
                    }
                    else
                    {
                        live = false;
                        state = buffer_state::empty;
                        ++releases;
                        ++total.releases;
                    }
                }
                break;
            case 10: simulation.refuse = !simulation.refuse; break;
            case 11:
                if (live)
                {
                    auto view = registry.view(handle);
                    assert(bool(view) == (!pinned && !reference));
                }
                break;
        }
        check();
    }
    simulation.refuse = false;
    simulation.quiescent = true;
    simulation.finish_fails = false;
    if (lease)
    {
        lease.reset();
        live = false;
        reference = false;
        ++releases;
        ++total.releases;
    }
    if (pinned)
    {
        assert(registry.complete(token, dma_outcome::success) == error::none);
        pinned = false;
        ++total.completions;
    }
    if (live)
    {
        assert(registry.release(handle) == error::none);
        live = false;
        ++releases;
        ++total.releases;
    }
    assert(registry.stats().live_allocations == 0);
    assert(simulation.releases == releases);
    assert(simulation.maps == simulation.unmaps);
    ++total.sequences;
}
} // namespace recovery_model
