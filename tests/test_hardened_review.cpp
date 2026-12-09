// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <mnemosyne/hardened.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
using namespace mnemosyne;
struct refusing_backend
{
    first_fit_heap<32>& heap;
    bool reject_next_release{};
    result<allocation> allocate(std::size_t size, std::size_t alignment) noexcept
    {
        return heap.allocate(size, alignment);
    }
    error release(void* pointer) noexcept
    {
        if (reject_next_release)
        {
            reject_next_release = false;
            return error::busy;
        }
        return heap.release(pointer);
    }
};
int main()
{
    alignas(64) std::array<std::byte, 1024> storage{};
    first_fit_heap<32> heap(storage);
    refusing_backend backend{heap};
    hardened_resource<8> hardened(as_resource(backend));
    assert(runtime::register_resource(as_resource(hardened)) == error::none);
    auto* original = static_cast<unsigned char*>(runtime::allocate(8));
    assert(original);
    for (unsigned i = 0; i < 8; ++i)
        original[i] = static_cast<unsigned char>(42 + i);
    backend.reject_next_release = true;
    assert(runtime::reallocate(original, 16) == nullptr);
    for (unsigned i = 0; i < 8; ++i)
        assert(original[i] == 42 + i);
    assert(runtime::live_allocations() == 1 && heap.stats().live_allocations == 1);
    assert(hardened.verify() == error::none && heap.verify() == error::none);
    assert(runtime::release(original) == error::none);
    assert(runtime::live_allocations() == 0 && heap.stats().free_bytes == storage.size());
    assert(runtime::register_resource({}) == error::none);
    std::puts("hardened runtime review: failed realloc preserves original payload and ownership");
}
