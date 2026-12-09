// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file region.hpp
 * @brief Capability selection among independent memory regions.
 * @details Region descriptors are immutable borrowed storage. Regions must not overlap or overflow.
 * Selection chooses the first descriptor satisfying all required capability bits; it never silently
 * substitutes a device-incompatible region. Release uses the selected resource owner.
 * @see docs/physical.md
 */
#pragma once
#include "core.hpp"
namespace mnemosyne
{
namespace capability
{
inline constexpr std::uint32_t read = 1, write = 2, execute = 4, dma = 8, retained = 16,
                               shared = 32, cacheable = 64;
}
/** @brief Region descriptor; follows the ownership and failure contract of this module. */
struct region_descriptor
{
    std::uint64_t begin{}, size{};
    std::uint32_t capabilities{};
    resource allocator{};
};
/** @brief Region manager; follows the ownership and failure contract of this module. */
class region_manager
{
    std::span<const region_descriptor> regions_{};

public:
    /**
     * @brief Validate and bind the supplied storage/configuration; inspect the returned status
     * before use.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error initialize(std::span<const region_descriptor> regions) noexcept
    {
        for (std::size_t i = 0; i < regions.size(); ++i)
        {
            const auto& a = regions[i];
            if (!a.size || a.size > UINT64_MAX - a.begin)
                return error::invalid_argument;
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto& b = regions[j];
                if (a.begin < b.begin + b.size && b.begin < a.begin + a.size)
                    return error::invalid_argument;
            }
        }
        regions_ = regions;
        return error::none;
    }
    /**
     * @brief Select a descriptor satisfying every required capability bit.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<std::size_t> select(std::uint32_t required) const noexcept
    {
        for (std::size_t i = 0; i < regions_.size(); ++i)
            if ((regions_[i].capabilities & required) == required)
                return {i};
        return {0, error::incompatible};
    }
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size, std::size_t alignment,
                                std::uint32_t required) const noexcept
    {
        auto chosen = select(required);
        if (!chosen)
            return {{}, chosen.status};
        return regions_[chosen.value].allocator.allocate(size, alignment);
    }
};
} // namespace mnemosyne
