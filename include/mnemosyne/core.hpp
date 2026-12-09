// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file core.hpp
 * @brief Checked arithmetic and non-owning allocation interfaces.
 * @details result::value is usable only when status is error::none. Allocation sizes are bytes.
 * resource borrows its context; callbacks and backing storage outlive every client. All native
 * failures are explicit and require inspection.
 * @see docs/contracts.md
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace mnemosyne
{
/** @brief Error; follows the ownership and failure contract of this module. */
enum class error
{
    none,
    invalid_argument,
    overflow,
    exhausted,
    invalid_pointer,
    double_free,
    stale_handle,
    busy,
    corrupt,
    incompatible
};
template <class T>
struct result
{
    T value{};
    error status{error::none};
    constexpr explicit operator bool() const noexcept
    {
        return status == error::none;
    }
};
/** @brief Test a nonzero power-of-two size; zero is invalid. */
constexpr bool power_of_two(std::size_t n) noexcept
{
    return n && !(n & (n - 1));
}
/** @brief Add byte counts without wrapping; return overflow on an unrepresentable sum. */
constexpr result<std::size_t> checked_add(std::size_t a, std::size_t b) noexcept
{
    if (b > std::numeric_limits<std::size_t>::max() - a)
        return {0, error::overflow};
    return {a + b};
}
/** @brief Multiply counts without wrapping; return overflow on an unrepresentable product. */
constexpr result<std::size_t> checked_mul(std::size_t a, std::size_t b) noexcept
{
    if (a && b > std::numeric_limits<std::size_t>::max() / a)
        return {0, error::overflow};
    return {a * b};
}
/** @brief Round upward to a power-of-two alignment; reject invalid alignment and overflow. */
constexpr result<std::size_t> align_up(std::size_t n, std::size_t alignment) noexcept
{
    if (!power_of_two(alignment))
        return {0, error::invalid_argument};
    auto sum = checked_add(n, alignment - 1);
    if (!sum)
        return sum;
    return {sum.value & ~(alignment - 1)};
}
/** @brief Allocation; follows the ownership and failure contract of this module. */
struct allocation
{
    std::byte* data{};
    std::size_t size{};
};
/** @brief Statistics; follows the ownership and failure contract of this module. */
struct statistics
{
    std::size_t capacity{}, allocated_bytes{}, requested_bytes{}, peak_allocated_bytes{};
    std::size_t live_allocations{}, allocations{}, releases{}, failures{}, largest_free_block{},
        free_bytes{}, metadata_bytes{};
};
// Non-owning injected interface. The resource and its storage outlive all clients.
/** @brief Resource; follows the ownership and failure contract of this module. */
struct resource
{
    void* context{};
    result<allocation> (*allocate_fn)(void*, std::size_t, std::size_t) noexcept {};
    error (*release_fn)(void*, void*) noexcept {};
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) const noexcept
    {
        return allocate_fn ? allocate_fn(context, size, alignment)
                           : result<allocation>{{}, error::invalid_argument};
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(void* ptr) const noexcept
    {
        return release_fn ? release_fn(context, ptr) : error::invalid_argument;
    }
    friend bool operator==(const resource&, const resource&) = default;
};
template <class T>
/** @brief Borrow an allocator through nonallocating function pointers; allocator and storage
   outlive the view. */
resource as_resource(T& allocator) noexcept
{
    return {&allocator, [](void* p, std::size_t s, std::size_t a) noexcept
            { return static_cast<T*>(p)->allocate(s, a); },
            [](void* p, void* q) noexcept { return static_cast<T*>(p)->release(q); }};
}
} // namespace mnemosyne
