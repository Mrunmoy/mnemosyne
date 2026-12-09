// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file compact_heap.hpp
 * @brief Compact first-fit with in-band 32-bit extents.
 * @details Storage must satisfy initialization alignment and the maximum extent representation.
 * Structural validation precedes mutation. Each block pays an in-band header plus padding; scans
 * are linear, not constant-time. Release requires an exact live payload pointer.
 * @see docs/contracts.md
 */
#pragma once
#include "core.hpp"

#include <cstring>
#include <new>
namespace mnemosyne
{
// Physical first-fit chain with 32-bit extents. Payloads are never metadata storage
// while allocated. Structural scans precede every mutation; no pointer is trusted.
/** @brief Compact heap; follows the ownership and failure contract of this module. */
class compact_heap
{
private:
    struct alignas(std::max_align_t) block
    {
        std::uint32_t extent{}, previous{}, requested{}, payload{};
    };
    static constexpr std::size_t quantum = alignof(block);
    static constexpr std::size_t minimum = sizeof(block) + quantum;
    std::byte* memory_{};
    std::size_t capacity_{};
    statistics counters_{};
    block* at(std::size_t offset) const noexcept
    {
        return reinterpret_cast<block*>(memory_ + offset);
    }
    result<allocation> failure(error e) noexcept
    {
        ++counters_.failures;
        return {{}, e};
    }
    block* find(void* pointer) const noexcept
    {
        auto address = reinterpret_cast<std::uintptr_t>(pointer);
        auto base = reinterpret_cast<std::uintptr_t>(memory_);
        if (address < base || address - base >= capacity_)
            return nullptr;
        for (std::size_t offset = 0; offset < capacity_;)
        {
            auto* b = at(offset);
            if (b->requested && offset + b->payload == address - base)
                return b;
            offset += b->extent;
        }
        return nullptr;
    }

public:
    /**
     * @brief Return the per-block in-band header size for this configuration.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    static constexpr std::size_t header_bytes() noexcept
    {
        return sizeof(block);
    }
    static constexpr std::size_t maximum_heap_bytes = UINT32_MAX;
    compact_heap() = default;
    compact_heap(const compact_heap&) = delete;
    compact_heap& operator=(const compact_heap&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<std::byte> memory) noexcept
    {
        if (counters_.live_allocations)
            return error::busy;
        auto base = reinterpret_cast<std::uintptr_t>(memory.data());
        if (!memory.data() || base % quantum || memory.size() < minimum ||
            memory.size() > UINT32_MAX)
            return error::invalid_argument;
        if (memory.size() > UINTPTR_MAX - base)
            return error::overflow;
        memory_ = memory.data();
        capacity_ = memory.size() & ~(quantum - 1);
        counters_ = {};
        auto* b = ::new (memory_) block{};
        b->extent = static_cast<std::uint32_t>(capacity_);
        return error::none;
    }
    /**
     * @brief Check documented metadata invariants without establishing a memory-protection
     * boundary.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error verify() const noexcept
    {
        if (!memory_)
            return error::invalid_argument;
        std::size_t offset = 0, previous = 0, live = 0, bytes = 0, requested = 0;
        bool previous_free = false;
        while (offset < capacity_)
        {
            if (capacity_ - offset < minimum)
                return error::corrupt;
            const auto& b = *at(offset);
            if (b.extent < minimum || b.extent % quantum || b.extent > capacity_ - offset ||
                b.previous != previous)
                return error::corrupt;
            if (b.requested)
            {
                if (b.payload < sizeof(block) || b.payload % quantum || b.payload > b.extent ||
                    b.requested > b.extent - b.payload)
                    return error::corrupt;
                ++live;
                bytes += b.extent;
                requested += b.requested;
            }
            else if (b.payload || previous_free)
                return error::corrupt;
            previous_free = !b.requested;
            previous = b.extent;
            offset += b.extent;
        }
        return offset == capacity_ && live == counters_.live_allocations &&
                       bytes == counters_.allocated_bytes && requested == counters_.requested_bytes
                   ? error::none
                   : error::corrupt;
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
        if (size > UINT32_MAX)
            return failure(error::overflow);
        auto status = verify();
        if (status != error::none)
            return failure(status);
        for (std::size_t offset = 0; offset < capacity_;)
        {
            auto* b = at(offset);
            const auto extent = b->extent;
            if (!b->requested)
            {
                const auto address = reinterpret_cast<std::uintptr_t>(b);
                auto aligned = align_up(address + sizeof(block), alignment);
                if (aligned)
                {
                    const auto padding = aligned.value - address;
                    if (padding <= extent && size <= extent - padding)
                    {
                        auto needed = align_up(padding + size, quantum);
                        if (!needed || needed.value > extent)
                            return failure(error::corrupt);
                        if (extent - needed.value >= minimum)
                        {
                            auto* tail = ::new (memory_ + offset + needed.value) block{};
                            tail->extent = extent - static_cast<std::uint32_t>(needed.value);
                            tail->previous = static_cast<std::uint32_t>(needed.value);
                            if (offset + extent < capacity_)
                                at(offset + extent)->previous = tail->extent;
                            b->extent = static_cast<std::uint32_t>(needed.value);
                        }
                        b->payload = static_cast<std::uint32_t>(padding);
                        b->requested = static_cast<std::uint32_t>(size);
                        ++counters_.allocations;
                        ++counters_.live_allocations;
                        counters_.allocated_bytes += b->extent;
                        counters_.requested_bytes += size;
                        if (counters_.allocated_bytes > counters_.peak_allocated_bytes)
                            counters_.peak_allocated_bytes = counters_.allocated_bytes;
                        return {{memory_ + offset + padding, size}};
                    }
                }
            }
            offset += extent;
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
        auto status = verify();
        if (status != error::none)
            return status;
        auto* b = find(pointer);
        if (!b)
            return error::invalid_pointer;
        counters_.allocated_bytes -= b->extent;
        counters_.requested_bytes -= b->requested;
        --counters_.live_allocations;
        ++counters_.releases;
        b->requested = b->payload = 0;
        auto offset = static_cast<std::size_t>(reinterpret_cast<std::byte*>(b) - memory_);
        if (offset + b->extent < capacity_)
        {
            auto* next = at(offset + b->extent);
            if (!next->requested)
                b->extent += next->extent;
        }
        if (b->previous)
        {
            auto* previous = at(offset - b->previous);
            if (!previous->requested)
            {
                previous->extent += b->extent;
                offset -= b->previous;
                b = previous;
            }
        }
        if (offset + b->extent < capacity_)
            at(offset + b->extent)->previous = b->extent;
        return error::none;
    }
    /**
     * @brief Allocate zero-initialized bytes after checked count-times-size arithmetic.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> callocate(std::size_t n, std::size_t size,
                                 std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        auto bytes = checked_mul(n, size);
        if (!bytes)
            return failure(bytes.status);
        auto a = allocate(bytes.value, alignment);
        if (a)
            std::memset(a.value.data, 0, a.value.size);
        return a;
    }
    /**
     * @brief Resize a live allocation; on nonzero-size failure the original allocation remains
     * owned.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> reallocate(void* pointer, std::size_t size,
                                  std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        if (!pointer)
            return allocate(size, alignment);
        if (!size || !power_of_two(alignment))
            return failure(error::invalid_argument);
        auto status = verify();
        if (status != error::none)
            return failure(status);
        auto* b = find(pointer);
        if (!b)
            return failure(error::invalid_pointer);
        const auto old_size = b->requested;
        if (reinterpret_cast<std::uintptr_t>(pointer) % alignment == 0 &&
            size <= b->extent - b->payload)
        {
            counters_.requested_bytes -= old_size;
            counters_.requested_bytes += size;
            b->requested = static_cast<std::uint32_t>(size);
            return {{static_cast<std::byte*>(pointer), size}};
        }
        auto replacement = allocate(size, alignment);
        if (!replacement)
            return replacement;
        std::memcpy(replacement.value.data, pointer, size < old_size ? size : old_size);
        // The source is still a verified live block; with external serialization this internal
        // release succeeds.
        (void)release(pointer);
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
        auto s = counters_;
        s.capacity = capacity_;
        if (verify() != error::none)
            return s;
        for (std::size_t offset = 0; offset < capacity_;)
        {
            const auto& b = *at(offset);
            s.metadata_bytes += sizeof(block);
            if (!b.requested)
            {
                s.free_bytes += b.extent;
                if (b.extent > s.largest_free_block)
                    s.largest_free_block = b.extent;
            }
            offset += b.extent;
        }
        return s;
    }
};
} // namespace mnemosyne
