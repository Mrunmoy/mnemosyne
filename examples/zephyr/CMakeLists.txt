# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mnemosyne_zephyr LANGUAGES C CXX)
target_include_directories(app PRIVATE ../../include)
target_compile_features(app PRIVATE cxx_std_20)
target_sources(app PRIVATE main.cpp)
