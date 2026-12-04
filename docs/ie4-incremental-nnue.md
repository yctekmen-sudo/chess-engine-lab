# IE4 — consolidated incremental NNUE candidate

Development candidate, 2026-12-01. Exact pre-integration baseline: PR #60 `9e1d60c6ab803034097bcc62d8a3f59625e3ad85`. Not committed, published or integrated.

Accepted A, C3.1, D/D1, E0.1, E1, E2 and E3: eager traversal-private accumulators, root count >=13 including kings, snapshot-free ready evaluation, restricted module exports, atomic success/quarantine checks. F rejected; retain the existing bitboard-based king refresh. B/C1/C2 superseded, F2 deferred. No score, weights, public evaluator ABI, TT, ordering, QS, controller, default evaluator or WASM policy changes intended.

The optional local native NNUE builder can produce a separately certified engine using `--certify-engine`. The exact locally built module SHA-256 is compiled into that engine. A normal build has no IE4 hooks and the original ABI path remains available. Only the exact certified native module and accepted identity/configuration may use IE4; the private protocol is version 6. Use trusted local source/weights only. The pinned external network must remain unchanged at its embedded absolute path; do not redistribute combined binaries without license review. The build-time digest is not an adversarial signature or runtime verification of external network bytes.

`CELAB_IE4_VERIFY=ON` enables the separate full-accumulator and score comparison build; `CELAB_IE4_TEST_HOOKS=ON` enables private concurrency regression hooks in a testing build. Neither is used in timed builds. These are CMake options, not environment variables. The optional `ie4_host_regression` target requires a certified native build; run with the certified module path, and with Material and C1 paths when test hooks are enabled.

Historical source provenance: accepted `ie4e3-win-20261201-132933-8f632032-evidence.zip` and WSL counterpart, 1,980 manifest entries and 928 deterministic paired records. Rejected F evidence: `ie4f-win-20261201-142537-776f56c6-evidence.zip` and WSL counterpart, 1,997 manifest entries. All local-only. At that original checkpoint consolidation and broader qualification remained pending; see the subsequent checkpoint below.

## Qualification and disposition (2026-12-03)

The historical PR #60 consolidation passed focused Standard validation and the 32-position Standard/COMP1 qualification (6,976 searches, 41,480 PV audits, 110,080,714 accumulator comparisons). Retain root threshold 13. The accepted shared source is now reconciled with PR #63 `fa0ef5c6d3aaa973502c5be3179b7b3e644e5a2b`, preserving the separately merged L5R.1 L-PST incremental mode 6, certified provider hash, H-PST/L-PST frame union, and policy 18. G0/G1 confirmed a WSL COMP1 non-NNUE regression; G2 specialization recovered the ordinary path but regressed NNUE with untrained PGO. G2.1 supplied equal mixed training to shared and specialized architectures. The shared traversal was faster or practically equal and avoided 16.57% more compiled code; reject G2 and accept mixed training. Historical WSL G2.1 evidence `ie4g21r3-wsl-20261203-002319-07adea8a-evidence.zip` (local-only, 1,890 verified manifest entries, 1,728 timing searches). Shared mixed-PGO vs historical main: MAT +0.19%, H-PST +0.72%, all NNUE +14.74%, active NNUE +20.44%. These are not current-main or Windows qualification results. Current-main qualification must compare main and candidate under equivalent mixed training, retain the ordinary-build control, and include L-PST regression/performance controls. ThreadSanitizer and authoritative Full CI remain pending.

## Optional COMP1 build with NNUE-aware PGO

`scripts/performance/build_ie4_optimized.py` wraps the existing local COMP1 builder and retains its 240 original MAT/H-PST training searches. It adds 216 NNUE-A searches using the frozen 54-root corpus (`ie4_nnue_training.json`, 48 original and six sparse roots) with QS and TT on/off. Profiles are merged unweighted. Use the same module and network from the locally built NNUE-A profile, verified by their full SHA-256 hashes. Supply `--module-sha` and, to enable incremental evaluation, the same digest in `--certificate`. The wrapper leaves the upstream optimized builder unchanged, adds explicit Node/certificate flags to its two build stages, validates profile coverage, and preserves the original compiler/PGO provenance. L-PST is not part of the accepted training schedule. Example (replace placeholder paths and digest; output must be a new no-space directory):

