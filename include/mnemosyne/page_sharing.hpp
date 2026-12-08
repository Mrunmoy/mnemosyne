#pragma once
#include "page.hpp"

namespace mnemosyne
{
struct page_owner_record
{
    page_allocator *source{};
    page_allocation allocation{};
    std::size_t references{};
    bool active{};
};
struct page_reference_record
{
    std::size_t owner_index{};
    std::uint64_t generation{};
    bool active{};
};
class page_reference_pool;
struct page_reference
{
    const page_reference_pool *pool{};
    std::size_t index{};
    std::uint64_t generation{};
};
// Every successful share creates a separately releasable generation identity.
// All operations and the underlying page allocators require common serialization.
class page_reference_pool
{
    std::span<page_owner_record> owners_{};
    std::span<page_reference_record> references_{};
    bool initialized_{};
    result<std::size_t> locate(page_reference handle) const noexcept
    {
        if (handle.pool != this || handle.index >= references_.size())
            return {0, error::stale_handle};
        const auto &r = references_[handle.index];
        if (!r.active || !r.generation || r.generation != handle.generation)
            return {0, error::stale_handle};
        return {handle.index};
    }
    std::size_t available_reference() const noexcept
    {
        for (std::size_t i = 0; i < references_.size(); ++i)
            if (!references_[i].active && references_[i].generation != UINT64_MAX)
                return i;
        return references_.size();
    }

  public:
    page_reference_pool() = default;
    page_reference_pool(const page_reference_pool &) = delete;
    page_reference_pool &operator=(const page_reference_pool &) = delete;
    error initialize(std::span<page_owner_record> owners,
                     std::span<page_reference_record> references) noexcept
    {
        if (initialized_)
            return error::busy;
        if (owners.empty() || references.empty())
            return error::invalid_argument;
        auto a = checked_mul(owners.size(), sizeof(page_owner_record));
        auto b = checked_mul(references.size(), sizeof(page_reference_record));
        if (!a || !b || !checked_add(a.value, b.value))
            return error::overflow;
        auto begin_a = reinterpret_cast<std::uintptr_t>(owners.data());
        auto begin_b = reinterpret_cast<std::uintptr_t>(references.data());
        auto end_a = checked_add(begin_a, a.value), end_b = checked_add(begin_b, b.value);
        if (!end_a || !end_b)
            return error::overflow;
        if (begin_a < end_b.value && begin_b < end_a.value)
            return error::invalid_argument;
        owners_ = owners;
        references_ = references;
        initialized_ = true;
        for (auto &owner : owners_)
            owner = {};
        for (auto &reference : references_)
            reference = {};
        return error::none;
    }
    error verify() const noexcept
    {
        if (!initialized_)
            return error::invalid_argument;
        for (const auto &r : references_)
            if (r.active)
            {
                if (!r.generation || r.owner_index >= owners_.size() ||
                    !owners_[r.owner_index].active)
                    return error::corrupt;
            }
        for (std::size_t i = 0; i < owners_.size(); ++i)
        {
            const auto &owner = owners_[i];
            if (!owner.active)
                continue;
            if (!owner.source || owner.source != owner.allocation.owner || !owner.references ||
                owner.source->validate(owner.allocation) != error::none)
                return error::corrupt;
            std::size_t actual = 0;
            for (const auto &r : references_)
                if (r.active && r.owner_index == i)
                    ++actual;
            if (actual != owner.references)
                return error::corrupt;
        }
        return error::none;
    }
    result<page_reference> adopt(page_allocator &source, page_allocation allocation) noexcept
    {
        auto status = verify();
        if (status != error::none)
            return {{}, status};
        status = source.validate(allocation);
        if (status != error::none)
            return {{}, status};
        auto group = owners_.size();
        for (std::size_t i = 0; i < owners_.size(); ++i)
        {
            const auto &owner = owners_[i];
            if (owner.active && owner.source == &source &&
                owner.allocation.address == allocation.address &&
                owner.allocation.generation == allocation.generation)
                return {{}, error::busy};
            if (!owner.active && group == owners_.size())
                group = i;
        }
        auto slot = available_reference();
        if (group == owners_.size() || slot == references_.size())
            return {{}, error::exhausted};
        owners_[group] = {&source, allocation, 1, true};
        auto &r = references_[slot];
        r.owner_index = group;
        r.active = true;
        ++r.generation;
        return {{this, slot, r.generation}};
    }
    result<page_reference> share(page_reference handle) noexcept
    {
        auto status = verify();
        if (status != error::none)
            return {{}, status};
        auto index = locate(handle);
        if (!index)
            return {{}, index.status};
        auto slot = available_reference();
        if (slot == references_.size())
            return {{}, error::exhausted};
        const auto group = references_[index.value].owner_index;
        auto &owner = owners_[group];
        if (owner.references >= references_.size())
            return {{}, error::corrupt};
        ++owner.references;
        auto &r = references_[slot];
        r.owner_index = group;
        r.active = true;
        ++r.generation;
        return {{this, slot, r.generation}};
    }
    result<page_allocation> view(page_reference handle) const noexcept
    {
        auto status = verify();
        if (status != error::none)
            return {{}, status};
        auto index = locate(handle);
        if (!index)
            return {{}, index.status};
        return {owners_[references_[index.value].owner_index].allocation};
    }
    error release(page_reference handle) noexcept
    {
        auto status = verify();
        if (status != error::none)
            return status;
        auto index = locate(handle);
        if (!index)
            return index.status;
        auto &reference = references_[index.value];
        auto &owner = owners_[reference.owner_index];
        if (owner.references == 1)
        {
            status = owner.source->release(owner.allocation);
            if (status != error::none)
                return status;
            owner = {};
        }
        else
            --owner.references;
        reference.active = false;
        return error::none;
    }
    std::size_t metadata_bytes() const noexcept
    {
        return owners_.size_bytes() + references_.size_bytes();
    }
};
} // namespace mnemosyne
