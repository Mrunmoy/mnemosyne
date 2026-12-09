// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file adapters_noexcept.hpp
 * @brief Exception-disabled STL allocator and PMR adapters.
 * @details Adapters borrow resources and use the configured non-returning failure policy on
 * allocation or release failure. Nothrow behavior belongs to the separate global-new interface.
 * These adapters do not install a global allocator.
 * @see docs/runtime-qualification.md
 */
#pragma once
#include "core.hpp"
#include "failure_policy.hpp"

#include <memory_resource>
#include <type_traits>
namespace mnemosyne
{
/** @brief Noexcept memory resource; follows the ownership and failure contract of this module. */
class noexcept_memory_resource final : public std::pmr::memory_resource
{
    resource resource_;
    void* do_allocate(std::size_t bytes, std::size_t alignment) override
    {
        auto a = resource_.allocate(bytes ? bytes : 1, alignment);
        if (!a)
            runtime::allocation_fatal(
                {runtime::failure_reason::allocation_failure, bytes, alignment});
        return a.value.data;
    }
    void do_deallocate(void* p, std::size_t, std::size_t) override
    {
        if (resource_.release(p) != error::none)
            runtime::allocation_fatal({runtime::failure_reason::release_failure, 0, 0});
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override
    {
        return this == &other;
    }

public:
    explicit noexcept_memory_resource(resource r) noexcept
        : resource_(r)
    {
    }
};
template <class T>
class noexcept_allocator
{
    template <class>
    friend class noexcept_allocator;
    resource resource_;

public:
    using value_type = T;
    using is_always_equal = std::false_type;
    using propagate_on_container_move_assignment = std::true_type;
    explicit noexcept_allocator(resource r) noexcept
        : resource_(r)
    {
    }
    template <class U>
    noexcept_allocator(const noexcept_allocator<U>& other) noexcept
        : resource_(other.resource_)
    {
    }
    T* allocate(std::size_t n)
    {
        auto size = checked_mul(n, sizeof(T));
        if (!size)
            runtime::allocation_fatal({runtime::failure_reason::size_overflow, n, alignof(T)});
        auto a = resource_.allocate(size.value ? size.value : 1, alignof(T));
        if (!a)
            runtime::allocation_fatal(
                {runtime::failure_reason::allocation_failure, size.value, alignof(T)});
        return reinterpret_cast<T*>(a.value.data);
    }
    void deallocate(T* p, std::size_t) noexcept
    {
        if (resource_.release(p) != error::none)
            runtime::allocation_fatal({runtime::failure_reason::release_failure, 0, 0});
    }
    template <class U>
    bool operator==(const noexcept_allocator<U>& other) const noexcept
    {
        return resource_ == other.resource_;
    }
};
} // namespace mnemosyne
