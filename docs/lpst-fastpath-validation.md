# L5R.1 — Incremental L-PST integration validation (2026-12-03 UTC)

Accepted for independent integration by the user. Exact pre-integration main is PR #62 `4c367f0b154814e5582650787404bef4e712d19e`. The source candidate is the exact seven validated code/test files (five modifications and two additions). This is **not** a committed Full CI or publication approval. Contextual overlays are research controls only and are excluded from the integration.

L-PST retains PS5.3's 768 frozen coefficients, native ABI, module ID/version, canonical configuration and qualified QS policy 18. Material remains default. The native host recognizes the exact built provider artifact plus identity/schema/configuration and selects incremental mode 6 for the native supported search path. Unrecognized evaluators and unsupported paths retain snapshot evaluation. The 16-byte state holds three int32 accumulators (material, MG, EG), uint8 raw phase and padding; interpolation clamps phase only at score time and preserves signed truncation before adding material. Native binary moves update state; seed and diagnostics compare with the independent ABI provider. The search node remains 160 bytes. The shared traversal storage is selected by immutable policy. No change to provider tables or controller/search policies.

## Exact-main performance

| Evaluator | Windows aggregate NPS | WSL aggregate NPS |
|---|---:|---:|
| MAT | 2,440,764 | 2,650,992 |
| H-PST | 2,243,153 | 2,413,437 |
| L-PST incremental | 2,368,621 | 2,511,470 |
| L-PST snapshot (main) | 1,961,617 | 2,197,352 |
| H-CPST rook (research) | 2,254,512 | 2,442,143 |
| H-CPST passed pawn (research) | 2,195,837 | 2,399,945 |
| L-CPST B4 (research) | 2,095,248 | 2,247,610 |
| L5A ordinary (research) | 2,372,413 | 2,562,500 |
| B4 zero-context (research) | 2,165,670 | 2,272,176 |

| Comparison | Windows paired NPS | WSL paired NPS | Windows aggregate NPS | WSL aggregate NPS |
|---|---:|---:|---:|---:|
| L-PST fast vs main | +13.82% | +13.63% | +20.75% | +14.30% |
| MAT control | +1.32% | +0.26% | -0.41% | +0.33% |
| H-PST control | +1.16% | -1.22% | -0.05% | -0.30% |
| B4 maintenance vs ordinary | -9.82% | -13.45% | -8.71% | -11.33% |
| B4 fast vs snapshot | +12.40% | +11.78% | +24.08% | +23.16% |

Each configuration has 250 timed observations/platform (five positions, QS off/on, five TT modes and five timing blocks). Aggregate NPS is total nodes / summed search time; paired NPS is geometric mean of ratios. Equivalent fast/snapshot searches have identical deterministic fields. Between-family results reflect different trees and do not prove strength. L-PST searches 13,708,195 nodes per platform and gains 13.82%/13.63% paired NPS vs exact main. All-family observations: 3,770/platform (3,500 timed, 270 diagnostic), 20 native builds, 78 focused tests, 7,316 historical oracle comparisons and 3,770 cross-platform matches. L-PST exact pairs: 536 across platforms; no differences. Prior standalone GCC/Clang UBSan 225,340 transitions each. These are standard native development builds, not COMP1, WASM or Full CI. Five positions limit generalization; new contextual coefficient strength remains unproven.

Evidence: `CELab-LPST-all-families-evidence-fd541ca4.zip`, SHA-256 `425c8ff3bc831fead7cc31c6bb486673cefc95ac8b56ffe996e82f3f17b044f0`; 7,764 manifest entries independently verified, raw search lines reparsed and exact source inventories checked. Experiment kit `CELab-LPST-fastpath-L5R.1-v2-all-families.zip`, SHA-256 `5ad771b5ebdd0150235795c17809489b4ad13b6dce5058577179280caa76abf1`. Validated tracked patch SHA-256 `3c2f9da431ba3fcf994bdf892ab884a9a8ba3e776931cbeca055c28ce4f71e7b`; added files separately fingerprinted in evidence. Source maps: 292 baseline, 294 candidate files. Evidence archives remain local-only, not checked into Git. Commit preparation adds documentation only. Committed-revision Full CI (54 gates), reference review if required, publication and merge remain outstanding and each needs appropriate authorization. Do not infer a Full CI pass from these tests.
