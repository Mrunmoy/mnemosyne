# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
cmake_minimum_required(VERSION 3.20)
project(mnemosyne_freertos_validation LANGUAGES C CXX)
set(FREERTOS_KERNEL_DIR "" CACHE PATH "Existing FreeRTOS-Kernel V11.3.3 source; read-only")
if(NOT EXISTS "${FREERTOS_KERNEL_DIR}/portable/ThirdParty/GCC/Posix/port.c")
 message(FATAL_ERROR "Provide FREERTOS_KERNEL_DIR with the upstream GCC Posix port")
endif()
find_package(Threads REQUIRED)
set(port "${FREERTOS_KERNEL_DIR}/portable/ThirdParty/GCC/Posix")
add_library(kernel STATIC
 "${FREERTOS_KERNEL_DIR}/tasks.c" "${FREERTOS_KERNEL_DIR}/queue.c" "${FREERTOS_KERNEL_DIR}/list.c"
 "${port}/port.c" "${port}/utils/wait_for_event.c")
target_include_directories(kernel PUBLIC "${FREERTOS_KERNEL_DIR}/include" "${port}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(kernel PUBLIC projCOVERAGE_TEST=0)
target_link_libraries(kernel PUBLIC Threads::Threads)
add_executable(test_freertos test_freertos.cpp)
target_include_directories(test_freertos PRIVATE ../../include)
target_compile_features(test_freertos PRIVATE cxx_std_20)
target_compile_options(test_freertos PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG -fno-exceptions -fno-rtti)
target_link_libraries(test_freertos PRIVATE kernel)
enable_testing()
add_test(NAME real_freertos_priority COMMAND test_freertos)
set_tests_properties(real_freertos_priority PROPERTIES TIMEOUT 20)
