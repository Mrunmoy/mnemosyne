// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
int main()
{
    static std::array<std::byte, 65536> storage;
    static mnemosyne::first_fit_heap<> heap(storage);
    assert(mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)) ==
           mnemosyne::error::none);
    auto* p = std::malloc(1024);
    assert(p);
    assert(heap.stats().live_allocations == 1);
    auto a = reinterpret_cast<std::uintptr_t>(p),
         b = reinterpret_cast<std::uintptr_t>(storage.data());
    assert(a >= b && a - b < storage.size());
    std::memset(p, 42, 1024);
    auto* q = std::realloc(p, 2048);
    assert(q);
    for (int i = 0; i < 1024; ++i)
        assert(static_cast<unsigned char*>(q)[i] == 42);
    std::free(q);
    auto* c = std::calloc(32, 8);
    assert(c);
    for (int i = 0; i < 256; ++i)
        assert(static_cast<unsigned char*>(c)[i] == 0);
    std::free(c);
    auto* aligned = std::aligned_alloc(256, 512);
    assert(aligned && reinterpret_cast<std::uintptr_t>(aligned) % 256 == 0);
    std::free(aligned);
    assert(heap.stats().live_allocations == 0 && heap.stats().free_bytes == storage.size());
    assert(mnemosyne::runtime::register_resource({}) == mnemosyne::error::none);
}
