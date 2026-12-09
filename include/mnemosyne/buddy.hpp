// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file buddy.hpp
 * @brief Power-of-two physical extents with generation ownership.
 * @details The allocator manages numeric addresses without mapping them. Caller-owned nodes and
 * configured physical range remain valid throughout use. Splits, merges and reservations obey the
 * configured tree budget; exact owner/order/generation are required for release.
 * @see docs/buddy.md
 */
#pragma once
#include "core.hpp"

#include <bit>
namespace mnemosyne
{
/** @brief Buddy state; follows the ownership and failure contract of this module. */
enum class buddy_state : unsigned char
{
    free,
    split,
    allocated,
    reserved
};
/** @brief Buddy node; follows the ownership and failure contract of this module. */
struct buddy_node
{
    std::uint64_t generation{};
    int largest{-1};
    buddy_state state{buddy_state::free};
};
/** @brief Buddy allocator; follows the ownership and failure contract of this module. */
class buddy_allocator;
/** @brief Buddy allocation; follows the ownership and failure contract of this module. */
struct buddy_allocation
{
    std::uint64_t address{};
    unsigned order{};
    std::uint64_t generation{};
    const buddy_allocator* owner{};
};
/** @brief Buddy allocator; follows the ownership and failure contract of this module. */
class buddy_allocator
{
    std::span<buddy_node> nodes_{};
    std::uint64_t base_{}, generation_{};
    std::size_t page_size_{}, count_{}, free_{};
    unsigned order_{};
    bool split(std::size_t i, unsigned order) noexcept
    {
        if (!order || i >= nodes_.size() / 2)
            return false;
        auto& parent = nodes_[i];
        if (parent.state == buddy_state::split)
            return true;
        if (parent.state != buddy_state::free)
            return false;
        parent.state = buddy_state::split;
        for (std::size_t child = 2 * i + 1; child <= 2 * i + 2; ++child)
        {
            nodes_[child].state = buddy_state::free;
            nodes_[child].largest = static_cast<int>(order) - 1;
        }
        return true;
    }
    bool refresh(std::size_t i, unsigned order) noexcept
    {
        if (!order || i >= nodes_.size() / 2)
            return false;
        auto& left = nodes_[2 * i + 1];
        auto& right = nodes_[2 * i + 2];
        auto& parent = nodes_[i];
        if (left.state == buddy_state::free && right.state == buddy_state::free)
        {
            parent.state = buddy_state::free;
            parent.largest = static_cast<int>(order);
        }
        else
        {
            parent.state = buddy_state::split;
            parent.largest = left.largest > right.largest ? left.largest : right.largest;
        }
        return true;
    }
    result<buddy_allocation> take(std::size_t i, unsigned order, std::size_t start,
                                  unsigned wanted) noexcept
    {
        if (i >= nodes_.size() || wanted > order || order > order_)
            return {{}, error::corrupt};
        if (nodes_[i].largest > static_cast<int>(order))
            return {{}, error::corrupt};
        if (nodes_[i].largest < static_cast<int>(wanted))
            return {{}, error::exhausted};
        if (order == wanted)
        {
            if (nodes_[i].state != buddy_state::free)
                return {{}, error::corrupt};
            nodes_[i].state = buddy_state::allocated;
            nodes_[i].largest = -1;
            nodes_[i].generation = ++generation_;
            free_ -= std::size_t{1} << order;
            return {
                {base_ + start * static_cast<std::uint64_t>(page_size_), order, generation_, this}};
        }
        if (!order || i >= nodes_.size() / 2 || !split(i, order))
            return {{}, error::corrupt};
        auto a = take(2 * i + 1, order - 1, start, wanted);
        if (!a && a.status == error::exhausted)
            a = take(2 * i + 2, order - 1, start + (std::size_t{1} << (order - 1)), wanted);
        if (!refresh(i, order))
            return {{}, error::corrupt};
        return a;
    }
    bool page_free(std::size_t index) const noexcept
    {
        std::size_t node = 0, start = 0;
        unsigned order = order_;
        for (;;)
        {
            if (node >= nodes_.size())
                return false;
            if (nodes_[node].state == buddy_state::free)
                return true;
            if (nodes_[node].state != buddy_state::split || !order || node >= nodes_.size() / 2)
                return false;
            auto half = std::size_t{1} << (--order);
            if (index < start + half)
                node = 2 * node + 1;
            else
            {
                node = 2 * node + 2;
                start += half;
            }
        }
    }
    error reserve_page(std::size_t i, unsigned order, std::size_t start,
                       std::size_t target) noexcept
    {
        if (i >= nodes_.size())
            return error::corrupt;
        if (!order)
        {
            nodes_[i].state = buddy_state::reserved;
            nodes_[i].largest = -1;
            return error::none;
        }
        if (i >= nodes_.size() / 2 || !split(i, order))
            return error::corrupt;
        auto half = std::size_t{1} << (order - 1);
        auto status = target < start + half
                          ? reserve_page(2 * i + 1, order - 1, start, target)
                          : reserve_page(2 * i + 2, order - 1, start + half, target);
        if (status != error::none)
            return status;
        return refresh(i, order) ? error::none : error::corrupt;
    }
    error check(std::size_t i, unsigned order, std::size_t& free) const noexcept
    {
        if (i >= nodes_.size())
            return error::corrupt;
        const auto& n = nodes_[i];
        if (n.state == buddy_state::free)
        {
            if (n.largest != static_cast<int>(order))
                return error::corrupt;
            free += std::size_t{1} << order;
            return error::none;
        }
        if (n.state == buddy_state::allocated)
            return n.largest == -1 && n.generation && n.generation <= generation_ ? error::none
                                                                                  : error::corrupt;
        if (n.state == buddy_state::reserved)
            return !order && n.largest == -1 ? error::none : error::corrupt;
        if (n.state != buddy_state::split || !order || i >= nodes_.size() / 2)
            return error::corrupt;
        const auto& l = nodes_[2 * i + 1];
        const auto& r = nodes_[2 * i + 2];
        if ((l.state == buddy_state::free && r.state == buddy_state::free) ||
            n.largest != (l.largest > r.largest ? l.largest : r.largest))
            return error::corrupt;
        auto status = check(2 * i + 1, order - 1, free);
        if (status != error::none)
            return status;
        return check(2 * i + 2, order - 1, free);
    }

public:
    buddy_allocator() = default;
    buddy_allocator(const buddy_allocator&) = delete;
    buddy_allocator& operator=(const buddy_allocator&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::uint64_t base, std::size_t page_size, std::size_t pages,
                     std::span<buddy_node> metadata) noexcept
    {
        if (!power_of_two(page_size) || !power_of_two(pages))
            return error::invalid_argument;
        if (pages > (UINT64_MAX - base) / page_size)
            return error::overflow;
        auto bytes = static_cast<std::uint64_t>(pages) * page_size;
        if (base % bytes)
            return error::invalid_argument;
        if (pages > std::numeric_limits<std::size_t>::max() / 2)
            return error::overflow;
        auto needed = pages * 2 - 1;
        if (metadata.size() < needed)
            return error::invalid_argument;
        if (count_)
            return error::busy;
        base_ = base;
        page_size_ = page_size;
        count_ = free_ = pages;
        order_ = static_cast<unsigned>(std::countr_zero(pages));
        nodes_ = metadata.first(needed);
        for (auto& n : nodes_)
            n = {};
        nodes_[0].largest = static_cast<int>(order_);
        return error::none;
    }
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<buddy_allocation> allocate(unsigned order) noexcept
    {
        if (!count_)
            return {{}, error::invalid_argument};
        if (order > order_ || generation_ == UINT64_MAX)
            return {{}, error::exhausted};
        return take(0, order_, 0, order);
    }
    /**
     * @brief Exclude an address range from subsequent physical allocation.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error reserve(std::uint64_t address, std::size_t pages) noexcept
    {
        if (!count_ || !pages || address < base_ || (address - base_) % page_size_)
            return error::invalid_argument;
        auto index = (address - base_) / page_size_;
        if (index >= count_ || pages > count_ - index)
            return error::invalid_argument;
        for (std::size_t j = 0; j < pages; ++j)
            if (!page_free(static_cast<std::size_t>(index) + j))
                return error::busy;
        for (std::size_t j = 0; j < pages; ++j)
        {
            auto status = reserve_page(0, order_, 0, static_cast<std::size_t>(index) + j);
            if (status != error::none)
                return status;
        }
        free_ -= pages;
        return error::none;
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(buddy_allocation a) noexcept
    {
        if (a.owner != this || !count_ || a.address < base_ || (a.address - base_) % page_size_)
            return error::invalid_pointer;
        if (a.order > order_)
            return error::stale_handle;
        auto index = (a.address - base_) / page_size_;
        auto pages = std::size_t{1} << a.order;
        if (index >= count_ || index % pages)
            return error::invalid_pointer;
        auto node = (count_ >> a.order) - 1 + static_cast<std::size_t>(index / pages);
        // Verify ancestors: stale child metadata can survive coalescing.
        for (auto parent = node; parent;)
        {
            parent = (parent - 1) / 2;
            if (nodes_[parent].state != buddy_state::split)
                return error::stale_handle;
        }
        auto& n = nodes_[node];
        if (n.state != buddy_state::allocated || n.generation != a.generation)
            return error::stale_handle;
        n.state = buddy_state::free;
        n.largest = static_cast<int>(a.order);
        free_ += pages;
        auto order = a.order;
        while (node)
        {
            node = (node - 1) / 2;
            if (!refresh(node, ++order))
                return error::corrupt;
        }
        return error::none;
    }
    /**
     * @brief Return the current number of available physical pages.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    std::size_t free_pages() const noexcept
    {
        return free_;
    }
    int largest_free_order() const noexcept
    {
        return count_ ? nodes_[0].largest : -1;
    }
    /**
     * @brief Return metadata storage bytes, excluding separately managed payload storage.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    std::size_t metadata_bytes() const noexcept
    {
        return nodes_.size_bytes();
    }
    /**
     * @brief Check documented metadata invariants without establishing a memory-protection
     * boundary.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error verify() const noexcept
    {
        if (!count_)
            return error::none;
        std::size_t free = 0;
        auto status = check(0, order_, free);
        return status == error::none && free == free_ ? error::none : error::corrupt;
    }
};
} // namespace mnemosyne
