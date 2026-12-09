// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <mutex>
#include <thread>
int main()
{
    std::array<std::byte, 65536> bytes{};
    mnemosyne::first_fit_heap<> heap(bytes);
    std::mutex mutex;
    using namespace mnemosyne;
    assert(runtime::configure_synchronization(
               {&mutex, [](void* p) noexcept { static_cast<std::mutex*>(p)->lock(); },
                [](void* p) noexcept { static_cast<std::mutex*>(p)->unlock(); }}) == error::none);
    assert(runtime::register_resource(as_resource(heap)) == error::none);
    std::array<std::thread, 4> threads;
    for (auto& t : threads)
        t = std::thread(
            []
            {
                for (int i = 0; i < 10000; ++i)
                {
                    auto* p = static_cast<unsigned char*>(runtime::allocate(64));
                    assert(p);
                    p[0] = 73;
                    auto* q = static_cast<unsigned char*>(runtime::reallocate(p, 128));
                    assert(q && q[0] == 73);
                    assert(runtime::release(q) == error::none);
                }
            });
    for (auto& t : threads)
        t.join();
    assert(runtime::live_allocations() == 0 && heap.verify() == error::none &&
           heap.stats().free_bytes == bytes.size());
    assert(runtime::register_resource({}) == error::none);
    assert(runtime::configure_synchronization({}) == error::none);
}
