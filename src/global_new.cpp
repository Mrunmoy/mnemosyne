// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cstdlib>
#include <mnemosyne/runtime.hpp>
#include <new>
namespace
{
void* get(std::size_t size, std::size_t alignment)
{
    for (;;)
    {
        if (auto* p = mnemosyne::runtime::allocate(size, alignment))
            return p;
        auto handler = std::get_new_handler();
        if (!handler)
            throw std::bad_alloc{};
        handler();
    }
}
void put(void* p) noexcept
{
    if (!p)
        return;
    if (mnemosyne::runtime::release(p) != mnemosyne::error::none)
        std::abort();
}
} // namespace
void* operator new(std::size_t n)
{
    return get(n, alignof(std::max_align_t));
}
void* operator new[](std::size_t n)
{
    return get(n, alignof(std::max_align_t));
}
void* operator new(std::size_t n, std::align_val_t a)
{
    return get(n, static_cast<std::size_t>(a));
}
void* operator new[](std::size_t n, std::align_val_t a)
{
    return get(n, static_cast<std::size_t>(a));
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept
{
    try
    {
        return ::operator new(n);
    }
    catch (...)
    {
        return nullptr;
    }
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept
{
    try
    {
        return ::operator new[](n);
    }
    catch (...)
    {
        return nullptr;
    }
}
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept
{
    try
    {
        return ::operator new(n, a);
    }
    catch (...)
    {
        return nullptr;
    }
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept
{
    try
    {
        return ::operator new[](n, a);
    }
    catch (...)
    {
        return nullptr;
    }
}
void operator delete(void* p) noexcept
{
    put(p);
}
void operator delete[](void* p) noexcept
{
    put(p);
}
void operator delete(void* p, std::size_t) noexcept
{
    put(p);
}
void operator delete[](void* p, std::size_t) noexcept
{
    put(p);
}
void operator delete(void* p, std::align_val_t) noexcept
{
    put(p);
}
void operator delete[](void* p, std::align_val_t) noexcept
{
    put(p);
}
void operator delete(void* p, std::size_t, std::align_val_t) noexcept
{
    put(p);
}
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept
{
    put(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept
{
    put(p);
}
void operator delete[](void* p, const std::nothrow_t&) noexcept
{
    put(p);
}
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
    put(p);
}
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
    put(p);
}
