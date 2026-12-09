// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <barrier>
#include <cassert>
#include <cstdio>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/synchronized.hpp>
#include <mutex>
#include <thread>
using namespace mnemosyne;
int main()
{
    constexpr std::size_t workers = 4, per_worker = 8, rounds = 1000;
    alignas(64) std::array<std::byte, 4096> storage{};
    first_fit_heap<128> raw(storage);
    std::mutex mutex;
    synchronized_allocator heap(raw, mutex);
    std::array<std::array<allocation, per_worker>, workers> live{};
    std::barrier rendezvous(static_cast<std::ptrdiff_t>(workers));
    std::array<std::thread, workers> threads;
    for (std::size_t w = 0; w < workers; ++w)
        threads[w] = std::thread(
            [&, w]
            {
                for (std::size_t round = 0; round < rounds; ++round)
                {
                    for (std::size_t slot = 0; slot < per_worker; ++slot)
                    {
                        auto a = heap.allocate(32, 32);
                        assert(a);
                        live[w][slot] = a.value;
                        for (std::size_t j = 0; j < a.value.size; ++j)
                            a.value.data[j] = std::byte((round + w + slot + j) & 255);
                    }
                    rendezvous.arrive_and_wait();
                    auto owner = (w + 1) % workers;
                    for (std::size_t slot = 0; slot < per_worker; ++slot)
                    {
                        auto a = live[owner][slot];
                        for (std::size_t j = 0; j < a.size; ++j)
                            assert(a.data[j] == std::byte((round + owner + slot + j) & 255));
                        assert(heap.release(a.data) == error::none);
                    }
                    assert(heap.verify() == error::none);
                    auto stats = heap.stats();
                    assert(stats.allocated_bytes + stats.free_bytes == storage.size());
                    rendezvous.arrive_and_wait();
                }
            });
    for (auto& thread : threads)
        thread.join();
    auto stats = heap.stats();
    assert(stats.allocations == workers * per_worker * rounds &&
           stats.releases == stats.allocations);
    assert(stats.live_allocations == 0 && stats.free_bytes == storage.size());
    std::printf("concurrency: %zu verified allocations and cross-thread releases; full recovery\n",
                stats.allocations);
}
