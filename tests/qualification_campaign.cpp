// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
#include <string>
#include <vector>

namespace
{
using clock_type = std::chrono::steady_clock;
struct configuration
{
    std::string allocator = "tlsf", distribution = "mixed";
    std::size_t bytes = 65536, slots = 128, descriptors = 256;
    std::uint64_t seed = 1984, operations = 100000;
    double seconds = 0, report_seconds = 30;
    std::size_t verify_period = 128;
};
struct item
{
    std::byte* data{};
    std::size_t size{}, alignment{};
    std::uint64_t tag{};
};
struct latency
{
    std::array<std::uint64_t, 64> buckets{};
    std::uint64_t samples{}, maximum{}, total{};
    void add(std::uint64_t ns)
    {
        ++samples;
        total += ns;
        maximum = std::max(maximum, ns);
        std::size_t b = 0;
        auto n = ns;
        while (n > 1 && b < 63)
        {
            n >>= 1;
            ++b;
        }
        ++buckets[b];
    }
};
struct counts
{
    std::uint64_t decisions{}, allocations{}, releases{}, reallocations{}, failures{}, max_live{},
        live{};
    std::uint64_t free_below_request{}, fragmented_extent{}, fit_or_metadata_limit{};
    latency allocation_time{}, release_time{}, reallocation_time{};
    double worst_fragmentation{};
};
[[noreturn]] void fail(const char* reason, std::uint64_t decision)
{
    std::fprintf(stderr, "{\"unexpected_failure\":\"%s\",\"decision\":%llu}\n", reason,
                 static_cast<unsigned long long>(decision));
    std::abort();
}
void require(bool b, const char* reason, std::uint64_t decision)
{
    if (!b)
        fail(reason, decision);
}
unsigned char pattern(const item& a, std::size_t i)
{
    return static_cast<unsigned char>((a.tag ^ (i * 131u) ^ (i >> 8)) & 255u);
}
void check(const item& a, std::uint64_t step)
{
    if (a.data)
        for (std::size_t i = 0; i < a.size; ++i)
            require(std::to_integer<unsigned char>(a.data[i]) == pattern(a, i), "payload_integrity",
                    step);
}
void fill(const item& a)
{
    for (std::size_t i = 0; i < a.size; ++i)
        a.data[i] = std::byte{pattern(a, i)};
}
void print_latency(const char* name, const latency& l)
{
    std::printf(",\"%s\":{\"samples\":%llu,\"max_ns\":%llu,\"total_ns\":%llu,\"log2_ns_buckets\":[",
                name, static_cast<unsigned long long>(l.samples),
                static_cast<unsigned long long>(l.maximum),
                static_cast<unsigned long long>(l.total));
    for (std::size_t i = 0; i < l.buckets.size(); ++i)
        std::printf("%s%llu", i ? "," : "", static_cast<unsigned long long>(l.buckets[i]));
    std::printf("]}");
}
template <class Heap>
void campaign(Heap& heap, std::span<std::byte> memory, const configuration& cfg)
{
    counts c;
    std::vector<item> live(cfg.slots);
    std::uint64_t random = cfg.seed;
    auto next = [&]
    {
        random ^= random << 13;
        random ^= random >> 7;
        random ^= random << 17;
        return random;
    };
    auto start = clock_type::now();
    double next_report = cfg.report_seconds;
    const auto initial = heap.stats().free_bytes;
    auto audit = [&]
    {
        std::size_t requested = 0, n = 0;
        for (const auto& a : live)
            if (a.data)
            {
                check(a, c.decisions);
                requested += a.size;
                ++n;
            }
        require(heap.verify() == mnemosyne::error::none, "metadata_integrity", c.decisions);
        auto s = heap.stats();
        require(s.requested_bytes == requested && s.live_allocations == n, "shadow_accounting",
                c.decisions);
        require(s.allocated_bytes + s.free_bytes == s.capacity, "capacity_accounting", c.decisions);
        if (s.free_bytes)
            c.worst_fragmentation = std::max(
                c.worst_fragmentation, 1. - double(s.largest_free_block) / double(s.free_bytes));
    };
    auto interval = [&](const item& a)
    {
        const auto p = reinterpret_cast<std::uintptr_t>(a.data),
                   base = reinterpret_cast<std::uintptr_t>(memory.data());
        require(p >= base && p - base <= memory.size() && a.size <= memory.size() - (p - base),
                "region_bounds", c.decisions);
        require(p % a.alignment == 0, "alignment", c.decisions);
        for (const auto& other : live)
            if (&other != &a && other.data)
            {
                const auto q = reinterpret_cast<std::uintptr_t>(other.data);
                require(p + a.size <= q || q + other.size <= p, "live_overlap", c.decisions);
            }
    };
    auto report = [&](bool final)
    {
        const double elapsed = std::chrono::duration<double>(clock_type::now() - start).count();
        auto s = heap.stats();
        std::printf(
            "{\"final\":%s,\"allocator\":\"%s\",\"distribution\":\"%s\",\"seed\":%llu,\"heap_"
            "capacity\":%zu,\"elapsed_seconds\":%.6f,\"decisions\":%llu,\"allocations\":%llu,"
            "\"releases\":%llu,\"reallocations\":%llu,\"expected_failures\":%llu,\"live\":%llu,"
            "\"maximum_live\":%llu,\"requested_bytes\":%zu,\"allocated_bytes\":%zu,\"free_bytes\":%"
            "zu,\"largest_free_extent\":%zu,\"worst_sampled_external_fragmentation\":%.9f,"
            "\"external_control_bytes\":%zu,\"metadata_bytes_reported\":%zu,\"free_below_request\":"
            "%llu,\"fragmented_extent\":%llu,\"fit_or_metadata_limit\":%llu,\"unexpected_"
            "failures\":0,\"payload_violations\":0,\"metadata_violations\":0",
            final ? "true" : "false", cfg.allocator.c_str(), cfg.distribution.c_str(),
            static_cast<unsigned long long>(cfg.seed), s.capacity, elapsed,
            static_cast<unsigned long long>(c.decisions),
            static_cast<unsigned long long>(c.allocations),
            static_cast<unsigned long long>(c.releases),
            static_cast<unsigned long long>(c.reallocations),
            static_cast<unsigned long long>(c.failures), static_cast<unsigned long long>(c.live),
            static_cast<unsigned long long>(c.max_live), s.requested_bytes, s.allocated_bytes,
            s.free_bytes, s.largest_free_block, c.worst_fragmentation, sizeof(heap),
            s.metadata_bytes, static_cast<unsigned long long>(c.free_below_request),
            static_cast<unsigned long long>(c.fragmented_extent),
            static_cast<unsigned long long>(c.fit_or_metadata_limit));
        print_latency("allocate_latency", c.allocation_time);
        print_latency("release_latency", c.release_time);
        print_latency("reallocate_latency", c.reallocation_time);
        std::printf("}\n");
        std::fflush(stdout);
    };
    auto failure = [&](std::size_t requested, mnemosyne::error status)
    {
        require(status == mnemosyne::error::exhausted, "unexpected_allocator_error", c.decisions);
        ++c.failures;
        auto s = heap.stats();
        if (s.free_bytes < requested)
            ++c.free_below_request;
        else if (s.largest_free_block < requested)
            ++c.fragmented_extent;
        else
            ++c.fit_or_metadata_limit;
        audit();
    };
    // The first eight successful slots stay live for the whole campaign.
    const auto retained = std::min<std::size_t>(8, cfg.slots / 4);
    for (std::uint64_t step = 0;; ++step)
    {
        if (cfg.seconds > 0)
        {
            if (step % 1024 == 0 &&
                std::chrono::duration<double>(clock_type::now() - start).count() >= cfg.seconds)
                break;
        }
        else if (step >= cfg.operations)
            break;
        auto index = static_cast<std::size_t>(next() % cfg.slots);
        if (index < retained && live[index].data)
            index = retained + static_cast<std::size_t>(next() % (cfg.slots - retained));
        auto& a = live[index];
        auto size = std::size_t{1} + next() % 2048;
        if (cfg.distribution == "boundary")
        {
            auto shift = next() % 14;
            auto boundary = std::size_t{1} << shift;
            size = boundary + (next() % 3);
            if (next() % 2 && size > 1)
                --size;
        }
        else if (cfg.distribution == "bimodal")
            size = next() % 2 ? 1 + next() % 32 : 1024 + next() % 8192;
        else if (step % 127 == 0)
            size = cfg.bytes - (next() % std::min<std::size_t>(cfg.bytes, 512));
        const auto alignment = std::size_t{1} << (next() % 9);
        ++c.decisions;
        if (!a.data)
        {
            auto begin = clock_type::now();
            auto result = heap.allocate(size, alignment);
            auto end = clock_type::now();
            c.allocation_time.add(static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count()));
            if (result)
            {
                require(result.value.size == size, "requested_size", step);
                a = {result.value.data, size, alignment, next()};
                interval(a);
                fill(a);
                ++c.allocations;
                ++c.live;
                c.max_live = std::max(c.max_live, c.live);
            }
            else
                failure(size, result.status);
        }
        else
        {
            check(a, step);
            if (next() % 3 == 0)
            {
                auto begin = clock_type::now();
                auto result = [&]
                {
                    if constexpr (requires { heap.reallocate(a.data, size, a.alignment); })
                        return heap.reallocate(a.data, size, a.alignment);
                    else
                        return heap.reallocate(a.data, size);
                }();
                auto end = clock_type::now();
                c.reallocation_time.add(static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count()));
                if (result)
                {
                    item replacement{result.value.data, size, a.alignment, a.tag};
                    for (std::size_t i = 0; i < std::min(a.size, size); ++i)
                        require(std::to_integer<unsigned char>(replacement.data[i]) ==
                                    pattern(a, i),
                                "reallocation_preservation", step);
                    a = replacement;
                    interval(a);
                    fill(a);
                    ++c.reallocations;
                }
                else
                {
                    failure(size, result.status);
                    check(a, step);
                }
            }
            else
            {
                auto begin = clock_type::now();
                auto status = heap.release(a.data);
                auto end = clock_type::now();
                require(status == mnemosyne::error::none, "release", step);
                c.release_time.add(static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count()));
                a = {};
                ++c.releases;
                --c.live;
            }
        }
        if (step % cfg.verify_period == 0)
            audit();
        if (step % 1024 == 0 &&
            std::chrono::duration<double>(clock_type::now() - start).count() >= next_report)
        {
            audit();
            report(false);
            next_report += cfg.report_seconds;
        }
    }
    audit();
    for (auto& a : live)
        if (a.data)
        {
            check(a, c.decisions);
            require(heap.release(a.data) == mnemosyne::error::none, "final_release", c.decisions);
            a = {};
            ++c.releases;
            --c.live;
        }
    audit();
    require(heap.stats().free_bytes == initial, "final_recovery", c.decisions);
    require(c.allocations == c.releases, "allocation_release_balance", c.decisions);
    report(true);
}
} // namespace
std::uint64_t number(const std::string& value)
{
    if (value.empty() || value.front() < '0' || value.front() > '9')
        std::exit(2);
    char* end = nullptr;
    errno = 0;
    auto n = std::strtoull(value.c_str(), &end, 10);
    if (errno || !end || *end)
        std::exit(2);
    return n;
}
double real_number(const std::string& value)
{
    char* end = nullptr;
    errno = 0;
    auto n = std::strtod(value.c_str(), &end);
    if (errno || !end || end == value.c_str() || *end || !std::isfinite(n))
        std::exit(2);
    return n;
}
int main(int argc, char** argv)
{
    configuration cfg;
    for (int i = 1; i < argc; i += 2)
    {
        if (i + 1 == argc)
            return 2;
        std::string option = argv[i], value = argv[i + 1];
        if (option == "--allocator")
            cfg.allocator = value;
        else if (option == "--distribution")
            cfg.distribution = value;
        else if (option == "--bytes")
            cfg.bytes = number(value);
        else if (option == "--slots")
            cfg.slots = number(value);
        else if (option == "--seed")
            cfg.seed = number(value);
        else if (option == "--operations")
            cfg.operations = number(value);
        else if (option == "--seconds")
            cfg.seconds = real_number(value);
        else if (option == "--report-seconds")
            cfg.report_seconds = real_number(value);
        else if (option == "--verify-period")
            cfg.verify_period = number(value);
        else if (option == "--descriptors")
            cfg.descriptors = number(value);
        else
            return 2;
    }
    if (cfg.bytes < 512 || cfg.bytes > 1024u * 1024u * 1024u || cfg.slots < 4 ||
        cfg.slots > 65536 || !cfg.seed || !cfg.verify_period || cfg.seconds < 0 ||
        cfg.report_seconds <= 0 || (cfg.seconds == 0 && cfg.operations == 0))
        return 2;
    if (cfg.distribution != "mixed" && cfg.distribution != "boundary" &&
        cfg.distribution != "bimodal")
        return 2;
    std::vector<std::byte> backing(cfg.bytes + 4096);
    auto address = reinterpret_cast<std::uintptr_t>(backing.data());
    auto aligned = (address + 4095) & ~std::uintptr_t{4095};
    std::span<std::byte> memory{reinterpret_cast<std::byte*>(aligned), cfg.bytes};
    if (cfg.allocator == "external")
    {
        auto run = [&]<std::size_t N>()
        {
            auto heap = std::make_unique<mnemosyne::first_fit_heap<N>>(memory);
            campaign(*heap, memory, cfg);
        };
        if (cfg.descriptors == 64)
            run.template operator()<64>();
        else if (cfg.descriptors == 256)
            run.template operator()<256>();
        else if (cfg.descriptors == 4096)
            run.template operator()<4096>();
        else
            return 2;
    }
    else if (cfg.allocator == "compact")
    {
        auto heap = std::make_unique<mnemosyne::compact_heap>();
        require(heap->initialize(memory) == mnemosyne::error::none, "initialize", 0);
        campaign(*heap, memory, cfg);
    }
    else if (cfg.allocator == "tlsf_configured")
    {
        auto run = [&]<std::size_t Maximum>()
        {
            auto heap = std::make_unique<mnemosyne::tlsf_bounded<false, Maximum, 4>>();
            require(heap->initialize(memory) == mnemosyne::error::none, "initialize", 0);
            campaign(*heap, memory, cfg);
        };
        if (cfg.bytes <= 4096)
            run.template operator()<4096>();
        else if (cfg.bytes <= 8192)
            run.template operator()<8192>();
        else if (cfg.bytes <= 16384)
            run.template operator()<16384>();
        else if (cfg.bytes <= 32768)
            run.template operator()<32768>();
        else if (cfg.bytes <= 65536)
            run.template operator()<65536>();
        else if (cfg.bytes <= 131072)
            run.template operator()<131072>();
        else if (cfg.bytes <= 262144)
            run.template operator()<262144>();
        else if (cfg.bytes <= 524288)
            run.template operator()<524288>();
        else if (cfg.bytes <= 1048576)
            run.template operator()<1048576>();
        else
            return 2;
    }
    else if (cfg.allocator == "tlsf" || cfg.allocator == "tlsf_checked")
    {
        auto run = [&]<bool Checked>()
        {
            auto heap = std::make_unique<mnemosyne::tlsf_bounded<Checked>>();
            require(heap->initialize(memory) == mnemosyne::error::none, "initialize", 0);
            campaign(*heap, memory, cfg);
        };
        if (cfg.allocator == "tlsf")
            run.template operator()<false>();
        else
            run.template operator()<true>();
    }
    else
        return 2;
}
