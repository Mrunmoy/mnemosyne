// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
/**
 * @file recovery.hpp
 * @brief Persistent recoverable leases and DMA state transitions.
 * @details Caller-owned records retain ownership after facade destruction, timeouts or refused
 * release. Handle and transfer generations reject stale operations. Quarantine forbids reuse until
 * injected hooks establish quiescence and completion. Records, backend resources and hooks outlive
 * outstanding handles; external synchronization is required.
 * @see docs/recovery.md
 */
#pragma once
#include "dma.hpp"
#include "ownership_failure.hpp"

namespace mnemosyne
{
/** @brief Buffer state; follows the ownership and failure contract of this module. */
enum class buffer_state
{
    empty,
    cpu_owned,
    device_owned,
    completed,
    failed_quiesced,
    cancelled_quiesced,
    ownership_uncertain,
    quarantined,
    release_pending
};
/** @brief Dma outcome; follows the ownership and failure contract of this module. */
enum class dma_outcome
{
    success,
    failed,
    cancelled
};
/** @brief Dma constraints; follows the ownership and failure contract of this module. */
struct dma_constraints
{
    std::size_t cache_line{1}, device_alignment{1};
    // Half-open device address range. Mapping must fit in its entirety.
    std::uint64_t device_begin{}, device_end{UINT64_MAX};
    std::uint64_t available_capabilities{}, required_capabilities{};
    bool physically_contiguous{true}, require_contiguous{true};
    const void* mapping_domain{};
    void* context{};
    bool (*accept)(void*, allocation, std::uint64_t, dma_direction) noexcept {};
};
/** @brief Recovery limits; follows the ownership and failure contract of this module. */
struct recovery_limits
{
    std::size_t references{std::numeric_limits<std::size_t>::max()};
    std::uint64_t generations{UINT64_MAX}, transfers{UINT64_MAX};
};
/** @brief Buffer registry; follows the ownership and failure contract of this module. */
class buffer_registry;
/** @brief Buffer handle; follows the ownership and failure contract of this module. */
struct buffer_handle
{
    buffer_registry* registry{};
    std::size_t index{};
    std::uint64_t generation{};
};
/** @brief Dma transfer token; follows the ownership and failure contract of this module. */
struct dma_transfer_token
{
    buffer_handle buffer{};
    std::uint64_t transfer{};
};
/** @brief Dma segment; follows the ownership and failure contract of this module. */
struct dma_segment
{
    std::uint64_t address{};
    std::size_t size{};
};
/** @brief Buffer snapshot; follows the ownership and failure contract of this module. */
struct buffer_snapshot
{
    buffer_state state{buffer_state::empty};
    std::size_t bytes{}, references{};
    std::uint64_t transfer{};
    error last_error{error::none};
    bool mapped{};
};
/** @brief Recovery statistics; follows the ownership and failure contract of this module. */
struct recovery_statistics
{
    std::size_t live_allocations{}, live_bytes{}, pinned_allocations{}, pinned_bytes{};
    std::size_t quarantined_allocations{}, pending_releases{}, retired_records{}, metadata_bytes{};
};
/** @brief Recovery observer; follows the ownership and failure contract of this module. */
struct recovery_observer
{
    void* context{};
    void (*notify)(void*, buffer_handle, buffer_state, error) noexcept {};
};
/** @brief Buffer record; follows the ownership and failure contract of this module. */
class buffer_record
{
    friend class buffer_registry;
    friend class recoverable_exclusive_lease;
    friend class recoverable_shared_lease;
    enum class access
    {
        none,
        exclusive,
        shared
    };
    resource owner_{};
    allocation memory_{};
    dma_hooks hooks_{};
    dma_constraints constraints_{};
    std::uint64_t generation_{}, transfer_{}, device_address_{};
    std::size_t references_{};
    buffer_state state_{buffer_state::empty};
    dma_direction direction_{};
    error last_error_{error::none};
    access access_{access::none};
    bool dma_configured_{}, mapped_{};

public:
    buffer_record() = default;
};
/** @brief Recoverable exclusive lease; follows the ownership and failure contract of this module.
 */
class recoverable_exclusive_lease;
/** @brief Recoverable shared lease; follows the ownership and failure contract of this module. */
class recoverable_shared_lease;
/** @brief Buffer registry; follows the ownership and failure contract of this module. */
class buffer_registry
{
    friend class recoverable_exclusive_lease;
    friend class recoverable_shared_lease;
    std::span<buffer_record> records_;
    recovery_limits limits_;
    recovery_observer observer_;
    ownership_failure_handler failure_;
    static bool known_state(buffer_state state) noexcept
    {
        switch (state)
        {
            case buffer_state::empty:
            case buffer_state::cpu_owned:
            case buffer_state::device_owned:
            case buffer_state::completed:
            case buffer_state::failed_quiesced:
            case buffer_state::cancelled_quiesced:
            case buffer_state::ownership_uncertain:
            case buffer_state::quarantined:
            case buffer_state::release_pending: return true;
        }
        return false;
    }
    static bool cpu_accessible(buffer_state state) noexcept
    {
        return state == buffer_state::cpu_owned || state == buffer_state::completed ||
               state == buffer_state::failed_quiesced ||
               state == buffer_state::cancelled_quiesced || state == buffer_state::release_pending;
    }
    buffer_record* find(buffer_handle handle) noexcept
    {
        if (handle.registry != this || handle.index >= records_.size())
            return nullptr;
        auto& record = records_[handle.index];
        return record.state_ != buffer_state::empty && record.generation_ == handle.generation
                   ? &record
                   : nullptr;
    }
    const buffer_record* find(buffer_handle handle) const noexcept
    {
        if (handle.registry != this || handle.index >= records_.size())
            return nullptr;
        const auto& record = records_[handle.index];
        return record.state_ != buffer_state::empty && record.generation_ == handle.generation
                   ? &record
                   : nullptr;
    }
    buffer_record* transfer(dma_transfer_token token) noexcept
    {
        auto* record = find(token.buffer);
        return record && record->mapped_ && record->transfer_ == token.transfer ? record : nullptr;
    }
    void changed(buffer_handle handle, buffer_record& record, buffer_state state,
                 error status = error::none) noexcept
    {
        record.state_ = state;
        record.last_error_ = status;
        if (observer_.notify)
            observer_.notify(observer_.context, handle, state, status);
    }
    error acquire(buffer_handle handle, buffer_record::access mode) noexcept
    {
        auto* record = find(handle);
        if (!record)
            return error::stale_handle;
        if (!cpu_accessible(record->state_) || record->mapped_)
            return error::busy;
        if (record->references_ &&
            (mode != buffer_record::access::shared || record->access_ != mode))
            return error::busy;
        if (record->references_ == limits_.references)
            return error::exhausted;
        ++record->references_;
        record->access_ = mode;
        return error::none;
    }
    error drop_reference(buffer_handle handle) noexcept
    {
        auto* record = find(handle);
        if (!record || !record->references_)
            return error::stale_handle;
        --record->references_;
        if (record->references_)
            return error::none;
        record->access_ = buffer_record::access::none;
        return release(handle);
    }
    result<allocation> exclusive_view(buffer_handle handle) const noexcept
    {
        const auto* record = find(handle);
        if (!record)
            return {{}, error::stale_handle};
        if (record->references_ != 1 || record->access_ != buffer_record::access::exclusive ||
            !cpu_accessible(record->state_) || record->mapped_)
            return {{}, error::busy};
        return {record->memory_};
    }
    result<std::span<const std::byte>> shared_view(buffer_handle handle) const noexcept
    {
        const auto* record = find(handle);
        if (!record)
            return {{}, error::stale_handle};
        if (!record->references_ || record->access_ != buffer_record::access::shared ||
            !cpu_accessible(record->state_) || record->mapped_)
            return {{}, error::busy};
        return {std::span<const std::byte>{record->memory_.data, record->memory_.size}};
    }

public:
    // Records must be fresh and dedicated to this registry; all methods, observers,
    // hooks and facade destruction are serialized by the application.
    explicit buffer_registry(std::span<buffer_record> records, recovery_limits limits = {},
                             recovery_observer observer = {},
                             ownership_failure_handler failure = nullptr) noexcept
        : records_(records)
        , limits_(limits)
        , observer_(observer)
        , failure_(failure)
    {
        for (auto& record : records_)
            record = {};
    }
    buffer_registry(const buffer_registry&) = delete;
    buffer_registry& operator=(const buffer_registry&) = delete;
    ~buffer_registry()
    {
        for (const auto& record : records_)
            if (record.state_ != buffer_state::empty)
                ownership_contract_failure(error::busy, failure_);
    }
    /**
     * @brief Transfer ownership only if adoption succeeds; otherwise the caller retains it.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<buffer_handle> adopt(resource owner, allocation memory) noexcept
    {
        if (!owner.release_fn || !memory.data || !memory.size)
            return {{}, error::invalid_argument};
        const auto begin = reinterpret_cast<std::uintptr_t>(memory.data);
        if (memory.size > UINTPTR_MAX - begin)
            return {{}, error::overflow};
        const auto end = begin + memory.size;
        auto overlaps = [begin, end](const void* pointer, std::size_t bytes) noexcept
        {
            const auto start = reinterpret_cast<std::uintptr_t>(pointer);
            return bytes && start < end && (start >= begin || bytes > begin - start);
        };
        if (overlaps(records_.data(), records_.size_bytes()) || overlaps(this, sizeof(*this)))
            return {{}, error::invalid_argument};
        std::size_t slot = records_.size();
        for (std::size_t i = 0; i < records_.size(); ++i)
        {
            const auto& record = records_[i];
            if (record.state_ != buffer_state::empty)
            {
                if (overlaps(record.memory_.data, record.memory_.size))
                    return {{}, error::invalid_argument};
            }
            else if (slot == records_.size() && record.generation_ < limits_.generations)
                slot = i;
        }
        if (slot == records_.size())
            return {{}, error::exhausted};
        auto& record = records_[slot];
        const auto generation = record.generation_ + 1;
        record = {};
        record.generation_ = generation;
        record.owner_ = owner;
        record.memory_ = memory;
        buffer_handle handle{this, slot, generation};
        changed(handle, record, buffer_state::cpu_owned);
        return {handle};
    }
    /**
     * @brief Recover a generation identity from persistent registry state.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<buffer_handle> recovery_handle(std::size_t index) noexcept
    {
        if (index >= records_.size() || records_[index].state_ == buffer_state::empty)
            return {{}, error::invalid_argument};
        return {{this, index, records_[index].generation_}};
    }
    /**
     * @brief Inspect ownership state without transferring or releasing it.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<buffer_snapshot> inspect(buffer_handle handle) const noexcept
    {
        const auto* record = find(handle);
        if (!record)
            return {{}, error::stale_handle};
        return {{record->state_, record->memory_.size, record->references_, record->transfer_,
                 record->last_error_, record->mapped_}};
    }
    /**
     * @brief Borrow a CPU-visible view while the controlling ownership state remains valid.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> view(buffer_handle handle) const noexcept
    {
        const auto* record = find(handle);
        if (!record)
            return {{}, error::stale_handle};
        if (!cpu_accessible(record->state_) || record->mapped_ || record->references_)
            return {{}, error::busy};
        return {record->memory_};
    }
    /**
     * @brief Return the exact owned allocation or identity; a refusal must be handled by the
     * caller.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error release(buffer_handle handle) noexcept
    {
        auto* record = find(handle);
        if (!record)
            return error::stale_handle;
        if (!cpu_accessible(record->state_) || record->mapped_ || record->references_)
            return error::busy;
        const auto status = record->owner_.release(record->memory_.data);
        if (status != error::none)
        {
            changed(handle, *record, buffer_state::release_pending, status);
            return status;
        }
        const auto generation = record->generation_;
        *record = {};
        record->generation_ = generation;
        if (observer_.notify)
            observer_.notify(observer_.context, handle, buffer_state::empty, error::none);
        return error::none;
    }
    /**
     * @brief Validate and bind device mapping/cache constraints before submission.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error configure_dma(buffer_handle handle, dma_hooks hooks, dma_constraints constraints) noexcept
    {
        auto* record = find(handle);
        if (!record)
            return error::stale_handle;
        if (!cpu_accessible(record->state_) || record->mapped_ || record->references_)
            return error::busy;
        if (!hooks.map || !hooks.prepare || !hooks.quiescent || !hooks.finish || !hooks.unmap ||
            !power_of_two(constraints.cache_line) || !power_of_two(constraints.device_alignment) ||
            constraints.device_begin >= constraints.device_end)
            return error::invalid_argument;
        if (reinterpret_cast<std::uintptr_t>(record->memory_.data) % constraints.cache_line ||
            record->memory_.size % constraints.cache_line ||
            (constraints.available_capabilities & constraints.required_capabilities) !=
                constraints.required_capabilities ||
            (constraints.require_contiguous && !constraints.physically_contiguous))
            return error::incompatible;
        record->hooks_ = hooks;
        record->constraints_ = constraints;
        record->dma_configured_ = true;
        return error::none;
    }
    /**
     * @brief Transfer to device ownership after successful mapping and preparation.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<dma_transfer_token> submit(buffer_handle handle, dma_direction direction) noexcept
    {
        auto* record = find(handle);
        if (!record)
            return {{}, error::stale_handle};
        if (direction != dma_direction::to_device && direction != dma_direction::from_device &&
            direction != dma_direction::bidirectional)
            return {{}, error::invalid_argument};
        if (!cpu_accessible(record->state_) || record->mapped_ || record->references_)
            return {{}, error::busy};
        if (!record->dma_configured_)
            return {{}, error::invalid_argument};
        if (record->transfer_ == limits_.transfers)
            return {{}, error::exhausted};
        auto& hooks = record->hooks_;
        auto mapped = hooks.map(hooks.context, record->memory_, direction);
        if (!mapped)
            return {{}, mapped.status};
        const auto& constraints = record->constraints_;
        if (mapped.value < constraints.device_begin || mapped.value >= constraints.device_end ||
            record->memory_.size > constraints.device_end - mapped.value ||
            mapped.value % constraints.device_alignment ||
            (constraints.accept &&
             !constraints.accept(constraints.context, record->memory_, mapped.value, direction)))
        {
            hooks.unmap(hooks.context, mapped.value, record->memory_.size);
            return {{}, error::incompatible};
        }
        for (const auto& other : records_)
        {
            if (!other.mapped_ || other.constraints_.mapping_domain != constraints.mapping_domain)
                continue;
            if (mapped.value < other.device_address_ + other.memory_.size &&
                other.device_address_ < mapped.value + record->memory_.size)
            {
                hooks.unmap(hooks.context, mapped.value, record->memory_.size);
                return {{}, error::incompatible};
            }
        }
        const auto status = hooks.prepare(hooks.context, record->memory_, direction);
        if (status != error::none)
        {
            hooks.unmap(hooks.context, mapped.value, record->memory_.size);
            return {{}, status};
        }
        record->device_address_ = mapped.value;
        record->direction_ = direction;
        record->mapped_ = true;
        ++record->transfer_;
        changed(handle, *record, buffer_state::device_owned);
        return {{handle, record->transfer_}};
    }
    result<std::uint64_t> device_address(dma_transfer_token token) const noexcept
    {
        const auto* record = find(token.buffer);
        if (!record || !record->mapped_ || record->transfer_ != token.transfer)
            return {0, error::stale_handle};
        return {record->device_address_};
    }
    /**
     * @brief Describe validated transfers without submitting or changing device ownership.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<std::size_t> describe_scatter(std::span<const dma_transfer_token> tokens,
                                         std::span<dma_segment> output) const noexcept
    {
        if (tokens.empty() || output.size() < tokens.size())
            return {0, error::invalid_argument};
        const buffer_record* first = nullptr;
        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            const auto* record = find(tokens[i].buffer);
            if (!record || !record->mapped_ || record->transfer_ != tokens[i].transfer)
                return {0, error::stale_handle};
            if (!first)
                first = record;
            else if (record->constraints_.mapping_domain != first->constraints_.mapping_domain ||
                     record->direction_ != first->direction_)
                return {0, error::incompatible};
            for (std::size_t j = 0; j < i; ++j)
                if (tokens[j].buffer.index == tokens[i].buffer.index)
                    return {0, error::invalid_argument};
        }
        // No outputs change until the whole group is valid. Caller serializes
        // descriptor creation against completion/release, as for all registry APIs.
        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            const auto& record = records_[tokens[i].buffer.index];
            output[i] = {record.device_address_, record.memory_.size};
        }
        return {tokens.size()};
    }
    error mark_uncertain(dma_transfer_token token) noexcept
    {
        auto* record = transfer(token);
        if (!record)
            return error::stale_handle;
        changed(token.buffer, *record, buffer_state::ownership_uncertain, error::busy);
        return error::none;
    }
    error quarantine(dma_transfer_token token) noexcept
    {
        auto* record = transfer(token);
        if (!record)
            return error::stale_handle;
        changed(token.buffer, *record, buffer_state::quarantined, error::busy);
        return error::none;
    }
    /**
     * @brief Complete only when quiescence/cache hooks permit safe ownership recovery.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error complete(dma_transfer_token token, dma_outcome outcome) noexcept
    {
        if (outcome != dma_outcome::success && outcome != dma_outcome::failed &&
            outcome != dma_outcome::cancelled)
            return error::invalid_argument;
        auto* record = transfer(token);
        if (!record)
            return error::stale_handle;
        auto& hooks = record->hooks_;
        if (!hooks.quiescent(hooks.context))
        {
            changed(token.buffer, *record, buffer_state::ownership_uncertain, error::busy);
            return error::busy;
        }
        const auto status = hooks.finish(hooks.context, record->memory_, record->direction_);
        if (status != error::none)
        {
            changed(token.buffer, *record, buffer_state::quarantined, status);
            return status;
        }
        hooks.unmap(hooks.context, record->device_address_, record->memory_.size);
        record->mapped_ = false;
        const auto state = outcome == dma_outcome::success  ? buffer_state::completed
                           : outcome == dma_outcome::failed ? buffer_state::failed_quiesced
                                                            : buffer_state::cancelled_quiesced;
        changed(token.buffer, *record, state);
        return error::none;
    }
    recovery_statistics stats() const noexcept
    {
        recovery_statistics stats;
        stats.metadata_bytes = records_.size_bytes() + sizeof(*this);
        for (const auto& record : records_)
        {
            if (record.state_ == buffer_state::empty)
            {
                if (record.generation_ >= limits_.generations)
                    ++stats.retired_records;
                continue;
            }
            ++stats.live_allocations;
            stats.live_bytes += record.memory_.size;
            if (record.mapped_)
            {
                ++stats.pinned_allocations;
                stats.pinned_bytes += record.memory_.size;
            }
            if (record.state_ == buffer_state::quarantined)
                ++stats.quarantined_allocations;
            if (record.state_ == buffer_state::release_pending)
                ++stats.pending_releases;
        }
        return stats;
    }
    /**
     * @brief Check documented metadata invariants without establishing a memory-protection
     * boundary.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error verify() const noexcept
    {
        for (std::size_t i = 0; i < records_.size(); ++i)
        {
            const auto& record = records_[i];
            if (!known_state(record.state_))
                return error::corrupt;
            if (record.state_ == buffer_state::empty)
            {
                if (record.memory_.data || record.memory_.size || record.owner_.release_fn ||
                    record.references_ || record.mapped_ || record.dma_configured_ ||
                    record.transfer_)
                    return error::corrupt;
                continue;
            }
            if (!record.generation_ || record.generation_ > limits_.generations ||
                !record.memory_.data || !record.memory_.size || !record.owner_.release_fn ||
                record.references_ > limits_.references || record.transfer_ > limits_.transfers ||
                (record.references_ == 0) != (record.access_ == buffer_record::access::none) ||
                (record.access_ == buffer_record::access::exclusive && record.references_ != 1))
                return error::corrupt;
            if (record.mapped_ == cpu_accessible(record.state_) ||
                (record.mapped_ &&
                 (!record.dma_configured_ || !record.transfer_ || record.references_)))
                return error::corrupt;
            const auto begin = reinterpret_cast<std::uintptr_t>(record.memory_.data);
            if (record.memory_.size > UINTPTR_MAX - begin)
                return error::corrupt;
            if (record.dma_configured_)
            {
                const auto& c = record.constraints_;
                const auto& h = record.hooks_;
                if (!h.map || !h.prepare || !h.quiescent || !h.finish || !h.unmap ||
                    !power_of_two(c.cache_line) || !power_of_two(c.device_alignment) ||
                    c.device_begin >= c.device_end || begin % c.cache_line ||
                    record.memory_.size % c.cache_line ||
                    (c.available_capabilities & c.required_capabilities) !=
                        c.required_capabilities ||
                    (c.require_contiguous && !c.physically_contiguous))
                    return error::corrupt;
                if (record.mapped_ &&
                    (record.device_address_ < c.device_begin ||
                     record.device_address_ >= c.device_end ||
                     record.memory_.size > c.device_end - record.device_address_ ||
                     record.device_address_ % c.device_alignment ||
                     (record.direction_ != dma_direction::to_device &&
                      record.direction_ != dma_direction::from_device &&
                      record.direction_ != dma_direction::bidirectional)))
                    return error::corrupt;
            }
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto& other = records_[j];
                if (other.state_ == buffer_state::empty)
                    continue;
                const auto start = reinterpret_cast<std::uintptr_t>(other.memory_.data);
                if (start < begin + record.memory_.size &&
                    (start >= begin || other.memory_.size > begin - start))
                    return error::corrupt;
            }
        }
        return error::none;
    }
};
/** @brief Recoverable exclusive lease; follows the ownership and failure contract of this module.
 */
class recoverable_exclusive_lease
{
    buffer_registry* registry_{};
    buffer_handle handle_{};
    bool active_{};
    recoverable_exclusive_lease(buffer_registry& registry, buffer_handle handle) noexcept
        : registry_(&registry)
        , handle_(handle)
        , active_(true)
    {
    }

public:
    recoverable_exclusive_lease() = default;
    recoverable_exclusive_lease(const recoverable_exclusive_lease&) = delete;
    recoverable_exclusive_lease& operator=(const recoverable_exclusive_lease&) = delete;
    recoverable_exclusive_lease(recoverable_exclusive_lease&& other) noexcept
        : registry_(other.registry_)
        , handle_(other.handle_)
        , active_(other.active_)
    {
        other.active_ = false;
    }
    recoverable_exclusive_lease& operator=(recoverable_exclusive_lease&&) = delete;
    ~recoverable_exclusive_lease()
    {
        // Refusal is retained in the caller-owned registry; facade destruction does not discard
        // ownership.
        (void)reset();
    }
    static result<recoverable_exclusive_lease> acquire(buffer_registry& registry,
                                                       buffer_handle handle) noexcept
    {
        const auto status = registry.acquire(handle, buffer_record::access::exclusive);
        if (status != error::none)
            return {{}, status};
        return {recoverable_exclusive_lease(registry, handle)};
    }
    /**
     * @brief Borrow a CPU-visible view while the controlling ownership state remains valid.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<allocation> view() const noexcept
    {
        return active_ ? registry_->exclusive_view(handle_)
                       : result<allocation>{{}, error::stale_handle};
    }
    buffer_handle recovery_handle() const noexcept
    {
        return handle_;
    }
    /**
     * @brief Release or reset this facade according to its ownership contract; inspect refusal.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error reset() noexcept
    {
        if (!active_)
            return error::none;
        active_ = false;
        return registry_->drop_reference(handle_);
    }
};
/** @brief Recoverable shared lease; follows the ownership and failure contract of this module. */
class recoverable_shared_lease
{
    buffer_registry* registry_{};
    buffer_handle handle_{};
    bool active_{};
    recoverable_shared_lease(buffer_registry& registry, buffer_handle handle) noexcept
        : registry_(&registry)
        , handle_(handle)
        , active_(true)
    {
    }

public:
    recoverable_shared_lease() = default;
    recoverable_shared_lease(const recoverable_shared_lease&) = delete;
    recoverable_shared_lease& operator=(const recoverable_shared_lease&) = delete;
    recoverable_shared_lease(recoverable_shared_lease&& other) noexcept
        : registry_(other.registry_)
        , handle_(other.handle_)
        , active_(other.active_)
    {
        other.active_ = false;
    }
    recoverable_shared_lease& operator=(recoverable_shared_lease&&) = delete;
    ~recoverable_shared_lease()
    {
        // Refusal is retained in the caller-owned registry; facade destruction does not discard
        // ownership.
        (void)reset();
    }
    static result<recoverable_shared_lease> acquire(buffer_registry& registry,
                                                    buffer_handle handle) noexcept
    {
        const auto status = registry.acquire(handle, buffer_record::access::shared);
        if (status != error::none)
            return {{}, status};
        return {recoverable_shared_lease(registry, handle)};
    }
    /**
     * @brief Acquire a distinct shared reference; copying a handle alone does not acquire
     * ownership.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<recoverable_shared_lease> share() const noexcept
    {
        return active_ ? acquire(*registry_, handle_)
                       : result<recoverable_shared_lease>{{}, error::stale_handle};
    }
    /**
     * @brief Borrow a CPU-visible view while the controlling ownership state remains valid.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    result<std::span<const std::byte>> view() const noexcept
    {
        return active_ ? registry_->shared_view(handle_)
                       : result<std::span<const std::byte>>{{}, error::stale_handle};
    }
    buffer_handle recovery_handle() const noexcept
    {
        return handle_;
    }
    /**
     * @brief Release or reset this facade according to its ownership contract; inspect refusal.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error reset() noexcept
    {
        if (!active_)
            return error::none;
        active_ = false;
        return registry_->drop_reference(handle_);
    }
};
/** @brief Dma transfer; follows the ownership and failure contract of this module. */
class dma_transfer
{
    buffer_registry* registry_{};
    dma_transfer_token token_{};
    bool active_{};
    dma_transfer(buffer_registry& registry, dma_transfer_token token) noexcept
        : registry_(&registry)
        , token_(token)
        , active_(true)
    {
    }

public:
    dma_transfer() = default;
    dma_transfer(const dma_transfer&) = delete;
    dma_transfer& operator=(const dma_transfer&) = delete;
    dma_transfer(dma_transfer&& other) noexcept
        : registry_(other.registry_)
        , token_(other.token_)
        , active_(other.active_)
    {
        other.active_ = false;
    }
    dma_transfer& operator=(dma_transfer&&) = delete;
    ~dma_transfer()
    {
        if (active_)
            // Quarantine retains the matching transfer; a stale token cannot change a newer
            // ownership epoch.
            (void)registry_->quarantine(token_);
    }
    static result<dma_transfer> start(buffer_registry& registry, buffer_handle handle,
                                      dma_direction direction) noexcept
    {
        auto token = registry.submit(handle, direction);
        if (!token)
            return {{}, token.status};
        return {dma_transfer(registry, token.value)};
    }
    dma_transfer_token token() const noexcept
    {
        return token_;
    }
    /**
     * @brief Record uncertain device ownership without permitting premature buffer reuse.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error timeout() noexcept
    {
        return active_ ? registry_->mark_uncertain(token_) : error::stale_handle;
    }
    /**
     * @brief Complete only when quiescence/cache hooks permit safe ownership recovery.
     * @note Storage, lifetime and synchronization preconditions are specified in this file
     * contract.
     */
    error complete(dma_outcome outcome) noexcept
    {
        if (!active_)
            return error::stale_handle;
        const auto status = registry_->complete(token_, outcome);
        if (status == error::none || status == error::stale_handle)
            active_ = false;
        return status;
    }
};
} // namespace mnemosyne
