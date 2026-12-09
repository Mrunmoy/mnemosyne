// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/buddy.hpp>
#include <mnemosyne/page.hpp>
int main()
{
    std::array<std::uint64_t, 1> bitmap{};
    std::array<mnemosyne::page_record, 16> records{};
    mnemosyne::page_allocator pages;
    example::check(pages.initialize(0x100000000ULL, 4096, 16, bitmap, records),
                   "numeric physical range");
    example::check(pages.reserve(0x100000000ULL, 1), "reserved page");
    mnemosyne::result<mnemosyne::page_allocation> run = pages.allocate(3, 4);
    example::check(run, "aligned contiguous run");
    // Physical addresses are identifiers, never CPU pointers in this example.
    example::check(pages.release(run.value), "release run");
    std::array<mnemosyne::buddy_node, 31> nodes{};
    mnemosyne::buddy_allocator buddy;
    example::check(buddy.initialize(0x200000000ULL, 4096, 16, nodes), "buddy range");
    mnemosyne::result<mnemosyne::buddy_allocation> block = buddy.allocate(2);
    example::check(block, "buddy order two");
    example::check(buddy.release(block.value), "buddy merge");
    example::check(buddy.verify(), "buddy consistency");
    return example::passed("physical_pages");
}
