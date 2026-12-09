// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
// Select the public backend at compile time; each choice is an independent executable.
int main()
{
    alignas(256) std::array<std::byte, 8192> memory{};
#if defined(EXAMPLE_EXTERNAL)
    mnemosyne::first_fit_heap<64> heap(memory);
#elif defined(EXAMPLE_COMPACT)
    mnemosyne::compact_heap heap;
    example::check(heap.initialize(memory), "initialize compact heap");
#else
    mnemosyne::tlsf_bounded<true, 8192, 4> heap;
    example::check(heap.initialize(memory), "initialize checked configured TLSF");
#endif
    mnemosyne::result<mnemosyne::allocation> block = heap.allocate(123, 256);
    example::check(block, "aligned allocation");
    example::check(reinterpret_cast<std::uintptr_t>(block.value.data) % 256 == 0, "alignment");
    block.value.data[0] = std::byte{42};
    mnemosyne::result<mnemosyne::allocation> failed = heap.allocate(memory.size() + 1);
    example::check(!failed, "expected bounded exhaustion");
    example::check(block.value.data[0] == std::byte{42}, "preserve live data");
    example::check(heap.release(block.value.data), "release");
    example::check(heap.verify(), "metadata verification");
    example::check(heap.stats().free_bytes == memory.size(), "full recovery");
    return example::passed("heap");
}
