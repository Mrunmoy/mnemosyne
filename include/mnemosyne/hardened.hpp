// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file hardened.hpp
 * @brief Optional bounded guards and allocation diagnostics.
 * @details The adapter borrows its source and uses an explicit record budget. Guard checks,
 * ownership validation and poisoning impose memory/runtime overhead. Diagnostic checks are not
 * protection against coherent arbitrary writes. Observe the documented reset/release and
 * synchronization contracts.
 * @see docs/contracts.md
 */
#pragma once
#include "core.hpp"

#include <array>
#include <cstring>
namespace mnemosyne
{
// Diagnostic wrapper: guard detection is not protection against arbitrary writes.
template <std::size_t Capacity, bool PoisonOnRelease = false>
class hardened_resource
{
    static_assert(Capacity > 0);
    struct entry
    {
        allocation raw{}, user{};
    };
    resource backend_;
    std::array<entry, Capacity> entries_{};
    static constexpr std::size_t guard_bytes = 16;
    static constexpr std::byte canary{0xa7};

public:
    explicit hardened_resource(resource backend) noexcept
        : backend_(backend)
    {
    }
    hardened_resource(const hardened_resource&) = delete;
    hardened_resource& operator=(const hardened_resource&) = delete;
    /**
     * @brief Request storage with the supplied size and alignment; inspect failure before accessing
     * the value.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> allocate(std::size_t size,
                                std::size_t alignment = alignof(std::max_align_t)) noexcept
    {
        if (!size || !power_of_two(alignment))
            return {{}, error::invalid_argument};
        auto prefix = align_up(guard_bytes, alignment);
        if (!prefix)
            return {{}, prefix.status};
        auto total = checked_add(prefix.value, size);
        if (!total)
            return {{}, total.status};
        total = checked_add(total.value, guard_bytes);
        if (!total)
            return {{}, total.status};
        entry* slot = nullptr;
        for (auto& e : entries_)
            if (!e.raw.data)
            {
                slot = &e;
                break;
            }
        if (!slot)
            return {{}, error::exhausted};
        auto raw = backend_.allocate(total.value, alignment);
        if (!raw)
            return raw;
        auto* user = raw.value.data + prefix.value;
        std::memset(user - guard_bytes, 0xa7, guard_bytes);
        std::memset(user + size, 0xa7, guard_bytes);
        std::memset(user, 0xcd, size);
        *slot = {raw.value, {user, size}};
        return {slot->user};
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(void* pointer) noexcept
    {
        if (!pointer)
            return error::none;
        for (auto& e : entries_)
            if (e.user.data == pointer)
            {
                for (std::size_t i = 0; i < guard_bytes; ++i)
                    if (e.user.data[-static_cast<std::ptrdiff_t>(guard_bytes) +
                                    static_cast<std::ptrdiff_t>(i)] != canary ||
                        e.user.data[e.user.size + i] != canary)
                        return error::corrupt;
                // Enable release poisoning only with a backend guaranteeing successful
                // release of valid ownership; default preserves bytes on release refusal.
                if constexpr (PoisonOnRelease)
                    std::memset(e.user.data, 0xdd, e.user.size);
                auto status = backend_.release(e.raw.data);
                if (status == error::none)
                    e = {};
                return status;
            }
        return error::invalid_pointer;
    }
    /**
     * @brief Check documented metadata invariants without establishing a memory-protection
     * boundary.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error verify() const noexcept
    {
        for (const auto& e : entries_)
            if (e.raw.data)
                for (std::size_t i = 0; i < guard_bytes; ++i)
                    if (e.user.data[-static_cast<std::ptrdiff_t>(guard_bytes) +
                                    static_cast<std::ptrdiff_t>(i)] != canary ||
                        e.user.data[e.user.size + i] != canary)
                        return error::corrupt;
        return error::none;
    }
};
} // namespace mnemosyne
