# Embedded memory footprint comparison

Actual ARM GNU 14.3.1 Cortex-M4 cross-build measurements, using the current production headers. `reports/final/cross/footprint.json` records the compiler command, source revision and object hash. Values below are bytes; heap storage is additional to external control. External first-fit uses 256 descriptors in this comparison.

| Managed region | External first-fit control | Compact control | TLSF control, 4 subdivisions | TLSF control, 16 subdivisions |
|---:|---:|---:|---:|---:|
| 4,096 | 7,220 | 52 | 304 | 928 |
| 8,192 | 7,220 | 52 | 320 | 992 |
| 16,384 | 7,220 | 52 | 336 | 1056 |
| 32,768 | 7,220 | 52 | 352 | 1120 |
| 65,536 | 7,220 | 52 | 376 | 1192 |
| 131,072 | 7,220 | 52 | 392 | 1256 |
| 262,144 | 7,220 | 52 | 408 | 1320 |
| 524,288 | 7,220 | 52 | 424 | 1384 |
| 1,048,576 | 7,220 | 52 | 448 | 1456 |

External first-fit stores allocation metadata outside the managed region. Descriptor capacity can run out before bytes do; reducing the descriptor count saves static memory but limits live blocks and split fragments. Its 7,220-byte control reservation is 44.1% of a 16 KiB region or 11.0% of a 64 KiB region, in addition to that region. Compact control is 52 bytes (0.32% of 16 KiB); 16 KiB TLSF/S4 control is 336 bytes (2.05%). These percentages exclude in-band overhead.

Compact uses a 16-byte in-band header for each block; configured TLSF uses a 32-byte header on this 32-bit target. Requests also pay alignment/quantum padding and may absorb a remainder too small to split. External first-fit has no in-band header but its fixed descriptor reservation is not free. Neither a free-byte total nor the reserved region is equivalent to the maximum satisfiable user request; TLSF class rounding can further reduce searchable capacity. Formula-level minimum header overhead is not an average workload overhead measurement.

## Same 64 KiB linker-provisioned firmware

All three variants execute the same throwing-C++/Newlib acceptance fixture under Cortex-M4 QEMU with a 65,536-byte linker heap. The fixture exercises actual C allocation, global new/delete, containers, PMR, startup allocations and recovery; it also includes dedicated pools, arena and simulated DMA. The runtime registry budget and linker stack are common. Full logs are in `reports/final/cross/three-heaps.log`; commands and input/ELF hashes are retained in the variant manifests.

| Backend | External heap control | ELF text | Initialized data | ELF BSS | Observed stack high-water | Final free bytes |
|---|---:|---:|---:|---:|---:|---:|
| external_256 | 7,220 | 87,964 | 1,744 | 114,992 | 1,912 | 64,444 |
| compact | 52 | 87,556 | 1,744 | 107,824 | 1,912 | 64,432 |
| tlsf_64k_S4 | 376 | 88,460 | 1,744 | 108,080 | 1,912 | 64,256 |

BSS includes the linker heap and other firmware/runtime state; do not add the heap to BSS again. Text includes standard-library and exception runtime code and is not isolated allocator code size. Stack high-water is the observed fixture path, not a worst-case call-chain bound. The free-byte values return to the recorded runtime baseline, which intentionally contains startup allocations; these are not leaked test allocations. The independent soak tests drain to zero live allocations and recover the complete managed region.

For contrast, the installed exception-disabled Cortex-M4 consumer uses text 6,217, data 80, BSS 310,704 and observed stack 1,272 bytes with a 256 KiB heap. The Cortex-M0 consumer uses text 6,545, data 80, BSS 8,112 and observed stack 1,312 bytes with a 4 KiB heap and 32 external descriptors (948-byte control). These use Newlib-nano and a different acceptance workload, so their code-size difference cannot be attributed solely to heap choice.

## Guidance and comparison limits

- Small MCU heaps: compact first-fit minimizes control reservation, at the cost of linear scans and per-block headers. Dedicated pools avoid general-heap fragmentation for fixed-size objects.
- Configurable TLSF: size the maximum and subdivision count for the actual region; four subdivisions materially reduce control RAM. Validate the resulting packing/search behavior against application request sizes.
- External metadata: useful when descriptors must live outside the user heap, but budget descriptor storage explicitly and test descriptor exhaustion.
- Larger regions: more TLSF levels add control gradually, while external descriptor capacity does not automatically grow with backing bytes. Larger regions still need sufficient metadata and realistic live-allocation tests.

The equal-total-budget x86-64 comparison in `reports/allocator-comparison-summary.md` accounts for control and backing together and reports actual FreeRTOS/ThreadX measurements. Its pointer/header sizes differ from ARM. It also reports packing (16-byte refill counts), maximum searchable requests, failures and latency distributions; it is not a substitute for board-specific measurements. No universal average per-allocation overhead or physical-hardware WCET is claimed.
