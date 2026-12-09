// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/page_sharing.hpp>
#include <mnemosyne/page_zones.hpp>
int main()
{
    std::array<std::uint64_t, 1> bits{};
    std::array<mnemosyne::page_record, 4> page_records{};
    mnemosyne::page_allocator pages;
    example::check(pages.initialize(0x100000, 4096, 4, bits, page_records), "page range");
    std::array<mnemosyne::page_zone, 1> zones{{{&pages, 3}}};
    mnemosyne::page_zone_manager manager;
    example::check(manager.initialize(zones), "zone descriptors");
    mnemosyne::result<mnemosyne::zoned_page_allocation> block = manager.allocate(2, 1, 2);
    example::check(block, "zone capability selection");
    std::array<mnemosyne::page_owner_record, 1> owners{};
    std::array<mnemosyne::page_reference_record, 2> references{};
    mnemosyne::page_reference_pool shared;
    example::check(shared.initialize(owners, references), "shared records");
    mnemosyne::result<mnemosyne::page_reference> first =
        shared.adopt(pages, block.value.allocation);
    example::check(first, "transfer ownership only on successful adoption");
    mnemosyne::result<mnemosyne::page_reference> second = shared.share(first.value);
    example::check(second, "new reference identity");
    example::check(shared.release(first.value), "release first identity");
    example::check(pages.free_pages() == 2, "second reference pins pages");
    example::check(shared.release(second.value), "last reference returns pages");
    example::check(pages.free_pages() == 4, "full recovery");
    return example::passed("shared_pages");
}
