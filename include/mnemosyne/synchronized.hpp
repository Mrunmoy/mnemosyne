// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file synchronized.hpp
 * @brief Serialized access through an injected allocator lock.
 * @details Allocator and lock outlive this adapter. Lock/unlock must not throw or recursively
 * allocate. Scheduling, ISR suitability, priority inheritance and SMP safety belong to the supplied
 * lock; this wrapper makes no universal ISR guarantee.
 * @see docs/concurrency.md
 */
#pragma once
#include "core.hpp"
namespace mnemosyne
{
// Lock must supply lock()/unlock(); neither may throw or recursively allocate.
// The application chooses scheduling, ISR, priority inheritance and SMP properties.
template <class Allocator, class Lock>
class synchronized_allocator
{
    Allocator& allocator_;
    Lock& lock_;
    class guard
    {
        Lock& lock_;

    public:
        explicit guard(Lock& lock) noexcept
            : lock_(lock)
        {
            lock_.lock();
        }
        ~guard() noexcept
        {
            lock_.unlock();
        }
        guard(const guard&) = delete;
        guard& operator=(const guard&) = delete;
    };

public:
    synchronized_allocator(Allocator& allocator, Lock& lock) noexcept
        : allocator_(allocator)
        , lock_(lock)
    {
    }
    synchronized_allocator(const synchronized_allocator&) = delete;
    synchronized_allocator& operator=(const synchronized_allocator&) = delete;
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        guard held(lock_);
        return allocator_.allocate(size, alignment);
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(void* pointer) noexcept
    {
        guard held(lock_);
        return allocator_.release(pointer);
    }
    /**
     * @brief Read allocation accounting; synchronize with concurrent mutation using the same
     * policy.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    statistics stats() noexcept
    {
        guard held(lock_);
        return allocator_.stats();
    }
    /**
     * @brief Check documented metadata invariants without establishing a memory-protection
     * boundary.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error verify() noexcept
        requires requires(Allocator& a) { a.verify(); }
    {
        guard held(lock_);
        return allocator_.verify();
    }
    /**
     * @brief Resize a live allocation; on nonzero-size failure the original allocation remains
     * owned.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> reallocate(void* pointer, std::size_t size) noexcept
        requires requires(Allocator& a) { a.reallocate(pointer, size); }
    {
        guard held(lock_);
        return allocator_.reallocate(pointer, size);
    }
};
} // namespace mnemosyne
