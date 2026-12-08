# Actual priority-based RTOS regression

The optional `examples/freertos` project builds and executes FreeRTOS-Kernel **V11.3.3** with its upstream **GCC POSIX** port and Mnemosyne pools. This is a real FreeRTOS scheduler/queue/mutex runtime using host pthreads for the port, not a mock scheduler. It is separate from the default build and introduces no mandatory dependency.

The test starts statically allocated FreeRTOS tasks at distinct priorities and verifies:

1. A priority-1 task owns an injected FreeRTOS mutex while a priority-4 allocation task blocks on that mutex. The owner observes its inherited priority as 4. A newly ready priority-3 task cannot preempt that owner or outrun the high-priority waiter. After unlock, the owner observes its priority restored to 1.
2. The high-priority task checks payload bytes allocated by the low-priority task and releases that allocation through the synchronized Mnemosyne pool, exercising cross-task ownership transfer.
3. A separate one-block pool reports predictable exhaustion. Two tasks of priorities 3 and 2 block concurrently on an application-provided availability semaphore. Returning the block permits the higher-priority waiter first; both subsequently acquire, fill, check and release it.
4. Both pools recover complete capacity, with five successful allocations, five successful releases and one expected exhaustion. Three payloads are checked (one cross-task transfer and two waiter allocations). These tiny directed counts are regression evidence, not stress or endurance results.

The availability semaphore is an example application policy layered above nonblocking pool allocation. It is not hidden blocking in Mnemosyne's native API. The injected lock uses FreeRTOS mutex priority inheritance; it is not ISR-safe. The POSIX port's signal-driven tick, host timing and pthread support do not establish interrupt latency, hardware behavior or SMP safety on an embedded target. Static FreeRTOS task allocation also does not imply an allocation-free host process: the POSIX port and pthread runtime may use the host heap.

## Reproduction and provenance

Run with an existing upstream checkout:

```sh
python3 examples/freertos/run.py /path/to/FreeRTOS-Kernel
```

The runner copies exactly the 32 required source/header/license files into a fresh `/tmp/mnemosyne-freertos-*` snapshot, verifies every copied file against `examples/freertos/kernel.sha256`, then configures, builds and executes the test entirely in that isolated directory. It performs no downloads and does not modify or build inside the supplied repository. CTest enforces a 20-second timeout; a highest-priority watchdog also detects a stalled regression.

Inputs were inspected read-only from Atlas's existing FreeRTOS dependency cache. Upstream Git revision: `89592801dd8b73329a7583719b7e3567b50910e5`. The source manifest SHA256 is `14fa8025e43c310e1e549836fa5c2928bb56551113829210b9ba532dee16d216`. The snapshot includes the upstream MIT license; third-party source is not vendored into Mnemosyne. Atlas's FreeRTOS configuration and integration CMake were inspected as engineering references; this test is newly written and does not link Atlas.

Executed GCC 11 Release build and CTest passed against the verified snapshot in approximately 0.01 seconds reported by CTest. The test output confirms priority inheritance `1->4->1`, both ordered waiters, exhaustion, cross-task transfer and full recovery. No other repository or board was modified.

## Other local kernels

A local top-level FreeRTOS tree existed but its `FreeRTOS/Source` submodule directory contained only a Git pointer, so it did not supply buildable kernel sources. The cached upstream kernel above supplied a complete POSIX port.

Historical baseline: local ThreadX Linux and Zephyr native_sim sources were inspected read-only. ThreadX's Linux port documentation calls for GCC multilib and privileged pthread scheduling; no ThreadX executable was built or run in this campaign. Zephyr includes a native_sim/native_64 board, but no Zephyr build or runtime validation was attempted after establishing the FreeRTOS path. Subsequent real execution of both kernels is documented in [ThreadX and Zephyr](threadx-zephyr.md); the baseline limitation no longer describes the current examples. Priority cancellation, interrupt-driven pool release, actual embedded RTOS execution and multi-core RTOS integration remain unverified.
