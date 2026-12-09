// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file tlsf.hpp
 * @brief Experimental segregated allocation backend.
 * @details This earlier allocator remains distinct from tlsf_bounded and carries no bounded-search
 * guarantee. Caller-owned storage and exact live allocation ownership are required. Use the
 * documented checked release and verification contract rather than assuming arbitrary-corruption
 * resistance.
 * @see docs/tlsf-bounded.md
 */
#pragma once
#include "core.hpp"

#include <bit>
#include <cstring>
#include <new>

namespace mnemosyne
{
// Experimental two-level segregated heap; see docs/tlsf.md for complexity.
/** @brief Segregated heap; follows the ownership and failure contract of this module. */
class segregated_heap
{
    struct alignas(std::max_align_t) block
    {
        std::size_t span{}, requested{}, offset{};
        block *previous{}, *next{}, *free_previous{}, *free_next{};
    };
    static constexpr std::size_t levels = std::numeric_limits<std::size_t>::digits;
    static constexpr std::size_t divisions = 4;
    static constexpr std::size_t quantum = alignof(block);
    block* bins_[levels * divisions]{};
    std::uint8_t second_[levels]{};
    std::uint64_t first_{};
    std::byte* storage_{};
    std::size_t capacity_{};
    statistics counters_{};
    static std::size_t index(std::size_t size) noexcept
    {
        auto level = std::bit_width(size) - 1;
        auto base = std::size_t{1} << level;
        auto step = base / divisions;
        return level * divisions + (step ? (size - base) / step : 0);
    }
    block* first_block() const noexcept
    {
        return reinterpret_cast<block*>(storage_);
    }
    void insert(block* b) noexcept
    {
        auto i = index(b->span);
        auto level = i / divisions;
        b->free_previous = nullptr;
        b->free_next = bins_[i];
        if (bins_[i])
            bins_[i]->free_previous = b;
        bins_[i] = b;
        second_[level] |= std::uint8_t(1u << (i % divisions));
        first_ |= std::uint64_t{1} << level;
    }
    void remove(block* b) noexcept
    {
        auto i = index(b->span);
        auto level = i / divisions;
        if (b->free_previous)
            b->free_previous->free_next = b->free_next;
        else
            bins_[i] = b->free_next;
        if (b->free_next)
            b->free_next->free_previous = b->free_previous;
        b->free_next = b->free_previous = nullptr;
        if (!bins_[i])
        {
            second_[level] &= std::uint8_t(~(1u << (i % divisions)));
            if (!second_[level])
                first_ &= ~(std::uint64_t{1} << level);
        }
    }
    bool physical(const block* candidate) const noexcept
    {
        if (!storage_)
            return false;
        auto* b = first_block();
        while (b)
        {
            if (b == candidate)
                return true;
            b = b->next;
        }
        return false;
    }
    block* find_pointer(void* pointer) const noexcept
    {
        for (auto* b = first_block(); b; b = b->next)
            if (b->requested && reinterpret_cast<std::byte*>(b) + b->offset == pointer)
                return b;
        return nullptr;
    }

public:
    segregated_heap() noexcept = default;
    segregated_heap(const segregated_heap&) = delete;
    segregated_heap& operator=(const segregated_heap&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<std::byte> storage) noexcept
    {
        if (counters_.live_allocations)
            return error::busy;
        auto address = reinterpret_cast<std::uintptr_t>(storage.data());
        if (!storage.data() || address % quantum || storage.size() < sizeof(block) + quantum)
            return error::invalid_argument;
        if (storage.size() > std::numeric_limits<std::uintptr_t>::max() - address)
            return error::overflow;
        for (auto& b : bins_)
            b = nullptr;
        for (auto& b : second_)
            b = 0;
        first_ = 0;
        storage_ = storage.data();
        capacity_ = storage.size() & ~(quantum - 1);
        counters_ = {};
        auto* b = ::new (storage_) block{};
        b->span = capacity_;
        insert(b);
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
        if (!storage_)
            return error::invalid_argument;
        std::size_t consumed = 0, live = 0, used = 0, requested = 0, free_count = 0;
        block* previous = nullptr;
        for (auto* b = first_block(); b;)
        {
            if (consumed > capacity_ - sizeof(block) ||
                reinterpret_cast<std::byte*>(b) != storage_ + consumed)
                return error::corrupt;
            if (b->previous != previous || b->span < sizeof(block) || b->span % quantum ||
                b->span > capacity_ - consumed)
                return error::corrupt;
            if (b->requested)
            {
                if (b->offset < sizeof(block) || b->offset > b->span ||
                    b->requested > b->span - b->offset)
                    return error::corrupt;
                ++live;
                used += b->span;
                requested += b->requested;
            }
            else
            {
                ++free_count;
                if (previous && !previous->requested)
                    return error::corrupt;
            }
            consumed += b->span;
            auto* expected =
                consumed == capacity_ ? nullptr : reinterpret_cast<block*>(storage_ + consumed);
            if (b->next != expected)
                return error::corrupt;
            previous = b;
            b = expected;
        }
        if (consumed != capacity_ || live != counters_.live_allocations ||
            used != counters_.allocated_bytes || requested != counters_.requested_bytes)
            return error::corrupt;
        std::size_t listed = 0;
        for (std::size_t i = 0; i < levels * divisions; ++i)
        {
            if (bool(bins_[i]) != bool(second_[i / divisions] & (1u << (i % divisions))))
                return error::corrupt;
            block* prev = nullptr;
            for (auto* b = bins_[i]; b;)
            {
                if (++listed > free_count || !physical(b))
                    return error::corrupt;
                if (b->requested || index(b->span) != i || b->free_previous != prev)
                    return error::corrupt;
                prev = b;
                b = b->free_next;
            }
        }
        for (std::size_t l = 0; l < levels; ++l)
            if (bool(second_[l]) != bool(first_ & (std::uint64_t{1} << l)))
                return error::corrupt;
        return listed == free_count ? error::none : error::corrupt;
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
            return {{}, error::invalid_argument};
        auto total = checked_add(sizeof(block), size);
        if (!total)
            return {{}, total.status};
        total = checked_add(total.value, alignment - 1);
        if (!total)
            return {{}, total.status};
        total = align_up(total.value, quantum);
        if (!total)
            return {{}, total.status};
        auto valid = verify();
        if (valid != error::none)
            return {{}, valid};
        // Within the first bin, scan to avoid discarding fitting blocks at class boundaries.
        auto i = index(total.value);
        block* chosen = nullptr;
        for (auto* b = bins_[i]; b; b = b->free_next)
            if (b->span >= total.value)
            {
                chosen = b;
                break;
            }
        if (!chosen)
        {
            auto level = i / divisions;
            auto sub = i % divisions;
            auto available = unsigned(second_[level]) & (~0u << (sub + 1));
            if (available)
                i = level * divisions + std::countr_zero(available);
            else
            {
                auto higher = level + 1 < 64 ? first_ & (~std::uint64_t{0} << (level + 1)) : 0;
                if (!higher)
                {
                    ++counters_.failures;
                    return {{}, error::exhausted};
                }
                level = std::countr_zero(higher);
                i = level * divisions + std::countr_zero(unsigned(second_[level]));
            }
            chosen = bins_[i];
        }
        auto address = reinterpret_cast<std::uintptr_t>(chosen) + sizeof(block);
        auto aligned = align_up(address, alignment);
        if (!aligned)
            return {{}, aligned.status};
        auto offset = aligned.value - reinterpret_cast<std::uintptr_t>(chosen);
        auto actual = align_up(offset + size, quantum).value;
        remove(chosen);
        if (chosen->span - actual >= sizeof(block) + quantum)
        {
            auto* tail = ::new (reinterpret_cast<std::byte*>(chosen) + actual) block{};
            tail->span = chosen->span - actual;
            tail->previous = chosen;
            tail->next = chosen->next;
            if (tail->next)
                tail->next->previous = tail;
            chosen->next = tail;
            chosen->span = actual;
            insert(tail);
        }
        chosen->requested = size;
        chosen->offset = offset;
        ++counters_.allocations;
        ++counters_.live_allocations;
        counters_.allocated_bytes += chosen->span;
        counters_.requested_bytes += size;
        if (counters_.allocated_bytes > counters_.peak_allocated_bytes)
            counters_.peak_allocated_bytes = counters_.allocated_bytes;
        return {{reinterpret_cast<std::byte*>(chosen) + offset, size}};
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
        auto valid = verify();
        if (valid != error::none)
            return valid;
        auto* b = find_pointer(pointer);
        if (!b)
            return error::invalid_pointer;
        counters_.allocated_bytes -= b->span;
        counters_.requested_bytes -= b->requested;
        --counters_.live_allocations;
        ++counters_.releases;
        b->requested = b->offset = 0;
        if (b->next && !b->next->requested)
        {
            auto* next = b->next;
            remove(next);
            b->span += next->span;
            b->next = next->next;
            if (b->next)
                b->next->previous = b;
        }
        if (b->previous && !b->previous->requested)
        {
            auto* prev = b->previous;
            remove(prev);
            prev->span += b->span;
            prev->next = b->next;
            if (prev->next)
                prev->next->previous = prev;
            b = prev;
        }
        insert(b);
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
            return {{}, total.status};
        auto a = allocate(total.value, alignment);
        if (a)
            std::memset(a.value.data, 0, total.value);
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
            return {{}, error::invalid_argument};
        auto valid = verify();
        if (valid != error::none)
            return {{}, valid};
        auto* b = find_pointer(pointer);
        if (!b)
            return {{}, error::invalid_pointer};
        auto replacement = allocate(size, alignment);
        if (!replacement)
            return replacement;
        std::memcpy(replacement.value.data, pointer, size < b->requested ? size : b->requested);
        // The old allocation remains live; callers must serialize the complete reallocation
        // operation.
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
        for (auto* b = first_block(); b; b = b->next)
        {
            s.metadata_bytes += sizeof(block);
            if (!b->requested)
            {
                s.free_bytes += b->span;
                if (b->span > s.largest_free_block)
                    s.largest_free_block = b->span;
            }
        }
        return s;
    }
};
} // namespace mnemosyne
