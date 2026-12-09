// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <mnemosyne/adapters_noexcept.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
#include <vector>
namespace
{
void fatal(mnemosyne::runtime::failure_info info) noexcept
{
    if (info.reason == mnemosyne::runtime::failure_reason::allocation_failure &&
        info.size == 1000000)
        std::_Exit(73);
    std::_Exit(74);
}
void* reservation;
unsigned handler_calls;
void recovery_handler()
{
    ++handler_calls;
    ::operator delete(reservation);
    reservation = nullptr;
    std::set_new_handler(nullptr);
}
struct alignas(256) item
{
    unsigned value = 42;
};
} // namespace
int main(int argc, char** argv)
{
    alignas(256) static std::array<std::byte, 65536> bytes{};
    static mnemosyne::first_fit_heap<256> heap(bytes);
    using namespace mnemosyne;
    runtime::set_failure_handler(fatal);
    assert(runtime::register_resource(as_resource(heap)) == error::none);
    if (argc > 1 && std::strcmp(argv[1], "returning") == 0)
        runtime::set_failure_handler([](runtime::failure_info) noexcept {});
    if (argc > 1)
    {
        auto* p = ::operator new(1000000);
        *static_cast<volatile unsigned char*>(p) = 1;
        return 99;
    }
    {
        auto* a = new item[3];
        assert(reinterpret_cast<std::uintptr_t>(a) % 256 == 0 && a[2].value == 42);
        delete[] a;
        auto* p = ::operator new(0);
        assert(p);
        ::operator delete(p);
        assert(::operator new(1000000, std::nothrow) == nullptr);
        assert(::operator new[](1000000, std::align_val_t{256}, std::nothrow) == nullptr);
        std::vector<int> v;
        v.assign(100, 17);
        assert(v[99] == 17);
        std::list<int> list;
        list.push_back(23);
        assert(list.front() == 23);
        noexcept_memory_resource mr(as_resource(heap));
        std::pmr::vector<item> pv(&mr);
        pv.resize(4);
        assert(reinterpret_cast<std::uintptr_t>(pv.data()) % 256 == 0);
        std::vector<int, noexcept_allocator<int>> dedicated{
            noexcept_allocator<int>{as_resource(heap)}};
        dedicated.assign(50, 29);
        assert(dedicated[49] == 29);
    }
    assert(heap.stats().live_allocations == 0);
    reservation = ::operator new(50000);
    std::set_new_handler(recovery_handler);
    auto* retried = ::operator new(50000);
    assert(retried && handler_calls == 1 && reservation == nullptr);
    ::operator delete(retried);
    assert(heap.verify() == error::none && heap.stats().free_bytes == bytes.size());
    assert(runtime::register_resource({}) == error::none);
}
