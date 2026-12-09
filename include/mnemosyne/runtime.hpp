// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file runtime.hpp
 * @brief Explicit dispatch for optional standard allocation replacement.
 * @details Configure resources and synchronization before starting clients. Outstanding runtime
 * allocations prevent resource replacement. Hooks must not allocate or recurse. Optional nonzero
 * context IDs require lock-free pointer atomics and identify simultaneously active execution
 * contexts. Null returns indicate allocation failure; native release returns a status.
 * @see docs/runtime.md
 */
#pragma once
#include "core.hpp"
namespace mnemosyne::runtime
{
/** @brief Synchronization; follows the ownership and failure contract of this module. */
struct synchronization
{
    void* context{};
    void (*lock)(void*) noexcept {};
    void (*unlock)(void*) noexcept {};
    // Optional reentrancy detection before lock acquisition. Return a stable,
    // nonzero ID unique among simultaneously active contexts; must not allocate.
    std::uintptr_t (*context_id)(void*) noexcept {};
};
// Configure only before starting clients, with no live allocations. Hooks must
// not allocate or reenter runtime functions. Null hooks select single-thread mode.
// Context IDs require lock-free pointer-sized atomics; unsupported targets
// reject that option and retain externally serialized nonreentrant lock mode.
/** @brief Report whether lock-free context-ID recursion detection is supported. */
bool context_guard_supported() noexcept;
/** @brief Configure nonallocating serialization hooks before clients start. */
error configure_synchronization(synchronization) noexcept;
// All dispatch operations use configured hooks; null hooks require serialization.
// Backend recursion is rejected in single-thread mode or when context_id is supplied.
// Without context_id, locked backends must never reenter this dispatcher.
// Unregister/replacement fails while runtime allocations remain outstanding.
/** @brief Replace the borrowed backend only when no runtime allocations remain. */
error register_resource(resource) noexcept;
/** @brief Read the active runtime registry count under the configured synchronization. */
std::size_t live_allocations() noexcept;
void* allocate(std::size_t, std::size_t = alignof(std::max_align_t)) noexcept;
/** @brief Release an exact runtime-owned pointer; return the explicit backend/registry status. */
error release(void*) noexcept;
void* callocate(std::size_t, std::size_t) noexcept;
void* reallocate(void*, std::size_t) noexcept;
void* aligned_allocate(std::size_t alignment, std::size_t size) noexcept;
/** @brief Store a new pointer only on success and return the POSIX error code otherwise. */
int posix_allocate(void** output, std::size_t alignment, std::size_t size) noexcept;
} // namespace mnemosyne::runtime
