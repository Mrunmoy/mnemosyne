// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
#include <vector>
struct alignas(256) item
{
    int value{17};
};
struct throwing
{
    throwing()
    {
        throw 42;
    }
};
int main()
{
    static std::array<std::byte, 65536> storage;
    static mnemosyne::first_fit_heap<> heap(storage);
    assert(mnemosyne::runtime::register_resource(mnemosyne::as_resource(heap)) ==
           mnemosyne::error::none);
    {
        auto* object = new item;
        assert(object->value == 17);
        assert(reinterpret_cast<std::uintptr_t>(object) % 256 == 0);
        delete object;
        auto* array = new item[4];
        delete[] array;
        std::vector<int> v;
        v.reserve(256);
        assert(heap.stats().live_allocations == 1);
        auto address = reinterpret_cast<std::uintptr_t>(v.data());
        assert(address >= reinterpret_cast<std::uintptr_t>(storage.data()) &&
               address < reinterpret_cast<std::uintptr_t>(storage.data() + storage.size()));
        mnemosyne::memory_resource mr(mnemosyne::as_resource(heap));
        std::pmr::vector<int> p(&mr);
        p.reserve(256);
        try
        {
            auto* t = new throwing;
            delete t;
            assert(false);
        }
        catch (int code)
        {
            assert(code == 42);
        }
        assert(::operator new(100000, std::nothrow) == nullptr);
        bool failed = false;
        try
        {
            auto* q = ::operator new(100000);
            ::operator delete(q);
        }
        catch (const std::bad_alloc&)
        {
            failed = true;
        }
        assert(failed);
    }
    assert(heap.stats().live_allocations == 0 && heap.stats().free_bytes == storage.size());
    assert(mnemosyne::runtime::register_resource({}) == mnemosyne::error::none);
}
