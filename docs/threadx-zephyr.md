# ThreadX and Zephyr runtime qualification

These standalone fixtures compile and run real pinned RTOS kernels. Run from any
checkout; all upstream Git objects are exported into fresh `/tmp` directories.
The supplied upstream repository is read only. Dirty upstream working files are
not used. No vendored kernel, build output, or host dependency is added here.

## ThreadX

```
ARM_PREFIX=/path/to/arm-none-eabi- QEMU_ARM=/path/to/qemu-system-arm \
  python3 examples/threadx/run.py /path/to/threadx
```

Pinned commit `4b6e8100d932a3a67b34c6eb17f84f3bffb9e2ae`, Cortex-M4 GNU
port, QEMU `mps2-an386`. Requires ARM GCC with C++20/newlib and QEMU ARM.
The example uses the upstream low-level initialization and SysTick handler,
Mnemosyne's vector/reset and linker model, soft-float Cortex-M4 code, static
ThreadX tasks/stacks, and a ThreadX mutex configured with `TX_INHERIT`.
The high-priority task waits on a semaphore, then blocks on the low-priority
task's held mutex. Checks observe the owner's priority change 3→1 and restoration
1→3. Both tasks then run 10,000 allocate/write/yield/check/release iterations on
each of compact first-fit, configured TLSF (16 KiB/four subdivisions), and pool.
Periodic sleeps exercise the kernel tick and task switching. Final heap
verification and zero-live-allocation checks precede semihost exit.

This avoids claiming privileged Linux FIFO behavior without available host
realtime scheduling permission. It qualifies emulated Cortex-M4 scheduling,
not a physical board, cache coherency, interrupt latency, or WCET.

## Zephyr

```
python3 examples/zephyr/run.py /path/to/zephyr
```

Pinned commit `ec2bcaaad8a1696a9df1a41a019d0e09b4af2b88` (4.3.99), board
`native_sim/native/64`, host GCC C++20, external host C/C++ runtime. Requires
CMake, Ninja, host GCC/G++, and Zephyr Python requirements (including PyYAML,
pykwalify, pyelftools and west). Native simulator sources are part of this pin;
no external modules are needed. The empty named fixture module permits explicit
module discovery outside a west workspace. The runner disables ccache so a
read-only user cache does not block the build.

Two unequal-priority tasks check mutex priority inheritance and restoration,
transfer a pool allocation across tasks, and run the same 60,000 combined
Mnemosyne allocator cycles. They also run 20,000 native slab cycles, checking
contents after yields. Before the workers start, all eight slab slots are
allocated, the next nonblocking request must fail, and all slots are recovered.
Periodic sleeps make the two priority levels interleave; yields alone would not
allow the lower-priority ready thread to run. Final heap/pool/slab live counts
must be zero. Native simulation is host scheduling coverage, not ARM, SMP,
protection-domain, or physical-board qualification.

Both runners print source archive and executable SHA256 hashes, enforce a
60-second runtime timeout, propagate build/runtime failure status, and retain
source/build snapshots for diagnosis. Neither fixture substitutes a lockless
allocator contract: one RTOS mutex protects shared allocator state. No allocator
implementation changes are included in this platform qualification.
