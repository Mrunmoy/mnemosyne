// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file dma.hpp
 * @brief Explicit DMA mapping and device/CPU ownership.
 * @details Hooks supply address mapping, cache maintenance and proof of quiescence. Buffers must
 * satisfy cache-line start and extent isolation. Device ownership blocks CPU access and release.
 * Legacy destructor cleanup requires the documented infallible release/quiescence contract;
 * recoverable ownership is available in recovery.hpp.
 * @see docs/physical.md
 */
#pragma once
#include "core.hpp"
#include "ownership_failure.hpp"
namespace mnemosyne
{
/** @brief Dma direction; follows the ownership and failure contract of this module. */
enum class dma_direction
{
    to_device,
    from_device,
    bidirectional
};
/** @brief Dma hooks; follows the ownership and failure contract of this module. */
struct dma_hooks
{
    void* context{};
    result<std::uint64_t> (*map)(void*, allocation, dma_direction) noexcept {};
    error (*prepare)(void*, allocation, dma_direction) noexcept {};
    bool (*quiescent)(void*) noexcept {};
    error (*finish)(void*, allocation, dma_direction) noexcept {};
    void (*unmap)(void*, std::uint64_t, std::size_t) noexcept {};
};
// Explicit release is mandatory before destruction. For recoverable abandonment,
// use buffer_registry and dma_transfer from recovery.hpp.
/** @brief Dma buffer; follows the ownership and failure contract of this module. */
class dma_buffer
{
    allocation memory_{};
    resource owner_{};
    dma_hooks hooks_{};
    std::uint64_t device_address_{};
    dma_direction direction_{};
    bool device_owned_{};
    ownership_failure_handler failure_{};

public:
    explicit dma_buffer(ownership_failure_handler failure = nullptr) noexcept
        : failure_(failure)
    {
    }
    ~dma_buffer()
    {
        if (memory_.data)
            ownership_contract_failure(error::busy, failure_);
    }
    dma_buffer(const dma_buffer&) = delete;
    dma_buffer& operator=(const dma_buffer&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(allocation memory, resource owner, dma_hooks hooks,
                     std::size_t cache_line) noexcept
    {
        if (memory_.data)
            return error::busy;
        if (!memory.data || !memory.size || !power_of_two(cache_line) ||
            reinterpret_cast<std::uintptr_t>(memory.data) % cache_line ||
            memory.size % cache_line || !owner.release_fn || !hooks.map || !hooks.prepare ||
            !hooks.quiescent || !hooks.finish || !hooks.unmap)
            return error::invalid_argument;
        if (memory.size > UINTPTR_MAX - reinterpret_cast<std::uintptr_t>(memory.data))
            return error::overflow;
        memory_ = memory;
        owner_ = owner;
        hooks_ = hooks;
        return error::none;
    }
    /**
     * @brief Transfer to device ownership after successful mapping and preparation.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error submit(dma_direction direction) noexcept
    {
        if (direction != dma_direction::to_device && direction != dma_direction::from_device &&
            direction != dma_direction::bidirectional)
            return error::invalid_argument;
        if (!memory_.data)
            return error::invalid_argument;
        if (device_owned_)
            return error::busy;
        auto mapped = hooks_.map(hooks_.context, memory_, direction);
        if (!mapped)
            return mapped.status;
        if (memory_.size > UINT64_MAX - mapped.value)
        {
            hooks_.unmap(hooks_.context, mapped.value, memory_.size);
            return error::overflow;
        }
        auto status = hooks_.prepare(hooks_.context, memory_, direction);
        if (status != error::none)
        {
            hooks_.unmap(hooks_.context, mapped.value, memory_.size);
            return status;
        }
        device_address_ = mapped.value;
        direction_ = direction;
        device_owned_ = true;
        return error::none;
    }
    result<std::uint64_t> device_address() const noexcept
    {
        if (!device_owned_)
            return {0, error::invalid_argument};
        return {device_address_};
    }
    result<allocation> cpu_view() const noexcept
    {
        if (!memory_.data)
            return {{}, error::invalid_argument};
        if (device_owned_)
            return {{}, error::busy};
        return {memory_};
    }
    /**
     * @brief Complete only when quiescence/cache hooks permit safe ownership recovery.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error complete() noexcept
    {
        if (!device_owned_)
            return error::invalid_argument;
        if (!hooks_.quiescent(hooks_.context))
            return error::busy;
        auto status = hooks_.finish(hooks_.context, memory_, direction_);
        if (status != error::none)
            return status;
        hooks_.unmap(hooks_.context, device_address_, memory_.size);
        device_owned_ = false;
        return error::none;
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release() noexcept
    {
        if (device_owned_)
            return error::busy;
        if (!memory_.data)
            return error::none;
        auto status = owner_.release(memory_.data);
        if (status == error::none)
            memory_ = {};
        return status;
    }
};
} // namespace mnemosyne
