// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
extern "C"
{
#include "FreeRTOS.h"

#include "task.h"
}
#include "trace.hpp"

#include <cstdlib>
extern "C"
{
    alignas(16) uint8_t ucHeap[configTOTAL_HEAP_SIZE];
}
static StaticTask_t task_buffer, idle_buffer;
static StackType_t stack[configMINIMAL_STACK_SIZE], idle_stack[configMINIMAL_STACK_SIZE];
extern "C" void vApplicationGetIdleTaskMemory(StaticTask_t** t, StackType_t** s,
                                              configSTACK_DEPTH_TYPE* n)
{
    *t = &idle_buffer;
    *s = idle_stack;
    *n = configMINIMAL_STACK_SIZE;
}
struct adapter
{
    void* allocate(std::size_t n)
    {
        return pvPortMalloc(n);
    }
    void release(void* p)
    {
        vPortFree(p);
    }
    void verify()
    {
        HeapStats_t stats;
        vPortGetHeapStats(&stats);
        assert(stats.xNumberOfFreeBlocks == 1);
    }
};
static void run(void*)
{
    environment();
    adapter h;
    for (bool mixed : {false, true})
        benchmark(h, "FreeRTOS_heap4", 64, mixed ? "mixed1to4096" : "small8to128", mixed);
    std::exit(0);
}
int main()
{
    assert(xTaskCreateStatic(run, "benchmark", configMINIMAL_STACK_SIZE, nullptr, 3, stack,
                             &task_buffer));
    vTaskStartScheduler();
    return 1;
}
