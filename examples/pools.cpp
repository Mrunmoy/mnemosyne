// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <mnemosyne/pool.hpp>
struct message
{
    unsigned value;
    explicit message(unsigned initial) noexcept
        : value(initial)
    {
    }
};
int main()
{
    mnemosyne::static_pool<64, 2, 64> pool;
    mnemosyne::result<mnemosyne::allocation> first = pool.allocate(64);
    mnemosyne::result<mnemosyne::allocation> second = pool.allocate(64);
    example::check(first, "first block");
    example::check(second, "second block");
    example::check(pool.allocate(1).status == mnemosyne::error::exhausted, "expected exhaustion");
    example::check(pool.release(second.value.data), "release second");
    example::check(pool.release(first.value.data), "release first");
    mnemosyne::object_pool<message, 2> objects;
    mnemosyne::result<mnemosyne::object_pool<message, 2>::handle> handle = objects.create(42u);
    example::check(handle, "construct message");
    mnemosyne::result<message*> object = objects.get(handle.value);
    example::check(object, "borrow message");
    example::check(object.value->value == 42, "message value");
    example::check(objects.destroy(handle.value), "destroy message");
    example::check(objects.get(handle.value).status == mnemosyne::error::stale_handle,
                   "expired identity");
    return example::passed("pools");
}