```text
python scripts/performance/build_ie4_optimized.py --repo . --output build/ie4-opt --compiler <absolute-clang-cl-or-clang++-path> --node <absolute-node24-path> --module <absolute-library-path> --module-sha <sha256> --certificate <sha256>
```

Use `python3` on Linux and optional `--cc` for the matching Clang C compiler. Profile-use executable is under `build/ie4-opt/use/`. The module path and pinned network must remain unchanged. To register an optimized executable use its actual path and digest, not the bootstrap executable's registration metadata. No automatic registration, default change, or redistribution is authorized.

## Final integration qualification (2026-12-04 UTC)

Accepted for integration preparation, not yet committed or merged. Exact pre-integration main: PR #63 `fa0ef5c6d3aaa973502c5be3179b7b3e644e5a2b`. The 18-file candidate was qualified on Windows and WSL in Standard and COMP1; all exported files are byte-identical across platforms. This preparation changes documentation only. Preserve L5R.1, default MAT, the public evaluator C ABI v2, search policy and fallback. No S3/S4 or contextual evaluator changes. The ordinary build compiles out IE4 hooks; a separately certified local native build enables the private ABI 6 path with root threshold 13 pieces (including kings). The exact module artifact is certified, not arbitrary third-party modules or runtime network bytes. Callers serialize evaluator lifetime/use/replacement; module callbacks do not re-enter the host. Independent concurrent sessions are supported by the exercised private contract.

### Direct exact-main performance

Aggregate NPS = sum of nodes / sum of median elapsed times per configuration. All three COMP1 arms independently trained using identical 240 MAT/H-PST + 216 NNUE searches; L-PST is measured but not a training input. 32 NNUE roots, two non-NNUE roots, QS/TT on/off, balanced six repetitions per configuration. Cross-evaluator ratios are not controlled evaluator microbenchmarks.

| Platform/build | Evaluator | Main NPS | Ordinary IE4 NPS | Certified IE4 NPS | Certified vs main |
|---|---|---:|---:|---:|---:|
| Windows Standard | MAT | 2,326,274 | 2,332,836 | 2,269,098 | -2.46% |
| Windows Standard | H-PST | 2,307,568 | 2,277,880 | 2,300,549 | -0.30% |
| Windows Standard | L-PST | 2,205,658 | 2,203,367 | 2,235,913 | +1.37% |
| Windows Standard | NNUE-A all | 1,075,603 | 1,069,329 | 1,153,753 | +7.27% |
| Windows Standard | NNUE-A active | 1,018,861 | 1,006,817 | 1,137,850 | +11.68% |
| Windows Standard | NNUE-A sparse | 1,176,300 | 1,182,149 | 1,179,084 | +0.24% |
| Windows COMP1 | MAT | 4,043,113 | 4,149,314 | 4,016,293 | -0.66% |
| Windows COMP1 | H-PST | 4,066,760 | 4,129,174 | 4,081,145 | +0.35% |
| Windows COMP1 | L-PST | 3,699,250 | 3,805,184 | 3,771,136 | +1.94% |
| Windows COMP1 | NNUE-A all | 1,417,412 | 1,432,865 | 1,555,366 | +9.73% |
| Windows COMP1 | NNUE-A active | 1,337,912 | 1,357,061 | 1,548,942 | +15.77% |
| Windows COMP1 | NNUE-A sparse | 1,559,887 | 1,567,449 | 1,565,345 | +0.35% |
| WSL Standard | MAT | 2,701,179 | 2,700,559 | 2,689,505 | -0.43% |
| WSL Standard | H-PST | 2,568,913 | 2,605,457 | 2,571,388 | +0.10% |
| WSL Standard | L-PST | 2,547,112 | 2,559,077 | 2,556,220 | +0.36% |
| WSL Standard | NNUE-A all | 1,448,613 | 1,459,072 | 1,552,816 | +7.19% |
| WSL Standard | NNUE-A active | 1,357,041 | 1,364,218 | 1,509,288 | +11.22% |
| WSL Standard | NNUE-A sparse | 1,616,255 | 1,633,670 | 1,624,847 | +0.53% |
| WSL COMP1 | MAT | 4,796,359 | 4,875,419 | 4,870,091 | +1.54% |
| WSL COMP1 | H-PST | 4,571,543 | 4,693,566 | 4,697,733 | +2.76% |
| WSL COMP1 | L-PST | 4,461,718 | 4,474,975 | 4,511,036 | +1.11% |
| WSL COMP1 | NNUE-A all | 1,932,952 | 1,943,770 | 2,134,691 | +10.44% |
| WSL COMP1 | NNUE-A active | 1,784,441 | 1,789,604 | 2,072,856 | +16.16% |
| WSL COMP1 | NNUE-A sparse | 2,216,504 | 2,240,436 | 2,237,278 | +0.94% |

