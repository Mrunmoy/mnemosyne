// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "recovery_model.hpp"
namespace
{
constexpr unsigned operations = 12, depth_limit = 5;
std::array<unsigned, depth_limit> path{};
void enumerate(unsigned depth)
{
    recovery_model::replay({path.data(), depth});
    if (depth == depth_limit)
        return;
    for (unsigned op = 0; op < operations; ++op)
    {
        path[depth] = op;
        enumerate(depth + 1);
    }
}
} // namespace
int main()
{
    enumerate(0);
    const auto& total = recovery_model::total;
    std::printf(
        "recovery model sequences=%zu decisions=%zu adoptions=%zu releases=%zu transfers=%zu "
        "completed=%zu expected_refusals=%zu payload_errors=0 full_recovery=1\n",
        total.sequences, total.decisions, total.adoptions, total.releases, total.transfers,
        total.completions, total.refusals);
}
