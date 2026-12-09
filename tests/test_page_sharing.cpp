// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <mnemosyne/page_sharing.hpp>
int main()
{
    using namespace mnemosyne;
    std::array<std::uint64_t, 1> bits{};
    std::array<page_record, 8> pages_meta{};
    page_allocator pages;
    assert(pages.initialize(0x100000000ULL, 4096, 8, bits, pages_meta) == error::none);
    std::array<page_owner_record, 2> owners{};
    std::array<page_reference_record, 3> refs{};
    page_reference_pool shared;
    assert(shared.initialize(owners, refs) == error::none);
    auto a = pages.allocate(2);
    assert(a);
    auto first = shared.adopt(pages, a.value);
    assert(first);
    assert(shared.adopt(pages, a.value).status == error::busy);
    owners[0].source =
        reinterpret_cast<page_allocator*>(reinterpret_cast<std::uintptr_t>(&pages) + 1);
    assert(shared.verify() == error::corrupt);
    assert(shared.release(first.value) == error::corrupt);
    owners[0].source = &pages;
    assert(shared.verify() == error::none);
    auto second = shared.share(first.value);
    assert(second);
    auto third = shared.share(second.value);
    assert(third);
    assert(shared.share(first.value).status == error::exhausted);
    assert(shared.release(first.value) == error::none);
    assert(shared.release(first.value) == error::stale_handle);
    assert(pages.free_pages() == 6 && shared.view(second.value).value.count == 2);
    assert(shared.release(second.value) == error::none);
    assert(pages.free_pages() == 6);
    assert(shared.release(third.value) == error::none);
    assert(pages.free_pages() == 8);
    auto b = pages.allocate(1);
    assert(b);
    auto new_ref = shared.adopt(pages, b.value);
    assert(new_ref);
    assert(!shared.view(first.value));
    assert(shared.release(new_ref.value) == error::none);
    assert(shared.verify() == error::none);
}
