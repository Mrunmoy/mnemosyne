# Public API examples

The focused applications use installed public headers and exported `mnemosyne::` CMake targets. They check failures explicitly, including in optimized builds. Each is a separate executable; no general heap is linked into a pool-only example.

## Build and run

With GCC/Clang, CMake and Ninja installed:

```sh
tools/build.sh examples
```

This builds and installs two isolated packages (throwing and exception-disabled global-new policies), independently configures this directory against each installation, and runs every applicable example. Expected output is `PASS <example>`; CTest reports all examples passed. The no-exception package exposes `noexcept_cpp` instead of `standard_cpp`. No global replacement is added to native-only applications.

Build just one example from any installed package:

```sh
cmake -S examples -B build/one-example -G Ninja \
  -DCMAKE_PREFIX_PATH=/absolute/path/to/mnemosyne/install \
  -DMNEMOSYNE_EXAMPLE=compact_heap
cmake --build build/one-example
ctest --test-dir build/one-example --output-on-failure
```

Use the target name from the table below. Standard runtime examples require the corresponding optional installed target. An unknown or unavailable example is a configuration error, not a silent skip.

## Coverage matrix

| Example / application | Public capability and expected behavior | Execution class |
|---|---|---|
| `pools` | Fixed pool exhaustion/recovery; object construction, borrowed lookup, generation expiry | Host |
| `slabs` | Smallest compatible class; over-aligned large block; incompatible class error | Host |
| `arena_stack` | Scratch checkpoint/rollback; LIFO release and rejected out-of-order release | Host |
| `external_heap` | External descriptors, 256-byte alignment, predictable exhaustion and recovery | Host |
| `compact_heap` | Small-control in-band first-fit with the same allocation workflow | Host |
| `configured_tlsf` | Checked 8 KiB/four-subdivision geometry and explicit allocation errors | Host |
| `memory_budgets` | Independent 4 KiB compact and 64 KiB configured TLSF policies; prints region/control bytes | Host; sizes depend on ABI |
| `regions` | Two actual heap instances; capability selection confines a DMA request to its owner | Host; capability routing, not actual DMA |
| `physical_pages` | Numeric 64-bit bitmap range/reservation; contiguous alignment; buddy split/merge | Host, no address dereference |
| `shared_pages` | Page zone selection, adoption, distinct shared identities and last-owner recovery | Host |
| `leases_dma` | Exclusive lease, transfer timeout, quarantine, refusal to reuse, quiescence and recovery | Simulated device hooks only |
| `standard_c` | Actual calloc/realloc/free; checks returned storage lies in registered Mnemosyne region | Host libc interposition |
| `standard_cpp` | Actual global new backing vector; nothrow exhaustion; explicit bad_alloc handling | Host throwing C++ |
| `noexcept_cpp` | Same container use with a non-returning failure policy and nothrow exhaustion | Host, `-fno-exceptions -fno-rtti` |
| `standard_adapters` | Independent STL allocator and PMR resource; resources outlive containers | Host throwing adapters |
| `thread_safe` | Injected mutex, cross-thread transfer/release, synchronized accounting | Host pthreads, not ISR-safe |
| `arm/acceptance.cpp` | Linker-provisioned heap, startup C/C++/PMR, separate pools/arena and simulated DMA | Cortex-M4 QEMU |
| `arm/acceptance_noexcept.cpp` | Linker memory, actual no-exception standard runtime and fatal policy | Cortex-M0/M4 QEMU |
| `ownership_arm/acceptance.cpp` | Native pool-only recoverable ownership without a general heap | Cortex-M4 QEMU |
| `freertos/` | Real kernel priority inheritance, waiter ordering and cross-task ownership | FreeRTOS POSIX port |
| `threadx/` | Real kernel priority inheritance/restoration, compact/TLSF/pool operations | ThreadX Cortex-M4 QEMU |
| `zephyr/` | Real kernel inheritance, cross-thread release, native slab exhaustion/recovery | Zephyr native simulation |
| `consumer/` | Independent pool/heap/PMR/runtime find_package consumption | Extracted installed host package |

Existing platform fixtures retain their direct reproducible commands and pinned upstream manifests. The canonical entry points are `tools/build.sh emulate`, `arm64`, `consume --arm` and `validate` with `FREERTOS_KERNEL_DIR`, `THREADX_SOURCE_DIR` and `ZEPHYR_SOURCE_DIR` configured. See [runtime](../docs/runtime-qualification.md), [RTOS](../docs/rtos.md), [ThreadX/Zephyr](../docs/threadx-zephyr.md) and [development](../docs/development.md).

## Choosing a memory budget

Pools/slabs suit known object sizes and lifetimes; arenas suit request-scoped scratch, and stack allocation requires LIFO release. Compact first-fit minimizes external control for small variable-size heaps but performs linear scans. Configured TLSF trades size-class geometry and in-band metadata against search/packing behavior. External metadata isolates descriptors from payload storage but requires a separate descriptor budget. The printed control sizes are additional to managed bytes; compare the actual [embedded footprint](../docs/embedded-footprint.md) and [benchmark methodology](../docs/allocator-comparison.md), not just an empty heap's capacity.

The examples are teaching applications, not physical-hardware qualification. They do not program MMU/MPU state, execute a real DMA controller or prove worst-case interrupt latency. Destroy objects before reclaiming their raw storage, keep borrowed contexts alive and select an appropriate synchronization policy in the application.
