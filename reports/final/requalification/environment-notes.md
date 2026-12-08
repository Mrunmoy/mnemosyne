# Final validation environment observations

The configured-TLSF fuzzer had two invocations with no libFuzzer startup banner and a repeated SIGSEGV/signal-handler stack observed via debugger attachment. Those processes were terminated; their attempts are not counted as successful validation. A 1,000-input direct invocation completed. The timed qualification was rerun with `ASAN_OPTIONS=detect_leaks=0 timeout 90 setarch x86_64 -R /tmp/mnemosyne-final-fuzz/fuzz_tlsf_geometry -max_total_time=60 -seed=1729 -max_len=1024 -print_final_stats=1`. Its full output is `fuzz-geometry-fixed-address.log`. No production code was changed for this rerun. The exact cause of the earlier pre-banner signal recursion was not established.

The initial final Zephyr rebuild could not write the default ccache temporary directory under the sandbox. Retrying with `CCACHE_DISABLE=1`, `CCACHE_DIR=/tmp/mnemosyne-final-ccache` and `CCACHE_TEMPDIR=/tmp/mnemosyne-final-ccache-tmp` completed compilation and actual execution. Initial failure and successful retry logs are both retained.

ASan/UBSan coverage is retained; LeakSanitizer is excluded because it cannot run under this environment's ptrace arrangement. TSan uses non-PIE binaries and disabled process ASLR, with exact commands in `tools/check_tsan.sh`.
