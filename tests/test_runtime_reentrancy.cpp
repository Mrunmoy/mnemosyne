// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <mutex>
#include <thread>
struct recursive_backend
{
    mnemosyne::first_fit_heap<32> heap;
    bool nested{};
    bool recurse{true};
    unsigned rejected{};
    explicit recursive_backend(std::span<std::byte> storage)
        : heap(storage)
    {
    }
    mnemosyne::result<mnemosyne::allocation> allocate(std::size_t n, std::size_t alignment) noexcept
    {
        if (recurse && !nested)
        {
            nested = true;
            assert(mnemosyne::runtime::allocate(8) == nullptr);
            assert(mnemosyne::runtime::register_resource({}) == mnemosyne::error::busy);
            assert(mnemosyne::runtime::configure_synchronization({}) == mnemosyne::error::busy);
            ++rejected;
            nested = false;
        }
        return heap.allocate(n, alignment);
    }
    mnemosyne::error release(void* p) noexcept
    {
        if (recurse && !nested)
        {
            nested = true;
            assert(mnemosyne::runtime::release(nullptr) == mnemosyne::error::busy);
            ++rejected;
            nested = false;
        }
        return heap.release(p);
    }
};
int main()
{
    using namespace mnemosyne;
    std::array<std::byte, 4096> storage{};
    recursive_backend backend(storage);
    assert(runtime::register_resource(as_resource(backend)) == error::none);
    auto* p = runtime::allocate(32);
    assert(p && runtime::live_allocations() == 1);
    assert(runtime::release(p) == error::none);
    assert(runtime::live_allocations() == 0 && backend.heap.stats().live_allocations == 0 &&
           backend.rejected == 2);
    assert(runtime::register_resource({}) == error::none);
    std::mutex mutex;
    runtime::synchronization locking{&mutex, [](void* p) noexcept
                                     { static_cast<std::mutex*>(p)->lock(); }, [](void* p) noexcept
                                     { static_cast<std::mutex*>(p)->unlock(); }};
    locking.context_id = [](void*) noexcept
    {
        static thread_local unsigned identity;
        return reinterpret_cast<std::uintptr_t>(&identity);
    };
    assert(runtime::configure_synchronization(locking) == error::none);
    assert(runtime::register_resource(as_resource(backend)) == error::none);
    p = runtime::allocate(32);
    assert(p);
    assert(runtime::release(p) == error::none);
    assert(backend.rejected == 4);
    std::array<std::thread, 4> clients;
    for (auto& client : clients)
        client = std::thread(
            []
            {
                for (unsigned i = 0; i < 1000; ++i)
                {
                    auto* data = static_cast<unsigned char*>(runtime::allocate(64));
                    assert(data);
                    data[0] = 73;
                    assert(data[0] == 73);
                    assert(runtime::release(data) == error::none);
                }
            });
    for (auto& client : clients)
        client.join();
    assert(backend.rejected == 8004 && runtime::live_allocations() == 0);
    assert(backend.heap.verify() == error::none &&
           backend.heap.stats().free_bytes == storage.size());
    assert(runtime::register_resource({}) == error::none);
    assert(runtime::configure_synchronization({}) == error::none);
}
