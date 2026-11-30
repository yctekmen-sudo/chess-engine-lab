# E3 — accepted NNUE A research evaluator (2026-11-29)

Research acceptance: user accepted E3 on 2026-11-29. Exact qualification baseline: PR #59, `c9975d4b0c9e94ddc343914a66e953ec2cc1d071`. See [NNUE A build and registration](../evaluators/nnue-a/README.md). This candidate integrates the optional local evaluator recipe; no search source, ABI, default evaluator or WASM change. Isolated integration validation passed on both platforms; committed Full CI and publication remain pending. The separate accepted controller mate-distance patch is not part of this integration; it was applied only to isolated tournament builds. The Windows persistence failures also remain separate.

## Accepted configuration

HalfKP NNUE Probe `edcd97e998b0299f952786c68fe37f04a7ed7f0d`; `nn-04cf2b4ed1da.nnue`, SHA-256 `04cf2b4ed1da5af054bbba92d559b43d41be8fdbc174b63a4bdaaec140a465c2`. ABI v2 White-perspective cp, module `org.chesslab.experimental.e3.nnueprobe` version 1.0.0, `{}`. Native external snapshot path, no incremental NNUE. Standard QS on and SEE ordering, no SEE/delta pruning (policy 0). Numeric TT explicitly true for qualified runs; 16 MB for games. No experimental policy override. Material remains default; C1 remains selectable. E3's objective was to obtain a stronger evaluator for selective-search research, not to optimize NNUE throughput or distribute pretrained binaries.

## Evidence (historical, local-only archives)

- E3.3 Windows `e33-nnue-win-20261129-162747-196bccb7-evidence.zip`, WSL `e33-nnue-wsl-20261129-164516-653b41f2-evidence.zip`: 1,114 searches each, zero semantic differences, 11,048 completed-depth PV legality audits combined. 2,262 manifest entries verified. The 243 distinct A records serve as the integration behavior oracle.
- `e33-nnue-games-matefix-20261129-172307-4d48d8ef-evidence.zip`, `e33-nnue-games-continuation-20261129-205652-cb5ff37f-evidence.zip`: paired openings, 100 ms/move. Unresolved/invalid games are not scored. Mate-distance fix applied to controller only (not in merged baseline); no engine-search failures after fix. Windows file persistence failures in I/J are technical, not chess losses. A vs C1 archive has summary only; individual games not independently audited here.

| Policy | Fixed-depth nodes | Tactical hits / 204 | Mates / 32 at d5 | Equal-time vs A (W/D/L/other) | Resolved score |
|---|---:|---:|---:|---|---:|
| A (unpruned) | 59,387,724 | 34 | 12 | reference | 50% |
| C (SEE <= 0, checks protected) | 34,609,308 | 42 | 12 | 5/10/15/2 | 33.3% |
| I (SEE <= 0, delta 0, checks protected) | 30,368,242 | 44 | 12 | 8/7/15/2 | 38.3% |
| J (existing Material/C1 policy) | 26,707,661 | 42 | 12 | 9/2/19/2 | 33.3% |

A vs C1: 27/2/0/3, 96.55% among 29 resolved games; 87.5% even if all unresolved games score zero. C, I, J are not selected for NNUE, despite fixed-depth savings and aggregate tactical improvements. Samples are small and not definitive Elo estimates. I vs C1 not needed to accept A. Ethereal and incremental NNUE deferred. No inference about actual strength of existing Material/C1 pruning policies. Future selective-search work is separate and must use paired direct exact-main performance comparisons, tactical/mate diagnostics and equal-time strength tests. NNUE A found published Arasan #9 move `d3c4` at depth 6. Do not interpret exact fixed-depth agreement as a general minimax or equal-time-strength guarantee.

## Integration validation

Local-only reviewed evidence (2026-11-29):
- `e3-integration-win-20261129-233451-38f69322-evidence.zip` SHA-256 `de5b61422a1ffe85a2e19f9f31645b8aedf8a5a6b04918faef59d9b9a4f094d5`.
- `e3-integration-wsl-20261129-233451-38f69322-evidence.zip` SHA-256 `ef8a93b72a4186e7b4a54986ecef466a53a3d7f3b631dedf53568315b34b6ecf`.

Both archives passed: 991 manifest hashes, 918 completed searches, 216 exact-main paired observations, 459 cross-platform matches, 486 historical NNUE A reproductions, 4,876 PV legality audits, and 12 upstream oracle comparisons. Registry registration, persistence and duplicate prevention passed in isolated workspaces. All baseline/candidate scores, PVs, nodes, evaluator calls and TT metrics matched. Median of three repetitions per configuration; summed nodes divided by summed median time:

| Platform | Evaluator | Main NPS | Candidate NPS | Change |
|---|---|---:|---:|---:|
| Windows | Material | 2,447,740 | 2,456,859 | +0.37% |
| Windows | C1 | 2,342,067 | 2,331,708 | -0.44% |
| Windows | NNUE A | 1,078,295 | 1,082,920 | +0.43% |
| WSL | Material | 2,659,736 | 2,692,944 | +1.25% |
| WSL | C1 | 2,481,882 | 2,515,119 | +1.34% |
| WSL | NNUE A | 1,265,196 | 1,257,245 | -0.63% |

No material performance regression observed; timing differences are small. Candidate file content matched across platforms after CRLF normalization. Only this report and CURRENT_STATUS were updated after review, to record validation and authorization. The seven evaluator packaging files are unchanged. Full CI and separate publication authorization are pending. The actual workspace has not been modified. The independent controller fixes remain excluded.
