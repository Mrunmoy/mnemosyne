#pragma once
#include "core.hpp"

namespace mnemosyne
{
struct page_record
{
    std::size_t count{};
    std::uint64_t generation{};
};
class page_allocator;
struct page_allocation
{
    std::uint64_t address{};
    std::size_t count{};
    std::uint64_t generation{};
    const page_allocator *owner{};
};
class page_allocator
{
    std::uint64_t base_{};
    std::size_t page_size_{}, count_{}, free_{}, live_{};
    std::span<std::uint64_t> bits_{};
    std::span<page_record> records_{};
    bool occupied(std::size_t i) const noexcept
    {
        return (bits_[i / 64] & (std::uint64_t{1} << (i % 64))) != 0;
    }
    void mark(std::size_t i, bool busy) noexcept
    {
        auto mask = std::uint64_t{1} << (i % 64);
        if (busy)
            bits_[i / 64] |= mask;
        else
            bits_[i / 64] &= ~mask;
    }

  public:
    page_allocator() = default;
    page_allocator(const page_allocator &) = delete;
    page_allocator &operator=(const page_allocator &) = delete;
    error initialize(std::uint64_t base, std::size_t page_size, std::size_t count,
                     std::span<std::uint64_t> bitmap, std::span<page_record> records) noexcept
    {
        if (!power_of_two(page_size) || !count || base % page_size || records.size() < count ||
            bitmap.size() < count / 64 + (count % 64 != 0))
            return error::invalid_argument;
        if (count > (UINT64_MAX - base) / page_size)
            return error::overflow;
        auto words = count / 64 + (count % 64 != 0);
        auto bitmap_bytes = checked_mul(words, sizeof(std::uint64_t));
        auto record_bytes = checked_mul(count, sizeof(page_record));
        if (!bitmap_bytes || !record_bytes)
            return error::overflow;
        auto bitmap_begin = reinterpret_cast<std::uintptr_t>(bitmap.data());
        auto record_begin = reinterpret_cast<std::uintptr_t>(records.data());
        auto bitmap_end = checked_add(bitmap_begin, bitmap_bytes.value);
        auto record_end = checked_add(record_begin, record_bytes.value);
        if (!bitmap_end || !record_end || !checked_add(bitmap_bytes.value, record_bytes.value))
            return error::overflow;
        if (bitmap_begin < record_end.value && record_begin < bitmap_end.value)
            return error::invalid_argument;
        // Reinitialization would invalidate handles; require a fresh allocator instance.
        if (count_)
            return error::busy;
        base_ = base;
        page_size_ = page_size;
        count_ = free_ = count;
        bits_ = bitmap.first(count / 64 + (count % 64 != 0));
        records_ = records.first(count);
        for (auto &b : bits_)
            b = 0;
        for (auto &r : records_)
            r = {};
        return error::none;
    }
    error reserve(std::uint64_t address, std::size_t count) noexcept
    {
        if (!count_ || !count || address < base_ || (address - base_) % page_size_)
            return error::invalid_argument;
        auto index64 = (address - base_) / page_size_;
        if (index64 >= count_ || count > count_ - index64)
            return error::invalid_argument;
        auto index = static_cast<std::size_t>(index64);
        if (verify() != error::none)
            return error::corrupt;
        for (std::size_t j = 0; j < count; ++j)
            if (occupied(index + j))
                return error::busy;
        for (std::size_t j = 0; j < count; ++j)
            mark(index + j, true);
        free_ -= count;
        return error::none;
    }
    result<page_allocation> allocate(std::size_t count, std::size_t alignment_pages = 1) noexcept
    {
        if (!count_ || !count || !power_of_two(alignment_pages))
            return {{}, error::invalid_argument};
        if (verify() != error::none)
            return {{}, error::corrupt};
        if (count > free_)
            return {{}, error::exhausted};
        for (std::size_t i = 0; i <= count_ - count; ++i)
        {
            // Express alignment in physical pages without overflowing a byte product.
            if ((base_ / page_size_ + i) % alignment_pages || records_[i].generation == UINT64_MAX)
                continue;
            std::size_t j = 0;
            while (j < count && !occupied(i + j))
                ++j;
            if (j != count)
            {
                i += j;
                continue;
            }
            for (j = 0; j < count; ++j)
                mark(i + j, true);
            auto &r = records_[i];
            r.count = count;
            ++r.generation;
            free_ -= count;
            ++live_;
            return {
                {base_ + i * static_cast<std::uint64_t>(page_size_), count, r.generation, this}};
        }
        return {{}, error::exhausted};
    }
    error validate(page_allocation a) const noexcept
    {
        if (a.owner != this || !count_ || a.address < base_ || (a.address - base_) % page_size_)
            return error::invalid_pointer;
        auto i64 = (a.address - base_) / page_size_;
        if (i64 >= count_)
            return error::invalid_pointer;
        const auto i = static_cast<std::size_t>(i64);
        const auto &r = records_[i];
        if (!r.count || r.count != a.count || r.generation != a.generation)
            return error::stale_handle;
        if (r.count > count_ - i)
            return error::corrupt;
        for (std::size_t j = 0; j < r.count; ++j)
            if (!occupied(i + j))
                return error::corrupt;
        return verify();
    }
    error release(page_allocation a) noexcept
    {
        auto status = validate(a);
        if (status != error::none)
            return status;
        auto i = static_cast<std::size_t>((a.address - base_) / page_size_);
        auto &r = records_[i];
        for (std::size_t j = 0; j < r.count; ++j)
            mark(i + j, false);
        free_ += r.count;
        r.count = 0;
        --live_;
        return error::none;
    }
    error verify() const noexcept
    {
        if (!count_)
            return error::none;
        if (count_ % 64 && (bits_.back() & (~std::uint64_t{0} << (count_ % 64))))
            return error::corrupt;
        std::size_t free = 0, live = 0, last_end = 0;
        for (std::size_t i = 0; i < count_; ++i)
        {
            if (!occupied(i))
                ++free;
            const auto &r = records_[i];
            if (!r.count)
                continue;
            if (i < last_end || r.count > count_ - i || !r.generation)
                return error::corrupt;
            for (std::size_t j = 0; j < r.count; ++j)
                if (!occupied(i + j))
                    return error::corrupt;
            last_end = i + r.count;
            ++live;
        }
        return free == free_ && live == live_ ? error::none : error::corrupt;
    }
    std::uint64_t begin_address() const noexcept { return base_; }
    std::uint64_t end_address() const noexcept
    {
        return base_ + count_ * static_cast<std::uint64_t>(page_size_);
    }
    std::size_t page_size() const noexcept { return page_size_; }
    std::size_t capacity_pages() const noexcept { return count_; }
    std::size_t free_pages() const noexcept { return free_; }
    std::size_t live_allocations() const noexcept { return live_; }
    std::size_t metadata_bytes() const noexcept
    {
        return bits_.size_bytes() + records_.size_bytes();
    }
};
} // namespace mnemosyne
