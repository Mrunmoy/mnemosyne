// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <barrier>
#include <cassert>
#include <cstdio>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/recovery.hpp>
#include <mutex>
#include <thread>
using namespace mnemosyne;
namespace
{
constexpr std::size_t clients = 4, rounds = 10000, buffer_bytes = 128;
using pool_type = static_pool<buffer_bytes, clients, 64>;
struct device
{
    pool_type* pool{};
    bool active{}, refuse{}, finish_fails{};
    std::uint64_t address{};
    std::size_t releases{}, maps{}, unmaps{};
};
resource owner(device& d)
{
    return {&d, nullptr, [](void* context, void* pointer) noexcept
            {
                auto& d = *static_cast<device*>(context);
                assert(!d.active);
                if (d.refuse)
                    return error::busy;
                auto status = d.pool->release(pointer);
                if (status == error::none)
                    ++d.releases;
                return status;
            }};
}
dma_hooks hooks(device& d)
{
    return {&d,
            [](void* context, allocation, dma_direction) noexcept -> result<std::uint64_t>
            {
                auto& d = *static_cast<device*>(context);
                assert(!d.active);
                ++d.maps;
                return {d.address};
            },
            [](void*, allocation, dma_direction) noexcept { return error::none; },
            [](void* context) noexcept { return !static_cast<device*>(context)->active; },
            [](void* context, allocation, dma_direction) noexcept
            {
                auto& d = *static_cast<device*>(context);
                assert(!d.active);
                return d.finish_fails ? error::busy : error::none;
            },
            [](void* context, std::uint64_t, std::size_t) noexcept
            {
                auto& d = *static_cast<device*>(context);
                assert(!d.active);
                ++d.unmaps;
            }};
}
} // namespace
int main()
{
    pool_type pool;
    std::array<buffer_record, clients> records{};
    buffer_registry registry(records);
    std::array<device, clients> devices{};
    std::array<buffer_handle, clients> handles{};
    std::array<dma_transfer_token, clients> tokens{};
    std::array<std::thread, clients> threads;
    std::barrier phase(static_cast<std::ptrdiff_t>(clients));
    std::mutex mutex;
    for (std::size_t i = 0; i < clients; ++i)
    {
        devices[i].pool = &pool;
        devices[i].address = 4096 + i * buffer_bytes;
    }
    for (std::size_t index = 0; index < clients; ++index)
        threads[index] = std::thread(
            [&, index]
            {
                for (std::size_t round = 0; round < rounds; ++round)
                {
                    const auto pattern = static_cast<std::byte>((round + index) % 256);
                    {
                        std::lock_guard held(mutex);
                        auto a = pool.allocate(buffer_bytes, 64);
                        assert(a);
                        for (auto& byte : std::span(a.value.data, a.value.size))
                            byte = pattern;
                        auto h = registry.adopt(owner(devices[index]), a.value);
                        assert(h);
                        handles[index] = h.value;
                        dma_constraints constraints;
                        constraints.cache_line = 64;
                        constraints.device_alignment = 64;
                        assert(registry.configure_dma(h.value, hooks(devices[index]),
                                                      constraints) == error::none);
                        auto t = registry.submit(h.value, dma_direction::bidirectional);
                        assert(t);
                        tokens[index] = t.value;
                        devices[index].active = true;
                        assert(registry.complete(t.value, dma_outcome::failed) == error::busy);
                        assert(registry.release(h.value) == error::busy);
                        assert(registry.verify() == error::none);
                    }
                    phase.arrive_and_wait();
                    {
                        std::lock_guard held(mutex);
                        devices[index].active = false;
                        devices[index].finish_fails = round % 7 == 0;
                        devices[index].refuse = round % 11 == 0;
                    }
                    phase.arrive_and_wait();
                    const auto previous = (index + clients - 1) % clients;
                    {
                        std::lock_guard held(mutex);
                        auto& device = devices[previous];
                        auto handle = handles[previous];
                        auto token = tokens[previous];
                        if (device.finish_fails)
                        {
                            assert(registry.complete(token, dma_outcome::failed) == error::busy);
                            assert(registry.inspect(handle).value.state ==
                                   buffer_state::quarantined);
                            assert(registry.release(handle) == error::busy);
                            device.finish_fails = false;
                        }
                        assert(registry.complete(token, round % 2
                                                            ? dma_outcome::cancelled
                                                            : dma_outcome::success) == error::none);
                        {
                            auto read = recoverable_shared_lease::acquire(registry, handle);
                            assert(read);
                            auto shared = read.value.share();
                            assert(shared);
                            const auto bytes = shared.value.view();
                            assert(bytes);
                            for (auto value : bytes.value)
                                assert(value == static_cast<std::byte>((round + previous) % 256));
                            auto moved = static_cast<recoverable_shared_lease&&>(shared.value);
                            assert(!shared.value.view());
                            assert(moved.view());
                        }
                        if (device.refuse)
                        {
                            assert(registry.inspect(handle).value.state ==
                                   buffer_state::release_pending);
                            assert(registry.inspect(handle).value.references == 0);
                            device.refuse = false;
                            assert(registry.release(handle) == error::none);
                        }
                        assert(registry.verify() == error::none);
                    }
                    phase.arrive_and_wait();
                }
            });
    for (auto& thread : threads)
        thread.join();
    assert(registry.stats().live_allocations == 0 && registry.stats().pinned_allocations == 0);
    assert(pool.stats().free_bytes == clients * buffer_bytes);
    std::size_t releases = 0, transfers = 0;
    for (const auto& device : devices)
    {
        assert(device.maps == device.unmaps);
        releases += device.releases;
        transfers += device.maps;
    }
    assert(releases == clients * rounds && transfers == clients * rounds);
    std::printf("recovery concurrent allocations=%zu cross_thread_releases=%zu transfers=%zu "
                "payload_errors=0 full_recovery=1\n",
                releases, releases, transfers);
}
