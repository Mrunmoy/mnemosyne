# Mnemosyne

C++20 memory allocation mechanisms using caller-owned storage, explicit budgets and independently selectable components. This repository is an early implementation with executed host validation, not a production-qualified release.

```cpp
#include <mnemosyne/heap.hpp>
#include <array>

std::array<std::byte, 8192> storage;
mnemosyne::first_fit_heap<64> heap(storage);
auto allocation = heap.allocate(128, 64);
if (allocation) heap.release(allocation.value.data);
```

Build and run: `cmake --preset strict`, `cmake --build --preset strict`, `ctest --preset strict`. The standard preset explicitly enables global C/C++ replacement libraries and their isolated tests. Ordinary consumers do not receive global overrides. Install with `cmake --install build/strict --prefix <prefix>`; the standalone consumer demonstrates `find_package(mnemosyne REQUIRED)` and `mnemosyne::heap`.

Components include fixed/object pools, checkpoint arenas, first-fit and bounded TLSF heaps, an experimental segregated heap, physical bitmap/buddy allocators, capability regions, DMA ownership, exclusive/shared leases, injected synchronization, allocator/PMR adapters and opt-in runtime dispatch. Native core uses no exceptions, RTTI or external allocator. Allocator instances and backing memory outlive their clients; concurrency is explicit.

Read [contracts](docs/contracts.md), [heap](docs/heap.md), [static allocation](docs/static.md), [physical memory and DMA](docs/physical.md), [buddy](docs/buddy.md), [runtime](docs/runtime.md), and [validation status](docs/status.md) before integration. The experimental segregated heap is distinct from [bounded TLSF](docs/tlsf-bounded.md); the latter has separate checked and precondition-based modes. Platform protection, MMU/MPU configuration and hardware cache operations belong to injected platform services.

Reports distinguish operation selections, successful verified allocations, exhaustion, fuzz inputs and actual wall-clock duration. No finite test campaign establishes absence of allocator defects.

## Qualification artifacts

See [the consolidated report](docs/qualification-report.md), [capability matrix and limitations](docs/capability-matrix.md), [embedded memory footprint](docs/embedded-footprint.md), and [actual RTOS allocator benchmarks](reports/allocator-comparison-summary.md). Exact historical endurance manifests and complete logs are preserved in `reports/endurance/`; final integration evidence is in `reports/final/`.
