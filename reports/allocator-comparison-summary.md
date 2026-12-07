# Actual RTOS allocator comparison observations

Three repeats × four allocators × two traces × 100,000 decisions  = 2,400,000
scheduled decisions, plus untimed capacity probes and final drains. All payload,
alignment, recovery and implementation verification checks passed. Deterministic
allocation/failure counts and recovery capacities matched across all repeats.
GCC 11.4.0 x86-64 `-O2`; all runs pinned to CPU 0. Host policy 0/priority 0 was observed.

Timings below are nanoseconds, the **median of three per-run percentiles**, not a
pooled distribution. See raw report for every run's p50/p95/p99/max and failed
allocation distributions. Read `../docs/allocator-comparison.md` for synchronization,
validation, host-noise and total-system-memory limitations.

| Workload | Allocator | Successes | Failures | Allocate p50/p95/p99 | Release p50/p95/p99 |
|---|---|---:|---:|---:|---:|
| small8to128 | compact | 50061 | 0 | 1490/1912/2162 | 1480/1925/2165 |
| small8to128 | tlsf64kS4 | 50061 | 0 | 80/160/247 | 59/125/215 |
| small8to128 | ThreadX_byte_pool | 50061 | 0 | 4344/10854/13130 | 105/213/256 |
| mixed1to4096 | compact | 20961 | 29100 | 760/1046/1202 | 828/1161/1313 |
| mixed1to4096 | tlsf64kS4 | 19840 | 30221 | 104/148/263 | 78/135/220 |
| mixed1to4096 | ThreadX_byte_pool | 21016 | 29045 | 2257/5161/6333 | 110/235/280 |
| small8to128 | FreeRTOS_heap4 | 50061 | 0 | 1676/2137/2377 | 1667/2129/2372 |
| mixed1to4096 | FreeRTOS_heap4 | 20974 | 29087 | 1725/2173/2368 | 1729/2178/2373 |

| Allocator/workload | Initial 16-byte slots | Immediate refill | Refill after coalescing | Maximum searchable request before/after |
|---|---:|---:|---:|---:|
| compact/small8to128 | 2044 | 2044 | 2044 | 65408/65408 |
| tlsf64kS4/small8to128 | 810 | 810 | 810 | 57280/57280 |
| ThreadX_byte_pool/small8to128 | 2044 | 2009 | 2044 | 65392/65392 |
| compact/mixed1to4096 | 2044 | 2044 | 2044 | 65408/65408 |
| tlsf64kS4/mixed1to4096 | 810 | 810 | 810 | 57280/57280 |
| ThreadX_byte_pool/mixed1to4096 | 2044 | 2033 | 2044 | 65392/65392 |
| FreeRTOS_heap4/small8to128 | 2045 | 2045 | 2045 | 65440/65440 |
| FreeRTOS_heap4/mixed1to4096 | 2045 | 2045 | 2045 | 65440/65440 |

The small trace fits every allocator. The mixed trace exposes packing and
search-policy differences, with 20k–21k successful requests from 50,061 attempts.
ThreadX defers coalescing; its immediate small-slot refill reduction is recovered
by a large-request search. TLSF's larger in-band header and rounded class search
reduce small-slot capacity and maximum searchable request on this configuration.
Raw TLSF timings exclude external locking, while real RTOS allocators include
port synchronization. These numbers do not establish a universally faster
allocator, embedded timing, real-time guarantees, or cross-policy fairness.
