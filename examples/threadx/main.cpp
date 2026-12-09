// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cstring>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
#include <new>
#include <tx_api.h>
using namespace mnemosyne;
static void print(const char* s)
{
    register unsigned r0 asm("r0") = 4;
    register const char* r1 asm("r1") = s;
    asm volatile("bkpt 0xab" : "+r"(r0), "+r"(r1) : : "memory");
}
[[noreturn]] static void finish(unsigned code)
{
    unsigned args[2] = {0x20026, code};
    register unsigned r0 asm("r0") = 0x20;
    register void* r1 asm("r1") = args;
    asm volatile("bkpt 0xab" : "+r"(r0), "+r"(r1) : : "memory");
    for (;;)
    {
    }
}
extern "C" void firmware_fault()
{
    print("MNEMOSYNE THREADX FAULT\n");
    finish(1);
}
static void check(bool ok)
{
    if (!ok)
    {
        print("MNEMOSYNE THREADX FAIL\n");
        finish(1);
    }
}
static TX_THREAD low, high;
static TX_MUTEX mutex;
static TX_SEMAPHORE wake, done;
alignas(8) static unsigned char stacks[2][8192];
alignas(64) static std::byte a[16384], b[16384];
static compact_heap* compact;
static tlsf_bounded<false, 16384, 4>* tlsf;
static static_pool<64, 16, 16>* pool;
alignas(compact_heap) static unsigned char ch[sizeof(compact_heap)];
alignas(
    tlsf_bounded<false, 16384, 4>) static unsigned char th[sizeof(tlsf_bounded<false, 16384, 4>)];
alignas(static_pool<64, 16, 16>) static unsigned char ph[sizeof(static_pool<64, 16, 16>)];
template <class H>
static void exercise(H& heap, unsigned v)
{
    auto p = heap.allocate(48, 16);
    check(bool(p));
    std::memset(p.value.data, int(v), 48);
    tx_thread_relinquish();
    for (unsigned i = 0; i < 48; ++i)
        check(std::to_integer<unsigned char>(p.value.data[i]) == static_cast<unsigned char>(v));
    check(heap.release(p.value.data) == error::none);
}
static void cycles(unsigned id)
{
    for (unsigned i = 0; i < 10000; ++i)
    {
        check(tx_mutex_get(&mutex, TX_WAIT_FOREVER) == TX_SUCCESS);
        exercise(*compact, i + id);
        exercise(*tlsf, i + id);
        exercise(*pool, i + id);
        check(tx_mutex_put(&mutex) == TX_SUCCESS);
        if (i % 32 == 0)
            tx_thread_sleep(1);
    }
}
static void high_main(ULONG)
{
    check(tx_semaphore_get(&wake, TX_WAIT_FOREVER) == TX_SUCCESS);
    check(tx_mutex_get(&mutex, TX_WAIT_FOREVER) == TX_SUCCESS);
    check(tx_mutex_put(&mutex) == TX_SUCCESS);
    cycles(2);
    tx_semaphore_put(&done);
}
static void low_main(ULONG)
{
    check(tx_mutex_get(&mutex, TX_WAIT_FOREVER) == TX_SUCCESS);
    check(tx_semaphore_put(&wake) == TX_SUCCESS);
    check(low.tx_thread_priority == 1);
    check(tx_mutex_put(&mutex) == TX_SUCCESS);
    check(low.tx_thread_priority == 3);
    cycles(1);
    check(tx_semaphore_get(&done, TX_WAIT_FOREVER) == TX_SUCCESS);
    check(compact->verify() == error::none);
    check(tlsf->verify() == error::none);
    check(compact->stats().live_allocations == 0 && tlsf->stats().live_allocations == 0 &&
          pool->stats().live_allocations == 0);
    print("MNEMOSYNE THREADX PASS: priority inheritance and restoration; 60000 "
          "allocator cycles\n");
    finish(0);
}
extern "C" void tx_application_define(void*)
{
    compact = new (ch) compact_heap;
    tlsf = new (th) tlsf_bounded<false, 16384, 4>;
    pool = new (ph) static_pool<64, 16, 16>;
    check(compact->initialize(a) == error::none);
    check(tlsf->initialize(b) == error::none);
    check(tx_mutex_create(&mutex, const_cast<char*>("heap"), TX_INHERIT) == TX_SUCCESS);
    check(tx_semaphore_create(&wake, const_cast<char*>("wake"), 0) == TX_SUCCESS);
    check(tx_semaphore_create(&done, const_cast<char*>("done"), 0) == TX_SUCCESS);
    check(tx_thread_create(&high, const_cast<char*>("high"), high_main, 0, stacks[0],
                           sizeof stacks[0], 1, 1, TX_NO_TIME_SLICE, TX_AUTO_START) == TX_SUCCESS);
    check(tx_thread_create(&low, const_cast<char*>("low"), low_main, 0, stacks[1], sizeof stacks[1],
                           3, 3, TX_NO_TIME_SLICE, TX_AUTO_START) == TX_SUCCESS);
}
extern "C" void firmware_main()
{
    tx_kernel_enter();
    firmware_fault();
}
