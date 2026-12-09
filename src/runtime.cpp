// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <mnemosyne/runtime.hpp>
#ifndef MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS
#define MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS 1024
#endif
static_assert(MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS > 0);
namespace mnemosyne::runtime
{
namespace
{
struct entry
{
    void* pointer{};
    std::size_t size{};
};
constinit resource backend{};
constinit std::array<entry, MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS> entries{};
constinit std::size_t count{};
constinit synchronization sync{};
constexpr bool context_detection = std::atomic<std::uintptr_t>::is_always_lock_free;
[[maybe_unused]] constinit std::atomic<std::uintptr_t> active_context{};
// On targets without lock-free pointer atomics, this flag is accessed only by
// serialized clients (or during startup configuration with no active clients).
[[maybe_unused]] constinit bool fallback_active{};
bool active() noexcept
{
    if constexpr (context_detection)
        return active_context.load(std::memory_order_acquire) != 0;
    else
        return fallback_active;
}
struct guard
{
    bool entered{};
    guard() noexcept
    {
        if constexpr (context_detection)
        {
            const auto id = sync.context_id ? sync.context_id(sync.context) : (sync.lock ? 0u : 1u);
            if (sync.context_id && !id)
                return;
            if (id && active_context.load(std::memory_order_acquire) == id)
                return;
            if (sync.lock)
                sync.lock(sync.context);
            active_context.store(id ? id : std::numeric_limits<std::uintptr_t>::max(),
                                 std::memory_order_release);
        }
        else
        {
            if (!sync.lock && fallback_active)
                return;
            if (sync.lock)
                sync.lock(sync.context);
            fallback_active = true;
        }
        entered = true;
    }
    ~guard() noexcept
    {
        if (!entered)
            return;
        if constexpr (context_detection)
            active_context.store(0, std::memory_order_release);
        else
            fallback_active = false;
        if (sync.unlock)
            sync.unlock(sync.context);
    }
};
} // namespace
bool context_guard_supported() noexcept
{
    return context_detection;
}
error configure_synchronization(synchronization value) noexcept
{
    if (active() || count)
        return error::busy;
    if (bool(value.lock) != bool(value.unlock))
        return error::invalid_argument;
    if (value.context_id && !context_detection)
        return error::incompatible;
    sync = value;
    return error::none;
}
error register_resource(resource r) noexcept
{
    guard held;
    if (!held.entered)
        return error::busy;
    if (count)
        return error::busy;
    if (bool(r.allocate_fn) != bool(r.release_fn))
        return error::invalid_argument;
    backend = r;
    return error::none;
}
std::size_t live_allocations() noexcept
{
    guard held;
    return count;
}
static void* allocate_unlocked(std::size_t size, std::size_t alignment) noexcept
{
    entry* slot = nullptr;
    for (auto& e : entries)
        if (!e.pointer)
        {
            slot = &e;
            break;
        }
    if (!slot)
        return nullptr;
    auto a = backend.allocate(size ? size : 1, alignment);
    if (!a)
        return nullptr;
    *slot = {a.value.data, size};
    ++count;
    return a.value.data;
}
static error release_unlocked(void* p) noexcept
{
    if (!p)
        return error::none;
    for (auto& e : entries)
        if (e.pointer == p)
        {
            auto status = backend.release(p);
            if (status == error::none)
            {
                e = {};
                --count;
            }
            return status;
        }
    return error::invalid_pointer;
}
void* allocate(std::size_t size, std::size_t alignment) noexcept
{
    guard held;
    if (!held.entered)
        return nullptr;
    return allocate_unlocked(size, alignment);
}
error release(void* p) noexcept
{
    guard held;
    if (!held.entered)
        return error::busy;
    return release_unlocked(p);
}
void* callocate(std::size_t n, std::size_t s) noexcept
{
    guard held;
    if (!held.entered)
        return nullptr;
    auto size = checked_mul(n, s);
    if (!size)
        return nullptr;
    auto* p = allocate_unlocked(size.value, alignof(std::max_align_t));
    if (p)
        std::memset(p, 0, size.value);
    return p;
}
void* reallocate(void* p, std::size_t size) noexcept
{
    guard held;
    if (!held.entered)
        return nullptr;
    if (!p)
        return allocate_unlocked(size, alignof(std::max_align_t));
    for (auto& e : entries)
        if (e.pointer == p)
        {
            if (!size)
            {
                release_unlocked(p);
                return nullptr;
            }
            auto* q = allocate_unlocked(size, alignof(std::max_align_t));
            if (!q)
                return nullptr;
            std::memcpy(q, p, e.size < size ? e.size : size);
            if (release_unlocked(p) != error::none)
            {
                // Roll back the replacement under the registered backend infallible-release
                // contract.
                (void)release_unlocked(q);
                return nullptr;
            }
            return q;
        }
    return nullptr;
}
void* aligned_allocate(std::size_t alignment, std::size_t size) noexcept
{
    if (!power_of_two(alignment) || size % alignment)
        return nullptr;
    return allocate(size, alignment);
}
int posix_allocate(void** output, std::size_t alignment, std::size_t size) noexcept
{
    if (!output || !power_of_two(alignment) || alignment % sizeof(void*))
        return EINVAL;
    auto* p = allocate(size, alignment);
    if (!p)
        return ENOMEM;
    *output = p;
    return 0;
}
} // namespace mnemosyne::runtime
