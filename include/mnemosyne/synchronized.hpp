#pragma once
#include "core.hpp"
namespace mnemosyne
{
// Lock must supply lock()/unlock(); neither may throw or recursively allocate.
// The application chooses scheduling, ISR, priority inheritance and SMP properties.
template <class Allocator, class Lock> class synchronized_allocator
{
    Allocator &allocator_;
    Lock &lock_;
    class guard
    {
        Lock &lock_;

      public:
        explicit guard(Lock &lock) noexcept : lock_(lock) { lock_.lock(); }
        ~guard() noexcept { lock_.unlock(); }
        guard(const guard &) = delete;
        guard &operator=(const guard &) = delete;
    };

  public:
    synchronized_allocator(Allocator &allocator, Lock &lock) noexcept
        : allocator_(allocator), lock_(lock)
    {
    }
    synchronized_allocator(const synchronized_allocator &) = delete;
    synchronized_allocator &operator=(const synchronized_allocator &) = delete;
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        guard held(lock_);
        return allocator_.allocate(size, alignment);
    }
    error release(void *pointer) noexcept
    {
        guard held(lock_);
        return allocator_.release(pointer);
    }
    statistics stats() noexcept
    {
        guard held(lock_);
        return allocator_.stats();
    }
    error verify() noexcept
        requires requires(Allocator &a) { a.verify(); }
    {
        guard held(lock_);
        return allocator_.verify();
    }
    result<allocation> reallocate(void *pointer, std::size_t size) noexcept
        requires requires(Allocator &a) { a.reallocate(pointer, size); }
    {
        guard held(lock_);
        return allocator_.reallocate(pointer, size);
    }
};
} // namespace mnemosyne
