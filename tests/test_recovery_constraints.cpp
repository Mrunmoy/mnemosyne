// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/recovery.hpp>
using namespace mnemosyne;
struct simulation
{
    std::uint64_t mapped{4096};
    bool map_failure{}, prepare_failure{}, accepted{true};
    unsigned maps{}, prepares{}, unmaps{};
};
int main()
{
    alignas(128) std::array<std::byte, 512> bytes{};
    std::array<buffer_record, 3> records{};
    buffer_registry registry(records);
    simulation s;
    resource owner{nullptr, nullptr, [](void*, void*) noexcept { return error::none; }};
    dma_hooks hooks{&s,
                    [](void* p, allocation, dma_direction) noexcept -> result<std::uint64_t>
                    {
                        auto& s = *static_cast<simulation*>(p);
                        ++s.maps;
                        return s.map_failure ? result<std::uint64_t>{0, error::exhausted}
                                             : result<std::uint64_t>{s.mapped};
                    },
                    [](void* p, allocation, dma_direction) noexcept
                    {
                        auto& s = *static_cast<simulation*>(p);
                        ++s.prepares;
                        return s.prepare_failure ? error::busy : error::none;
                    },
                    [](void*) noexcept { return true; },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void* p, std::uint64_t, std::size_t) noexcept
                    { ++static_cast<simulation*>(p)->unmaps; }};
    auto a = registry.adopt(owner, {bytes.data(), 128});
    auto b = registry.adopt(owner, {bytes.data() + 128, 128});
    assert(a && b);
    dma_constraints c;
    c.cache_line = 64;
    c.device_alignment = 64;
    c.available_capabilities = 3;
    c.required_capabilities = 4;
    assert(registry.configure_dma(a.value, hooks, c) == error::incompatible);
    c.required_capabilities = 2;
    c.physically_contiguous = false;
    assert(registry.configure_dma(a.value, hooks, c) == error::incompatible);
    c.physically_contiguous = true;
    c.cache_line = 256;
    assert(registry.configure_dma(a.value, hooks, c) == error::incompatible);
    c.cache_line = 64;
    c.context = &s;
    c.accept = [](void* p, allocation, std::uint64_t, dma_direction) noexcept
    { return static_cast<simulation*>(p)->accepted; };
    assert(registry.configure_dma(a.value, hooks, c) == error::none);
    assert(registry.configure_dma(b.value, hooks, c) == error::none);
    assert(registry.submit(a.value, static_cast<dma_direction>(99)).status ==
           error::invalid_argument);
    assert(s.maps == 0);
    s.map_failure = true;
    assert(registry.submit(a.value, dma_direction::to_device).status == error::exhausted);
    assert(s.unmaps == 0);
    s.map_failure = false;
    s.prepare_failure = true;
    assert(registry.submit(a.value, dma_direction::to_device).status == error::busy);
    assert(s.unmaps == 1);
    s.prepare_failure = false;
    s.accepted = false;
    auto before = s.prepares;
    assert(registry.submit(a.value, dma_direction::to_device).status == error::incompatible);
    assert(s.prepares == before);
    s.accepted = true;
    s.mapped = UINT64_MAX - 63;
    assert(registry.submit(a.value, dma_direction::to_device).status == error::incompatible);
    s.mapped = 4096;
    auto t = registry.submit(a.value, dma_direction::to_device);
    assert(t);
    assert(registry.submit(b.value, dma_direction::to_device).status == error::incompatible);
    assert(registry.complete(t.value, static_cast<dma_outcome>(99)) == error::invalid_argument);
    assert(registry.inspect(a.value).value.mapped);
    // A distinct hardware mapping domain may legitimately use the same device address.
    c.mapping_domain = &c;
    assert(registry.configure_dma(b.value, hooks, c) == error::none);
    auto other = registry.submit(b.value, dma_direction::to_device);
    assert(other);
    assert(registry.complete(t.value, dma_outcome::success) == error::none);
    assert(registry.complete(other.value, dma_outcome::failed) == error::none);
    assert(registry.release(a.value) == error::none && registry.release(b.value) == error::none);
    auto misaligned = registry.adopt(owner, {bytes.data() + 1, 64});
    assert(misaligned);
    assert(registry.configure_dma(misaligned.value, hooks, c) == error::incompatible);
    assert(registry.release(misaligned.value) == error::none);
    assert(registry.verify() == error::none);
}
