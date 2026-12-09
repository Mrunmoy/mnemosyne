// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <limits>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <vector>

namespace
{
struct fallible_resource
{
    mnemosyne::first_fit_heap<32> heap;
    void* protected_pointer{};
    explicit fallible_resource(std::span<std::byte> memory)
        : heap(memory)
    {
    }
    mnemosyne::result<mnemosyne::allocation> allocate(std::size_t n, std::size_t a) noexcept
    {
        return heap.allocate(n, a);
    }
    mnemosyne::error release(void* p) noexcept
    {
        return p == protected_pointer ? mnemosyne::error::busy : heap.release(p);
    }
};
} // namespace
int main()
{
    using namespace mnemosyne;
    alignas(256) std::array<std::byte, 4096> memory{}, second{};
    first_fit_heap<2> limited(memory);
    auto a = limited.allocate(1, 1);
    auto b = limited.allocate(1, 256);
    assert(a && b);
    assert(limited.stats().allocated_bytes == memory.size());
    assert(limited.stats().requested_bytes == 2);
    auto grown = limited.reallocate(b.value.data, 16);
    assert(grown);
    assert(grown.value.data == b.value.data);
    assert(limited.release(a.value.data) == error::none);
    assert(limited.release(grown.value.data) == error::none);
    assert(limited.verify() == error::none);
    auto whole = limited.allocate(memory.size(), 1);
    assert(whole);
    assert(limited.release(whole.value.data) == error::none);
    first_fit_heap<> h1(memory), h2(second);
    auto r1 = as_resource(h1), r2 = as_resource(h2);
    {
        using alloc = allocator<int>;
        std::vector<int, alloc> x{alloc(r1)}, y{alloc(r2)};
        x.assign(24, 17);
        y.assign(8, 9);
        y = std::move(x);
        assert(y[23] == 17 && y.get_allocator() == alloc(r1));
        assert(h2.stats().live_allocations == 0);
        bool caught = false;
        try
        {
            (void)alloc(r1).allocate(std::numeric_limits<std::size_t>::max());
        }
        catch (const std::bad_array_new_length&)
        {
            caught = true;
        }
        assert(caught);
    }
    assert(h1.stats().live_allocations == 0);
    fallible_resource fallible(memory);
    assert(runtime::register_resource(as_resource(fallible)) == error::none);
    auto* original = runtime::allocate(32);
    assert(original);
    static_cast<std::byte*>(original)[0] = std::byte{0xa5};
    fallible.protected_pointer = original;
    // Backend ownership refusal must not be hidden by a successful realloc return.
    assert(runtime::reallocate(original, 64) == nullptr);
    assert(runtime::live_allocations() == 1);
    assert(static_cast<std::byte*>(original)[0] == std::byte{0xa5});
    fallible.protected_pointer = nullptr;
    assert(runtime::release(original) == error::none);
    assert(runtime::register_resource({}) == error::none);
    assert(fallible.heap.stats().free_bytes == memory.size());
}
