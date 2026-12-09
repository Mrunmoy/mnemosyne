// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cassert>
#include <cstdint>
#include <mnemosyne/region.hpp>
using namespace mnemosyne;
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* input, std::size_t length)
{
    std::array<region_descriptor, 8> descriptors{};
    const auto count = length / 4 < 8 ? length / 4 : 8;
    bool valid = true;
    for (std::size_t i = 0; i < count; ++i)
    {
        auto& d = descriptors[i];
        d.begin = input[i * 4] * 16;
        d.size = input[i * 4 + 1];
        d.capabilities = input[i * 4 + 2];
        if (input[i * 4 + 3] & 1)
            d.begin = UINT64_MAX - d.begin;
        if (!d.size || d.size > UINT64_MAX - d.begin)
            valid = false;
        // Compare distances, independently of the manager's interval-end expression.
        for (std::size_t j = 0; j < i; ++j)
        {
            const auto& p = descriptors[j];
            if ((d.begin >= p.begin && d.begin - p.begin < p.size) ||
                (p.begin >= d.begin && p.begin - d.begin < d.size))
                valid = false;
        }
    }
    region_manager manager;
    assert(manager.initialize(std::span<const region_descriptor>(descriptors.data(), count)) ==
           (valid ? error::none : error::invalid_argument));
    if (valid)
        for (unsigned mask = 0; mask < 256; ++mask)
        {
            std::size_t first = count;
            for (std::size_t i = 0; i < count; ++i)
                if ((descriptors[i].capabilities & mask) == mask)
                {
                    first = i;
                    break;
                }
            auto selected = manager.select(mask);
            assert(selected.status == (first == count ? error::incompatible : error::none));
            if (selected)
                assert(selected.value == first);
        }
    return 0;
}
