// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cassert>
#include <vector>
extern "C" void note_creation();
extern "C" void note_destruction();
namespace
{
struct client
{
    std::vector<int> v;
    client()
        : v(128, 29)
    {
        note_creation();
    }
    ~client()
    {
        assert(v[127] == 29);
        note_destruction();
    }
};
__attribute__((init_priority(202))) client instance;
} // namespace
