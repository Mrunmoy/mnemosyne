// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <cstdint>
#include <mnemosyne/compact_heap.hpp>
#include <mnemosyne/heap.hpp>
#include <mnemosyne/tlsf_bounded.hpp>
using namespace mnemosyne;
#define ROW(bytes)                                                                                 \
    bytes, sizeof(first_fit_heap<256>), sizeof(compact_heap), compact_heap::header_bytes(),        \
        sizeof(tlsf_bounded<false, bytes, 4>), sizeof(tlsf_bounded<false, bytes, 16>),             \
        tlsf_bounded<false, bytes, 4>::header_bytes()
extern "C" const std::uint32_t mnemosyne_allocator_footprints[] = {
    ROW(4096),   ROW(8192),   ROW(16384),  ROW(32768),  ROW(65536),
    ROW(131072), ROW(262144), ROW(524288), ROW(1048576)};
