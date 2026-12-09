// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file adapters.hpp
 * @brief Exception-enabled STL allocator and PMR adapters.
 * @details Adapters borrow a native resource that outlives containers. Allocation failure becomes
 * std::bad_alloc; refused deallocation violates the adapter contract and terminates. Destroy
 * containers before destroying/resetting their resource. No global replacement is installed by
 * using an explicit adapter.
 * @see docs/runtime.md
 */
#pragma once
#include "core.hpp"

#include <cstdlib>
#include <memory_resource>
#include <new>
#include <type_traits>

namespace mnemosyne
{
/** @brief Memory resource; follows the ownership and failure contract of this module. */
class memory_resource final : public std::pmr::memory_resource
{
    resource resource_;
    void* do_allocate(std::size_t bytes, std::size_t alignment) override
    {
        auto a = resource_.allocate(bytes ? bytes : 1, alignment);
        if (!a)
            throw std::bad_alloc{};
        return a.value.data;
    }
    void do_deallocate(void* p, std::size_t, std::size_t) override
    {
        if (resource_.release(p) != error::none)
            std::abort();
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override
    {
        // Identity equality is conservative and valid even for shared underlying heaps.
        return this == &other;
    }

public:
    explicit memory_resource(resource r) noexcept
        : resource_(r)
    {
    }
};
template <class T>
class allocator
{
    template <class>
    friend class allocator;
    resource resource_;

public:
    using value_type = T;
    using is_always_equal = std::false_type;
    using propagate_on_container_move_assignment = std::true_type;
    explicit allocator(resource r) noexcept
        : resource_(r)
    {
    }
    template <class U>
    allocator(const allocator<U>& other) noexcept
        : resource_(other.resource_)
    {
    }
    T* allocate(std::size_t n)
    {
        auto size = checked_mul(n, sizeof(T));
        if (!size)
            throw std::bad_array_new_length{};
        auto a = resource_.allocate(size.value ? size.value : 1, alignof(T));
        if (!a)
            throw std::bad_alloc{};
        return reinterpret_cast<T*>(a.value.data);
    }
    void deallocate(T* p, std::size_t) noexcept
    {
        if (resource_.release(p) != error::none)
            std::abort();
    }
    template <class U>
    bool operator==(const allocator<U>& other) const noexcept
    {
        return resource_ == other.resource_;
    }
};
} // namespace mnemosyne
