// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cassert>
#include <csignal>
#include <list>
#include <map>
#include <mnemosyne/adapters.hpp>
#include <mnemosyne/heap.hpp>
#include <vector>
namespace
{
mnemosyne::error refuse(void*, void*) noexcept
{
    return mnemosyne::error::busy;
}
void rejected_release(bool pmr)
{
    mnemosyne::resource refusing{nullptr, nullptr, refuse};
    int object{};
    if (pmr)
    {
        mnemosyne::memory_resource r(refusing);
        r.deallocate(&object, sizeof(object), alignof(int));
    }
    else
    {
        mnemosyne::allocator<int> a(refusing);
        a.deallocate(&object, 1);
    }
}
} // namespace
int main()
{
    using namespace mnemosyne;
    std::array<std::byte, 32768> left{}, right{};
    first_fit_heap<> a(left), b(right);
    auto ar = as_resource(a), br = as_resource(b);
    {
        using vec = std::vector<int, allocator<int>>;
        vec x{allocator<int>{ar}}, y{allocator<int>{br}};
        x.assign(100, 17);
        y.assign(20, 9);
        y = x;
        assert(y.get_allocator() == allocator<int>{br} && y[99] == 17);
        vec copied(x);
        assert(copied.get_allocator() == allocator<int>{ar});
        vec moved(std::move(copied));
        assert(moved[99] == 17);
        y = std::move(moved);
        assert(y.get_allocator() == allocator<int>{ar});
        std::list<int, allocator<int>> list{allocator<int>{ar}};
        list.assign(15, 23);
        assert(list.front() == 23);
        using pair = std::pair<const int, int>;
        std::map<int, int, std::less<int>, allocator<pair>> map{std::less<int>{},
                                                                allocator<pair>{br}};
        map.emplace(4, 5);
        assert(map.at(4) == 5);
        memory_resource one(ar), two(br);
        std::pmr::vector<int> pv(&one);
        pv.assign(100, 19);
        std::pmr::vector<int> target(&two);
        target = std::move(pv);
        assert(target.get_allocator().resource() == &two && target[99] == 19);
        std::pmr::vector<int> explicit_copy(target, &one);
        assert(explicit_copy[99] == 19);
    }
    assert(a.stats().live_allocations == 0 && b.stats().live_allocations == 0);
    rlimit limit{0, 0};
    assert(setrlimit(RLIMIT_CORE, &limit) == 0);
    for (bool pmr : {false, true})
    {
        auto pid = fork();
        assert(pid >= 0);
        if (!pid)
        {
            rejected_release(pmr);
            _exit(0);
        }
        int status{};
        assert(waitpid(pid, &status, 0) == pid);
        assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}
