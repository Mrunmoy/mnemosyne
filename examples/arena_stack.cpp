// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/arena.hpp>
#include <mnemosyne/stack.hpp>
int main()
{
    alignas(64) std::array<std::byte, 1024> scratch{}, lifo{};
    mnemosyne::arena arena(scratch);
    const mnemosyne::arena::marker checkpoint = arena.checkpoint();
    example::check(arena.allocate(128, 64), "arena scratch");
    // Only raw bytes were used. End object lifetimes before rollback in real code.
    example::check(arena.rollback(checkpoint), "reclaim scratch");
    std::array<mnemosyne::stack_record, 4> records{};
    mnemosyne::stack_allocator stack;
    example::check(stack.initialize(lifo, records), "initialize stack");
    mnemosyne::result<mnemosyne::allocation> a = stack.allocate(20), b = stack.allocate(30);
    example::check(a, "first LIFO block");
    example::check(b, "second LIFO block");
    example::check(stack.release(a.value.data) == mnemosyne::error::busy,
                   "reject out-of-order release");
    example::check(stack.release(b.value.data), "release top");
    example::check(stack.release(a.value.data), "release bottom");
    return example::passed("arena_stack");
}
