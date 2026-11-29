# IE — eager incremental evaluation integration

Accepted IE3 production candidate, 2026-11-29. Exact pre-integration main (merged PR #58): `00b349c56b258a9778a3685fc24a9e23aa6550a6`. User accepted IE1-A, IE2-A and IE3; IE1-B (lazy) rejected for the current search and IE1-C (hybrid) deferred. No search-policy, playing-strength, material/PST parameter, evaluator C ABI v2, score-unit, TT, controller or GUI change is intended. Material remains the packaged default; C1 remains selectable and the principal playing-strength reference.

## Implementation and compatibility

* Native rules search maintains a White-perspective static material score by inheriting the parent score on zero-delta moves and applying exact capture/promotion deltas, including en passant. Configured material weights are resolved once per traversal. The initial score is established through the existing evaluator path; terminal/claim/TT/search policies are preserved.
* C1 uses an eight-byte state (signed 32-bit material/non-king PST balance, signed byte MG and EG king PST differences, unsigned byte uncapped phase, one padding byte). Move deltas preserve exact signed interpolation and truncation, with phase capped only at scoring. Castling updates king and rook; promotion, capture and EP update affected contributions. The state is in optional inline 66-slot traversal storage (528 bytes of payload), engaged only for C1; no per-move heap allocation. The production candidate removes lazy/hybrid experimental paths and incoming-parent bookkeeping.
* Native compatibility is tied to the build-generated SHA-256 of the packaged provider library; linked providers use actual entry-point identity. Unknown artifacts, other evaluator implementations/configurations and generic rules adapters retain the snapshot ABI path. This is an exact-build compatibility check, not a security boundary against concurrent adversarial artifact replacement. Diagnostic counters and differential checks compile out by default; `CHESS_LAB_IE_DIAGNOSTICS=ON` enables the separate verification build. The evaluator ABI remains position-only, including for external plugins.
* `PreparedNode` 160 bytes and `OrderedMove` 24 bytes on both tested compilers, unchanged from main. Material score occupies existing padding. Production Traversal 4,344 bytes versus 4,368 in experimental IE2. This is per traversal reserved storage, not a claim of zero overall memory increase versus main.

## Direct performance comparison with exact main

Evidence: local-only `CELab-IE3-evidence-20261129T060203Z-367e7926.zip`, SHA-256 `7699a9520af40a16f007d91cc89378343c66e2eb8ecd44c3ee5a13443f3fca5c`. All 4,252 manifest entries independently verified; frozen and candidate source inventories match across platforms. Standard Release compares exact main, accepted IE1+IE2 experimental path, and IE3. COMP1 uses independent O3/native/Full LTO/PGO generation/use builds of exact main and candidate with the existing pinned training corpus. Three positions (initial d6, Kiwipete d5, endgame d6), QS off/on, five TT modes (off, numeric cold/warm, hint cold/warm), both evaluator families. Six balanced blocks for standard, four paired ABBA blocks for COMP1; 3,120 measured observations total. One common benchmark-only extension to `search_performance.cpp` supports custom weights; it is not included in the integration commit. All timed default configurations use the same harness for the corresponding builds. No engine production-source difference from the accepted candidate is allowed at commit preparation.

Aggregate NPS = sum of nodes divided by sum of median elapsed search times for the matched configurations (not an arithmetic mean of per-position NPS). MNPS, rounded:

| Evaluator | Platform | Build | Main MNPS | IE3 MNPS | NPS gain |
|---|---|---|---:|---:|---:|
| Material | Windows | Standard | 1.962 | 2.313 | +17.91% |
| Material | WSL | Standard | 2.218 | 2.541 | +14.56% |
| C1 | Windows | Standard | 1.780 | 2.139 | +20.12% |
| C1 | WSL | Standard | 2.015 | 2.346 | +16.45% |
| Material | Windows | COMP1 | 3.285 | 3.850 | +17.21% |
| Material | WSL | COMP1 | 3.897 | 4.591 | +17.82% |
| C1 | Windows | COMP1 | 2.995 | 3.582 | +19.60% |
| C1 | WSL | COMP1 | 3.521 | 4.075 | +15.74% |

Standard IE3 versus the accepted experimental implementation: material +0.81% Windows/+0.24% WSL, C1 +2.09% Windows/+0.48% WSL. Across 240 platform/build/evaluator configurations 233 improved. Seven regressions (NPS change): Windows COMP1 C1 endgame QS-off numeric warm −16.61%, initial QS-on numeric warm −6.29%; WSL standard C1 initial QS-off numeric warm −0.74%; WSL COMP1 material endgame QS-off numeric warm −0.02%; WSL COMP1 C1 initial QS-off numeric warm −1.16%, initial QS-on numeric warm −0.88%, endgame QS-off numeric cold −4.49%. Warm measurements are generally submillisecond. These are finite workloads on one desktop, not universal speedup or playing-strength evidence.

## Isolated development validation

Both Windows and WSL passed: 138 standard native CTest executions and 69 COMP1 native CTest executions per platform; 8,757 standalone C1 arithmetic transitions per platform; 1,912 search observations per platform (1,560 timed); 167,636 material and 209,843 C1 differential checks per platform, including warm population. Cross-platform 1,912/1,912 search records; 2,388 independent candidate-to-baseline comparisons; no search-result, node-count, PV or TT-statistic differences. 480 paired COMP1 training records matched (240/platform). Special moves, phase, custom weights, linked/provider identity and byte-distinct artifact fallback passed. The new permanent arithmetic oracle is registered for native/WASM. Development excluded `m76_policy_build`; no Full CI claim follows from these data.

## Integration gate

This document records accepted native development evidence, not a completed authoritative Full CI or a merged PR. The integration kit regenerates and verifies every source blob against the accepted IE3 inventory (excluding the temporary common benchmark harness extension), records the exact committed tree, and invokes the unchanged `scripts/validation/full-ci.ps1` on the clean isolated commit. The existing approved reference is not replaced automatically. All 54 gates, both workers, WASM and historical reference review must be verified before publication; merge remains separately authorized. No further engine investigation is included; S3.1 LMR remains the next planned investigation after integration.
