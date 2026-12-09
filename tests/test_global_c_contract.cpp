// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cassert>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/runtime.hpp>
namespace
{
struct errno_backend
{
    mnemosyne::first_fit_heap<> heap;
    bool refuse{};
    explicit errno_backend(std::span<std::byte> bytes)
        : heap(bytes)
    {
    }
    mnemosyne::result<mnemosyne::allocation> allocate(std::size_t n, std::size_t a) noexcept
    {
        return heap.allocate(n, a);
    }
    mnemosyne::error release(void* p) noexcept
    {
        if (refuse)
            return mnemosyne::error::busy;
        auto e = heap.release(p);
        errno = ERANGE;
        return e;
    }
};
} // namespace
int main()
{
    alignas(256) static std::array<std::byte, 32768> bytes{};
    static errno_backend backend(bytes);
    using namespace mnemosyne;
    assert(runtime::register_resource(as_resource(backend)) == error::none);
    for (auto size : {std::size_t{0}, std::size_t{1}, std::size_t{16}})
    {
        auto* p = std::malloc(size);
        assert(p);
        errno = EDOM;
        std::free(p);
        assert(errno == EDOM);
    }
    errno = EDOM;
    std::free(nullptr);
    assert(errno == EDOM);
    volatile std::size_t maximum = SIZE_MAX;
    errno = 0;
    assert(!std::calloc(maximum, 2) && errno == ENOMEM);
    errno = 0;
    assert(!std::malloc(maximum) && errno == ENOMEM);
    volatile std::size_t invalid_alignment = 3;
    errno = 0;
    assert(!std::aligned_alloc(invalid_alignment, 64) && errno == EINVAL);
    errno = 0;
    assert(!std::aligned_alloc(64, 65) && errno == EINVAL);
    auto* zero = std::calloc(0, 32);
    assert(zero);
    std::free(zero);
    auto* p = std::realloc(nullptr, 128);
    assert(p);
    std::memset(p, 0x6a, 128);
    auto live = runtime::live_allocations();
    assert(!std::realloc(p, maximum) && runtime::live_allocations() == live);
    for (unsigned i = 0; i < 128; ++i)
        assert(static_cast<unsigned char*>(p)[i] == 0x6a);
    assert(std::realloc(p, 0) == nullptr && runtime::live_allocations() == 0);
    auto* aligned = std::aligned_alloc(256, 512);
    assert(aligned && reinterpret_cast<std::uintptr_t>(aligned) % 256 == 0);
    std::free(aligned);
    void* output = reinterpret_cast<void*>(std::uintptr_t{1});
    errno = EDOM;
    assert(::posix_memalign(&output, 3, 10) == EINVAL && errno == EDOM &&
           output == reinterpret_cast<void*>(std::uintptr_t{1}));
    assert(::posix_memalign(&output, 256, 512) == 0 && output);
    std::free(output);
    assert(backend.heap.verify() == error::none && backend.heap.stats().free_bytes == bytes.size());
    rlimit limit{0, 0};
    assert(setrlimit(RLIMIT_CORE, &limit) == 0);
    for (bool resize : {false, true})
    {
        auto child = fork();
        assert(child >= 0);
        if (child == 0)
        {
            auto* refused = std::malloc(16);
            assert(refused);
            backend.refuse = true;
            if (resize)
            {
                auto* result = std::realloc(refused, 0);
                (void)result;
            }
            else
                std::free(refused);
            _exit(99);
        }
        int status{};
        assert(waitpid(child, &status, 0) == child);
        assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    assert(runtime::register_resource({}) == error::none);
}
