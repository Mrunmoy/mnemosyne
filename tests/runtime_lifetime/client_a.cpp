// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cassert>
extern "C" void note_creation();
extern "C" void note_destruction();
namespace
{
struct client
{
    int* p;
    client()
        : p(new int(17))
    {
        note_creation();
    }
    ~client()
    {
        assert(*p == 17);
        delete p;
        note_destruction();
    }
};
__attribute__((init_priority(201))) client instance;
} // namespace