Windows Standard MAT confirmation: same exact artifacts, 24 warmups, 432 timed searches, 144 matched groups, 18 repetitions per configuration; main 2,360,566, ordinary 2,403,969, certified 2,371,247 NPS. Certified vs main +0.45%, ordinary vs main +1.84%. The earlier -2.46% aggregate certified regression was not reproduced; small per-configuration variation remains. No further optimization is requested.

### Correctness and concurrency

6,672 validation searches, 2,112 matched timing groups, 336 differential/fallback searches, 38,824 completed-depth PV audits, 444 native regression test executions (development excludes m76_policy_build), 2,736 matched PGO training searches, zero deterministic discrepancies. Standard diagnostic builds performed 76,644,560 exact incremental-state/accumulator comparisons across both platforms. Certified MAT/H-PST/L-PST routes (1/5/6), adaptive/sparse NNUE and uncertified L-PST/NNUE fallback passed. Both L-PST suites included.

WSL ThreadSanitizer: Clang 18.1.3, all eight clean/racy standalone/shared-library controls behaved as expected; all 125 compilation units instrumented across production engine, hook engine, and actual upstream NNUE module; no suppressions. Four host regressions, 48 concurrent searches, 12,000 shared-host iterations, 16,000 generic calls, 64 quarantine checks, E1/E2/E3 scenarios 4/6/12. Fourteen UCI searches, 74 completed-depth PV audits, 42 exact historical comparisons, zero unexpected sanitizer reports. GCC runtime initialization was blocked by its address-space layout; Clang passed without security-setting changes. Dynamic testing is not proof of race freedom outside exercised paths.

### Evidence provenance (local only)

| Archive | SHA-256 | Manifest entries |
|---|---|---:|
| `i4i2-s-win-20261203-014559-8fdeefdd-evidence.zip` | `e4fe64ca581804b293a07d05ec9240a6ac3a4a97c320a019471588a99b47a9bf` | 1,808 |
| `i4i2-c-win-20261203-120256-12366136-evidence.zip` | `d6d5c451316207c82ec2a5db41b37609e851dfcd95c780d152b81fd3b1c43e47` | 1,835 |
| `i4i2-s-wsl-20261203-014559-8fdeefdd-evidence.zip` | `c9322767b73539a562a3b3f3f77f872626eba151329d180d310b7b1d8c351df5` | 1,806 |
| `i4i2-c-wsl-20261203-120256-12366136-evidence.zip` | `69b393ceafcfef5f666a17f46c3faab0433893c41677d9cd26eeb9c121fc813f` | 1,833 |
| `i4d-mat-win-20261203-132654-2e93a28d-evidence.zip` | `b618dfd701ffc869d6a33c543c09ca259c59f24365bbfd0b79f3fa58c8936458` | 464 |
| `i4d-tsan-wsl-20261203-211606-3ebd94eb-evidence.zip` | `b7b3ba930445bebc34c285fe76481029615401305698fbda824777d3fbc4fcca` | 45 |

All manifest entries verified. The WSL full source inventory (303 files) matches the sanitizer evidence exactly; Windows source exports match byte for byte, with checkout line-ending differences in unchanged files. Keep evidence ZIPs outside Git. No upstream code, network weights, binaries or generated profiles are committed. Authoritative committed-revision Full CI (all 54 gates, including m76_policy_build and applicable WASM tests), reference review if required, push, PR and merge remain separate approval gates. Do not infer Full CI or a strength gain from this qualification.
