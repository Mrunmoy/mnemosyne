// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdio>
#include <mnemosyne/page_sharing.hpp>
using namespace mnemosyne;
namespace
{
constexpr unsigned depth = 6, choices = 9;
std::array<unsigned, depth> path{};
std::size_t sequences{}, adoptions{}, shares{}, releases{};
void replay(unsigned length)
{
    std::array<std::uint64_t, 1> bits{};
    std::array<page_record, 4> metadata{};
    page_allocator pages;
    assert(pages.initialize(0x100000000ULL, 4096, 4, bits, metadata) == error::none);
    std::array<page_owner_record, 2> owners{};
    std::array<page_reference_record, 3> records{};
    page_reference_pool pool;
    assert(pool.initialize(owners, records) == error::none);
    std::array<page_reference, 3> refs{};
    std::array<int, 3> group{{-1, -1, -1}};
    std::array<unsigned, 2> counts{};
    for (unsigned step = 0; step < length; ++step)
    {
        const auto op = path[step], slot = op % 3;
        if (op < 3 && group[slot] == -1)
        {
            auto a = pages.allocate(1);
            if (a)
            {
                auto r = pool.adopt(pages, a.value);
                if (r)
                {
                    unsigned g = counts[0] == 0 ? 0 : 1;
                    assert(counts[g] == 0);
                    counts[g] = 1;
                    group[slot] = static_cast<int>(g);
                    refs[slot] = r.value;
                    ++adoptions;
                }
                else
                {
                    assert(r.status == error::exhausted);
                    assert(pages.release(a.value) == error::none);
                }
            }
        }
        else if (op < 6 && group[slot] >= 0)
        {
            auto free = 3u;
            for (unsigned i = 0; i < 3; ++i)
                if (group[i] < 0)
                {
                    free = i;
                    break;
                }
            auto r = pool.share(refs[slot]);
            if (free == 3)
                assert(!r && r.status == error::exhausted);
            else
            {
                assert(r);
                refs[free] = r.value;
                group[free] = group[slot];
                ++counts[static_cast<unsigned>(group[slot])];
                ++shares;
            }
        }
        else if (op >= 6 && group[slot] >= 0)
        {
            auto old = refs[slot];
            assert(pool.release(old) == error::none);
            assert(pool.release(old) == error::stale_handle);
            --counts[static_cast<unsigned>(group[slot])];
            group[slot] = -1;
            ++releases;
        }
        const auto owners_live =
            static_cast<unsigned>(counts[0] > 0) + static_cast<unsigned>(counts[1] > 0);
        assert(pages.free_pages() == 4 - owners_live && pages.live_allocations() == owners_live);
        assert(pool.verify() == error::none && pages.verify() == error::none);
        for (unsigned i = 0; i < 3; ++i)
            if (group[i] >= 0)
                assert(pool.view(refs[i]));
    }
    for (unsigned i = 0; i < 3; ++i)
        if (group[i] >= 0)
        {
            assert(pool.release(refs[i]) == error::none);
            ++releases;
        }
    assert(pages.free_pages() == 4 && pool.verify() == error::none);
    ++sequences;
}
void enumerate(unsigned length)
{
    replay(length);
    if (length == depth)
        return;
    for (unsigned op = 0; op < choices; ++op)
    {
        path[length] = op;
        enumerate(length + 1);
    }
}
} // namespace
int main()
{
    enumerate(0);
    std::printf(
        "page sharing model: sequences=%zu adoptions=%zu shares=%zu releases=%zu full_recovery=1\n",
        sequences, adoptions, shares, releases);
}
