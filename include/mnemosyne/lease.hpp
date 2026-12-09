// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file lease.hpp
 * @brief Exclusive and shared native buffer leases.
 * @details Leases are ownership facades, not memory protection. Underlying resources and shared
 * controls outlive clients; shared operations need external serialization. Legacy destructor
 * cleanup assumes infallible release; use recoverable leases when backend refusal can outlive a
 * facade.
 * @see docs/recovery.md
 */
#pragma once
#include "core.hpp"
#include "ownership_failure.hpp"
namespace mnemosyne
{
// release_fn must succeed for valid live ownership. Serialize externally.
/** @brief Exclusive lease; follows the ownership and failure contract of this module. */
class exclusive_lease
{
    resource owner_{};
    allocation storage_{};
    ownership_failure_handler failure_{};

public:
    exclusive_lease() = default;
    exclusive_lease(resource owner, allocation storage,
                    ownership_failure_handler failure = nullptr) noexcept
        : owner_(owner)
        , storage_(storage)
        , failure_(failure)
    {
    }
    exclusive_lease(const exclusive_lease&) = delete;
    exclusive_lease& operator=(const exclusive_lease&) = delete;
    exclusive_lease(exclusive_lease&& other) noexcept
        : owner_(other.owner_)
        , storage_(other.storage_)
        , failure_(other.failure_)
    {
        other.storage_ = {};
    }
    exclusive_lease& operator=(exclusive_lease&&) = delete;
    ~exclusive_lease()
    {
        const auto status = reset();
        if (status != error::none)
            ownership_contract_failure(status, failure_);
    }
    allocation view() const noexcept
    {
        return storage_;
    }
    /**
     * @brief Release or reset this facade according to its ownership contract; inspect refusal.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error reset() noexcept
    {
        if (!storage_.data)
            return error::none;
        auto status = owner_.release(storage_.data);
        if (status == error::none)
            storage_ = {};
        return status;
    }
};
/** @brief Shared read lease; follows the ownership and failure contract of this module. */
class shared_read_lease;
/** @brief Shared lease control; follows the ownership and failure contract of this module. */
class shared_lease_control
{
    friend class shared_read_lease;
    resource owner_{};
    allocation storage_{};
    std::size_t references_{};
    ownership_failure_handler failure_{};

public:
    shared_lease_control() = default;
    shared_lease_control(const shared_lease_control&) = delete;
    shared_lease_control& operator=(const shared_lease_control&) = delete;
    ~shared_lease_control()
    {
        if (references_)
            ownership_contract_failure(error::busy, failure_);
    }
    std::size_t references() const noexcept
    {
        return references_;
    }
};
// Control storage and resource outlive every lease; all operations require external serialization.
/** @brief Shared read lease; follows the ownership and failure contract of this module. */
class shared_read_lease
{
    shared_lease_control* control_{};
    explicit shared_read_lease(shared_lease_control& c) noexcept
        : control_(&c)
    {
    }

public:
    shared_read_lease() = default;
    shared_read_lease(const shared_read_lease&) = delete;
    shared_read_lease& operator=(const shared_read_lease&) = delete;
    shared_read_lease(shared_read_lease&& other) noexcept
        : control_(other.control_)
    {
        other.control_ = nullptr;
    }
    shared_read_lease& operator=(shared_read_lease&&) = delete;
    ~shared_read_lease()
    {
        const auto status = reset();
        if (status != error::none)
            ownership_contract_failure(status, control_->failure_);
    }
    /**
     * @brief Construct an object in a free slot and return its generation identity.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    static result<shared_read_lease> create(shared_lease_control& c, resource owner,
                                            allocation memory,
                                            ownership_failure_handler failure = nullptr) noexcept
    {
        if (c.references_)
            return {{}, error::busy};
        if (!memory.data || !memory.size || !owner.release_fn)
            return {{}, error::invalid_argument};
        c.owner_ = owner;
        c.storage_ = memory;
        c.references_ = 1;
        c.failure_ = failure;
        return {shared_read_lease(c)};
    }
    /**
     * @brief Acquire a distinct shared reference; copying a handle alone does not acquire
     * ownership.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<shared_read_lease> share() const noexcept
    {
        if (!control_)
            return {{}, error::invalid_argument};
        if (control_->references_ == std::numeric_limits<std::size_t>::max())
            return {{}, error::exhausted};
        ++control_->references_;
        return {shared_read_lease(*control_)};
    }
    std::span<const std::byte> view() const noexcept
    {
        return control_
                   ? std::span<const std::byte>(control_->storage_.data, control_->storage_.size)
                   : std::span<const std::byte>{};
    }
    /**
     * @brief Release or reset this facade according to its ownership contract; inspect refusal.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error reset() noexcept
    {
        if (!control_)
            return error::none;
        if (control_->references_ == 1)
        {
            auto status = control_->owner_.release(control_->storage_.data);
            if (status != error::none)
                return status;
            control_->storage_ = {};
        }
        --control_->references_;
        control_ = nullptr;
        return error::none;
    }
};

} // namespace mnemosyne
