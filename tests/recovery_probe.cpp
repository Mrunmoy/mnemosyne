// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <mnemosyne/recovery.hpp>
extern "C" const unsigned mnemosyne_recovery_sizes[] = {
    sizeof(mnemosyne::buffer_record), sizeof(mnemosyne::buffer_registry),
    sizeof(mnemosyne::recoverable_exclusive_lease), sizeof(mnemosyne::recoverable_shared_lease),
    sizeof(mnemosyne::dma_transfer)};
extern "C" mnemosyne::error probe_recovery(mnemosyne::buffer_registry& registry,
                                           mnemosyne::resource owner, mnemosyne::allocation memory,
                                           mnemosyne::dma_hooks hooks,
                                           mnemosyne::dma_constraints constraints) noexcept
{
    auto adopted = registry.adopt(owner, memory);
    if (!adopted)
        return adopted.status;
    auto handle = adopted.value;
    auto configured = registry.configure_dma(handle, hooks, constraints);
    if (configured != mnemosyne::error::none)
        return configured;
    auto transfer =
        mnemosyne::dma_transfer::start(registry, handle, mnemosyne::dma_direction::bidirectional);
    if (!transfer)
        return transfer.status;
    auto moved = static_cast<mnemosyne::dma_transfer&&>(transfer.value);
    auto status = moved.complete(mnemosyne::dma_outcome::success);
    if (status != mnemosyne::error::none)
        return status;
    auto lease = mnemosyne::recoverable_shared_lease::acquire(registry, handle);
    if (!lease)
        return lease.status;
    auto shared = lease.value.share();
    if (!shared)
        return shared.status;
    if (!shared.value.view())
        return mnemosyne::error::busy;
    return registry.verify();
}
extern "C" mnemosyne::error probe_exclusive_recovery(mnemosyne::buffer_registry& registry,
                                                     mnemosyne::buffer_handle handle) noexcept
{
    auto lease = mnemosyne::recoverable_exclusive_lease::acquire(registry, handle);
    if (!lease)
        return lease.status;
    auto moved = static_cast<mnemosyne::recoverable_exclusive_lease&&>(lease.value);
    auto view = moved.view();
    if (!view)
        return view.status;
    return moved.reset();
}
extern "C" mnemosyne::result<std::size_t>
probe_scatter_recovery(mnemosyne::buffer_registry& registry,
                       std::span<const mnemosyne::dma_transfer_token> tokens,
                       std::span<mnemosyne::dma_segment> output) noexcept
{
    return registry.describe_scatter(tokens, output);
}
