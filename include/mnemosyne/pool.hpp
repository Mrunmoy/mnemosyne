// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file pool.hpp
 * @brief Fixed-size and generation-identified object pools.
 * @details fixed_pool borrows storage and slot records; static_pool owns its fixed arrays. Requests
 * must fit both size and alignment. Exhaustion never falls back to another heap. object_pool
 * requires nonthrowing construction/destruction and invalidates identities on destruction.
 * Serialize all shared access.
 * @see docs/static.md
 */
#pragma once
#include "core.hpp"

#include <array>
#include <memory>
#include <type_traits>
#include <utility>

namespace mnemosyne
{
/** @brief Pool slot; follows the ownership and failure contract of this module. */
struct pool_slot
{
    std::size_t next{}, requested{};
    bool live{};
};
/** @brief Fixed pool; follows the ownership and failure contract of this module. */
class fixed_pool
{
    std::span<std::byte> storage_{};
    std::span<pool_slot> slots_{};
    std::size_t stride_{}, alignment_{}, head_{};
    statistics stats_{};

public:
    fixed_pool() noexcept = default;
    fixed_pool(const fixed_pool&) = delete;
    fixed_pool& operator=(const fixed_pool&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<std::byte> storage, std::span<pool_slot> slots,
                     std::size_t block_size, std::size_t alignment) noexcept
    {
        if (stats_.live_allocations)
            return error::busy;
        if (!block_size || !power_of_two(alignment) || slots.empty() || storage.empty())
            return error::invalid_argument;
        auto stride = align_up(block_size, alignment);
        if (!stride)
            return stride.status;
        auto bytes = checked_mul(stride.value, slots.size());
        auto metadata = checked_mul(sizeof(pool_slot), slots.size());
        if (!bytes || !metadata)
            return error::overflow;
        if (bytes.value > storage.size())
            return error::invalid_argument;
        const auto base = reinterpret_cast<std::uintptr_t>(storage.data());
        const auto meta = reinterpret_cast<std::uintptr_t>(slots.data());
        auto end = checked_add(base, bytes.value);
        auto meta_end = checked_add(meta, metadata.value);
        if (!end || !meta_end)
            return error::overflow;
        if (base % alignment || (base < meta_end.value && meta < end.value))
            return error::invalid_argument;
        storage_ = storage.first(bytes.value);
        slots_ = slots;
        stride_ = stride.value;
        alignment_ = alignment;
        head_ = 0;
        stats_ = {};
        stats_.capacity = bytes.value;
        stats_.free_bytes = bytes.value;
        stats_.largest_free_block = stride_;
        stats_.metadata_bytes = metadata.value;
        for (std::size_t i = 0; i < slots.size(); ++i)
            slots_[i] = {i + 1, 0, false};
        return error::none;
    }
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        if (!size || !power_of_two(alignment) || size > stride_ || alignment > alignment_)
        {
            ++stats_.failures;
            return {{}, error::invalid_argument};
        }
        if (head_ == slots_.size())
        {
            ++stats_.failures;
            return {{}, error::exhausted};
        }
        if (head_ > slots_.size() || slots_[head_].live || slots_[head_].next > slots_.size())
        {
            ++stats_.failures;
            return {{}, error::corrupt};
        }
        const auto index = head_;
        auto& slot = slots_[index];
        head_ = slot.next;
        slot.live = true;
        slot.requested = size;
        ++stats_.allocations;
        ++stats_.live_allocations;
        stats_.allocated_bytes += stride_;
        stats_.requested_bytes += size;
        stats_.free_bytes -= stride_;
        if (stats_.peak_allocated_bytes < stats_.allocated_bytes)
            stats_.peak_allocated_bytes = stats_.allocated_bytes;
        stats_.largest_free_block = stats_.free_bytes ? stride_ : 0;
        return {{storage_.data() + index * stride_, size}};
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(void* pointer) noexcept
    {
        if (!pointer)
            return error::none;
        auto address = reinterpret_cast<std::uintptr_t>(pointer);
        auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        if (!stride_ || address < base || address - base >= storage_.size() ||
            (address - base) % stride_)
            return error::invalid_pointer;
        const auto index = (address - base) / stride_;
        auto& slot = slots_[index];
        if (!slot.live)
            return error::double_free;
        if (slot.requested > stride_ || slot.requested > stats_.requested_bytes ||
            !stats_.live_allocations)
            return error::corrupt;
        stats_.requested_bytes -= slot.requested;
        slot = {head_, 0, false};
        head_ = index;
        --stats_.live_allocations;
        ++stats_.releases;
        stats_.allocated_bytes -= stride_;
        stats_.free_bytes += stride_;
        stats_.largest_free_block = stride_;
        return error::none;
    }
    /**
     * @brief Read allocation accounting; synchronize with concurrent mutation using the same
     * policy.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    statistics stats() const noexcept
    {
        return stats_;
    }
};

template <std::size_t BlockSize, std::size_t Count,
          std::size_t Alignment = alignof(std::max_align_t)>
/** @brief Static pool; follows the ownership and failure contract of this module. */
class static_pool
{
    static_assert(BlockSize && Count && power_of_two(Alignment));
    static constexpr auto rounded = align_up(BlockSize, Alignment);
    static_assert(rounded.status == error::none);
    static constexpr auto total = checked_mul(rounded.value, Count);
    static_assert(total.status == error::none);
    alignas(Alignment) std::array<std::byte, total.value> storage_{};
    std::array<pool_slot, Count> slots_{};
    fixed_pool pool_;

public:
    static_pool() noexcept
    {
        // Fixed array sizes/alignment satisfy initialize preconditions by construction and
        // static_assert.
        (void)pool_.initialize(storage_, slots_, BlockSize, Alignment);
    }
    static_pool(const static_pool&) = delete;
    static_pool& operator=(const static_pool&) = delete;
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size, std::size_t alignment = Alignment) noexcept
    {
        return pool_.allocate(size, alignment);
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(void* pointer) noexcept
    {
        return pool_.release(pointer);
    }
    /**
     * @brief Read allocation accounting; synchronize with concurrent mutation using the same
     * policy.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    statistics stats() const noexcept
    {
        return pool_.stats();
    }
};

template <class T, std::size_t Count>
class object_pool
{
    static_assert(Count > 0 && std::is_nothrow_destructible_v<T>);
    struct slot
    {
        alignas(T) std::byte storage[sizeof(T)];
        std::uint64_t generation{1};
        bool live{};
    };
    std::array<slot, Count> slots_{};

public:
    class handle
    {
        friend class object_pool;
        const object_pool* owner_{};
        std::size_t index_{};
        std::uint64_t generation_{};
        handle(const object_pool* owner, std::size_t index, std::uint64_t generation) noexcept
            : owner_(owner)
            , index_(index)
            , generation_(generation)
        {
        }

    public:
        handle() noexcept = default;
    };
    object_pool() noexcept = default;
    object_pool(const object_pool&) = delete;
    object_pool& operator=(const object_pool&) = delete;
    ~object_pool() noexcept
    {
        clear();
    }
    template <class... Args>
        requires std::is_nothrow_constructible_v<T, Args...>
    /**
     * @brief Construct an object in a free slot and return its generation identity.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<handle> create(Args&&... args) noexcept
    {
        for (std::size_t i = 0; i < Count; ++i)
        {
            auto& s = slots_[i];
            if (!s.live && s.generation)
            {
                std::construct_at(reinterpret_cast<T*>(s.storage), std::forward<Args>(args)...);
                s.live = true;
                return {handle(this, i, s.generation)};
            }
        }
        return {{}, error::exhausted};
    }
    /**
     * @brief Borrow the object identified by a current generation handle.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<T*> get(handle h) noexcept
    {
        if (h.owner_ != this || h.index_ >= Count)
            return {nullptr, error::stale_handle};
        auto& s = slots_[h.index_];
        if (!s.live || s.generation != h.generation_)
            return {nullptr, error::stale_handle};
        return {std::launder(reinterpret_cast<T*>(s.storage))};
    }
    /**
     * @brief Destroy exactly the object identified by the live owner/generation handle.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error destroy(handle h) noexcept
    {
        auto object = get(h);
        if (!object)
            return object.status;
        std::destroy_at(object.value);
        auto& s = slots_[h.index_];
        s.live = false;
        // Zero permanently retires the slot rather than wrapping a handle generation.
        ++s.generation;
        return error::none;
    }
    /**
     * @brief Destroy live objects according to the owning pool contract.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    void clear() noexcept
    {
        for (std::size_t i = 0; i < Count; ++i)
            if (slots_[i].live)
                // Only the current live slot identity is passed; destruction cannot be refused
                // under the pool contract.
                (void)destroy(handle(this, i, slots_[i].generation));
    }
};
} // namespace mnemosyne
