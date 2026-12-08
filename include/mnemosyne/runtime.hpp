#pragma once
#include "core.hpp"
namespace mnemosyne::runtime
{
struct synchronization
{
    void *context{};
    void (*lock)(void *) noexcept {};
    void (*unlock)(void *) noexcept {};
    // Optional reentrancy detection before lock acquisition. Return a stable,
    // nonzero ID unique among simultaneously active contexts; must not allocate.
    std::uintptr_t (*context_id)(void *) noexcept {};
};
// Configure only before starting clients, with no live allocations. Hooks must
// not allocate or reenter runtime functions. Null hooks select single-thread mode.
// Context IDs require lock-free pointer-sized atomics; unsupported targets
// reject that option and retain externally serialized nonreentrant lock mode.
bool context_guard_supported() noexcept;
error configure_synchronization(synchronization) noexcept;
// All dispatch operations use configured hooks; null hooks require serialization.
// Backend recursion is rejected in single-thread mode or when context_id is supplied.
// Without context_id, locked backends must never reenter this dispatcher.
// Unregister/replacement fails while runtime allocations remain outstanding.
error register_resource(resource) noexcept;
std::size_t live_allocations() noexcept;
void *allocate(std::size_t, std::size_t = alignof(std::max_align_t)) noexcept;
error release(void *) noexcept;
void *callocate(std::size_t, std::size_t) noexcept;
void *reallocate(void *, std::size_t) noexcept;
void *aligned_allocate(std::size_t alignment, std::size_t size) noexcept;
int posix_allocate(void **output, std::size_t alignment, std::size_t size) noexcept;
} // namespace mnemosyne::runtime
