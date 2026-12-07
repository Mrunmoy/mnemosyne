# Equal-budget comparison with real RTOS allocators

Run `python3 examples/allocator-comparison/run.py /path/to/threadx-git
/path/to/freertos-kernel-git` (one command). The runner exports pinned Git objects
to `/tmp`, builds the actual upstream Linux/POSIX ports, and runs each executable
three times on one available host CPU. Original repositories remain untouched.
Requirements: Git, tar, GCC/G++ supporting C++20, CMake, Ninja, pthreads and taskset.
Pins are ThreadX `4b6e8100d932a3a67b34c6eb17f84f3bffb9e2ae` and FreeRTOS
`89592801dd8b73329a7583719b7e3567b50910e5`. Kernel code is neither stubbed nor
rewritten. Calls execute inside a real RTOS task with the scheduler running.

## Accounting and common contract

Every allocator reserves 65,536 bytes for its backing storage and allocator
control state, including rounded padding. This is an allocator storage budget,
not a whole-system RAM comparison: the common test trace/sample arrays, RTOS
thread stacks, scheduler globals, Linux port infrastructure, code/rodata, and
host runtime are additional and excluded. They must be budgeted separately in a
product. No unbounded libc allocator is treated as an equal-budget comparator.

| Allocator | Control bytes reserved | Backing bytes | Allocated-block header bytes on this x86-64 build |
|---|---:|---:|---:|
| Compact first-fit | 112 | 65,424 | 16 |
| Configured TLSF, maximum 64 KiB/four subdivisions | 704 | 64,832 | 64 |
| FreeRTOS heap4 | 64 | 65,472 | 16 |
| ThreadX byte pool | 112 | 65,424 | 16 |

Compact control is 104 bytes, TLSF 696, each rounded to 16. Compile-time assertions
require each heap/control/backing aggregate to be exactly 65,536 bytes. heap4's
mutable `.bss` symbols occupy 64 bytes including linker padding: xStart 16,
pxEnd 8, four size_t counters 32, padding 8 (confirmed by `nm -S`). ThreadX reserves
its 96-byte TX_BYTE_POOL plus the global created-pool pointer 8 and count 4, rounded
to 112. This Linux ThreadX port has 32-bit ULONG and 64-bit ALIGN_TYPE/pointers.
Upstream performance counters, event tracing and heap protection are disabled.
ThreadX and heap4 include their ordinary in-band end sentinel overhead inside
the backing budget. Compact and TLSF retain their implemented validation costs.

All requests are nonzero, nonblocking, at least 8-byte aligned, and release exact
live pointers. This is the common valid-input intersection of these APIs; it
makes no claim about equivalent invalid-pointer defenses. Compact verifies its
physical chain on mutation, TLSF is the unchecked bounded configuration,
heap4 suspends/resumes scheduling and uses its kernel critical section, and
ThreadX uses its port's interrupt disable/restore machinery. The single task
needs no extra external allocator mutex. Different built-in synchronization
and validation costs remain in the measured call costs and are not normalized
away. The benchmark therefore compares these deployed policies, not just
abstract search algorithms or interrupt-masked WCET.

## Trace and recovery oracle

For each of two workloads, the same xorshift32 seed 0x12345678 drives 100,000
scheduled decisions over 256 slots. Each chosen slot alternates allocation and
release independent of whether the allocator's previous request succeeded.
Thus failures never alter subsequent request sizes or lifetime decisions.
Requests are either 8..128 bytes or 1..4096 bytes. Full requested payloads are
filled and checked before every release, outside the timed section. Allocation
alignment is checked. A large-request search normalizes coalescing left by the initial capacity probe
before timed work starts. Final live allocations are drained and capacity probes
run outside the timed section. Each trace has 50,061 allocation attempts.

Timings use steady_clock nanoseconds around the allocator call only, separate
for successful allocations, failed allocations and non-null releases. There is
one sample per timed call. Raw reports include counts, p50/p95/p99/max, empty
clock-pair overhead, CPU affinity, actual host scheduling policy, source hashes,
compiler version and all three repetitions. Final drain/probes are not included
in timed counts, so release count differs from successful allocation count.

Recovery checks compare the maximum searchable single request before/after
using binary search, then refill with 16-byte blocks. ThreadX defers coalescing:
its immediate refill count can be lower even when all allocations were freed.
The report preserves this count, then forces a large-request search and checks
that normalized refill capacity equals the initial count. Full-size single
request capacity must also recover exactly. This distinguishes delayed
coalescing from lost memory. Compact/TLSF additionally run their verifiers and
check zero live allocations; heap4 requires one free block; ThreadX checks no
suspended waiters.

## Interpretation limits

These are host observations under ordinary SCHED_OTHER (policy 0, priority 0),
not successful privileged SCHED_FIFO scheduling qualification. The real ports
request realtime priority but this account cannot grant it. Cortex-M4 ThreadX
priority-inheritance functional qualification is separately documented in
`threadx-zephyr.md`. Timing samples include timer activity, host scheduling,
clock overhead and other concurrent machine work. Three repetitions are
bounded smoke measurements, not confidence intervals, an exhaustive workload
survey, worst-case bounds, real interrupt latency, or board performance.
Smaller TLSF classes and fixed metadata improve control size but this policy's
rounded search can reject a large request before all raw free bytes are usable;
the reported maximum searchable request intentionally exposes this behavior.

Results and representative distributions are in `../reports/allocator-comparison.txt`
and `../reports/allocator-comparison-summary.md`.
