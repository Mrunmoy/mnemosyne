#pragma once
#include "core.hpp"

namespace mnemosyne
{
class arena
{
    std::span<std::byte> storage_;
    std::size_t used_{};
    std::uint64_t epoch_{1};

  public:
    class marker
    {
        friend class arena;
        const arena *owner_{};
        std::size_t offset_{};
        std::uint64_t epoch_{};
        marker(const arena *owner, std::size_t offset, std::uint64_t epoch) noexcept
            : owner_(owner), offset_(offset), epoch_(epoch)
        {
        }

      public:
        marker() noexcept = default;
    };
    explicit arena(std::span<std::byte> storage) noexcept : storage_(storage) {}
    arena(const arena &) = delete;
    arena &operator=(const arena &) = delete;
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        if (!size || !power_of_two(alignment))
            return {{}, error::invalid_argument};
        auto base = reinterpret_cast<std::uintptr_t>(storage_.data());
        auto address = checked_add(base, used_);
        if (!address)
            return {{}, address.status};
        auto aligned = align_up(address.value, alignment);
        if (!aligned)
            return {{}, aligned.status};
        auto offset = aligned.value - base;
        auto end = checked_add(offset, size);
        if (!end)
            return {{}, end.status};
        if (end.value > storage_.size())
            return {{}, error::exhausted};
        if (!checked_add(base, end.value))
            return {{}, error::overflow};
        used_ = end.value;
        return {{storage_.data() + offset, size}};
    }
    error release(void *pointer) noexcept { return pointer ? error::incompatible : error::none; }
    marker checkpoint() const noexcept { return marker(this, used_, epoch_); }
    // The caller must first end every object lifetime in reclaimed storage.
    error rollback(marker point) noexcept
    {
        if (point.owner_ != this || point.epoch_ != epoch_ || point.offset_ > used_)
            return error::stale_handle;
        if (epoch_ == std::numeric_limits<std::uint64_t>::max())
            return error::exhausted;
        used_ = point.offset_;
        ++epoch_;
        return error::none;
    }
    error reset() noexcept { return rollback(marker(this, 0, epoch_)); }
    std::size_t used() const noexcept { return used_; }
    std::size_t capacity() const noexcept { return storage_.size(); }
};
} // namespace mnemosyne
