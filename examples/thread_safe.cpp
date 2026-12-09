// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <mnemosyne/pool.hpp>
#include <mnemosyne/synchronized.hpp>
#include <mutex>
#include <thread>
int main()
{
    mnemosyne::static_pool<64, 2> pool;
    std::mutex mutex;
    mnemosyne::synchronized_allocator guarded(pool, mutex);
    mnemosyne::result<mnemosyne::allocation> block = guarded.allocate(32);
    example::check(block, "locked allocation");
    block.value.data[0] = std::byte{42};
    std::thread consumer(
        [&guarded, block]
        {
            example::check(block.value.data[0] == std::byte{42}, "joined ownership transfer");
            example::check(guarded.release(block.value.data), "cross-thread release");
        });
    consumer.join();
    example::check(guarded.stats().live_allocations == 0, "locked diagnostics");
    return example::passed("thread_safe");
}
