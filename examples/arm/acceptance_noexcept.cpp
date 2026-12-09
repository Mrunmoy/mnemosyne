// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cstdlib>
#include <cstring>
#include <mnemosyne/adapters_noexcept.hpp>
#include <mnemosyne/arena.hpp>
#include <mnemosyne/dma.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
#include <vector>

extern "C" std::byte _heap_start[], _heap_end[], _dma_start[], _dma_end[];
extern "C" std::byte _stack_bottom[], _stack_top[];
extern "C" void _init() {}
extern "C" void _fini() {}
extern "C"
{
    void* __dso_handle = nullptr;
}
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
    {
    }
}
void number(const char* label, std::size_t n)
{
    char buffer[24];
    auto* p = buffer + sizeof(buffer);
    *--p = '\0';
    *--p = '\n';
    do
    {
        *--p = static_cast<char>('0' + n % 10);
        n /= 10;
    } while (n);
    print(label);
    print(p);
}
void require(bool condition, unsigned line)
{
    if (!condition)
    {
        number("FAIL line ", line);
        finish(1);
    }
}
#define CHECK(value) require(bool(value), __LINE__)
#ifndef MNEMOSYNE_ACCEPTANCE_DESCRIPTORS
#define MNEMOSYNE_ACCEPTANCE_DESCRIPTORS 256
#endif
using heap_type = mnemosyne::first_fit_heap<MNEMOSYNE_ACCEPTANCE_DESCRIPTORS>;
alignas(heap_type) std::byte heap_object[sizeof(heap_type)];
heap_type* heap;
std::size_t heap_size;
bool in_heap(void* p)
{
    const auto address = reinterpret_cast<std::uintptr_t>(p);
    return address >= reinterpret_cast<std::uintptr_t>(_heap_start) &&
           address < reinterpret_cast<std::uintptr_t>(_heap_end);
}
struct example_object
{
    unsigned value = 0x1234abcd;
};
// Exercises allocation during static initialization after explicit early registration.
example_object* startup_object = new example_object;
struct alignas(256) aligned_object
{
    unsigned value = 19;
};
bool expected_fatal = false;
[[noreturn]] void failure_policy(mnemosyne::runtime::failure_info info) noexcept
{
    CHECK(expected_fatal && info.reason == mnemosyne::runtime::failure_reason::allocation_failure &&
          info.size == heap_size + 1);
    print("PASS ordinary allocation exhaustion reached configured nonreturning policy\n");
    finish(0);
}
bool dma_done = false;
mnemosyne::result<std::uint64_t> map(void*, mnemosyne::allocation,
                                     mnemosyne::dma_direction) noexcept
{
    return {UINT64_C(0x40000000)};
}
mnemosyne::error prepare(void*, mnemosyne::allocation, mnemosyne::dma_direction) noexcept
{
    return mnemosyne::error::none;
}
bool quiescent(void*) noexcept
{
    return dma_done;
}
mnemosyne::error complete(void*, mnemosyne::allocation, mnemosyne::dma_direction) noexcept
{
    return mnemosyne::error::none;
}
void unmap(void*, std::uint64_t, std::size_t) noexcept {}
} // namespace
extern "C" void firmware_early_init()
{
    mnemosyne::runtime::set_failure_handler(failure_policy);
    heap_size =
        reinterpret_cast<std::uintptr_t>(_heap_end) - reinterpret_cast<std::uintptr_t>(_heap_start);
    heap = ::new (heap_object) heap_type(std::span<std::byte>{_heap_start, heap_size});
    CHECK(mnemosyne::runtime::register_resource(mnemosyne::as_resource(*heap)) ==
          mnemosyne::error::none);
}
extern "C" [[noreturn]] void firmware_fault()
{
    print("FAIL CPU fault\n");
    finish(2);
}
extern "C" [[noreturn]] void firmware_main()
{
    using namespace mnemosyne;
#if defined(__ARM_ARCH_6M__)
    print("Mnemosyne Cortex-M0 exception-disabled runtime acceptance\n");
    CHECK(!runtime::context_guard_supported());
#else
    print("Mnemosyne Cortex-M4 exception-disabled runtime acceptance\n");
    CHECK(runtime::context_guard_supported());
#endif
    CHECK(startup_object && startup_object->value == 0x1234abcd && in_heap(startup_object));
    delete startup_object;
    startup_object = nullptr;
    const auto baseline = heap->stats();
    {
        auto* raw = std::malloc(1024);
        CHECK(raw && in_heap(raw));
        std::memset(raw, 0x5a, 1024);
        auto* grown = std::realloc(raw, 2048);
        CHECK(grown && in_heap(grown));
        for (unsigned i = 0; i < 1024; ++i)
            CHECK(static_cast<unsigned char*>(grown)[i] == 0x5a);
        CHECK(!std::realloc(grown, heap_size + 1));
        CHECK(static_cast<unsigned char*>(grown)[0] == 0x5a);
        std::free(grown);
        auto* zero = std::calloc(32, 4);
        CHECK(zero && in_heap(zero));
        for (unsigned i = 0; i < 128; ++i)
            CHECK(static_cast<unsigned char*>(zero)[i] == 0);
        std::free(zero);
        auto* object = new example_object;
        CHECK(in_heap(object));
        delete object;
        auto* aligned = new aligned_object[2];
        CHECK(in_heap(aligned) && reinterpret_cast<std::uintptr_t>(aligned) % 256 == 0);
        delete[] aligned;
        std::vector<int> samples;
        samples.reserve(256);
        samples.assign(256, 37);
        CHECK(in_heap(samples.data()) && samples[255] == 37);
#ifdef MNEMOSYNE_NOEXCEPT_PMR
        noexcept_memory_resource resource(as_resource(*heap));
        std::pmr::vector<int> bounded_samples{&resource};
#else
        std::vector<int, noexcept_allocator<int>> bounded_samples{
            noexcept_allocator<int>{as_resource(*heap)}};
#endif
        bounded_samples.reserve(256);
        CHECK(in_heap(bounded_samples.data()));
        CHECK(::operator new(heap_size + 1, std::nothrow) == nullptr);
        CHECK(::operator new[](heap_size + 1, std::align_val_t{256}, std::nothrow) == nullptr);
    }
    CHECK(heap->verify() == error::none);
    CHECK(heap->stats().live_allocations == baseline.live_allocations);
    CHECK(heap->stats().free_bytes == baseline.free_bytes);
    {
        static_pool<32, 8, 32> pool;
        auto block = pool.allocate(32);
        CHECK(block);
        CHECK(pool.release(block.value.data) == error::none);
        std::array<std::byte, 256> bytes;
        arena scratch(bytes);
        auto marker = scratch.checkpoint();
        CHECK(scratch.allocate(64, 32));
        CHECK(scratch.rollback(marker) == error::none);
        std::array<pool_slot, 4> metadata;
        fixed_pool buffers;
        CHECK(buffers.initialize(std::span<std::byte>{_dma_start, 256}, metadata, 64, 32) ==
              error::none);
        auto buffer = buffers.allocate(64, 32);
        CHECK(buffer);
        dma_buffer dma;
        CHECK(dma.initialize(buffer.value, as_resource(buffers),
                             {nullptr, map, prepare, quiescent, complete, unmap},
                             32) == error::none);
        CHECK(dma.submit(dma_direction::bidirectional) == error::none);
        CHECK(dma.release() == error::busy);
        CHECK(dma.complete() == error::busy);
        dma_done = true;
        CHECK(dma.complete() == error::none);
        CHECK(dma.release() == error::none);
        CHECK(buffers.stats().free_bytes == 256);
    }
    const auto stats = heap->stats();
    number("heap capacity=", stats.capacity);
    number("heap control bytes=", sizeof(heap_type));
    number("verified final free bytes=", stats.free_bytes);
    number("runtime baseline live=", baseline.live_allocations);
    number("allocations=", stats.allocations);
    number("releases=", stats.releases);
    number("expected failures=", stats.failures);
    number("peak allocated bytes=", stats.peak_allocated_bytes);
    auto painted = reinterpret_cast<std::uintptr_t>(_stack_bottom);
    const auto stack_end = reinterpret_cast<std::uintptr_t>(_stack_top);
    while (painted < stack_end && *reinterpret_cast<const std::byte*>(painted) == std::byte{0xa5})
        ++painted;
    number("painted stack high-water bytes=", stack_end - painted);
#ifdef MNEMOSYNE_NOEXCEPT_PMR
    print("PASS malloc/new/vector/PMR startup failure recovery pools arena simulated DMA\n");
#else
    print("PASS malloc/new/vector/dedicated-allocator startup failure recovery pools arena "
          "simulated DMA\n");
#endif
    expected_fatal = true;
    auto* impossible = ::operator new(heap_size + 1);
    *static_cast<volatile unsigned char*>(impossible) = 1;
    print("FAIL ordinary new returned from exhaustion\n");
    finish(4);
}

extern "C" void* _sbrk(std::ptrdiff_t)
{
    print("FAIL external libc heap requested\n");
    finish(3);
}
extern "C" [[noreturn]] void _exit(int code)
{
    finish(static_cast<unsigned>(code));
}
