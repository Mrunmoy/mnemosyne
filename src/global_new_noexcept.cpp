// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <mnemosyne/failure_policy.hpp>
#include <mnemosyne/runtime.hpp>
#include <new>
namespace
{
void* attempt(std::size_t size, std::size_t alignment) noexcept
{
    for (;;)
    {
        if (auto* p = mnemosyne::runtime::allocate(size, alignment))
            return p;
        auto handler = std::get_new_handler();
        if (!handler)
            return nullptr;
        handler();
    }
}
void* required(std::size_t size, std::size_t alignment) noexcept
{
    if (auto* p = attempt(size, alignment))
        return p;
    mnemosyne::runtime::allocation_fatal(
        {mnemosyne::runtime::failure_reason::allocation_failure, size, alignment});
}
void release(void* p) noexcept
{
    if (!p)
        return;
    if (mnemosyne::runtime::release(p) != mnemosyne::error::none)
        mnemosyne::runtime::allocation_fatal(
            {mnemosyne::runtime::failure_reason::release_failure, 0, 0});
}
} // namespace
void* operator new(std::size_t n)
{
    return required(n, alignof(std::max_align_t));
}
void* operator new[](std::size_t n)
{
    return required(n, alignof(std::max_align_t));
}
void* operator new(std::size_t n, std::align_val_t a)
{
    return required(n, static_cast<std::size_t>(a));
}
void* operator new[](std::size_t n, std::align_val_t a)
{
    return required(n, static_cast<std::size_t>(a));
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept
{
    return attempt(n, alignof(std::max_align_t));
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept
{
    return attempt(n, alignof(std::max_align_t));
}
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept
{
    return attempt(n, static_cast<std::size_t>(a));
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept
{
    return attempt(n, static_cast<std::size_t>(a));
}
void operator delete(void* p) noexcept
{
    release(p);
}
void operator delete[](void* p) noexcept
{
    release(p);
}
void operator delete(void* p, std::size_t) noexcept
{
    release(p);
}
void operator delete[](void* p, std::size_t) noexcept
{
    release(p);
}
void operator delete(void* p, std::align_val_t) noexcept
{
    release(p);
}
void operator delete[](void* p, std::align_val_t) noexcept
{
    release(p);
}
void operator delete(void* p, std::size_t, std::align_val_t) noexcept
{
    release(p);
}
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept
{
    release(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept
{
    release(p);
}
void operator delete[](void* p, const std::nothrow_t&) noexcept
{
    release(p);
}
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
    release(p);
}
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
    release(p);
}
