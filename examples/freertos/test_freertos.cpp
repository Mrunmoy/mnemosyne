// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
#include <mnemosyne/pool.hpp>
#include <mnemosyne/synchronized.hpp>
extern "C"
{
#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
}
#include <array>
#include <atomic>
#include <cassert>
#include <cstdio>
using namespace mnemosyne;
namespace
{
StaticSemaphore_t mutex_storage{}, available_storage{};
SemaphoreHandle_t mutex{}, available{};
struct kernel_lock
{
    void lock() noexcept
    {
        assert(xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE);
    }
    void unlock() noexcept
    {
        assert(xSemaphoreGive(mutex) == pdTRUE);
    }
} lock;
static_pool<32, 2, 32> priority_raw;
static_pool<32, 1, 32> waiting_raw;
synchronized_allocator priority_pool(priority_raw, lock);
synchronized_allocator waiting_pool(waiting_raw, lock);
std::array<StaticTask_t, 7> tasks{};
std::array<std::array<StackType_t, configMINIMAL_STACK_SIZE>, 7> stacks{};
StaticTask_t idle_task{};
StackType_t idle_stack[configMINIMAL_STACK_SIZE];
TaskHandle_t supervisor{}, high{}, medium{}, waiter_high{}, waiter_low{};
allocation transferred{};
std::atomic<bool> high_done{}, medium_ran{}, inherited{}, completed{};
std::atomic<unsigned> waiting{}, served{}, expected_exhaustions{}, verified_transfers{};
void done()
{
    xTaskNotifyGive(supervisor);
    vTaskDelete(nullptr);
}
void high_task(void*)
{
    assert(ulTaskNotifyTake(pdTRUE, portMAX_DELAY) == 1);
    auto a = priority_pool.allocate(32, 32);
    assert(a);
    assert(!medium_ran.load());
    for (std::size_t i = 0; i < transferred.size; ++i)
        assert(transferred.data[i] == std::byte(i + 7));
    ++verified_transfers;
    assert(priority_pool.release(transferred.data) == error::none);
    assert(priority_pool.release(a.value.data) == error::none);
    high_done = true;
    done();
}
void medium_task(void*)
{
    assert(ulTaskNotifyTake(pdTRUE, portMAX_DELAY) == 1);
    medium_ran = true;
    assert(high_done.load());
    done();
}
void low_task(void*)
{
    lock.lock();
    auto a = priority_raw.allocate(32, 32);
    assert(a);
    transferred = a.value;
    for (std::size_t i = 0; i < a.value.size; ++i)
        a.value.data[i] = std::byte(i + 7);
    xTaskNotifyGive(high); // High blocks on our mutex; kernel must inherit priority 4.
    assert(uxTaskPriorityGet(nullptr) == 4);
    inherited = true;
    xTaskNotifyGive(medium);
    assert(!medium_ran.load());
    lock.unlock();
    assert(uxTaskPriorityGet(nullptr) == 1);
    done();
}
void waiter_task(void* argument)
{
    auto expected = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(argument));
    assert(ulTaskNotifyTake(pdTRUE, portMAX_DELAY) == 1);
    ++waiting;
    assert(xSemaphoreTake(available, portMAX_DELAY) == pdTRUE);
    assert(served.fetch_add(1) == expected);
    auto a = waiting_pool.allocate(32, 32);
    assert(a);
    for (std::size_t i = 0; i < a.value.size; ++i)
        a.value.data[i] = std::byte(expected + i);
    vTaskDelay(1);
    for (std::size_t i = 0; i < a.value.size; ++i)
        assert(a.value.data[i] == std::byte(expected + i));
    assert(waiting_pool.release(a.value.data) == error::none);
    assert(xSemaphoreGive(available) == pdTRUE);
    done();
}
void supervisor_task(void*)
{
    unsigned finished = 0;
    while (finished < 3)
        finished += ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    assert(inherited && high_done && medium_ran);
    auto initial = waiting_pool.allocate(32, 32);
    assert(initial);
    assert(waiting_pool.allocate(1, 1).status == error::exhausted);
    ++expected_exhaustions;
    xTaskNotifyGive(waiter_high);
    xTaskNotifyGive(waiter_low);
    vTaskDelay(2);
    assert(waiting == 2 && served == 0);
    assert(waiting_pool.release(initial.value.data) == error::none);
    assert(xSemaphoreGive(available) == pdTRUE);
    finished = 0;
    while (finished < 2)
        finished += ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    assert(served == 2 && waiting_pool.stats().live_allocations == 0 &&
           priority_pool.stats().live_allocations == 0);
    assert(waiting_pool.stats().free_bytes == 32 && priority_pool.stats().free_bytes == 64);
    assert(waiting_pool.stats().allocations == 3 && waiting_pool.stats().releases == 3);
    assert(priority_pool.stats().allocations == 2 && priority_pool.stats().releases == 2);
    completed = true;
    vTaskEndScheduler();
    for (;;)
        vTaskDelay(1);
}
void watchdog_task(void*)
{
    vTaskDelay(5000);
    assert(false && "RTOS regression timed out");
}
TaskHandle_t create(unsigned slot, TaskFunction_t entry, const char* name, unsigned priority,
                    void* argument = nullptr)
{
    auto handle = xTaskCreateStatic(entry, name, configMINIMAL_STACK_SIZE, argument, priority,
                                    stacks[slot].data(), &tasks[slot]);
    assert(handle);
    return handle;
}
} // namespace
extern "C" void vApplicationGetIdleTaskMemory(StaticTask_t** task, StackType_t** stack,
                                              configSTACK_DEPTH_TYPE* depth)
{
    *task = &idle_task;
    *stack = idle_stack;
    *depth = configMINIMAL_STACK_SIZE;
}
int main()
{
    mutex = xSemaphoreCreateMutexStatic(&mutex_storage);
    assert(mutex);
    available = xSemaphoreCreateCountingStatic(1, 0, &available_storage);
    assert(available);
    supervisor = create(0, supervisor_task, "supervisor", 5);
    high = create(1, high_task, "high", 4);
    medium = create(2, medium_task, "medium", 3);
    create(3, low_task, "low", 1);
    waiter_high = create(4, waiter_task, "waiter-high", 3, reinterpret_cast<void*>(0));
    waiter_low = create(5, waiter_task, "waiter-low", 2, reinterpret_cast<void*>(1));
    create(6, watchdog_task, "watchdog", 6);
    vTaskStartScheduler();
    assert(completed);
    std::printf(
        "FreeRTOS %s: priority inheritance 1->4->1, two priority-ordered waiters, %u exhaustion, "
        "%u verified cross-task transfer, 5 allocations/releases, full pool recovery\n",
        tskKERNEL_VERSION_NUMBER, expected_exhaustions.load(), verified_transfers.load());
}
