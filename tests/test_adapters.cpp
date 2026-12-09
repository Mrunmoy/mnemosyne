// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cerrno>
#include <cstring>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <vector>
struct alignas(256) large
{
    int x{};
};
int main()
{
    alignas(256) std::array<std::byte, 65536> memory{};
    mnemosyne::first_fit_heap<> heap(memory);
    auto r = mnemosyne::as_resource(heap);
    {
        mnemosyne::memory_resource mr(r);
        std::pmr::vector<large> v(&mr);
        v.resize(16);
        assert(reinterpret_cast<std::uintptr_t>(v.data()) % 256 == 0);
        std::vector<int, mnemosyne::allocator<int>> a{mnemosyne::allocator<int>(r)};
        a.resize(100, 42);
        auto b = a;
        assert(b[42] == 42);
        bool failed = false;
        try
        {
            v.reserve(65536);
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        assert(failed);
    }
    assert(heap.stats().live_allocations == 0);
    using namespace mnemosyne;
    assert(runtime::register_resource(r) == error::none);
    auto* p = runtime::callocate(16, 4);
    assert(p);
    assert(runtime::register_resource({}) == error::busy);
    for (int i = 0; i < 64; ++i)
        assert(static_cast<unsigned char*>(p)[i] == 0);
    std::memset(p, 0xaa, 64);
    assert(!runtime::reallocate(p, 65537));
    auto* q = runtime::reallocate(p, 128);
    assert(q);
    for (int i = 0; i < 64; ++i)
        assert(static_cast<unsigned char*>(q)[i] == 0xaa);
    assert(runtime::release(q) == error::none);
    void* sentinel = reinterpret_cast<void*>(std::uintptr_t{1});
    assert(runtime::posix_allocate(&sentinel, 3, 10) == EINVAL);
    assert(sentinel == reinterpret_cast<void*>(std::uintptr_t{1}));
    assert(!runtime::aligned_allocate(64, 65));
    assert(runtime::register_resource({}) == error::none);
    assert(heap.verify() == error::none && heap.stats().free_bytes == memory.size());
}
