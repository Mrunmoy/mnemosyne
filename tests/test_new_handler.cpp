// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
namespace
{
void* reservation;
unsigned calls;
void recover()
{
    ++calls;
    ::operator delete(reservation);
    reservation = nullptr;
    std::set_new_handler(nullptr);
}
void throwing_handler()
{
    ++calls;
    throw 17;
}
} // namespace
int main()
{
    alignas(256) static std::array<std::byte, 65536> storage{};
    static mnemosyne::first_fit_heap<> heap(storage);
    using namespace mnemosyne;
    assert(runtime::register_resource(as_resource(heap)) == error::none);
    reservation = ::operator new(50000);
    std::set_new_handler(recover);
    auto* p = ::operator new(50000);
    assert(p && calls == 1 && !reservation);
    ::operator delete(p);
    std::set_new_handler(throwing_handler);
    assert(::operator new(100000, std::nothrow) == nullptr&& calls == 2);
    bool caught = false;
    try
    {
        auto* impossible = ::operator new(100000);
        *static_cast<volatile unsigned char*>(impossible) = 1;
        ::operator delete(impossible);
    }
    catch (int e)
    {
        caught = e == 17;
    }
    assert(caught && calls == 3);
    std::set_new_handler(nullptr);
    assert(heap.verify() == error::none && heap.stats().free_bytes == storage.size());
    assert(runtime::register_resource({}) == error::none);
}
