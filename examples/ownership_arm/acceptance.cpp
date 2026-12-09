// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/recovery.hpp>
using namespace mnemosyne;
namespace
{
int semihost(unsigned operation, const void* argument)
{
    register unsigned r0 asm("r0") = operation;
    register const void* r1 asm("r1") = argument;
    asm volatile("bkpt 0xab" : "+r"(r0) : "r"(r1) : "memory");
    return static_cast<int>(r0);
}
void print(const char* message)
{
    (void)semihost(4, message);
}
[[noreturn]] void finish(unsigned code)
{
    unsigned args[]{0x20026, code};
    (void)semihost(0x20, args);
    for (;;)
        asm volatile("wfi");
}
void number(const char* label, std::size_t number)
{
    char digits[24];
    auto* p = digits + sizeof(digits);
    *--p = 0;
    *--p = '\n';
    do
    {
        *--p = static_cast<char>('0' + number % 10);
        number /= 10;
    } while (number);
    print(label);
    print(p);
}
void require(bool value, unsigned line)
{
    if (!value)
    {
        number("FAIL line=", line);
        finish(1);
    }
}
#define CHECK(value) require(bool(value), __LINE__)
using pool_type = static_pool<128, 2, 64>;
struct device
{
    pool_type* pool;
    bool refuse{}, done{}, finish_fail{};
    unsigned releases{}, unmaps{};
};
} // namespace
extern "C" void* memset(void* out, int value, std::size_t n)
{
    auto* p = static_cast<unsigned char*>(out);
    for (std::size_t i = 0; i < n; ++i)
        p[i] = static_cast<unsigned char>(value);
    return out;
}
extern "C" void* memcpy(void* out, const void* in, std::size_t n)
{
    auto* p = static_cast<unsigned char*>(out);
    auto* q = static_cast<const unsigned char*>(in);
    for (std::size_t i = 0; i < n; ++i)
        p[i] = q[i];
    return out;
}
extern "C" void __libc_init_array() {}
extern "C" void firmware_early_init() {}
extern "C" [[noreturn]] void firmware_fault()
{
    print("FAIL CPU fault\n");
    finish(2);
}
extern "C" [[noreturn]] void firmware_main()
{
    pool_type pool;
    device controller{&pool};
    std::array<buffer_record, 2> records{};
    buffer_registry registry(records);
    resource owner{&controller, nullptr, [](void* context, void* memory) noexcept
                   {
                       auto& d = *static_cast<device*>(context);
                       if (d.refuse)
                           return error::busy;
                       auto status = d.pool->release(memory);
                       if (status == error::none)
                           ++d.releases;
                       return status;
                   }};
    auto raw = pool.allocate(128, 64);
    CHECK(raw);
    auto h = registry.adopt(owner, raw.value);
    CHECK(h);
    {
        auto lease = recoverable_exclusive_lease::acquire(registry, h.value);
        CHECK(lease);
        lease.value.view().value.data[0] = std::byte{42};
        controller.refuse = true;
    }
    CHECK(registry.inspect(h.value).value.state == buffer_state::release_pending);
    CHECK(registry.view(h.value).value.data[0] == std::byte{42});
    controller.refuse = false;
    CHECK(registry.release(h.value) == error::none);
    raw = pool.allocate(128, 64);
    CHECK(raw);
    h = registry.adopt(owner, raw.value);
    CHECK(h);
    dma_hooks hooks{&controller,
                    [](void*, allocation memory, dma_direction) noexcept -> result<std::uint64_t>
                    { return {reinterpret_cast<std::uintptr_t>(memory.data)}; },
                    [](void*, allocation, dma_direction) noexcept { return error::none; },
                    [](void* context) noexcept { return static_cast<device*>(context)->done; },
                    [](void* context, allocation, dma_direction) noexcept {
                        return static_cast<device*>(context)->finish_fail ? error::busy
                                                                          : error::none;
                    },
                    [](void* context, std::uint64_t, std::size_t) noexcept
                    { ++static_cast<device*>(context)->unmaps; }};
    dma_constraints constraints;
    constraints.cache_line = 64;
    constraints.device_alignment = 64;
    CHECK(registry.configure_dma(h.value, hooks, constraints) == error::none);
    {
        auto transfer = dma_transfer::start(registry, h.value, dma_direction::from_device);
        CHECK(transfer);
        CHECK(transfer.value.timeout() == error::none);
    }
    CHECK(registry.inspect(h.value).value.state == buffer_state::quarantined);
    CHECK(registry.release(h.value) == error::busy);
    CHECK(registry.stats().pinned_allocations == 1);
    auto recovered = registry.recovery_handle(h.value.index);
    CHECK(recovered);
    dma_transfer_token token{recovered.value, registry.inspect(recovered.value).value.transfer};
    CHECK(registry.complete(token, dma_outcome::cancelled) == error::busy);
    controller.done = true;
    controller.finish_fail = true;
    CHECK(registry.complete(token, dma_outcome::failed) == error::busy);
    controller.finish_fail = false;
    CHECK(registry.complete(token, dma_outcome::cancelled) == error::none);
    {
        auto read = recoverable_shared_lease::acquire(registry, h.value);
        CHECK(read);
        auto second = read.value.share();
        CHECK(second);
    }
    CHECK(registry.stats().live_allocations == 0);
    CHECK(registry.verify() == error::none);
    CHECK(pool.stats().free_bytes == 256);
    CHECK(controller.releases == 2 && controller.unmaps == 1);
    number("record bytes=", sizeof(buffer_record));
    number("registry bytes=", sizeof(buffer_registry));
    number("recovered pool bytes=", pool.stats().free_bytes);
    print("PASS recovery leases uncertain DMA quarantine retry full recovery; no general heap\n");
    finish(0);
}
