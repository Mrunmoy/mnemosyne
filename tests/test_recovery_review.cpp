// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstring>
#include <mnemosyne/recovery.hpp>
#include <utility>
using namespace mnemosyne;
namespace
{
struct backend
{
    bool refuse{};
    unsigned released{};
    resource resource_view() noexcept
    {
        return {this, nullptr, [](void* p, void*) noexcept
                {
                    auto& self = *static_cast<backend*>(p);
                    if (self.refuse)
                        return error::busy;
                    ++self.released;
                    return error::none;
                }};
    }
};
struct device
{
    std::uint64_t address{0x1000};
    bool idle{}, finish_refused{};
    unsigned mapped{}, unmapped{}, finished{};
    dma_hooks hooks() noexcept
    {
        return {this,
                [](void* p, allocation, dma_direction) noexcept -> result<std::uint64_t>
                {
                    auto& d = *static_cast<device*>(p);
                    ++d.mapped;
                    return {d.address};
                },
                [](void*, allocation, dma_direction) noexcept { return error::none; },
                [](void* p) noexcept { return static_cast<device*>(p)->idle; },
                [](void* p, allocation, dma_direction) noexcept
                {
                    auto& d = *static_cast<device*>(p);
                    ++d.finished;
                    return d.finish_refused ? error::busy : error::none;
                },
                [](void* p, std::uint64_t, std::size_t) noexcept
                { ++static_cast<device*>(p)->unmapped; }};
    }
};
} // namespace
int main()
{
    alignas(64) std::array<std::byte, 256> bytes{};
    std::array<buffer_record, 3> records{};
    backend owner;
    device first, second;
    buffer_registry registry(records);
    auto a = registry.adopt(owner.resource_view(), {bytes.data(), 64});
    assert(a);
    assert(registry.adopt(owner.resource_view(), {bytes.data() + 32, 64}).status ==
           error::invalid_argument);
    assert(registry
               .adopt(owner.resource_view(),
                      {reinterpret_cast<std::byte*>(records.data()), sizeof(records)})
               .status == error::invalid_argument);
    dma_constraints constraints;
    constraints.cache_line = 64;
    constraints.device_alignment = 64;
    assert(registry.configure_dma(a.value, first.hooks(), constraints) == error::none);
    dma_transfer_token current{};
    {
        auto old = dma_transfer::start(registry, a.value, dma_direction::to_device);
        assert(old);
        const auto old_token = old.value.token();
        first.idle = true;
        assert(registry.complete(old_token, dma_outcome::success) == error::none);
        first.idle = false;
        auto next = registry.submit(a.value, dma_direction::from_device);
        assert(next);
        current = next.value;
        assert(registry.complete(old_token, dma_outcome::failed) == error::stale_handle);
        // Destruction of a previously completed facade must not quarantine a newer transfer.
    }
    assert(registry.inspect(a.value).value.state == buffer_state::device_owned);
    assert(registry.inspect(a.value).value.transfer == current.transfer);
    assert(registry.complete(current, dma_outcome::cancelled) == error::busy);
    assert(registry.inspect(a.value).value.state == buffer_state::ownership_uncertain);
    std::array<std::byte, sizeof(buffer_record)> uncertain_bytes{}, quarantined_bytes{};
    std::memcpy(uncertain_bytes.data(), &records[a.value.index], sizeof(buffer_record));
    assert(registry.quarantine(current) == error::none);
    std::memcpy(quarantined_bytes.data(), &records[a.value.index], sizeof(buffer_record));
    std::size_t differing = 0, state_byte = 0;
    for (std::size_t i = 0; i < sizeof(buffer_record); ++i)
        if (uncertain_bytes[i] != quarantined_bytes[i])
        {
            ++differing;
            state_byte = i;
        }
    assert(differing == 1); // Only the known-state transition changes the record.
    auto corrupted = quarantined_bytes;
    corrupted[state_byte] = std::byte{0xff};
    std::memcpy(&records[a.value.index], corrupted.data(), sizeof(buffer_record));
    assert(registry.verify() == error::corrupt);
    std::memcpy(&records[a.value.index], quarantined_bytes.data(), sizeof(buffer_record));
    assert(registry.verify() == error::none);
    assert(!registry.view(a.value));
    assert(registry.release(a.value) == error::busy);
    first.idle = true;
    first.finish_refused = true;
    assert(registry.complete(current, dma_outcome::cancelled) == error::busy);
    assert(registry.inspect(a.value).value.state == buffer_state::quarantined);
    assert(registry.stats().pinned_bytes == 64 && first.unmapped == 1);
    first.finish_refused = false;
    assert(registry.complete(current, dma_outcome::cancelled) == error::none);
    assert(registry.inspect(a.value).value.state == buffer_state::cancelled_quiesced);
    assert(first.unmapped == 2 && registry.stats().pinned_bytes == 0);
    std::memset(registry.view(a.value).value.data, 0xa3, 64);
    owner.refuse = true;
    {
        auto shared = recoverable_shared_lease::acquire(registry, a.value);
        assert(shared);
        auto another = shared.value.share();
        assert(another);
        assert(shared.value.reset() == error::none);
        // Last-destructor release refusal must preserve a discoverable ownership record.
    }
    assert(registry.stats().pending_releases == 1);
    auto recovered = registry.recovery_handle(a.value.index);
    assert(recovered);
    assert(registry.inspect(recovered.value).value.references == 0);
    auto recovered_view = registry.view(recovered.value);
    assert(recovered_view && recovered_view.value.data == bytes.data());
    for (std::size_t i = 0; i < 64; ++i)
        assert(recovered_view.value.data[i] == std::byte{0xa3});
    {
        auto exclusive = recoverable_exclusive_lease::acquire(registry, recovered.value);
        assert(exclusive);
        auto moved = std::move(exclusive.value);
        assert(!exclusive.value.view());
        assert(moved.view());
        assert(moved.reset() == error::busy);
    }
    assert(registry.inspect(a.value).value.references == 0 && owner.released == 0);
    owner.refuse = false;
    assert(registry.release(a.value) == error::none);
    assert(owner.released == 1);
    auto reused = registry.adopt(owner.resource_view(), {bytes.data(), 64});
    assert(reused);
    assert(registry.inspect(a.value).status == error::stale_handle);
    assert(registry.complete(current, dma_outcome::success) == error::stale_handle);
    assert(registry.configure_dma(reused.value, first.hooks(), constraints) == error::none);
    auto b = registry.adopt(owner.resource_view(), {bytes.data() + 64, 64});
    assert(b);
    assert(registry.configure_dma(b.value, second.hooks(), constraints) == error::none);
    first.address = 0x1000;
    second.address = 0x1040;
    first.idle = second.idle = true;
    auto adjacent_a = registry.submit(reused.value, dma_direction::to_device);
    auto adjacent_b = registry.submit(b.value, dma_direction::from_device);
    assert(adjacent_a && adjacent_b);
    assert(registry.stats().pinned_bytes == 128);
    assert(registry.complete(adjacent_a.value, dma_outcome::failed) == error::none);
    assert(registry.complete(adjacent_b.value, dma_outcome::success) == error::none);
    constraints.device_alignment = 1;
    assert(registry.configure_dma(b.value, second.hooks(), constraints) == error::none);
    second.address = UINT64_MAX - 64;
    auto near_limit = registry.submit(b.value, dma_direction::to_device);
    assert(near_limit);
    assert(registry.complete(near_limit.value, dma_outcome::success) == error::none);
    second.address = UINT64_MAX - 63;
    assert(registry.submit(b.value, dma_direction::to_device).status == error::incompatible);
    assert(registry.release(reused.value) == error::none);
    assert(registry.release(b.value) == error::none);
    assert(registry.verify() == error::none && registry.stats().live_allocations == 0 &&
           owner.released == 3);
}
