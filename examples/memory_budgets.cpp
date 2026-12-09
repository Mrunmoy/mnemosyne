// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
int main()
{
    alignas(64) std::array<std::byte, 4096> small_region{};
    alignas(64) std::array<std::byte, 65536> large_region{};
    mnemosyne::compact_heap small;
    mnemosyne::tlsf_bounded<false, 65536, 4> large;
    example::check(small.initialize(small_region), "small-region compact policy");
    example::check(large.initialize(large_region), "larger-region configured TLSF policy");
    mnemosyne::result<mnemosyne::allocation> a = small.allocate(64), b = large.allocate(8192);
    example::check(a, "small budget allocation");
    example::check(b, "large budget allocation");
    std::printf("region/control bytes: compact=%zu/%zu TLSF=%zu/%zu\n", small_region.size(),
                sizeof(small), large_region.size(), sizeof(large));
    example::check(small.release(a.value.data), "small recovery");
    example::check(large.release(b.value.data), "large recovery");
    return example::passed("memory_budgets");
}
