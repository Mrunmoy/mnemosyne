<p align="center">
  <img src="assets/banner.png" alt="Mnemosyne — Keeper of Memory" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Mrunmoy/mnemosyne/actions/workflows/ci.yml"><img src="https://github.com/Mrunmoy/mnemosyne/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/Mrunmoy/mnemosyne/releases"><img src="https://img.shields.io/github/v/release/Mrunmoy/mnemosyne?label=release" alt="Release"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-blue" alt="C++20">
  <img src="https://img.shields.io/badge/platforms-Cortex--M0%2FM4%20QEMU%20%7C%20AArch64%20%7C%20Linux-informational" alt="Tested execution platforms">
  <img src="https://img.shields.io/badge/core-no%20hidden%20allocation-blue" alt="Core uses caller-owned memory without hidden external allocation">
  <img src="https://img.shields.io/badge/validation-ASan%20%7C%20UBSan%20%7C%20TSan-blue" alt="Sanitizer validation">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-green" alt="MIT license"></a>
</p>

# Mnemosyne

Portable C++20 memory management for embedded applications, using caller-owned or linker-provisioned storage, explicit memory budgets and independently selectable components. Native pools, arenas and ownership mechanisms work without a general heap. Applications can also select bounded first-fit or TLSF heaps and opt into actual standard C/C++ allocation.

The native core has no hidden external allocator, exceptions, RTTI or mandatory operating-system dependency. Runtime replacement libraries are explicit opt-ins; exception-enabled and exception-disabled global-new policies are separate targets. Memory protection, cache maintenance and device operations remain injected platform responsibilities.

## Quick Start

Use an existing C++20 GCC/Clang toolchain, CMake, Ninja and Python 3. Nix is optional (`nix develop`).

```sh
./tools/build.sh debug       # build and execute host tests
./tools/build.sh examples    # install packages, build and run public-API examples
./tools/build.sh format      # check coding conventions
./tools/build.sh help
```

For an independent installed consumer:

```sh
cmake --install build/debug --prefix "$PWD/build/install"
cmake -S examples -B build/consumer -G Ninja \
  -DCMAKE_PREFIX_PATH="$PWD/build/install" -DMNEMOSYNE_EXAMPLE=compact_heap
cmake --build build/consumer
ctest --test-dir build/consumer --output-on-failure
```

Use `find_package(mnemosyne CONFIG REQUIRED)` and link only the required `mnemosyne::<component>` targets. See the [complete example matrix](examples/README.md), [deployment contracts](docs/contracts.md) and [development commands](docs/development.md). Backing storage, metadata, resources and synchronization hooks must outlive their clients; every native error must be inspected.

## Allocation and ownership choices

- Fixed/object pools, slabs, checkpoint arenas and LIFO stacks for explicit bounded storage.
- External-metadata first-fit, compact first-fit and configurable TLSF for independently managed heaps.
- Physical bitmap/buddy allocation, capability regions, page zones and shared page ownership.
- Recoverable leases and DMA quarantine/recovery with persistent records and injected hardware hooks.
- Injected synchronization, STL allocator/PMR adapters and optional standard C/C++ runtime integration.

The earlier segregated heap remains experimental and is distinct from bounded TLSF. Checked TLSF adds diagnostics; unchecked configurations require exact live pointers and intact metadata. General-purpose heaps are not advertised as ISR-safe.

## Embedded footprint

Actual Cortex-M4 measurements for a 64 KiB managed region:

| Allocator | External control | In-band block header |
|---|---:|---:|
| External first-fit, 256 descriptors | 7,220 B | None |
| Compact first-fit | 52 B | 16 B |
| Configured TLSF, 64 KiB maximum / four subdivisions | 376 B | 32 B |

Control storage is additional to managed bytes; alignment, splitting and TLSF class rounding affect usable capacity. See the [4 KiB–1 MiB tables and linked firmware measurements](docs/embedded-footprint.md).

## Comparative results

Actual host FreeRTOS heap4 and ThreadX byte-pool comparison, with 65,536 total allocator-storage bytes each, identical request/lifetime traces and three repeats:

| Mixed 1–4096-byte trace | Successful allocations / 50,061 attempts | Allocate p50, ns |
|---|---:|---:|
| Compact first-fit | 20,961 | 760 |
| Configured TLSF | 19,840 | 104 |
| FreeRTOS heap4 | 20,974 | 1,725 |
| ThreadX byte pool | 21,016 | 2,257 |

Timings are the median of three per-run percentiles on x86-64 under SCHED_OTHER, including each allocator's different built-in synchronization/validation policy. They are not board measurements, equivalent-policy speed claims or worst-case bounds. TLSF packing/search losses and ThreadX deferred coalescing are disclosed in the [full results](reports/allocator-comparison-summary.md) and [methodology](docs/allocator-comparison.md).

## Qualification and release preparation

Five completed eight-hour campaigns and their exact source revisions are preserved in `reports/endurance/`. The [qualification report](docs/qualification-report.md) separates historical evidence from integrated testing. The [capability matrix](docs/capability-matrix.md) records simulation/emulation, hardware gaps and known limitations. Finite testing cannot establish absence of all defects.

```sh
./tools/build.sh validate
./tools/release.sh package v0.1.0 --output dist/v0.1.0
./tools/release.sh check dist/v0.1.0
./tools/release.sh help
```

Package preparation is local. Authorized publication requires successful main-push CI for the exact selected main-history commit, with eligibility rechecked before publication. Automatic eligibility additionally requires that commit to be the merged pull request's actual merge commit. See [release preparation](docs/release-preparation.md) and the [v0.1.0 validation report](reports/release/validation.md).
