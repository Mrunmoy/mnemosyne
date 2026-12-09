// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
namespace
{
using heap_type = mnemosyne::first_fit_heap<128>;
alignas(256) std::array<std::byte, 65536> memory;
alignas(heap_type) std::byte control[sizeof(heap_type)];
heap_type* heap;
unsigned created{}, destroyed{};
__attribute__((constructor(101))) void begin()
{
    heap = ::new (control) heap_type(memory);
    assert(mnemosyne::runtime::register_resource(mnemosyne::as_resource(*heap)) ==
           mnemosyne::error::none);
}
__attribute__((destructor(101))) void end()
{
    assert(created == 2 && destroyed == 2);
    assert(mnemosyne::runtime::live_allocations() == 0);
    assert(heap->verify() == mnemosyne::error::none && heap->stats().free_bytes == memory.size());
    assert(mnemosyne::runtime::register_resource({}) == mnemosyne::error::none);
    heap->~heap_type();
}
} // namespace
extern "C" void note_creation()
{
    ++created;
}
extern "C" void note_destruction()
{
    ++destroyed;
}
int main()
{
    assert(created == 2 && destroyed == 0);
    assert(mnemosyne::runtime::live_allocations() == 2);
    assert(mnemosyne::runtime::register_resource({}) == mnemosyne::error::busy);
}
