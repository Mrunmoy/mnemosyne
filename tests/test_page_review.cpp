// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/page.hpp>
int main()
{
    std::array<mnemosyne::page_record, 8> records{};
    mnemosyne::page_allocator alias;
    auto status = alias.initialize(0x100000, 4096, 8,
                                   std::span<std::uint64_t>(&records[0].generation, 1), records);
    assert(status == mnemosyne::error::invalid_argument);
    std::array<std::uint64_t, 1> bitmap{};
    mnemosyne::page_allocator pages;
    assert(pages.initialize(0x100000, 4096, 8, bitmap, records) == mnemosyne::error::none);
    assert(pages.reserve(0x100000, 1) == mnemosyne::error::none);
    auto a = pages.allocate(3);
    assert(a);
    assert(pages.release(a.value) == mnemosyne::error::none);
    assert(pages.free_pages() == 7);
    assert(pages.verify() == mnemosyne::error::none);
    auto b = pages.allocate(2);
    assert(b);
    bitmap[0] &= ~(std::uint64_t{1} << 1);
    assert(pages.verify() == mnemosyne::error::corrupt);
    assert(pages.release(b.value) == mnemosyne::error::corrupt);
    bitmap[0] |= std::uint64_t{1} << 1;
    assert(pages.release(b.value) == mnemosyne::error::none);
    assert(pages.verify() == mnemosyne::error::none);
}
