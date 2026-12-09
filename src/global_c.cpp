// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cerrno>
#include <cstdlib>
#include <mnemosyne/runtime.hpp>
extern "C"
{
    void* malloc(std::size_t n) noexcept
    {
        auto* p = mnemosyne::runtime::allocate(n);
        if (!p)
            errno = ENOMEM;
        return p;
    }
    void free(void* p) noexcept
    {
        if (!p)
            return;
        const auto saved = errno;
        if (mnemosyne::runtime::release(p) != mnemosyne::error::none)
            std::abort();
        errno = saved;
    }
    void* calloc(std::size_t n, std::size_t s) noexcept
    {
        auto* p = mnemosyne::runtime::callocate(n, s);
        if (!p)
            errno = ENOMEM;
        return p;
    }
    void* realloc(void* p, std::size_t n) noexcept
    {
        if (p && !n)
        {
            if (mnemosyne::runtime::release(p) != mnemosyne::error::none)
                std::abort();
            return nullptr;
        }
        auto* q = mnemosyne::runtime::reallocate(p, n);
        if (!q && n)
            errno = ENOMEM;
        return q;
    }
    void* aligned_alloc(std::size_t a, std::size_t n) noexcept
    {
        if (!mnemosyne::power_of_two(a) || n % a)
        {
            errno = EINVAL;
            return nullptr;
        }
        auto* p = mnemosyne::runtime::aligned_allocate(a, n);
        if (!p)
            errno = ENOMEM;
        return p;
    }
    int posix_memalign(void** p, std::size_t a, std::size_t n) noexcept
    {
        return mnemosyne::runtime::posix_allocate(p, a, n);
    }
}
