// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#pragma once
#include <cstdio>
#include <cstdlib>
#include <mnemosyne/core.hpp>
namespace example
{
/** @brief Stop the host example on a failed contract; checks remain active in Release. */
template <class Condition>
void check(const Condition& condition, const char* operation)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", operation);
        std::exit(EXIT_FAILURE);
    }
}
inline void check(mnemosyne::error status, const char* operation)
{
    check(status == mnemosyne::error::none, operation);
}
inline int passed(const char* name)
{
    std::printf("PASS %s\n", name);
    return EXIT_SUCCESS;
}
} // namespace example
