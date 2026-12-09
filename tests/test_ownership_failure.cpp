// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cassert>
#include <csignal>
#include <mnemosyne/dma.hpp>
#include <mnemosyne/lease.hpp>
#include <mnemosyne/recovery.hpp>
using namespace mnemosyne;
namespace
{
[[noreturn]] void died(error status) noexcept
{
    _exit(status == error::busy ? 86 : 87);
}
struct backend
{
    bool refuse{true};
    unsigned releases{};
};
resource owner(backend& b)
{
    return {&b, nullptr, [](void* context, void*) noexcept
            {
                auto& b = *static_cast<backend*>(context);
                if (b.refuse)
                    return error::busy;
                ++b.releases;
                return error::none;
            }};
}
template <class F>
void expect_death(F function)
{
    const auto pid = fork();
    assert(pid >= 0);
    if (!pid)
    {
        const rlimit limit{0, 0};
        if (setrlimit(RLIMIT_CORE, &limit) != 0)
            _exit(2);
        function();
        _exit(1);
    }
    int status{};
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 86);
}
template <class F>
void expect_trap(F function)
{
    const auto pid = fork();
    assert(pid >= 0);
    if (!pid)
    {
        const rlimit limit{0, 0};
        if (setrlimit(RLIMIT_CORE, &limit) != 0)
            _exit(2);
        function();
        _exit(1);
    }
    int status{};
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFSIGNALED(status));
    assert(WTERMSIG(status) == SIGILL || WTERMSIG(status) == SIGTRAP);
}
} // namespace
int main()
{
    std::array<std::byte, 64> bytes{};
    backend b;
    // Explicit reset refusal keeps the legacy lease usable for a later retry.
    {
        exclusive_lease lease(owner(b), {bytes.data(), bytes.size()});
        assert(lease.reset() == error::busy);
        assert(lease.view().data == bytes.data());
        b.refuse = false;
        assert(lease.reset() == error::none);
    }
    b.refuse = true;
    expect_trap([&] { exclusive_lease lease(owner(b), {bytes.data(), bytes.size()}); });
    expect_trap(
        [&]
        { exclusive_lease lease(owner(b), {bytes.data(), bytes.size()}, [](error) noexcept {}); });
    expect_death(
        [&]
        {
            std::array<buffer_record, 1> records{};
            buffer_registry registry(records, {}, {}, died);
            auto h = registry.adopt(owner(b), {bytes.data(), bytes.size()});
            assert(h);
        });
    expect_death([&] { exclusive_lease lease(owner(b), {bytes.data(), bytes.size()}, died); });
    expect_death(
        [&]
        {
            shared_lease_control control;
            auto lease =
                shared_read_lease::create(control, owner(b), {bytes.data(), bytes.size()}, died);
            assert(lease);
        });
    expect_death(
        [&]
        {
            dma_buffer buffer(died);
            dma_hooks hooks{nullptr,
                            [](void*, allocation, dma_direction) noexcept -> result<std::uint64_t>
                            { return {1}; },
                            [](void*, allocation, dma_direction) noexcept { return error::none; },
                            [](void*) noexcept { return false; },
                            [](void*, allocation, dma_direction) noexcept { return error::none; },
                            [](void*, std::uint64_t, std::size_t) noexcept {}};
            assert(buffer.initialize({bytes.data(), bytes.size()}, owner(b), hooks, 1) ==
                   error::none);
        });
}
