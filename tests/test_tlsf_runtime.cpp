// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdlib>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/runtime.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
#include <vector>
int main()
{
    alignas(256) static std::array<std::byte, 65536> storage{};
    static mnemosyne::tlsf_bounded<> heap;
    assert(heap.initialize(storage) == mnemosyne::error::none);
    assert(mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)) ==
           mnemosyne::error::none);
    auto inside = [](void* p)
    {
        auto a = reinterpret_cast<std::uintptr_t>(p),
             b = reinterpret_cast<std::uintptr_t>(storage.data());
        return a >= b && a - b < storage.size();
    };
    {
        auto* raw = std::malloc(1024);
        assert(raw && inside(raw));
        std::free(raw);
        auto* object = new int(42);
        assert(inside(object) && *object == 42);
        delete object;
        std::vector<int> samples;
        samples.reserve(256);
        assert(inside(samples.data()));
        mnemosyne::memory_resource resource(mnemosyne::as_resource(heap));
        std::pmr::vector<int> bounded(&resource);
        bounded.reserve(256);
        assert(inside(bounded.data()));
        assert(::operator new(65537, std::nothrow) == nullptr);
    }
    assert(heap.verify() == mnemosyne::error::none && heap.stats().free_bytes == storage.size());
    assert(mnemosyne::runtime::register_resource({}) == mnemosyne::error::none);
}
