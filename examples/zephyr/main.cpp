// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cstdlib>
#include <cstring>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
#include <zephyr/kernel.h>
using namespace mnemosyne;
K_MUTEX_DEFINE(lock);
K_SEM_DEFINE(done, 0, 2);
K_SEM_DEFINE(wake, 0, 1);
static void* transferred;
K_THREAD_STACK_DEFINE(stack1, 8192);
K_THREAD_STACK_DEFINE(stack2, 8192);
K_MEM_SLAB_DEFINE(slab, 64, 8, 16);
static k_thread threads[2];
alignas(64) static std::byte a[16384], b[16384];
static compact_heap compact;
static tlsf_bounded<false, 16384, 4> tlsf;
static static_pool<64, 16, 16> pool;
static void check(bool ok)
{
    if (!ok)
    {
        printk("MNEMOSYNE ZEPHYR FAIL\n");
        std::exit(1);
    }
}
template <class H>
static void exercise(H& heap, unsigned v)
{
    auto p = heap.allocate(48, 16);
    check(bool(p));
    std::memset(p.value.data, int(v), 48);
    k_yield();
    for (unsigned i = 0; i < 48; ++i)
        check(reinterpret_cast<unsigned char*>(p.value.data)[i] == static_cast<unsigned char>(v));
    check(heap.release(p.value.data) == error::none);
}
static void worker(void* arg, void*, void*)
{
    unsigned id = static_cast<unsigned>(reinterpret_cast<uintptr_t>(arg));
    if (id == 1)
    {
        check(k_sem_take(&wake, K_FOREVER) == 0);
        check(k_mutex_lock(&lock, K_FOREVER) == 0);
        check(static_cast<unsigned char*>(transferred)[0] == 0x5a);
        check(pool.release(transferred) == error::none);
        check(k_mutex_unlock(&lock) == 0);
    }
    else
    {
        check(k_mutex_lock(&lock, K_FOREVER) == 0);
        auto p = pool.allocate(48, 16);
        check(bool(p));
        transferred = p.value.data;
        std::memset(transferred, 0x5a, 48);
        k_sem_give(&wake);
        check(k_thread_priority_get(k_current_get()) == 2);
        check(k_mutex_unlock(&lock) == 0);
        check(k_thread_priority_get(k_current_get()) == 3);
    }
    for (unsigned i = 0; i < 10000; ++i)
    {
        check(k_mutex_lock(&lock, K_FOREVER) == 0);
        exercise(compact, i + id);
        exercise(tlsf, i + id);
        exercise(pool, i + id);
        check(k_mutex_unlock(&lock) == 0);
        void* p = nullptr;
        check(k_mem_slab_alloc(&slab, &p, K_FOREVER) == 0);
        std::memset(p, int(id), 64);
        k_yield();
        for (unsigned j = 0; j < 64; ++j)
            check(static_cast<unsigned char*>(p)[j] == id);
        k_mem_slab_free(&slab, p);
        if (i % 32 == 0)
            k_sleep(K_MSEC(1));
    }
    k_sem_give(&done);
}
int main()
{
    check(compact.initialize(a) == error::none);
    check(tlsf.initialize(b) == error::none);
    void* blocks[8];
    for (auto& p : blocks)
        check(k_mem_slab_alloc(&slab, &p, K_NO_WAIT) == 0);
    void* extra = nullptr;
    check(k_mem_slab_alloc(&slab, &extra, K_NO_WAIT) != 0);
    for (auto p : blocks)
        k_mem_slab_free(&slab, p);
    k_thread_create(&threads[0], stack1, K_THREAD_STACK_SIZEOF(stack1), worker,
                    reinterpret_cast<void*>(1), nullptr, nullptr, 2, 0, K_NO_WAIT);
    k_thread_create(&threads[1], stack2, K_THREAD_STACK_SIZEOF(stack2), worker,
                    reinterpret_cast<void*>(2), nullptr, nullptr, 3, 0, K_NO_WAIT);
    check(k_sem_take(&done, K_SECONDS(60)) == 0);
    check(k_sem_take(&done, K_SECONDS(60)) == 0);
    check(compact.verify() == error::none);
    check(tlsf.verify() == error::none);
    check(compact.stats().live_allocations == 0 && tlsf.stats().live_allocations == 0 &&
          pool.stats().live_allocations == 0);
    check(k_mem_slab_num_used_get(&slab) == 0);
    printk("MNEMOSYNE ZEPHYR PASS: priority inheritance/restoration, "
           "cross-thread release, slab exhaustion; 60000 allocator cycles, 20000 "
           "native slab cycles\n");
    std::exit(0);
}
