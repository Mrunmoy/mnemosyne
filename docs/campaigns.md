# Commit-pinned qualification campaigns

`tools/build.sh soak` snapshots an exact Git commit into a fresh temporary directory, builds that snapshot, records compiler/flags/archive/binary hashes and executes `qualification_campaign`. It preserves stdout JSONL, stderr, build output, the source archive and a completion record. A zero process exit is insufficient: completion also requires the final record, elapsed duration, no live allocations and full recovery. Existing campaign manifests cannot be overwritten.

Available backends are external-metadata first fit, compact first fit, default TLSF, checked TLSF and configured TLSF with four subdivisions and a maximum rounded to the next supported 4KiB–1MiB geometry.

Example: `tools/build.sh soak --revision HEAD --allocator tlsf --seconds 28800 --bytes 65536 --slots 128 --seed 1984`. Use `--seconds 0 --operations 1000000` for a finite stress campaign. The default niceness is 15 and Linux campaign processes share the last two available CPUs by default (`--cpu-count` controls the budget), reducing interference with interactive work. No physical devices are accessed.

The runner samples mixed, bimodal or size-class-boundary requests across a bounded set of simultaneously live slots. Up to eight slots retain allocations until final cleanup. Failed allocations trigger complete live-payload/accounting verification. Every release checks payload first; reallocations check retained contents and failure preservation. Independent numerical intervals check bounds/alignment/nonoverlap. Periodic scans check all payloads and allocator structural invariants. Caller metadata and test-model storage are distinct from the allocator's backing region.

Records separate allocations, releases, reallocations, exhaustion and decision counts. Allocation/release balance excludes internal realloc implementation operations. Each final release is counted, but cleanup release latency is outside the normal-operation histogram. Latency histograms include failed requests, use nanoseconds and logarithmic buckets: bucket 0 covers 0–1 ns, bucket b>0 covers [2^b,2^(b+1)-1] ns. Timer overhead and host scheduling remain part of observed latency. No WCET guarantee is implied.

Exhaustion diagnostics are observations, not definitive allocator-internal causes: free extent bytes below request, largest extent below request, or an unresolved fit/alignment/metadata limit. Header and alignment costs can prevent allocation even when the raw extent is larger than the payload request. Reported external fragmentation is 1-largest_free_extent/free_extent_bytes when free space exists. Per-allocator accounting definitions still apply.

The original 4d6ddfd baseline was launched separately with its existing million-decision trace runner for eight hours. That older runner fully recovers each trace but does not retain live allocations between traces or record latency distributions. Its results are never evidence for later algorithms; the richer campaign runner is separately commit-pinned.

The host harness uses standard-library storage for its independent model; that is not evidence of a heap dependency in production allocator code. The standalone instantiated core audit establishes the latter separately. An interrupted or failed campaign remains incomplete and retains its logs rather than being reported as a completed soak.
