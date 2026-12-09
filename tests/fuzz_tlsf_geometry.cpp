// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <mnemosyne/tlsf_bounded.hpp>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}
struct live
{
    std::byte* pointer{};
    std::size_t size{}, alignment{1};
    unsigned char tag{};
};
unsigned char pattern(const live& a, std::size_t i)
{
    return static_cast<unsigned char>((i * 131u) ^ a.tag ^ (i >> 8));
}
void verify_payload(const live& a, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
        require(std::to_integer<unsigned char>(a.pointer[i]) == pattern(a, i));
}
void fill(const live& a)
{
    for (std::size_t i = 0; i < a.size; ++i)
        a.pointer[i] = std::byte{pattern(a, i)};
}
} // namespace
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    alignas(256) std::array<std::byte, 2048> memory;
    mnemosyne::tlsf_bounded<true, 2048, 4, 16> heap;
    require(heap.initialize(memory) == mnemosyne::error::none);
    std::array<live, 16> objects{};
    for (std::size_t cursor = 0; cursor + 4 <= size; cursor += 4)
    {
        auto& a = objects[data[cursor + 1] % objects.size()];
        const auto command = data[cursor] % 8;
        std::size_t requested =
            (static_cast<std::size_t>(data[cursor + 2]) << 3) | (data[cursor + 3] & 7);
        std::size_t alignment = std::size_t{1} << ((data[cursor + 3] >> 3) % 10);
        if (data[cursor + 2] == 255)
            requested = std::numeric_limits<std::size_t>::max();
        if (command <= 2 && !a.pointer)
        {
            auto p = command == 2 ? heap.callocate(requested, 2, alignment)
                                  : heap.allocate(requested, alignment);
            if (p)
            {
                const auto expected = command == 2 ? requested * 2 : requested;
                require(p.value.size == expected);
                a = {p.value.data, expected, alignment, static_cast<unsigned char>(cursor)};
                if (command == 2)
                    for (std::size_t i = 0; i < expected; ++i)
                        require(a.pointer[i] == std::byte{});
                fill(a);
            }
        }
        else if (command == 3 && a.pointer)
        {
            require(heap.release(a.pointer) == mnemosyne::error::none);
            a = {};
        }
        else if (command == 4 && a.pointer)
        {
            auto replacement = heap.reallocate(a.pointer, requested, a.alignment);
            if (replacement)
            {
                if (!requested)
                {
                    require(!replacement.value.data);
                    a = {};
                }
                else
                {
                    live next{replacement.value.data, requested, a.alignment, a.tag};
                    verify_payload(next, requested < a.size ? requested : a.size);
                    a = next;
                    fill(a);
                }
            }
        }
        else if (command == 5 && a.pointer && a.size > 1)
        {
            require(heap.release(a.pointer + 1) == mnemosyne::error::invalid_pointer);
            require(heap.reallocate(a.pointer + 1, 8).status == mnemosyne::error::invalid_pointer);
        }
        else if (command == 6)
        {
            require(!heap.allocate(requested, 3));
        }
        else if (command == 7)
        {
            require(heap.release(nullptr) == mnemosyne::error::none);
            require(!heap.callocate(std::numeric_limits<std::size_t>::max(), 2));
        }
        std::size_t bytes = 0, count = 0;
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            const auto& x = objects[i];
            if (!x.pointer)
                continue;
            const auto address = reinterpret_cast<std::uintptr_t>(x.pointer);
            const auto base = reinterpret_cast<std::uintptr_t>(memory.data());
            require(address >= base && address - base < memory.size());
            require(x.size <= memory.size() - (address - base));
            require(address % x.alignment == 0);
            for (std::size_t j = 0; j < i; ++j)
            {
                const auto& y = objects[j];
                if (!y.pointer)
                    continue;
                auto other = reinterpret_cast<std::uintptr_t>(y.pointer);
                require(address + x.size <= other || other + y.size <= address);
            }
            verify_payload(x, x.size);
            bytes += x.size;
            ++count;
        }
        auto stats = heap.stats();
        require(stats.requested_bytes == bytes && stats.live_allocations == count);
        require(stats.allocated_bytes + stats.free_bytes == memory.size());
        require(heap.verify() == mnemosyne::error::none);
    }
    for (const auto& a : objects)
        if (a.pointer)
            require(heap.release(a.pointer) == mnemosyne::error::none);
    require(heap.stats().free_bytes == memory.size());
    require(heap.verify() == mnemosyne::error::none);
    auto full = heap.allocate(memory.size() / 2, 1);
    require(static_cast<bool>(full));
    require(heap.release(full.value.data) == mnemosyne::error::none);
    return 0;
}
