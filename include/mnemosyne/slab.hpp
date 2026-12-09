// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file slab.hpp
 * @brief Bounded size-class selection over injected resources.
 * @details Class descriptors, records and source resources outlive this allocator. The smallest
 * compatible class is selected; exhaustion fallback is enabled explicitly at initialization.
 * Releases are routed to their recorded source and propagate refusal.
 * @see docs/static.md
 */
#pragma once
#include "core.hpp"

namespace mnemosyne
{
/** @brief Slab class; follows the ownership and failure contract of this module. */
struct slab_class
{
    std::size_t size{}, alignment{};
    resource source{};
};
/** @brief Slab record; follows the ownership and failure contract of this module. */
struct slab_record
{
    std::byte* pointer{};
    std::size_t class_index{}, requested{};
};
// Bounded size-class routing. Sources, descriptors and records outlive this view.
/** @brief Slab allocator; follows the ownership and failure contract of this module. */
class slab_allocator
{
    std::span<const slab_class> classes_{};
    std::span<slab_record> records_{};
    statistics stats_{};
    bool fallback_{};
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
    slab_allocator() noexcept = default;
    slab_allocator(const slab_allocator&) = delete;
    slab_allocator& operator=(const slab_allocator&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<const slab_class> classes, std::span<slab_record> records,
                     bool fallback_on_exhaustion = false) noexcept
    {
        if (stats_.live_allocations)
            return error::busy;
        if (classes.empty() || records.empty())
            return error::invalid_argument;
        auto meta = checked_mul(records.size(), sizeof(slab_record));
        auto descriptors = checked_mul(classes.size(), sizeof(slab_class));
        if (!meta || !descriptors)
            return error::overflow;
        auto meta_start = reinterpret_cast<std::uintptr_t>(records.data());
        auto desc_start = reinterpret_cast<std::uintptr_t>(classes.data());
        auto meta_end = checked_add(meta_start, meta.value);
        auto desc_end = checked_add(desc_start, descriptors.value);
        if (!meta_end || !desc_end)
            return error::overflow;
        if (meta_start < desc_end.value && desc_start < meta_end.value)
            return error::invalid_argument;
        for (const auto& c : classes)
        {
            if (!c.size || !power_of_two(c.alignment) || !c.source.allocate_fn ||
                !c.source.release_fn)
                return error::invalid_argument;
        }
        classes_ = classes;
        records_ = records;
        fallback_ = fallback_on_exhaustion;
        stats_ = {};
        stats_.metadata_bytes = meta.value;
        for (auto& record : records_)
            record = {};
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
        if (!size || !power_of_two(alignment) || classes_.empty())
            return failure(error::invalid_argument);
        slab_record* slot = nullptr;
        for (auto& record : records_)
            if (!record.pointer)
            {
                slot = &record;
                break;
            }
        if (!slot)
            return failure(error::exhausted);
        std::size_t last = classes_.size();
        for (std::size_t attempt = 0; attempt < classes_.size(); ++attempt)
        {
            auto best = classes_.size();
            for (std::size_t i = 0; i < classes_.size(); ++i)
            {
                const auto& c = classes_[i];
                if (c.size < size || c.alignment < alignment)
                    continue;
                if (last != classes_.size() &&
                    (c.size < classes_[last].size || (c.size == classes_[last].size && i <= last)))
                    continue;
                if (best == classes_.size() || c.size < classes_[best].size)
                    best = i;
            }
            if (best == classes_.size())
                return failure(last == classes_.size() ? error::incompatible : error::exhausted);
            const auto& c = classes_[best];
            auto used = checked_add(stats_.allocated_bytes, c.size);
            auto requested = checked_add(stats_.requested_bytes, size);
            if (!used || !requested)
                return failure(error::overflow);
            auto result = c.source.allocate(c.size, c.alignment);
            if (result)
            {
                // An injected source must honor its allocation and disjointness contract.
                *slot = {result.value.data, best, size};
                stats_.allocated_bytes = used.value;
                stats_.requested_bytes = requested.value;
                ++stats_.live_allocations;
                increment(stats_.allocations);
                if (stats_.allocated_bytes > stats_.peak_allocated_bytes)
                    stats_.peak_allocated_bytes = stats_.allocated_bytes;
                return {{result.value.data, size}};
            }
            if (!fallback_ || result.status != error::exhausted)
                return failure(result.status);
            last = best;
        }
        return failure(error::exhausted);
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
        for (auto& record : records_)
            if (record.pointer == pointer)
            {
                if (record.class_index >= classes_.size() ||
                    record.requested > stats_.requested_bytes || !stats_.live_allocations)
                    return error::corrupt;
                const auto& c = classes_[record.class_index];
                if (c.size > stats_.allocated_bytes)
                    return error::corrupt;
                auto status = c.source.release(pointer);
                if (status != error::none)
                    return status;
                stats_.allocated_bytes -= c.size;
                stats_.requested_bytes -= record.requested;
                --stats_.live_allocations;
                increment(stats_.releases);
                record = {};
                return error::none;
            }
        return error::invalid_pointer;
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
