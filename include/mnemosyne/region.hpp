#pragma once
#include "core.hpp"
namespace mnemosyne
{
namespace capability
{
inline constexpr std::uint32_t read = 1, write = 2, execute = 4, dma = 8, retained = 16,
                               shared = 32, cacheable = 64;
}
struct region_descriptor
{
    std::uint64_t begin{}, size{};
    std::uint32_t capabilities{};
    resource allocator{};
};
class region_manager
{
    std::span<const region_descriptor> regions_{};

  public:
    error initialize(std::span<const region_descriptor> regions) noexcept
    {
        for (std::size_t i = 0; i < regions.size(); ++i)
        {
            const auto &a = regions[i];
            if (!a.size || a.size > UINT64_MAX - a.begin)
                return error::invalid_argument;
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto &b = regions[j];
                if (a.begin < b.begin + b.size && b.begin < a.begin + a.size)
                    return error::invalid_argument;
            }
        }
        regions_ = regions;
        return error::none;
    }
    result<std::size_t> select(std::uint32_t required) const noexcept
    {
        for (std::size_t i = 0; i < regions_.size(); ++i)
            if ((regions_[i].capabilities & required) == required)
                return {i};
        return {0, error::incompatible};
    }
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
