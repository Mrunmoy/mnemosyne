// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <mnemosyne/pool.hpp>
int main()
{
    mnemosyne::static_pool<64, 8, 32> pool;
    auto a = pool.allocate(32, 32);
    if (!a)
        return 1;
    return pool.release(a.value.data) == mnemosyne::error::none ? 0 : 2;
}
