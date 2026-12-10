# Repository instructions

Read `docs/CODING_STANDARD.md` and the applicable public contracts before editing.

- Accepted release candidate: `7a1f5faf1bdbd0ccc18c250600dd703f7b60db2b`; production token baseline: `1160a57ebc2ce8bcec35d523e82881fe863afa27`. Preserve allocator behavior, public names, ownership contracts and layouts. Release preparation is limited to convention alignment, comments, documentation, examples, build/CI and packaging.
- Work directly on local main for the current authorized task. Do not create worktrees or launch additional agents. Do not modify ecosystem repositories or use reserved hardware.
- Use `tools/build.sh help`, then the relevant canonical command. `tools/build.sh examples` validates installed-package examples; `tools/build.sh validate` runs the applicable configured matrix. Use `tools/build.sh format` before committing.
- Use `tools/release.sh package`, `check` and `next-version` for local preparation. Never execute `trigger`, push, tag or publish without explicit owner authorization. `trigger --dry-run` is read-only preparation.
- Preserve the five historical endurance campaigns and their exact provenance. Do not repeat unaffected eight-hour runs.
- Use explicit error handling in examples, Allman braces and public Doxygen contracts. Preserve real authorship, licensing, technical evidence and attribution. Do not add agent signatures or redundant co-author trailers.
- Keep the user informed during long commands. Record exact commands, revisions and actual outcomes; distinguish historical evidence, current execution, simulation/emulation and physical hardware.
