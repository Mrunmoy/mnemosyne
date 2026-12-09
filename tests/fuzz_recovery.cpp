// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "recovery_model.hpp"

#include <cstdint>
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* bytes, std::size_t size)
{
    std::array<unsigned, 4096> commands{};
    size = size < commands.size() ? size : commands.size();
    for (std::size_t i = 0; i < size; ++i)
        commands[i] = bytes[i] % 12;
    recovery_model::replay({commands.data(), size});
    return 0;
}
