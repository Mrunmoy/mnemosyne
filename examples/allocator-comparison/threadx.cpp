// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "trace.hpp"

#include <cstdlib>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
#include <tx_api.h>
static TX_THREAD worker;
alignas(16) static unsigned char stack[16384];
static constexpr auto tx_control = aligned(sizeof(TX_BYTE_POOL) + sizeof(void*) + sizeof(ULONG));
alignas(16) static unsigned char tx_memory[budget - tx_control];
struct tx_adapter
{
    TX_BYTE_POOL pool{};
    void* allocate(std::size_t n)
    {
        void* p = nullptr;
        auto s = tx_byte_allocate(&pool, &p, n, TX_NO_WAIT);
        assert(s == TX_SUCCESS || s == TX_NO_MEMORY);
        return s == TX_SUCCESS ? p : nullptr;
    }
    void release(void* p)
    {
        assert(tx_byte_release(p) == TX_SUCCESS);
    }
    void verify()
    {
        assert(pool.tx_byte_pool_suspended_count == 0);
    }
};
static tx_adapter tx;
template <class H>
struct mn_adapter
{
    H heap;
    alignas(16) std::byte memory[budget - aligned(sizeof(H))];
    void init()
    {
        assert(heap.initialize(memory) == mnemosyne::error::none);
    }
    void* allocate(std::size_t n)
    {
        auto p = heap.allocate(n, 8);
        return p ? p.value.data : nullptr;
    }
    void release(void* p)
    {
        assert(heap.release(p) == mnemosyne::error::none);
    }
    void verify()
    {
        assert(heap.verify() == mnemosyne::error::none);
        assert(heap.stats().live_allocations == 0);
    }
};
static_assert(sizeof(mn_adapter<mnemosyne::compact_heap>) == budget);
static_assert(sizeof(mn_adapter<mnemosyne::tlsf_bounded<false, 65536, 4>>) == budget);
static mn_adapter<mnemosyne::compact_heap> compact;
static mn_adapter<mnemosyne::tlsf_bounded<false, 65536, 4>> tlsf;
static void run(ULONG)
{
    environment();
    compact.init();
    tlsf.init();
    assert(tx_byte_pool_create(&tx.pool, const_cast<char*>("benchmark"), tx_memory,
                               sizeof tx_memory) == TX_SUCCESS);
    std::printf("ThreadX sizeof(TX_BYTE_POOL)=%zu sizeof(ULONG)=%zu compact=%zu "
                "TLSF=%zu\n",
                sizeof(TX_BYTE_POOL), sizeof(ULONG), sizeof(compact.heap), sizeof(tlsf.heap));
    for (bool mixed : {false, true})
    {
        const char* trace = mixed ? "mixed1to4096" : "small8to128";
        benchmark(compact, "compact", aligned(sizeof(compact.heap)), trace, mixed);
        benchmark(tlsf, "tlsf64kS4", aligned(sizeof(tlsf.heap)), trace, mixed);
        benchmark(tx, "ThreadX_byte_pool", tx_control, trace, mixed);
    }
    std::exit(0);
}
extern "C" void tx_application_define(void*)
{
    assert(tx_thread_create(&worker, const_cast<char*>("benchmark"), run, 0, stack, sizeof stack, 3,
                            3, TX_NO_TIME_SLICE, TX_AUTO_START) == TX_SUCCESS);
}
int main()
{
    tx_kernel_enter();
    return 1;
}
