// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <array>
#include <cstddef>
#include <cstdint>
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t*, std::size_t);
int main()
{
    std::array<std::uint8_t, 1024> input{};
    std::uint32_t state = 98310;
    for (unsigned round = 0; round < 4096; ++round)
    {
        for (auto& byte : input)
        {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            byte = static_cast<std::uint8_t>(state);
        }
        LLVMFuzzerTestOneInput(input.data(), input.size());
    }
}
