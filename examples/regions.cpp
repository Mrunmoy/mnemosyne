// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include "example_support.hpp"

#include <array>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/region.hpp>
int main()
{
    alignas(64) std::array<std::byte, 4096> fast{}, dma{};
    mnemosyne::first_fit_heap<32> fast_heap(fast), dma_heap(dma);
    std::array<mnemosyne::region_descriptor, 2> regions{
        {{reinterpret_cast<std::uintptr_t>(fast.data()), fast.size(),
          mnemosyne::capability::read | mnemosyne::capability::write,
          mnemosyne::as_resource(fast_heap)},
         {reinterpret_cast<std::uintptr_t>(dma.data()), dma.size(),
          mnemosyne::capability::read | mnemosyne::capability::write | mnemosyne::capability::dma,
          mnemosyne::as_resource(dma_heap)}}};
    mnemosyne::region_manager manager;
    example::check(manager.initialize(regions), "independent regions");
    mnemosyne::result<mnemosyne::allocation> block =
        manager.allocate(64, 64, mnemosyne::capability::dma);
    example::check(block, "DMA-capable region selection");
    example::check(dma_heap.stats().live_allocations == 1 &&
                       fast_heap.stats().live_allocations == 0,
                   "separate budgets");
    example::check(dma_heap.release(block.value.data), "release through selected owner");
    return example::passed("regions");
}
