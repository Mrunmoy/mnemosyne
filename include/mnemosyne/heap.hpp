// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file heap.hpp
 * @brief External-metadata first-fit allocation with coalescing.
 * @details The caller-owned region outlives this object and its allocations. Descriptor capacity is
 * a separate budget; splitting can exhaust descriptors before bytes.
 * Allocation/release/reallocation traverse bounded configured metadata and require external
 * synchronization. Failed reallocation retains the original block.
 * @see docs/heap.md
 */
#pragma once
#include "core.hpp"

#include <array>
#include <cstring>

namespace mnemosyne
{
// Address-ordered first fit. Metadata lives in this object, outside the payload.
// Traversals are O(MaxBlocks); synchronization is the caller's responsibility.
template <std::size_t MaxBlocks = 256>
class first_fit_heap
{
    static_assert(MaxBlocks > 0);
    static constexpr std::size_t none = MaxBlocks;
    struct block
    {
        std::size_t offset{}, extent{}, payload{}, requested{}, alignment{1}, next{none};
        bool used{}, live{};
    };
    std::span<std::byte> storage_;
    std::array<block, MaxBlocks> blocks_{};
    statistics counters_{};
    std::size_t unused() const noexcept
    {
        for (std::size_t i = 0; i < MaxBlocks; ++i)
            if (!blocks_[i].used)
                return i;
        return none;
    }
    std::size_t find(void* pointer) const noexcept
    {
        if (!pointer || storage_.empty())
            return none;
        auto address = reinterpret_cast<std::uintptr_t>(pointer);
        auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        if (address < base || address - base >= storage_.size())
            return none;
        for (std::size_t i = 0; i < MaxBlocks; ++i)
            if (blocks_[i].used && blocks_[i].live && blocks_[i].payload == address - base)
                return i;
        return none;
    }
    result<allocation> failed(error e) noexcept
    {
        ++counters_.failures;
        return {{}, e};
    }

public:
    explicit first_fit_heap(std::span<std::byte> storage) noexcept
        : storage_(storage)
    {
        if (storage.size() > std::numeric_limits<std::uintptr_t>::max() -
                                 reinterpret_cast<std::uintptr_t>(storage.data()))
            storage_ = {};
        if (!storage_.empty())
            blocks_[0] = {0, storage_.size(), 0, 0, 1, none, true, false};
        counters_.capacity = storage_.size();
        counters_.metadata_bytes = sizeof(*this);
    }
    first_fit_heap(const first_fit_heap&) = delete;
    first_fit_heap& operator=(const first_fit_heap&) = delete;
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
            return failed(error::invalid_argument);
        if (size > storage_.size())
            return failed(error::exhausted);
        const auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        for (std::size_t i = 0; i != none && blocks_[i].used; i = blocks_[i].next)
        {
            auto& b = blocks_[i];
            if (b.live)
                continue;
            auto aligned = align_up(base + b.offset, alignment);
            if (!aligned)
                continue;
            const auto padding = aligned.value - (base + b.offset);
            if (padding > b.extent || size > b.extent - padding)
                continue;
            const auto needed = padding + size;
            const auto slot = unused();
            if (needed < b.extent && slot != none)
            {
                blocks_[slot] = {
                    b.offset + needed, b.extent - needed, 0, 0, 1, b.next, true, false};
                b.extent = needed;
                b.next = slot;
            }
            b.live = true;
            b.payload = b.offset + padding;
            b.requested = size;
            b.alignment = alignment;
            counters_.allocated_bytes += b.extent;
            counters_.requested_bytes += size;
            ++counters_.live_allocations;
            ++counters_.allocations;
            if (counters_.allocated_bytes > counters_.peak_allocated_bytes)
                counters_.peak_allocated_bytes = counters_.allocated_bytes;
            return {{storage_.data() + b.payload, size}};
        }
        return failed(error::exhausted);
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
        const auto i = find(pointer);
        if (i == none)
            return error::invalid_pointer;
        auto& b = blocks_[i];
        counters_.allocated_bytes -= b.extent;
        counters_.requested_bytes -= b.requested;
        --counters_.live_allocations;
        ++counters_.releases;
        b.live = false;
        b.requested = 0;
        if (b.next != none && !blocks_[b.next].live)
        {
            auto next = b.next;
            b.extent += blocks_[next].extent;
            b.next = blocks_[next].next;
            blocks_[next] = {};
        }
        for (std::size_t p = 0; p < MaxBlocks; ++p)
            if (blocks_[p].used && blocks_[p].next == i && !blocks_[p].live)
            {
                blocks_[p].extent += b.extent;
                blocks_[p].next = b.next;
                b = {};
                break;
            }
        return error::none;
    }
    /**
     * @brief Allocate zero-initialized bytes after checked count-times-size arithmetic.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> callocate(std::size_t count, std::size_t size,
                                 std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        auto total = checked_mul(count, size);
        if (!total)
            return failed(total.status);
        auto allocated = allocate(total.value, alignment);
        if (allocated)
            std::memset(allocated.value.data, 0, total.value);
        return allocated;
    }
    /**
     * @brief Resize a live allocation; on nonzero-size failure the original allocation remains
     * owned.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> reallocate(void* pointer, std::size_t size) noexcept
    {
        if (!pointer)
            return allocate(size);
        auto index = find(pointer);
        if (index == none)
            return failed(error::invalid_pointer);
        if (!size)
        {
            release(pointer);
            return {{}};
        }
        auto& b = blocks_[index];
        if (size <= b.extent - (b.payload - b.offset))
        {
            counters_.requested_bytes -= b.requested;
            counters_.requested_bytes += size;
            b.requested = size;
            return {{storage_.data() + b.payload, size}};
        }
        auto replacement = allocate(size, b.alignment);
        if (!replacement)
            return replacement;
        std::memcpy(replacement.value.data, pointer, b.requested);
        release(pointer);
        return replacement;
    }
    /**
     * @brief Read allocation accounting; synchronize with concurrent mutation using the same
     * policy.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    statistics stats() const noexcept
    {
        auto out = counters_;
        for (const auto& b : blocks_)
            if (b.used && !b.live)
            {
                out.free_bytes += b.extent;
                if (b.extent > out.largest_free_block)
                    out.largest_free_block = b.extent;
            }
        return out;
    }
    /**
     * @brief Check documented metadata invariants without establishing a memory-protection
     * boundary.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error verify() const noexcept
    {
        if (storage_.empty())
            return error::none;
        std::size_t offset = 0, count = 0, live = 0, bytes = 0, requested = 0;
        bool previous_free = false;
        for (std::size_t i = 0; i != none;)
        {
            if (i >= MaxBlocks || ++count > MaxBlocks)
                return error::corrupt;
            const auto& b = blocks_[i];
            if (!b.used || b.offset != offset || !b.extent || b.extent > storage_.size() - offset)
                return error::corrupt;
            if (!b.live && previous_free)
                return error::corrupt;
            previous_free = !b.live;
            if (b.live)
            {
                if (b.payload < b.offset || b.payload - b.offset > b.extent || !b.requested ||
                    b.requested > b.extent - (b.payload - b.offset) || !power_of_two(b.alignment))
                    return error::corrupt;
                if ((reinterpret_cast<std::uintptr_t>(storage_.data()) + b.payload) % b.alignment)
                    return error::corrupt;
                ++live;
                bytes += b.extent;
                requested += b.requested;
            }
            offset += b.extent;
            i = b.next;
        }
        std::size_t used = 0;
        for (const auto& b : blocks_)
            used += b.used;
        return offset == storage_.size() && used == count && live == counters_.live_allocations &&
                       bytes == counters_.allocated_bytes && requested == counters_.requested_bytes
                   ? error::none
                   : error::corrupt;
    }
};
} // namespace mnemosyne
