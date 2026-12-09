// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <pthread.h>
inline constexpr std::size_t budget = 65536;
inline constexpr std::size_t aligned(std::size_t n)
{
    return (n + 15) & ~std::size_t(15);
}
inline auto now()
{
    return std::chrono::steady_clock::now();
}
struct samples
{
    std::array<std::uint64_t, 100000> values{};
    std::size_t n{};
    void add(std::chrono::steady_clock::time_point start)
    {
        values[n++] = std::chrono::duration_cast<std::chrono::nanoseconds>(now() - start).count();
    }
    void print(const char* label)
    {
        std::sort(values.begin(), values.begin() + n);
        std::printf(",%s_count=%zu,%s_p50=%llu,%s_p95=%llu,%s_p99=%llu,%s_max=%llu", label, n,
                    label, (unsigned long long)(n ? values[n / 2] : 0), label,
                    (unsigned long long)(n ? values[n * 95 / 100] : 0), label,
                    (unsigned long long)(n ? values[n * 99 / 100] : 0), label,
                    (unsigned long long)(n ? values[n - 1] : 0));
    }
};
struct slot
{
    void* p{};
    std::size_t size{};
    unsigned char value{};
    bool scheduled{};
};
inline void environment()
{
    int policy = 0;
    sched_param param{};
    assert(pthread_getschedparam(pthread_self(), &policy, &param) == 0);
    std::printf("host_thread_policy=%d priority=%d sizeof(void*)=%zu\n", policy,
                param.sched_priority, sizeof(void*));
    static samples clock;
    for (unsigned i = 0; i < 10000; ++i)
    {
        auto start = now();
        clock.add(start);
    }
    clock.print("clock_pair_ns");
    std::puts("");
}
static samples success, failure, releases;
static std::array<slot, 256> slots;
static std::array<void*, 4096> probe;
template <class H>
std::size_t capacity(H& h)
{
    std::size_t n = 0;
    while (n < probe.size())
    {
        auto p = h.allocate(16);
        if (!p)
            break;
        probe[n++] = p;
    }
    assert(n < probe.size());
    for (std::size_t i = n; i > 0; --i)
        h.release(probe[i - 1]);
    return n;
}
template <class H>
std::size_t largest(H& h)
{
    std::size_t lo = 0, hi = budget;
    while (lo < hi)
    {
        auto mid = (lo + hi + 1) / 2;
        auto p = h.allocate(mid);
        if (p)
        {
            h.release(p);
            lo = mid;
        }
        else
            hi = mid - 1;
    }
    return lo;
}
inline void validate(const slot& s)
{
    if (s.p)
        for (std::size_t j = 0; j < s.size; ++j)
            assert(static_cast<unsigned char*>(s.p)[j] == s.value);
}
template <class H>
void benchmark(H& h, const char* name, std::size_t control, const char* workload, bool mixed)
{
    success.n = failure.n = releases.n = 0;
    slots = {};
    auto largest_before = largest(h);
    auto before = capacity(h);
    // Normalize deferred coalescing left by the capacity probe before timing.
    assert(largest(h) == largest_before);
    std::uint32_t rng = 0x12345678;
    for (unsigned i = 0; i < 100000; ++i)
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        auto& s = slots[rng % slots.size()];
        if (s.scheduled)
        {
            validate(s);
            if (s.p)
            {
                auto start = now();
                h.release(s.p);
                releases.add(start);
            }
            s = {};
        }
        else
        {
            s.scheduled = true;
            s.size = mixed ? 1 + (rng >> 8) % 4096 : 8 + (rng >> 8) % 121;
            s.value = static_cast<unsigned char>(i);
            auto start = now();
            s.p = h.allocate(s.size);
            if (s.p)
                success.add(start);
            else
                failure.add(start);
            if (s.p)
            {
                assert(reinterpret_cast<std::uintptr_t>(s.p) % 8 == 0);
                std::memset(s.p, s.value, s.size);
            }
        }
    }
    for (auto& s : slots)
    {
        validate(s);
        if (s.p)
            h.release(s.p);
        s = {};
    }
    auto after = capacity(h);
    auto largest_after = largest(h);
    assert(largest_before == largest_after);
    auto normalized = capacity(h);
    assert(before == normalized);
    h.verify();
    std::printf("allocator=%s,workload=%s,reserved=%zu,control_reserved=%zu,backing=%zu,"
                "capacity16_before=%zu,capacity16_after=%zu,capacity16_after_coalescing=%"
                "zu,largest_before=%zu,largest_after=%zu",
                name, workload, budget, control, budget - control, before, after, normalized,
                largest_before, largest_after);
    success.print("allocate_ok_ns");
    failure.print("allocate_fail_ns");
    releases.print("release_ns");
    std::puts("");
    std::fflush(stdout);
}
