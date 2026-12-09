// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file stack.hpp
 * @brief Bounded last-in-first-out allocation.
 * @details Storage and stack records outlive allocations. Only the top live allocation can be
 * released; an out-of-order release returns busy. Record exhaustion is independent of byte
 * exhaustion. No object destructor is called by raw-storage release.
 * @see docs/static.md
 */
#pragma once
#include "core.hpp"

namespace mnemosyne
{
/** @brief Stack record; follows the ownership and failure contract of this module. */
struct stack_record
{
    std::size_t offset{}, previous_used{}, requested{};
};
/** @brief Stack allocator; follows the ownership and failure contract of this module. */
class stack_allocator
{
    std::span<std::byte> storage_{};
    std::span<stack_record> records_{};
    statistics stats_{};
    static void increment(std::size_t& value) noexcept
    {
        if (value != std::numeric_limits<std::size_t>::max())
            ++value;
    }
    result<allocation> failure(error e) noexcept
    {
        increment(stats_.failures);
        return {{}, e};
    }

public:
    stack_allocator() noexcept = default;
    stack_allocator(const stack_allocator&) = delete;
    stack_allocator& operator=(const stack_allocator&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<std::byte> storage, std::span<stack_record> records) noexcept
    {
        if (stats_.live_allocations)
            return error::busy;
        if (storage.empty() || records.empty())
            return error::invalid_argument;
        auto metadata = checked_mul(records.size(), sizeof(stack_record));
        if (!metadata)
            return metadata.status;
        auto address = reinterpret_cast<std::uintptr_t>(storage.data());
        auto meta = reinterpret_cast<std::uintptr_t>(records.data());
        auto end = checked_add(address, storage.size());
        auto meta_end = checked_add(meta, metadata.value);
        if (!end || !meta_end)
            return error::overflow;
        if (address < meta_end.value && meta < end.value)
            return error::invalid_argument;
        storage_ = storage;
        records_ = records;
        stats_ = {};
        stats_.capacity = storage.size();
        stats_.free_bytes = storage.size();
        stats_.largest_free_block = storage.size();
        stats_.metadata_bytes = metadata.value;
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
        if (!size || !power_of_two(alignment))
            return failure(error::invalid_argument);
        if (stats_.live_allocations == records_.size())
            return failure(error::exhausted);
        auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        auto address = checked_add(base, stats_.allocated_bytes);
        if (!address)
            return failure(address.status);
        auto aligned = align_up(address.value, alignment);
        if (!aligned)
            return failure(aligned.status);
        auto offset = aligned.value - base;
        auto end = checked_add(offset, size);
        if (!end)
            return failure(end.status);
        if (end.value > storage_.size())
            return failure(error::exhausted);
        records_[stats_.live_allocations] = {offset, stats_.allocated_bytes, size};
        ++stats_.live_allocations;
        increment(stats_.allocations);
        stats_.allocated_bytes = end.value;
        stats_.requested_bytes += size;
        stats_.free_bytes = storage_.size() - end.value;
        stats_.largest_free_block = stats_.free_bytes;
        if (stats_.allocated_bytes > stats_.peak_allocated_bytes)
            stats_.peak_allocated_bytes = stats_.allocated_bytes;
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
        if (!pointer)
            return error::none;
        if (!stats_.live_allocations)
            return error::invalid_pointer;
        auto address = reinterpret_cast<std::uintptr_t>(pointer);
        auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        if (address < base || address - base >= storage_.size())
            return error::invalid_pointer;
        const auto& top = records_[stats_.live_allocations - 1];
        if (address - base != top.offset)
        {
            for (std::size_t i = 0; i + 1 < stats_.live_allocations; ++i)
                if (address - base == records_[i].offset)
                    return error::busy;
            return error::invalid_pointer;
        }
        if (top.previous_used > top.offset || top.offset > stats_.allocated_bytes ||
            top.requested != stats_.allocated_bytes - top.offset ||
            top.requested > stats_.requested_bytes)
            return error::corrupt;
        stats_.allocated_bytes = top.previous_used;
        stats_.requested_bytes -= top.requested;
        --stats_.live_allocations;
        increment(stats_.releases);
        stats_.free_bytes = storage_.size() - stats_.allocated_bytes;
        stats_.largest_free_block = stats_.free_bytes;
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
} // namespace mnemosyne
