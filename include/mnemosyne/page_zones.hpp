#pragma once
#include "page.hpp"
namespace mnemosyne
{
struct page_zone
{
    page_allocator *allocator{};
    std::uint32_t capabilities{};
};
class page_zone_manager;
struct zoned_page_allocation
{
    page_allocation allocation{};
    std::size_t zone_index{};
    const page_zone_manager *owner{};
};
// Descriptors are immutable and outlive the manager and every allocation.
class page_zone_manager
{
    std::span<const page_zone> zones_{};

  public:
    page_zone_manager() = default;
    page_zone_manager(const page_zone_manager &) = delete;
    page_zone_manager &operator=(const page_zone_manager &) = delete;
    error initialize(std::span<const page_zone> zones) noexcept
    {
        for (const auto &zone : zones_)
            if (zone.allocator->live_allocations())
                return error::busy;
        if (zones.empty())
            return error::invalid_argument;
        for (std::size_t i = 0; i < zones.size(); ++i)
        {
            const auto *a = zones[i].allocator;
            if (!a || !a->capacity_pages())
                return error::invalid_argument;
            if (a->verify() != error::none)
                return error::corrupt;
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto *b = zones[j].allocator;
                if (a->begin_address() < b->end_address() && b->begin_address() < a->end_address())
                    return error::invalid_argument;
            }
        }
        zones_ = zones;
        return error::none;
    }
    result<zoned_page_allocation> allocate(std::size_t count, std::size_t alignment_pages,
                                           std::uint32_t required,
                                           bool fallback_on_exhaustion = false) noexcept
    {
        bool compatible = false;
        for (std::size_t i = 0; i < zones_.size(); ++i)
        {
            const auto &z = zones_[i];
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
    error release(zoned_page_allocation allocation) noexcept
    {
        if (allocation.owner != this || allocation.zone_index >= zones_.size())
            return error::invalid_pointer;
        return zones_[allocation.zone_index].allocator->release(allocation.allocation);
    }
};
} // namespace mnemosyne
