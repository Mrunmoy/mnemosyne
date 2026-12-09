// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/recovery.hpp>
struct simulated_device
{
    bool quiescent{};
};
int main()
{
    mnemosyne::static_pool<128, 2, 64> pool;
    std::array<mnemosyne::buffer_record, 2> records{};
    mnemosyne::buffer_registry registry(records);
    mnemosyne::result<mnemosyne::allocation> memory = pool.allocate(128);
    example::check(memory, "native buffer");
    mnemosyne::result<mnemosyne::buffer_handle> handle =
        registry.adopt(mnemosyne::as_resource(pool), memory.value);
    if (!handle)
    {
        example::check(pool.release(memory.value.data), "failed-adoption cleanup");
        example::check(handle, "adopt");
    }
    {
        mnemosyne::result<mnemosyne::recoverable_exclusive_lease> lease =
            mnemosyne::recoverable_exclusive_lease::acquire(registry, handle.value);
        example::check(lease, "exclusive lease");
        mnemosyne::result<mnemosyne::allocation> view = lease.value.view();
        example::check(view, "borrowed CPU view");
        view.value.data[0] = std::byte{42};
        example::check(lease.value.reset(), "release lease and owned buffer");
    }
    memory = pool.allocate(128);
    example::check(memory, "DMA buffer");
    handle = registry.adopt(mnemosyne::as_resource(pool), memory.value);
    if (!handle)
    {
        example::check(pool.release(memory.value.data), "failed-adoption cleanup");
        example::check(handle, "adopt DMA");
    }
    simulated_device device;
    mnemosyne::dma_hooks hooks{&device,
                               [](void*, mnemosyne::allocation, mnemosyne::dma_direction) noexcept
                               -> mnemosyne::result<std::uint64_t> { return {0x10000}; },
                               [](void*, mnemosyne::allocation, mnemosyne::dma_direction) noexcept
                               { return mnemosyne::error::none; },
                               [](void* p) noexcept
                               { return static_cast<simulated_device*>(p)->quiescent; },
                               [](void*, mnemosyne::allocation, mnemosyne::dma_direction) noexcept
                               { return mnemosyne::error::none; },
                               [](void*, std::uint64_t, std::size_t) noexcept {}};
    mnemosyne::dma_constraints constraints;
    constraints.cache_line = 64;
    constraints.device_alignment = 64;
    example::check(registry.configure_dma(handle.value, hooks, constraints),
                   "configure simulated device");
    mnemosyne::dma_transfer_token token;
    {
        mnemosyne::result<mnemosyne::dma_transfer> transfer = mnemosyne::dma_transfer::start(
            registry, handle.value, mnemosyne::dma_direction::from_device);
        example::check(transfer, "submit");
        token = transfer.value.token();
        example::check(transfer.value.timeout(), "mark uncertain ownership");
    }
    example::check(registry.release(handle.value) == mnemosyne::error::busy,
                   "quarantine prevents reuse");
    device.quiescent = true; // Simulation only: real hardware must prove this and maintain caches.
    example::check(registry.complete(token, mnemosyne::dma_outcome::cancelled),
                   "recover after quiescence");
    example::check(registry.release(handle.value), "release recovered buffer");
    example::check(pool.stats().live_allocations == 0, "no leaked pool blocks");
    return example::passed("leases_dma_simulation");
}
