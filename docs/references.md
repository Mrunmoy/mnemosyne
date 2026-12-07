# Reference acquisition and traceability

Run `python3 tools/acquire_references.py --output reference-cache` to acquire public documents and record SHA-256 hashes. Downloaded documents stay outside versioned artifacts; this does not grant redistribution rights. `reports/reference-acquisition.json` preserves the initial sandbox DNS failure; `reports/reference-acquisition-network.json` records the subsequent approved network acquisition; `reports/reference-acquisition-final.json` adds the published TLSF paper. Exact hashes identify mutable web content.

| Source | Revision / relevant requirements | Implementation and evidence |
|---|---|---|
| ISO C++ working draft N4861 | C++20 draft, not the purchased ISO publication; allocation failure, storage alignment, new/delete matching, allocator requirements, PMR | adapters.hpp; global_new.cpp; test_adapters, test_global_new; concurrent runtime remains opt-in injected synchronization |
| Open Group posix_memalign | Issue 8 URL, acquired hash in manifest; power-of-two/multiple-of-pointer alignment, unchanged output on failure | runtime.cpp; test_adapters |
| GNU ld output section types | Online manual, acquired hash; NOLOAD section behavior | examples/linker; ARM example evidence separately documented |
| Local Elysium | Exact revision/source hashes in elysium-inventory.md; first fit, coalescing, pool and frame regressions | Independent implementations; reproduced integer overflow and duplicate recycling; no source modification |
| Masmano et al., Implementation of a constant-time dynamic storage allocator | DOI 10.1002/spe.858, Software: Practice and Experience 38:995–1026, acquired published-paper mirror hash in final manifest; author bibliography confirmed by York | Independently reviewed mapping/search design; bounded TLSF work tracked separately |
| Matthew Conte TLSF in local ESP-IDF | Revision/hash in tlsf.md; two-level mapping and bitmap search | Experimental segregated allocator; no validated TLSF claim |
| Linux buddy page allocator | Versioned source identified in buddy.md | Independently written tree representation and exhaustive small-state tests |

The original TLSF authors' site timed out even with network access. The published 2008 implementation paper was subsequently acquired through a mirror. Complete C standard/newlib/picolibc requirements, target manuals/errata, Linux DMA, RTOS standards and runtime-specific audits remain incomplete. Existing host behavior and a downloaded draft do not establish broad standards conformance. Requirement links above are a compact initial traceability map, not comprehensive certification.
