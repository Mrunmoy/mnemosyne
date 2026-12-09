// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/slab.hpp>
int main()
{
    mnemosyne::static_pool<32, 2, 16> small;
    mnemosyne::static_pool<128, 2, 64> large;
    std::array<mnemosyne::slab_class, 2> classes{
        {{32, 16, mnemosyne::as_resource(small)}, {128, 64, mnemosyne::as_resource(large)}}};
    std::array<mnemosyne::slab_record, 4> records{};
    mnemosyne::slab_allocator allocator;
    example::check(allocator.initialize(classes, records), "initialize classes");
    mnemosyne::result<mnemosyne::allocation> block = allocator.allocate(80, 64);
    example::check(block, "select large aligned class");
    example::check(allocator.allocate(129).status == mnemosyne::error::incompatible,
                   "unsupported class");
    example::check(allocator.release(block.value.data), "return slab block");
    return example::passed("slabs");
}
