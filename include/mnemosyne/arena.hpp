// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file arena.hpp
 * @brief Caller-owned monotonic scratch storage and checkpoints.
 * @details Release of individual non-null pointers is incompatible. End all object lifetimes in
 * reclaimed bytes before rollback/reset. Checkpoints belong to one arena and become stale after
 * rollback. The arena is externally serialized.
 * @see docs/static.md
 */
#pragma once
#include "core.hpp"

namespace mnemosyne
{
/** @brief Arena; follows the ownership and failure contract of this module. */
class arena
{
    std::span<std::byte> storage_;
    std::size_t used_{};
    std::uint64_t epoch_{1};

public:
    class marker
    {
        friend class arena;
        const arena* owner_{};
        std::size_t offset_{};
        std::uint64_t epoch_{};
        marker(const arena* owner, std::size_t offset, std::uint64_t epoch) noexcept
            : owner_(owner)
            , offset_(offset)
            , epoch_(epoch)
        {
        }

    public:
        marker() noexcept = default;
    };
    explicit arena(std::span<std::byte> storage) noexcept
        : storage_(storage)
    {
    }
    arena(const arena&) = delete;
    arena& operator=(const arena&) = delete;
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        if (!size || !power_of_two(alignment))
            return {{}, error::invalid_argument};
        auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        auto address = checked_add(base, used_);
        if (!address)
            return {{}, address.status};
        auto aligned = align_up(address.value, alignment);
        if (!aligned)
            return {{}, aligned.status};
        auto offset = aligned.value - base;
        auto end = checked_add(offset, size);
        if (!end)
            return {{}, end.status};
        if (end.value > storage_.size())
            return {{}, error::exhausted};
        if (!checked_add(base, end.value))
            return {{}, error::overflow};
        used_ = end.value;
        return {{storage_.data() + offset, size}};
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(void* pointer) noexcept
    {
        return pointer ? error::incompatible : error::none;
    }
    marker checkpoint() const noexcept
    {
        return marker(this, used_, epoch_);
    }
    // The caller must first end every object lifetime in reclaimed storage.
    /**
     * @brief Reclaim bytes after a valid checkpoint; first end affected object lifetimes.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error rollback(marker point) noexcept
    {
        if (point.owner_ != this || point.epoch_ != epoch_ || point.offset_ > used_)
            return error::stale_handle;
        if (epoch_ == std::numeric_limits<std::uint64_t>::max())
            return error::exhausted;
        used_ = point.offset_;
        ++epoch_;
        return error::none;
    }
    /**
     * @brief Release or reset this facade according to its ownership contract; inspect refusal.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error reset() noexcept
    {
        return rollback(marker(this, 0, epoch_));
    }
    /**
     * @brief Return the number of bytes currently consumed from scratch storage.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    std::size_t used() const noexcept
    {
        return used_;
    }
    /**
     * @brief Return the configured storage capacity in bytes.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    std::size_t capacity() const noexcept
    {
        return storage_.size();
    }
};
} // namespace mnemosyne
