#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace mnemosyne
{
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
template <class T> struct result
{
    T value{};
    error status{error::none};
    constexpr explicit operator bool() const noexcept { return status == error::none; }
};
constexpr bool power_of_two(std::size_t n) noexcept { return n && !(n & (n - 1)); }
constexpr result<std::size_t> checked_add(std::size_t a, std::size_t b) noexcept
{
    if (b > std::numeric_limits<std::size_t>::max() - a)
        return {0, error::overflow};
    return {a + b};
}
constexpr result<std::size_t> checked_mul(std::size_t a, std::size_t b) noexcept
{
    if (a && b > std::numeric_limits<std::size_t>::max() / a)
        return {0, error::overflow};
    return {a * b};
}
constexpr result<std::size_t> align_up(std::size_t n, std::size_t alignment) noexcept
{
    if (!power_of_two(alignment))
        return {0, error::invalid_argument};
    auto sum = checked_add(n, alignment - 1);
    if (!sum)
        return sum;
    return {sum.value & ~(alignment - 1)};
}
struct allocation
{
    std::byte *data{};
    std::size_t size{};
};
struct statistics
{
    std::size_t capacity{}, allocated_bytes{}, requested_bytes{}, peak_allocated_bytes{};
    std::size_t live_allocations{}, allocations{}, releases{}, failures{}, largest_free_block{},
        free_bytes{}, metadata_bytes{};
};
// Non-owning injected interface. The resource and its storage outlive all clients.
struct resource
{
    void *context{};
    result<allocation> (*allocate_fn)(void *, std::size_t, std::size_t) noexcept {};
    error (*release_fn)(void *, void *) noexcept {};
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) const noexcept
    {
        return allocate_fn ? allocate_fn(context, size, alignment)
                           : result<allocation>{{}, error::invalid_argument};
    }
    error release(void *ptr) const noexcept
    {
        return release_fn ? release_fn(context, ptr) : error::invalid_argument;
    }
    friend bool operator==(const resource &, const resource &) = default;
};
template <class T> resource as_resource(T &allocator) noexcept
{
    return {&allocator, [](void *p, std::size_t s, std::size_t a) noexcept
            { return static_cast<T *>(p)->allocate(s, a); },
            [](void *p, void *q) noexcept { return static_cast<T *>(p)->release(q); }};
}
} // namespace mnemosyne
