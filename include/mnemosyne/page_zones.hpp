// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file page_zones.hpp
 * @brief Capability routing for disjoint physical page zones.
 * @details Zone descriptors and allocators outlive all handles. Fallback is explicit and occurs
 * only on exhaustion, not on other failures. Reconfiguration is refused while existing zones have
 * live allocations. This interface does not install MMU or MPU permissions.
 * @see docs/physical-ownership.md
 */
#pragma once
#include "page.hpp"
namespace mnemosyne
{
/** @brief Page zone; follows the ownership and failure contract of this module. */
struct page_zone
{
    page_allocator* allocator{};
    std::uint32_t capabilities{};
};
/** @brief Page zone manager; follows the ownership and failure contract of this module. */
class page_zone_manager;
/** @brief Zoned page allocation; follows the ownership and failure contract of this module. */
struct zoned_page_allocation
{
    page_allocation allocation{};
    std::size_t zone_index{};
    const page_zone_manager* owner{};
};
// Descriptors are immutable and outlive the manager and every allocation.
/** @brief Page zone manager; follows the ownership and failure contract of this module. */
class page_zone_manager
{
    std::span<const page_zone> zones_{};

public:
    page_zone_manager() = default;
    page_zone_manager(const page_zone_manager&) = delete;
    page_zone_manager& operator=(const page_zone_manager&) = delete;
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<const page_zone> zones) noexcept
    {
        for (const auto& zone : zones_)
            if (zone.allocator->live_allocations())
                return error::busy;
        if (zones.empty())
            return error::invalid_argument;
        for (std::size_t i = 0; i < zones.size(); ++i)
        {
            const auto* a = zones[i].allocator;
            if (!a || !a->capacity_pages())
                return error::invalid_argument;
            if (a->verify() != error::none)
                return error::corrupt;
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto* b = zones[j].allocator;
                if (a->begin_address() < b->end_address() && b->begin_address() < a->end_address())
                    return error::invalid_argument;
            }
        }
        zones_ = zones;
        return error::none;
    }
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<zoned_page_allocation> allocate(std::size_t count, std::size_t alignment_pages,
                                           std::uint32_t required,
                                           bool fallback_on_exhaustion = false) noexcept
    {
        bool compatible = false;
        for (std::size_t i = 0; i < zones_.size(); ++i)
        {
            const auto& z = zones_[i];
            if ((z.capabilities & required) != required)
                continue;
            compatible = true;
            auto a = z.allocator->allocate(count, alignment_pages);
            if (a)
                return {{a.value, i, this}};
            if (!fallback_on_exhaustion || a.status != error::exhausted)
                return {{}, a.status};
        }
        return {{}, compatible ? error::exhausted : error::incompatible};
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(zoned_page_allocation allocation) noexcept
    {
        if (allocation.owner != this || allocation.zone_index >= zones_.size())
            return error::invalid_pointer;
        return zones_[allocation.zone_index].allocator->release(allocation.allocation);
    }
};
} // namespace mnemosyne
