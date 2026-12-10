# Chess Engine Lab — Current Status and Next Actions

**TKE research checkpoint (2026-12-07):** TKE-0a numerical investigation and independent Stage I qualification accepted (2,048 root/position-disjoint holdout positions, 80 native configurations, all hard gates passed; evidence local-only). QKAll16 selected: B8 policy TV 5.084% → 3.447%, expected-score MAE 1.000 → 0.613 pp vs All16; B32 measured throughput +5.12%, residual cross-batch errors retained as known limitation. See [numerical report](tke-numerical-architecture.md), [roadmap](tke-architecture-roadmap.md) and [evidence index](../research/tke/configs/evidence-index.json). Historical research baseline `28ef92c55aa3e56eb29641fc203ab35453206827`; foundation candidate prepared against `8727e29bf98ff41ee5acbe015c7c9407e0fe9053`. Focused foundation rebuild/parity and timing validation accepted: 3 fresh builds, 32 configurations, 96 historical prediction hashes and 140 intermediate trace hashes matched; all 3 SASS files identical. QKAll16 B1 latency +22.89%, B8 −9.05%, B32 +0.20%, B64 −0.06%; B1 equivalence not established. Local evidence `TKE-foundation-v1-evidence.zip` SHA-256 `be6c60b3c722827dfffb9f94ceccb87a24b8dceb3e1b3c0829ebd429eb4bb7f6`. Source-only licensing review recorded; no production changes, commit, publication, merge or Full CI authorized. That checkpoint preceded the merged PR #68 foundation and subsequent TKE-1 work. Separate CG-NNUE/engine research unaffected.

**TKE research checkpoint (2026-12-08):** TKE-1 residual projection/sensitivity investigation executed against merged PR #68 `818ab29c6f26693907ed0ccad8b981337bf17c62`. TKE-1a/1a.1/1a.2 accepted, G16 independent PCA preferred (G8 secondary); TKE-1b completed (105 configurations) and proceeded to 1c. TKE-1c completed (23/23 configurations; 58.27 s); final acceptance proposed. HC768 vs uniform 768 at matched modeled cost: policy TV 5.355% → 4.115%, expected-score MAE 1.069 → 0.623 pp; modeled 22.5% savings vs original BT4. These are FP32 full-width projection-oracle results, not deployed speed or playing-strength claims. Local-only `TKE1c-v1-evidence.zip` SHA-256 `dc32ca62eef611003e1bbb451605c37477e972fe20c22440c705a46f849544cf`; preceding archives indexed in [roadmap](tke-architecture-roadmap.md). Cumulative TKE approximately 3862.72 s; training zero. User requested revised heterogeneous joint-optimization roadmap: next proposed TKE-2a FFN sensitivity followed by TKE-2b residual × FFN interactions, then attention/GAB and joint architecture search. No new experiment execution, production code, numerical changes, training, Full CI or CG-NNUE expenditure authorized by this documentation update.

**CG-NNUE research checkpoint (2026-12-07):** IART-N1 completed (36 models, 432 epochs, 2,000 fresh held-out positions); local square policy top-move agreement 21.20% vs matched dense 14.48% and dynamic relational 19.38%, with no demonstrated static value advantage. User approved the CG-NNUE name and [architecture roadmap](cg-nnue-architecture-roadmap.md). Explicit attention research suspended. Evidence `IARTN1-v1-evidence.zip` SHA-256 `1960f511aac9fab4718ebda1e6c9372e910577a514d4913475d968c77046ab0e` is local-only; roadmap indexes earlier archives. Approximately 9h48m of original research budget remains. Next CG0: frozen-model incremental spatial accumulator and value-only folding feasibility, proposed 30-minute ceiling; not yet executed. No production code, model weights, default evaluator, search policy, or integration acceptance changed. Separate TKE and engine development remain unaffected. Repository reference when preparing roadmap: `28ef92c55aa3e56eb29641fc203ab35453206827`.

**IE4 integration preparation (2026-12-04 UTC):** User accepted the shared incremental NNUE architecture (root threshold 13, mixed NNUE-aware PGO, no G2 specialization) and requested integration. Exact pre-integration main PR #63 `fa0ef5c6d3aaa973502c5be3179b7b3e644e5a2b`. Windows/WSL Standard and COMP1 qualification passed (6,672 searches, zero deterministic discrepancies, 76,644,560 exact incremental checks); active NNUE COMP1 gains +15.77%/+16.16%. Windows Standard MAT confirmation +0.45% certified vs main; WSL Clang ThreadSanitizer actual-module tests passed. Preserve L5R.1 and MAT default. See [IE4 final qualification](ie4-incremental-nnue.md#final-integration-qualification-2026-12-04-utc). Local commit, authoritative Full CI, reference review if required, publication and merge are pending separate approvals. No further IE4 experiments planned.

**L5R.1 integration checkpoint (2026-12-03 UTC):** User accepted incremental L-PST for independent integration. Exact pre-integration main PR #62 `4c367f0b154814e5582650787404bef4e712d19e`. Standard Windows/WSL focused development validation passed, +13.82%/+13.63% paired NPS vs exact main; 3,770 matched cross-platform observations, zero deterministic differences. See [L5R.1 validation](lpst-fastpath-validation.md). Committed Full CI, any required reference review, publication and merge remain pending. Contextual research overlays excluded; next L5B.1b–e, L5C, L6, L7 after integration.

**L-PST integration checkpoint (2026-12-02 UTC):** User accepted the frozen PS5.3 L-PST candidate and naming catalog and authorized local integration commit and committed-revision Full CI. Exact pre-integration main: `9e1d60c6ab803034097bcc62d8a3f59625e3ad85`. Windows/WSL Release validation passed: 288 paired exact-main search observations, 360 cross-platform deterministic comparisons, 3,720 ABI checks, six archived PS5.3 reproductions. See [evaluator catalog](evaluators.md#integration-validation-2026-12-02-utc) for benchmark results and evidence hashes. L-PST is opt-in native-only; MAT remains default. Full CI, reference review if required, publication and merge remain pending. No contextual, controller or selective-search changes included.

**E3 integration checkpoint (2026-11-29):** User accepted E3 and authorized the isolated integration commit and committed-revision Full CI. Exact pre-integration main is PR #59 `c9975d4b0c9e94ddc343914a66e953ec2cc1d071`. Windows/WSL integration validation passed: 918 searches, 216 exact-main pairs, 459 cross-platform matches, 486 historical NNUE A reproductions, 4,876 PV audits, 12 oracle comparisons and isolated registry persistence. Material remains default; C1 is the native positional control; NNUE A is the stronger research reference. See [E3 integration results](e3-nnue-a.md#integration-validation). Committed Full CI, reference review if required, PR publication and merge remain pending. Actual workspace registration remains a separate local action. No controller mate-distance or persistence fix is included.

**IE incremental evaluation (2026-11-29):** IE1-A, IE2-A and IE3 accepted. Based on exact merged PR #58 `00b349c56b258a9778a3685fc24a9e23aa6550a6`. Standard and COMP1 Windows/WSL development validation passed with unchanged scores, PVs, nodes and TT statistics. Material remains default, C1 selectable; exact ABI unchanged. See [incremental evaluation integration](ie-incremental-evaluation.md) for direct baseline performance, source and evidence provenance. Committed Full CI, historical-reference review and PR publication are pending; no merge or reference replacement authorized. S3.1 LMR follows integration.

**E2 research checkpoint (2026-11-27):** PR #57 merged at `30dae10bc3c761704876422aeda65a1463592fa6`. E2.3/E2.3b playing-strength experiments validated (448 games); C1 defeats all learned candidates. Material remains the default; C1 is the strength reference. No learned engine changes accepted. See [E2 research checkpoint](e2-research-summary.md). Optional [playing-strength tooling](playing-strength.md) is a tooling-only integration candidate; local validation and separate publication gates apply. Next engine investigation: S3.1 LMR.

**S2.1 + E1-C1 pre-commit candidate (2026-11-25):** v3 standard and COMP1 Windows/WSL evidence passed; material remains default, C1 selectable. PST attribution/extraction and focused revalidation prepared. See [review](s21-e1c1-precommit-review.md). Historical PV/reference approval, committed Full CI and separate publication authorization remain pending.

**S2.1 + E1-C1 production candidate (2026-11-25):** Based on merged PR #56 `f0145804513740993fd9b4543e7d29716327952a`. Material is packaged native and bundled default; C1 is selectable. Consolidation validation and publication pending. See [S2.1 PVS and E1-C1](s2-pvs-e1.md). S2.2 aspiration investigation is deferred and excluded. Older entries retain historical scope.

**S2.0 accepted development candidate (2026-11-25):** PR #55 is merged at `0a23602e30ec0151200f5b874902b5c49d499e27`. The integer-centipawn migration passed standard and COMP1 optimized Windows/WSL development validation and was explicitly accepted. See [S2.0 scoring contract](s2-centipawn.md) and [paired validation results](s2-centipawn-validation.md). The committed-revision 54-gate Full CI, historical-reference review and separate publication/merge approvals remain pending. Older dated entries describe their historical scope.

## S1 production consolidation — accepted local candidate, 2026-11-24 (America/New_York)

Exact pre-S1 main `84ea6ba22ffc52a5a4c42e5218c969052c0e99cb`. The user accepted production v2 after Windows/WSL native validation in `CELab-S1-production-evidence-s1prod-20261125T042518Z-6e77aa73.zip`. 384 native tests, 20,660 frozen search records, 256 additional verification searches and 600 PGO training searches completed; all 36 exported production files matched across platforms. Final commit preparation updates documentation and removes one trailing LF from `scripts/performance/targeting.py` (no Python AST or meaningful-token change); all other validated non-documentation bytes are preserved. See [S1 production validation and performance](s1-production-validation.md) and [policy/build workflow](s1-production.md).

Same-configuration QS-off NPS gains vs main: Windows MSVC +24.12%, WSL GCC +21.66%, optimized Windows Clang +34.82%, WSL Clang +32.56%. QS-on elapsed time fell on all four configurations. No aggregate tactical strength gain established. Native O3 + Full LTO + PGO is the accepted opt-in local configuration; portable builds remain supported.

The candidate is not merged. Local commit preparation and a single committed-revision Full CI run are next; reference review, publication and merge remain separate gates. No historical reference replacement is authorized. Older checkpoints below describe their historical scope, not current publication status.

## C1+C2+C3 accepted stack — 2026-11-14: draft integration candidate

C1 (packed UCI text comparison, conditional canonical resort, promotion validation),
C2-A (guarded exact native-type dispatch), C2-B (snapshot bitboard accumulation),
C3-A (cheap repetition-identity fields first), and C3-B (same ordering plus
one-byte piece-array memcmp) are **accepted experiments**. The stacked
integration uses **C3-B, which incorporates C3-A**, not two competing equality
operators. No previous B4/T1 accepted defaults are changed.

The stack is based on merged T1 main commit
`072032c0d086dbe37a5b7afd796424b283f0ba53`, tree
`dc1d2d03482fc8c1401ed3172c3c0b18a680bd23`.
Five source blobs match the independently validated C3-B combined-overlay
Git hashes exactly. Source evidence: `CELab-C1-evidence-c169e35d(4).zip`,
`CELab-C2-evidence-c252a530(1).zip`, and
`CELab-C3-evidence-c3952dd8.zip`.

Draft PR #49 (`feature/c1-c2-c3-accepted-stack`) contains the accepted
C1+C2+C3-B implementation, benchmarked as clean committed source
`fb25990f3b8a32114d916fcd3f67783fb0a3d604` (tree
`92a9d2d70c0c0d855e5a41f9d0b5940cf298d2f6`). The direct
same-host/same-toolchain benchmark against merged `origin/main` completed
2026-11-14: `CELab-Cstack-direct-evidence-cs8c6589.zip`.
Windows / Linux TT-off elapsed time saved **15.84% / 19.71%** and numeric
cold **15.88% / 18.45%**; all five TT modes and all 11 workloads improved
by median on both platforms. There were 660/660 raw benchmark observations,
184/184 native CTest executions, zero reported or independently observed
per-run search-result/TT/node mismatches, and 1471/1471 matching evidence
SHA-256 manifest entries. See
[`c-stack-integration-performance.md`](c-stack-integration-performance.md)
for exact summed-median methodology, per-mode comparison and Perft5 outliers.

**Still pending:** full clean committed 54-gate Windows/WSL/controller/GUI/WASM
CI and its historical-reference review, followed by separate merge approval.
The post-benchmark performance/status documentation updates change Git commit
but not the benchmarked engine source. Draft publication does not authorize
Full CI, merge or reference replacement.

## T1 accepted TT integration — 2026-11-13: isolated validation passed, PR preparation authorized

The eight approved optimizations (T1.1a, T1.1d.2 C, T1.1fH, T1.1h C,
T1.1i, T1.2a.5B, T1.2a.7 Mode 3 and T1.3a B2) have been reconstructed
on B4 merged `main` at `6e01eb17dc331261bc8fa823150f16a368920b97`.
The user's isolated Windows/WSL integration evidence from
`CELab-T1-integration-evidence-t1int-20261113T164656Z-49236.zip`
reports **PASSED**: 23/23 native tests per Windows B4 Release/Debug,
Windows candidate Release/Debug and WSL candidate Release/Debug;
270/270 benchmark records; 90 deterministic replay checks; and 45
cross-revision result comparisons. All tested best/PV checksums agreed.
These are isolated native results, **not** the authoritative 54-gate Full CI.

Against B4, the accepted candidate improved numeric cold time **60.81%**
(2.55x), hint-cold **25.80%**, hint-warm **71.41%**, and same-root
numeric-warm **99.77%**, while TT-off **regressed 2.23%** with unchanged
node counts. The warm numeric result represents re-searching a prepopulated
identical position, not ordinary full-game speed. See
[`docs/t1-integration-performance.md`](t1-integration-performance.md) for
five-mode methodology, raw-evidence provenance, full comparison, caveats and
required pre-merge gates.

The user authorized preparing a T1 integration PR. The PR publication kit
copies the exact SHA-256-verified eight accepted source/test overlays; it
does not include rejected T1.3b experiments or Claude's C1–C3 suggestions.
Full committed-revision Windows/WSL CI and PR review remain mandatory before
any merge. No production merge is authorized by this checkpoint.


## C4-02 scoped native batch encoder — 2026-11-08: local Tier 1 passed

Isolated branch `experiment/c4-02-scoped-batch-encoder`, frozen baseline
`86f907f8aeb24a86605c3dd76e42b2db053db6fb`, tree
`4f9f7443983ca435d488fe6ed1c1d50edaf28c8e`. The uncommitted candidate validates
native Core/Pos types once during synchronous nonempty batch construction,
retaining every member's invalidation/owner/frame/ordinal check and the checked
single-member helper. Cancellation/failure ordering, formatter, J1 sorting,
ownership, claims, history, TT and public contracts remain unchanged.

Executed Windows x64 Release serial ABBA and separate BAAB confirmation showed
paired sequence reductions of Initial d6 off **4.87% / 5.55%**, Tactical d6 off
**5.69% / 6.26%**, C17 d5 off **7.47% / 7.85%**, and C18 d5 off
**10.51% / 9.54%**. All control aggregates also improved; the fully inactive
synthetic control was near neutral. Individual adverse observations remain in
the evidence. These are finite-corpus, single-desktop results without affinity
or thermal isolation, not universal speedups or playing-strength evidence.

Exact public output/full PV/work, semantic TT state and full committed B2 nodes
matched. Timing retained 5,360 measured invocations / 12,344 depth records across
112 processes. Focused Windows Debug/Release, Linux Release and pinned WASM
Debug checks passed for the affected contracts, with B2/P1/NONE coverage.
The first Debug private-test injector caused a CRT abort/timeout; the corrected
injector and final private test passed on all selected builds. A timing-summary
parser error reused the four completed observations; no timing process retried.
Original failures, corrections and slower observations are preserved.

All reports/raw evidence are **ignored, local-only** under `work/c4-02/`, led by
`report.md`, `risk-review.md`, `token-usage.md`, `source.patch`, identities and
command manifests. C4-01 source/evidence was preserved and its investigation
was not rerun. Token accounting includes the fresh main session and linked
platform Guardian; active-session totals require external finalization.
Recommend advancing this exact Tier 1 patch for independent ChatGPT review.
No Full CI, commit, push, PR or merge was run or authorized by this result.

## Approach B cross-revision comparison correction — 2026-11-06: proposed

The first live one-command Full CI run at production SHA
`0e4ed6827907b0ce9f21515c15552b2c2a59f2c3` completed 54/54 gates with
both worker exits zero, seven matching deterministic sets (7,797 records),
no model calls/retries/interventions, and clean before/after/final source on
both platforms. The original sealed analysis recorded
`reference_review_required` with four whole-tree tracked/index fingerprint
differences against the older approved reference
`90b6e32ab1e3793d3d69782b2cf06909b74a59bc`.
Those differences arise from committed documentation/validation-tooling
changes, not source mutation. Original classification and evidence are retained.

A tooling-only analyzer correction is proposed: same-commit fingerprints stay
strict; cross-commit source identities are each verified independently; Git
diff paths outside `AGENTS.md`, `docs/`, `scripts/validation/` require
explicit review; evaluator/toolchain/deterministic comparisons remain strict.
Nine focused synthetic comparison tests passed offline; historical sealed
evidence still requires reanalysis using the corrected analyzer on Windows.
No Full CI rerun or automatic reference promotion is authorized.

## Approach B default-workflow follow-up — 2026-11-06: draft implementation

PR #39 is proposed (not merged) on production main
`9eaccba8dfbdeab786f37f5edc1bc1b0eaa1183c`. Adds the single-command
PowerShell launcher, clean per-commit Windows/WSL validation clone selection,
reference revision/tree verification, and explicit
`reference_review_required` status for passing Full CI whose
cross-revision fingerprints need human review. Corrects the original analyzer
assumption that the historical reference Git tree must equal the candidate.
Changes AGENTS.md, docs/local-ci.md and validation README accordingly.
Existing 54-gate CI policy and engine code remain untouched.

Offline focused workflow tests: **22/22 passed** on Linux using mocks; B1's
historical captured-evidence suite and live Windows PowerShell/WSL tests
were **not rerun** in this review. The new one-command workflow must be
qualified in the user's physical environment before relying on it as default.
No Full CI invocation, source reset, GitHub CI or production merge occurred.

## Approach B local validation — 2026-11-06: B2 qualified, tooling PR proposed

Production source SHA `bcfe5082d67a5bfc78f6c763f47897673633ee09` and Git tree
`934b5733357ce1c6274c6a3a0fb0fdb12ea508f1` remain frozen.
The optional deterministic runner and evidence analyzer in `scripts/validation/`
reuse the unchanged `scripts/ci/` Full policy. B1 passed 45/45 focused tests.
A2 Codex-directed and B2 model-free runs each passed authoritative 54/54 Full CI;
B2 matched all seven reference deterministic fingerprint sets, with zero
model calls in its runner, zero automatic retries and zero interventions.
A1's failed no-gate attempt is preserved separately. B3 cost accounting
is maintained as local evidence; API-rate proxies are not actual Codex credits.

The new scripts are proposed for a **tooling-only review PR**, not yet merged.
Keep historical validation evidence local, and run future Full CI on clean
independent Windows/WSL worktrees. G remains excluded from production.

## Experimental publication checkpoint — 2026-11-04: A+B+D

Feature `feature/implementation-efficiency-abd` is based on production ancestry
`90e30a29921fe5566f0de329af0c34c772de0bb0` for draft experimental review.
A reserves move-list capacity; B batches eligible positive-depth native nodes
unconditionally and caches checked move materialization; D formats native UCI
text directly in the eager and batch paths. Only the two implementation files
change. Rejected history-aware variant C is excluded; interfaces, sorting,
ordering policy and TT logic retain the frozen behavior.

Publication verification executed 2026-11-04 on Windows x64/MSVC
19.44.35229.0 Release, B2: all six search suites passed once (6/6, 8.47 s).
The implementation matches the tested A+B+D experiment byte-for-byte; combined
patch SHA-256 `fdbbf69d82a374606b7d3bf76bb2420f66b825f791432b5549cb8feeb3622715`.
The A+B intermediate matches recorded patch SHA-256
`1ba6cfe6bc98d763aaf8900451f5745476f6f58e21c55cf2c3556a4c6ec5d2f0`.

Historical Tier 1 reports remain ignored/local-only under
`work/implementation-efficiency/{reserve-capacity,positive-depth-batch,native-uci-formatting}/`.
Their separate incremental timing sessions are not additive or a direct
A+B+D-versus-production measurement. B's Repetition regression remains a known
tradeoff; short-control timing uncertainty and the existing unrelated GUI audit
findings remain unresolved. No authoritative Full CI or cross-platform
qualification of the combination has run; production acceptance is pending.
Final feature SHA and draft PR URL are recorded in the PR and ignored/local-only
`work/implementation-efficiency/publication-abd-20261104/publication.json`.
This publication does not authorize merge or marking the PR ready for review.


## Current checkpoint — 2026-10-29: B2 per-node A+B production candidate

The user approved freezing the exact screened A+B implementation for a feature
commit, one authoritative Full local CI run, and a draft PR conditional on all
54 command gates passing. Merge is not authorized. The baseline is merged M7.6
at `cbb3eb9db8c4ef037433978611e177f92d1d4e2a`; primary Windows/Linux main
checkouts remain clean there while isolated feature/validation worktrees are used.
B2 remains the default; P1/NONE remain selectable and covered by the local suite.

A reuses count one only at certified native claim-free leaves and retains the
count-boundary cancellation poll. B skips native claim scans only with distinct
supplied history and halfmove clock below 99. The production candidate is the
exact union of the accepted patches: no additional heuristic, TT change,
claim-summary flag, public-interface or evaluator change is included.

Ignored/local-only screening evidence:
`work/b2-per-node-ab/screen-20261029T034249Z/`. Six relevant native suites and
27 focused cases per image passed; 25 completed-depth/retention comparisons and
72 timing invocations (392 depth records) preserved exact results and deterministic
work. These are Tier 1 results, not an authoritative Full CI pass.

Contemporaneous two-block paired reductions versus frozen B2 were Initial d6
off 4.91%, Tactical d6 off 3.54%, and Middlegame d4 hint-warm 3.10%.
Direct comparisons against A alone were 3.40%/4.40% for Initial/Tactical;
against B alone 2.05%/1.64%, with a near-neutral block in each, so sufficient
incremental value over B remains unconfirmed. C17 d5 hint-cold was 1.48% slower
and adverse in both blocks; Repetition's short inactive control was 5.14% faster
and cannot be attributed to either shortcut. These are single-machine screening
observations, not universal gains or playing-strength claims. The review
recommended investigation; the user subsequently selected this exact combination
as the production candidate for Full CI and final PR review. Correctness acceptance
does not resolve the timing uncertainties.

At this checkpoint, authoritative Full CI and draft publication are pending.
The post-commit results and exact tested SHA will be recorded in the draft PR and
local publication/CI reports without rewriting this pre-validation checkpoint.

## Historical local checkpoint — 2026-10-28: M7.6 reversible ordering candidate

Primary Windows main is clean at `bc3f465f8d236a2cdb9cb27f3e30c520fd621040`
(merged G1b); Linux primary remains clean on its preserved Variant F main.
The M7.6 integration lives in an isolated feature worktree, uncommitted and not
published. B2 is the default, P1 and NONE are selectable by one CMake setting;
no new heuristic is included. See [the policy guide](m7.6-ordering.md).

The user accepted B2 after the completed adoption evaluation at
`work/m7.6-adoption-evaluation/experiment-20261028T024738Z/` (ignored/local-only).
B2 broad d4 geometric/aggregate reductions were 11.48%/15.43%; original d5 subset
47.96%/60.66%. Accepted adverse results remain C17 d5 off 32.42% slower and broad
d4 hint-cold 1.78% slower; hint-warm is near neutral. P1 remains functional and
retained for easy switching, despite its larger footprint and aggregate cost.
No playing-strength or universal speedup claim is made.

Integration evidence is local-only under
`work/m7.6-production/integration-20261028T162633Z/`. Its final report separates
fresh correctness, exact frozen work-record parity and performance from prior
experiments. Any dirty-tree Full run is non-authoritative regardless of passed
gates; clean-commit acceptance, commit and publication need separate approval.
Historical evidence below is unchanged and is not current Git/PR status.

## Historical local checkpoint — 2026-10-26: M7.5g.1b review pending

Variant F is merged through PR #29 at
`a59dc752de40bffe43caba9cf7b8f0d46cb87b77`. G1b is an uncommitted independent
worktree on `feature/m7.5g1b-boolean-history`, based directly on that commit.
The rejected map-based G1 primary worktree and its evidence remain unchanged;
they were not used as production source. Linux primary remains clean on main.

G1b initializes one duplicate-history Boolean at the root, reuses terminal()'s
existing current occurrence count for child state, restores the parent scalar
by noexcept RAII and uses linear prospective membership only when parent history
is distinct. No per-edge map/hash bookkeeping, new cleanup allocation, history
cutoff, generic count() change or Variant E/F/TT policy change is included.
Early terminal and synthetic claim-only paths consume no pending child flag.
Root initialization remains a one-time pairwise scan; extreme-history setup
latency beyond measured fixtures is not claimed solved. Internal polls change
from pairwise scan polls to boundary/linear-membership polls.

Ignored local evidence: `work/m7.5g1b/experiment-20261026T162959Z/`.
All 1,600 canonical processes, 6,784 general completed-depth records and
286,624 measured long-batch searches preserve exact results and deterministic
work. Initial d6 off improves 4.62%/4.05%; tactical d4 off 0.96%/1.97%;
distinct49 d2 off 57.88%/57.83%, distinct97 81.29%/81.17%, distinct129
90.62%/90.70%. Middlegame and persistent sequence improve. Repeated113 is
near-neutral or faster; it does not show G1's large regression. Retained adverse
observations include repetition d4 hint-warm -0.30%/-1.15% (paired added
0.097/0.388 ms), and small early-duplicate controls. No universal neutrality,
speedup, significance or playing-strength claim. Recommendation: advance as-is
for ChatGPT review with these performance caveats, not automatic adoption.

Windows baseline/candidate Release 12/12 each. Candidate Full CI-equivalent
54/54 gates pass (Windows24/24, Linux30/30); Debug/Release/Profile12/12 per
platform, controller107/107, GUI14/14, harness54/54 per platform, desktop2/2,
Playwright5/5 and pinned WASM11/11. Workers0/0; coordinator2;
`non_authoritative`, authoritative=false, because candidate source is dirty.
86 diagnostic records and 6,528 interruption trials pass, including roots where
a child first introduces a duplicate and restores a false parent on unwind.
Final documentation was added after the tested snapshots; production/tests
remain frozen and identical to tested sources. No commit, push, PR or merge;
authoritative same-clean-commit Full acceptance requires separate authorization.
GUI npm audit still reports one moderate and one critical vulnerability on both
platforms; unchanged dependencies remain a separate security follow-up.

## Historical checkpoint — 2026-10-26: M7.5f.1 experimental annotations

Variant E merged through PR #28 at
`bb93b263fe9af4145cfb8f7296dbdcbd22d7a0bd`. Windows is on
`feature/m7.5f1-repetition-annotations` at that frozen baseline with uncommitted
Variant F changes. Linux's primary checkout remains on merged `main`;
cross-platform validation uses separate worktrees. Older checkpoints below
remain historical and retain their measured evidence.

F reuses the existing per-move `claim_threefold` Boolean and once-per-prepared
node annotation pass. Native hypothetical identities use a snapshot and a
private, list-free legal-EP check rather than preparing hypothetical child
move lists. The no-duplicate fast rejection, ordinary child preparation,
synthetic fallback, Variant E guard, TT policy/layout, public interfaces and
search ordering remain unchanged. The synthetic fallback exception was
documented before benchmarking in local `DESIGN.md`.

Ignored local evidence: `work/m7.5f1/experiment-20261026T043522Z/`.
Focused Windows Release tests pass, with 1,462 additional regression searches
(6,053 native M7.2 searches total), 98 exact EP identities, 2,000 generated
position identity checks and 1,632 deterministic annotation cancellation/error
trials across E/F. All interruption statuses, work and restoration match.
Canonical timings use uninstrumented E/F Release binaries and the same frozen
material evaluator. The repetition depth-four paired time reductions are about
90.5–90.9% in both sessions for off/cold/warm, with F favored in every block.
E's 91,252 cold-search hypothetical child legal lists become zero in F, with
identical useful search work. These are workload-specific findings, not
universal speedup or playing-strength claims.

General controls include mixed/adverse initial and tactical observations;
the report retains all distributions. Focused results justify broader
correctness validation, not a claim that every performance criterion is
unconditionally satisfied. All 54 local Full CI-equivalent gates passed (Windows 24/24, Linux 30/30),
with both worker exits 0. The combined verdict is `non_authoritative`, combine
exit 2, because source is uncommitted. Native Debug/Release/Profile were 12/12
on each platform; controller 107/107 and GUI 14/14 each; harness 54/54 each,
desktop smoke 2/2, Linux Playwright 5/5 and pinned WASM 11/11. Final
documentation results were added after the isolated source snapshots closed;
the tested production code and regression tests remain identical.
Uncommitted source cannot receive authoritative clean-commit acceptance.
No commit, push, PR or merge is authorized. ChatGPT review remains the stop point.

## Historical checkpoint — 2026-10-25: M7.5e.3 production candidate

M7.5d.3 merged through PR #27 at
`02d1a3453f81d97f32c485681969f0be6f45818c`. Windows is now on
`feature/m7.5e3-hint-only-count-leaves` at that baseline, with an uncommitted
production candidate. Linux's primary checkout remains clean on `main` at the
baseline; validation uses an isolated checkout. Older branch and acceptance
snapshots below are historical, with their evidence preserved.

The production source and 270 regression searches reproduce the reviewed
M7.5e.1/E.2 Variant E exactly. Eligible native, claim-free depth-zero leaves can
use count-only preparation with an effective hint-only TT. Their ineffective
leaf probes and hintless store snapshot conversions are skipped. Numeric TT,
ineligible leaves, draw/history semantics, the existing 16 MiB default,
age/depth eviction policy and public interfaces remain unchanged. The exact
prospective-history uniqueness guard is retained without a length cutoff.

M7.5e.2's ignored local evidence is
`work/m7.5e2/validation-20261026T011943Z/`. Both variants passed Windows Debug
search 4/4, Release full native 12/12, Profile search 4/4, Linux Release search
4/4 and pinned WASM 11/11. Its 448 canonical invocations / 3,584 completed-depth
records preserved exact results and deterministic useful work. Initial,
tactical, middlegame and persistent-sequence hint-only searches improved in
every paired block; repetition did not improve. Middlegame TT-off was 1.74% /
0.61% slower, with B favored in 12/16 blocks. These single-machine observations
are not universal speedup or playing-strength claims. Distinct-history guard
cost is quadratic; diagnostic measurements motivated new uninstrumented
long-history acceptance work rather than a guard optimization.

M7.5e.3 evidence is local-only under
`work/m7.5e3/candidate-20261026T021744Z/`. Production-linked validation completed on 2026-10-25 (America/New_York):
all 54 local Full CI-equivalent gates passed (Windows 24/24, Linux 30/30),
both workers exited 0, and the combined verdict was `non_authoritative`
(coordinator combine exit 2), because the candidate is uncommitted. Native
Debug/Release/Profile were 12/12 on each platform; controller 107/107 and GUI
14/14 on each; harness 54/54 on each, desktop smoke 2/2, Playwright 5/5 and
pinned WASM 11/11. These are local checks, not hosted CI or clean-commit acceptance.

Fresh production-linked default-hint timing used 320 balanced invocations,
with separate 128-invocation TT-off controls. Middlegame cold paired reductions
were 57.48% / 57.92% across two sessions.
Middlegame TT-off reductions were -1.27% / -2.16%;
negative means slower. Repetition and binary-layout tradeoffs remain explicit.
The long-history matrix used 768 fresh-process invocations with fixed repeated
search batches and retained every measured iteration. No repeatable hint-only crossover was observed in the tested distinct 17/33/49/65/97-entry histories at depths 1/2. This is not a universal history-length guarantee.
The 49-entry control remains complete and the legacy 113-entry repeated control
remains explicitly incomplete. No history cutoff or guard optimization was added.
Exact results, useful work and positive-depth rotations match. The final local
report records distributions, exact counters, artifact hashes and limitations. An uncommitted run cannot be authoritative local Full CI. Production
acceptance remains pending ChatGPT review; no commit or publication is authorized.

## Historical checkpoint — 2026-10-25: M7.5d.3 B-only candidate

This checkpoint supersedes the older working-branch and acceptance snapshots
below; their historical measurements and provenance are retained. The task's
merged M7.5c baseline is `9f28852867f340f93e6abb7a49d303d2653ba38f`.
Windows is on `feature/m7.5d3-hintless-tt-stores` at that HEAD with an uncommitted
candidate. Linux's primary checkout remains clean on `main` at the same SHA.
Remote GitHub state was not refreshed during this investigation.

The production change is confined to `engine/src/search/transposition_table.cpp`
and matches M7.5d.2 B's approved implementation (experimental review patch
SHA-256 `8c654f6a3893d99e4609f0000cc8dece470423205652da2f76f38e0a872ecdb3`).
Hint-only stores without a PLAY move return before backend hashing/replacement;
certified-numeric writes, validation, public statistics, allocation and age/depth
priority are preserved. No C/D recency logic is adopted. Tests add forced-bucket
retention and mixed-mode numeric coverage and update the exact hint-only horizon
store expectation without relaxing result assertions.

Executed correctness: Windows Debug search **4/4**, Release full CTest **12/12**,
Profile search **4/4**; Linux Release search **4/4**; pinned Emscripten 4.0.10 / SDK
Node 22.16.0 WASM CTest **11/11**, retaining its bounded M7.2 matrix. Linux/WASM
used an isolated source mirror, not a modified Linux Git checkout. All 25
production-binary preflight configurations match frozen B results/work; numeric
and TT-off controls also match A's work. Hint-only A/B work may differ.

Fresh default hint-only 16 MiB comparisons use six balanced blocks per session,
two independent sessions, the frozen material evaluator and original fixtures.
Paired wall-time reductions (session 1 / session 2) include initial depth-six cold
**7.48% / 8.69%**, tactical depth-four warm **84.58% / 84.69%**, and the persistent
seven-position sequence warm **38.16% / 38.03%**. Cold repetition is **0.50% /
0.33% slower**, with mixed blocks. These are single-machine workload findings,
not universal speedup or playing-strength claims.

**Performance acceptance remains pending.** The previous M7.5d.2 initial TT-off
observation of **4.16% slower** is preserved. New eight-block/session controls
give initial **0.39% / 0.01% slower**, with balanced block signs, but middlegame
**2.40% / 2.81% slower**, with all 16 blocks favoring frozen A. Same-object linker
controls show construction sensitivity: direct objects are **0.82% / 1.63%
faster** than archive-linked B on middlegame (14/16 blocks). Adverse variation
remains against A; a physical CPU/cache cause is not established. Source-level
inactivity of the guard does not prove timing neutrality.

Evidence is ignored and local-only under
`work/m7.5d3/review-20261025T202753Z/`: source/patch hashes, exact test commands and
logs, separate TT-off/hint/link-control observations, linker maps/disassembly,
PE section hashes and preservation audit. M7.5d.1/M7.5d.2 evidence is unchanged.
Monitoring hit an automatic-approval usage limit during hint session 1; the
benchmark completed all observations, and session 2 was launched after resumption.
No observations were discarded or substituted.

No commit, push, PR, merge or authoritative Full CI was performed. The candidate,
tests, documentation and unresolved TT-off tradeoff await review.

## Historical handoffs (superseded by the checkpoint above)

**Latest handoff (2026-10-25, America/New_York):** ChatGPT accepted Choice 1: retain the original M7.5c.2 native TT-leaf batch unchanged, with the measured repetition and TT-off middlegame regressions retained as known tradeoffs. Windows is on `feature/m7.5c2-native-tt-leaf-batch`, base `5f3654c80cdc7ad3f7c01a9c0f70877a1bd531e2` (local M7.5b PR #25 merge). The original four implementation/test files plus these two documentation updates remain uncommitted, index empty; the private header remains untracked. Linux stays clean on main at the same baseline. Local implementation/performance acceptance is complete; authoritative Full CI and publication remain pending separate authorization. Current evidence is summarized below; older checkout/CI checkpoints remain historical.

**Earlier M7.5b pre-commit handoff (2026-10-24 UTC):** M7.4a.2 merged through PR #24 at `f3aaee0a284b206a347786a8e5418c3773654a40`. M7.5a profiling is complete, reviewed and accepted. ChatGPT approved the original M7.5b implementation, tests and controlled performance evidence. Windows is on `feature/m7.5b-native-leaf-count` at that merged baseline, with three approved implementation/test changes and the two documentation updates uncommitted; the index is empty. Linux is clean on `main` at the same baseline. M7.5b has **no authoritative 54-gate Full CI yet**; commit and publication require separate authorization. Section 4 records the measured benefits, unresolved TT uncertainty and local-only provenance. The dated pre-commit checkpoints below are historical, not current branch or acceptance status.

**Earlier M7.4a.2 pre-commit review checkpoint (2026-10-24 UTC):** ChatGPT completed M7.4a.2 and TT investigation review and decided to retain the original guarded native leaf implementation unchanged. Windows is on `feature/m7.4a2-guarded-leaf`, base `1d461dfab38e2f105ecb67529192c34b880f3efc`, with the source/test patch uncommitted. The isolated in-place signature variation was not adopted. Section 4 records exact correctness/work equivalence, repeated workload-specific TT-off gains and local-only evidence. **TT-enabled neutrality has not been demonstrated; regression root cause remains unresolved.** This documentation handoff reruns no suites/benchmarks and claims no authoritative Full CI pass. Commit, synchronization and acceptance validation need separate authorization.

**Earlier M7.4a.1 validation checkpoint (2026-10-23 UTC):** M7.4a.1 depth-zero ordering remains uncommitted on `feature/m7.4a1-leaf-ordering` at base `b04a198f543aad2a1eb9d9475db23779b010ca71`. ChatGPT independently approved the production/regression diff; controlled performance validation is now complete. Interleaved ABBA/BAAB measurements support a repeatable local improvement for depth-six TT-off/cold and depth-five off/cold/warm; depth-six warm remains inconclusive. Section 4 records the paired results and limitations. Earlier native/WASM correctness results remain historical validation, not a new Full CI pass. No M7.4a.2 deferred encoding or TT bookkeeping change is included.

**Earlier investigation checkpoint (2026-10-23 UTC):** fetched `origin/main` was `b04a198f543aad2a1eb9d9475db23779b010ca71`, the verified merge of [PR #22](https://github.com/yctekmen-sudo/chess-engine-lab/pull/22). Local CI infrastructure and hosted-workflow retirement are merged. The M7.4 baseline/design investigation completed on `investigation/m7.4-lazy-leaf` before production changes. ChatGPT subsequently approved that investigation and authorized the narrowly scoped M7.4a.1 implementation below; deferred encoding and further changes remain separate proposals.

**Earlier migration checkpoint (2026-10-23 UTC):** [PR #21](https://github.com/yctekmen-sudo/chess-engine-lab/pull/21) merged at `bae9da7914a769bdffcabe31fc78c1f2e63e8af7`. The user reported manually disabling all four hosted workflows. Local Windows 11 + WSL2 Ubuntu 24.04 CI is the validation process; GitHub retains source control, PRs and reviews. PR #22 subsequently retired the definitions and made their absence explicit in harness reports. No GitHub settings or branch-protection changes were made or reverified during this investigation.

**Prior authoritative validation:** at `6a0b3848f317c8f16b0f5fdee4878aa039d7b304`, all 54 gates passed, exit 0, with both checkouts clean and unchanged; PR #21's merge `bae9da7` has the same tracked tree. Retirement head `9b5ece5` subsequently passed the full matrix as recorded below. These are prior CI results, not a new Full run at the M7.4 investigation revision.

**Earlier verification:** local CI infrastructure prepared and hardened 2026-10-22 from `main` at `bead04a312180d8ce3ba3c48980659da273487c7` (merged PR #20). The hardening rerun passed all 54 command gates, including 50 harness regressions per platform, with both worker exits zero; uncommitted Windows changes made that combined result non-authoritative. UTC report directories below cross into 2026-10-23. Historical profiling evidence remains attributed to its recorded M7.3 revision. This is a dated snapshot, not live data.

**Repository:** private [yctekmen-sudo/chess-engine-lab](https://github.com/yctekmen-sudo/chess-engine-lab).

**Stable context:** [PROJECT_CONTEXT.md](PROJECT_CONTEXT.md). Read the root [AGENTS.md](../AGENTS.md) before implementation. ChatGPT supports architecture/design review; Codex implements only within the user's authorized scope.

## 1. Current repository checkpoint: M7.5c, 2026-10-25 (America/New_York)

ChatGPT accepted **Choice 1: retain the original M7.5c.2 implementation unchanged,
with the measured regressions retained as known tradeoffs**. No selective guard,
performance workaround or copied-source diagnostic variant was adopted. The
precise regression mechanism remains unresolved; this is not a claim of a fix.

| Item | Current local state / evidence |
| --- | --- |
| Baseline | Local `main` and feature HEAD `5f3654c80cdc7ad3f7c01a9c0f70877a1bd531e2`, the M7.5b PR #25 merge identified by local Git history |
| Windows | `feature/m7.5c2-native-tt-leaf-batch`; original three modified tracked implementation/test files, untracked `engine/src/native_move_batch.hpp`, and these two documentation updates; index empty |
| Linux | Clean on `main` at the same full baseline SHA; unchanged by this handoff |
| Acceptance | Original implementation/correctness/performance review accepted locally; M7.5c remains uncommitted and unpublished; no authoritative 54-gate Full CI yet |
| Next action | Final six-file ChatGPT review. Commit, clean aligned Full CI and publication require the applicable separate authorization; none is performed by this documentation task |

The adapter-private compact native move batch applies only to genuine depth-zero
leaves in **effective hint-only or certified numeric TT sessions**. It retains
complete legal generation, UCI text, canonical sorting and move metadata, while
avoiding individual polymorphic wrappers during ordinary leaf preparation.
Certified moves are materialized only for exceptional intended-claim lookahead.
Public adapter/evaluator interfaces, validation, position/frame lifetime,
restoration, exact search semantics and deterministic statistics are preserved.
Roots, positive depths, TT-off M7.5b count leaves, synthetic adapters and
speculative claim children retain their established paths.

Existing focused evidence: native Release/Debug/Profile **12/12 each**, pinned
Emscripten 4.0.10 WASM **11/11**, **162 new regression searches**, **2,053 structured
differential records per platform**, **225 exact completed-depth results and work
prefixes**, and **2,000 cancellation injections**, plus allocation, evaluator,
materialization and undo-failure/restoration checks. These are checked historical
implementation logs, not suites rerun for this documentation update.

Depth-six numeric TT avoids **7,557,314 wrappers cold / 7,557,332 warm**, with
**302,740 new batch owners** and exceptional materializations remaining. Complete
legal-generation and search-work counts are unchanged; this is not elimination
of all allocations. The separate **1,008-invocation**, 8 MiB certified-numeric
experiment remains distinct from the **336-invocation default hint-only** study.

The UCI defaults are a **16 MiB request**, `NumericTT=false` (an effective attached
hint-only table, not TT off); actual benchmark allocation was **9,044,156 bytes**.
Default-policy paired time reductions, **session 1 / session 2**, were:

| Workload | Paired time reduction |
| --- | --- |
| Initial depth-six cold | 18.27% / 18.06% |
| Initial depth-six warm | 17.22% / 17.11% |
| Tactical depth-four cold | 19.97% / 20.06% |
| Tactical depth-four warm | 20.57% / 19.98% |

**Known adverse default-study workloads:** repetition depth-four cold was
**2.73% / 2.62% slower**, warm **1.26% / 2.52% slower**; middlegame depth-four
TT-off was **2.57% / 1.65% slower**. The earlier numeric study separately found
repetition-cold **1.44% / 2.07% slower** and its middlegame TT-off control
**4.24% / 2.49% slower**. These studies are not pooled, and their single-machine,
workload-specific results do not establish universal speedup or playing strength.

M7.5c.3 completed **480 controlled invocations**, **32 diagnostic invocations**
and **2,112 exact completed-depth records**. No increased TT-off heap traffic was
demonstrated. `PreparedNode` grew **120 to 128 bytes**; rebuild/relink sensitivity
appeared even with identical raw function bodies. Disabling batches did not
consistently benefit repetition and made the initial benefit control approximately
**23% slower**. These observations do not prove a single causal mechanism or a
safe narrow fix. ChatGPT accepted the original with these tradeoffs retained.

Ignored, local-only provenance (not available through GitHub or a fresh clone):

- `work/m7.5c/investigation-20261025T005211Z/`: design, correctness/performance plans and baseline census.
- `work/m7.5c/implementation-20261025T012607Z/`: correctness, differential/cancellation logs, allocation census and original numeric `ab/` data.
- `work/m7.5c/default-tt-verification-20261025T021117Z/`: default-policy `report.md`, exact TT counters, raw `ab/` observations and artifact hashes.
- `work/m7.5c/regression-attribution-20261025T050554Z/`: `report.md`, `decision-analysis.md`, compiler/layout findings, diagnostic counts/costs, isolated variant diffs and controlled data.

Preserve all **13,311 previously verified frozen files**, the attribution archive,
all Linux historical evidence, branches, refs, worktrees, remotes and stashes.
No benchmarks, builds, Full CI or GitHub-state refresh were performed for this
documentation handoff. Earlier checkpoints and prior CI provenance below remain
historical; they are not current M7.5c acceptance runs.

### Historical repository checkpoint: M7.5b, 2026-10-24 UTC

The active Windows/Linux states were inspected read-only for this documentation
handoff. GitHub PR #24 was reverified merged on 2026-10-24 at 19:37:10 UTC;
earlier PR/CI rows retain their original provenance. Tests and benchmarks below
are checked existing evidence, not newly executed validation.

| Item | Verified state |
| --- | --- |
| M7.4a.2 integration / M7.5b baseline | [PR #24](https://github.com/yctekmen-sudo/chess-engine-lab/pull/24) merged 2026-10-24; `f3aaee0a284b206a347786a8e5418c3773654a40`, current Windows feature HEAD and clean Linux `main` |
| M7.2 | Merged; single-PV PLAY-only root search and controller root draw arbitration, including fixed-depth cancellation validation |
| M7.3 implementation | **Merged into `main`** at `f0a5affee25a333ff23df2343277e052a2c2ae81` |
| M7.3 PR | [#19: M7.3 (draft): Reuse prepared legal moves and annotate draw claims](https://github.com/yctekmen-sudo/chess-engine-lab/pull/19), **closed and merged**; “draft” remains in its historical title |
| Profiled M7.3 source / merged PR head | `54ec7d93c759e9ac7f6b8115fb5ef1985972863f`; measurements below remain attributed to this revision, not newly measured at the merge commit |
| PR #19 scope | Six files: `CMakeLists.txt`, `engine/src/chess_core.cpp`, `engine/src/search/search.cpp`, `docs/m7.3-search-node-design.md`, `tests/search/search_performance.cpp`, `tests/search/run_performance.mjs` |
| M7.3 PR-head CI | Native Debug/Release/Profile, WebAssembly correctness, M6 controller, and M7 GUI including Windows smoke: completed successfully; links below |
| Local M7.3 validation | Historical profiling-handoff log records native Release CTest **12/12 passed**, 0 failed, 4.68 s; newly executed local CI results are recorded in section 4 |
| Profiling investigation | **Completed and reviewed**; accepted with M7.3 per the user's handoff and PR #19's recorded correctness/performance acceptance notes; raw artifacts remain local |
| Next action | **M7.5b source/test and performance review approved**; final five-file documentation handoff. Commit, clean aligned Full CI and publication remain pending applicable separate authorization; TT-enabled neutrality remains unproven |
| Documentation handoff | [PR #20](https://github.com/yctekmen-sudo/chess-engine-lab/pull/20), merged into the local baseline above |
| Local CI implementation | [PR #21](https://github.com/yctekmen-sudo/chess-engine-lab/pull/21) merged at `bae9da7`; prior authoritative validation at its head `6a0b384` |
| Infrastructure retirement | PR #22 merged at `b04a198`; authoritative Full local CI at its head `9b5ece5f527fb154a669485e863f9b047cd6a9ef` passed 54/54 gates, exit 0, 441.429 s; local evidence `work/ci/20261023T051529887Z-ec9f96f3/` |
| Approved investigation | `investigation/m7.4-lazy-leaf` at `b04a198`: fresh five-repetition Release baseline and first-step design reviewed and approved by ChatGPT |
| Active implementation | `feature/m7.5b-native-leaf-count` at `f3aaee0`, dirty: three approved implementation/test files plus `docs/development.md` and this status file; no commit/publication authorized |
| M7.5a investigation | Completed, reviewed and accepted; measurements remain attributed to its separate frozen baseline session |
| M7.5b acceptance | Focused native/WASM correctness and controlled crossover complete; no authoritative Full CI on an M7.5b commit yet |

The successful PR-head CI results below belong to M7.3 PR #19 at `54ec7d9`; they are not proof of a pass at the merge commit or an updated PR #20 head. Check CI for the actual revision under review.

The approved [M7.3 design](m7.3-search-node-design.md) and implementation are now on `main`. Its original draft-era header is historical; the verified merge and PR #19's acceptance notes establish the completed milestone state. The preceding merged baseline was `17edf1e438370d8fc1dc17db66982b3fd0d5cf85` (PR #18 / M7.2).

Verified successful PR-head workflows:

- [Native Debug/Release/Profile, run 39823918573](https://github.com/yctekmen-sudo/chess-engine-lab/actions/runs/39823918573).
- [WebAssembly correctness, run 39823918638](https://github.com/yctekmen-sudo/chess-engine-lab/actions/runs/39823918638).
- [M6 headless controller, run 39823918536](https://github.com/yctekmen-sudo/chess-engine-lab/actions/runs/39823918536).
- [M7 GUI and Windows smoke, run 39823918527](https://github.com/yctekmen-sudo/chess-engine-lab/actions/runs/39823918527).

The push-triggered native workflow [39823909737](https://github.com/yctekmen-sudo/chess-engine-lab/actions/runs/39823909737) also completed successfully on attempt 2. Its earlier stale/in-progress display is historical, not a current failing check. Success applies to the recorded M7.3 SHA; recheck after any new commit. The Windows smoke job does not build the native C++ engine or establish Windows browser-gameplay coverage; local native results are separate.

### Protect existing local work

At the earlier M7.4a.2 pre-commit handoff, preserve the original source/test patch and all
ignored profiling, benchmark and CI artifacts. The TT investigation verified
3,743 historical files unchanged; preserve its audit and manifest too. Linux
was then clean on `main` at `1d461df`. Those checkout states are historical.

For the earlier M7.5b handoff, preserve all **5,555** previously verified historical
files, the **213** frozen local artifacts and the complete original ignored
`work/m7.5b/implementation-20261024T210345Z/` directory. Linux is now clean on
`main` at `f3aaee0`; this task does not modify it. Its stale local `origin/main`
tracking ref remains at `1d461df` (status reports ahead 2); no fetch or sync was
performed. Existing branches, stashes, remotes and worktrees are preserved.
The paragraphs below record earlier checkout states as history.

At the earlier retirement-preparation checkpoint, both checkouts used
`chore/retire-github-actions` from `bae9da7`. Original
`feature/local-ci-infrastructure` refs remain at `6a0b384`, with no reset or stash.
The pre-existing Windows status note was explicitly carried across the branch
switch and preserved separately under `work/ci/retire-actions-20261023T043737044Z/`.
Linux was clean before switching; the verified merge was fetched from the Windows
checkout's existing local remote after a stalled Linux HTTPS fetch was terminated.
The earlier `work/project-handoff/` documentation worktree is retained unchanged.
The harness itself never switches/resets/synchronizes checkouts.

At the M7.4 investigation's start, Windows was clean on `main` at `b04a198`; a new
`investigation/m7.4-lazy-leaf` branch was created there. Linux remains clean on
`chore/retire-github-actions` at `9b5ece5`, unchanged by this investigation. Existing
worktrees/stashes and all 257 M7.3 profiling files were preserved. The only tracked
investigation edit is this dated status update, written after clean-source timing.

The M7.4a.1 implementation explicitly carried that existing status work onto its
new feature branch and preserved a copy in its ignored evidence directory. Linux
remains unchanged. The implementation's tracked inventory is search.cpp,
m72_search.cpp, development.md and this status file; older profiling/baseline
artifacts remain intact.

Earlier handoff notes recorded stash object `3669920a80ede34c7943adfdcfc7c3dcd807b7fe`
and untracked M7.2 investigation files. At this infrastructure task's start,
`git status` was clean and `git stash list` was empty. Those old inventories are
historical; inspect actual status before attempting any restoration. No stash or
existing profiling artifact was modified by this task.

The earlier documentation handoff verified 178 unrelated files and 257 profiling
artifacts unchanged. Preserve existing evidence; those historical checks do not
replace current source snapshots in each new local CI report.

## 2. What merged M7.3 implements

Source inspection at `54ec7d9` confirms:

- `PreparedNode` owns a snapshot, legal-move list and repetition identity for one position encounter; iterative root preparation is reused.
- Legal EP is obtained from that prepared list rather than generating another list for repetition normalization. Evaluator snapshots retain raw EP.
- Native generated moves carry position/undo-frame certificates; encode/make avoid redundant legality generation when the certificate matches. External/foreign/stale inputs retain validation, and strict undo restores the matching parent frame.
- Native mate/stalemate classification uses the prepared list, consulting check state when empty. Synthetic adapters retain their independent status/clock semantics.
- Claim-aware nodes retain immediate and intended-claim metadata. A sound repeated-history-target filter avoids most speculative children. Intended fifty-move claims use halfmove/pawn/capture facts.
- M7.2 root PLAY-only policy, terminal precedence, canonical score/PV behavior, evaluator ABI and exact TT context requirements are preserved in the existing tests.

**Known follow-up costs:** rare intended-threefold candidates still prepare and discard speculative children; there is no general retained prepared-child cache. Historical repeated-target scanning remains pairwise, and ABI conversion is repeated for TT probe/store. These are observed details of the accepted M7.3 baseline, not implementations of M7.4 proposals. Passing the tested matrices does not prove all untested histories or positions equivalent.

## 3. Completed profiling: provenance and performance

The investigation changed diagnostic infrastructure only. Canonical runs use uninstrumented native **Release**; copied sources supply separate operation counters; separate optimized Profile binaries/PDBs supply samples. Runs were sequential, with no competing benchmark/build/test. All artifacts are retained locally under `work/m7.3/profiling/`, which Git ignores; **they are not included in this documentation PR or in PR #19**. A fresh clone or ChatGPT session needs those artifacts supplied separately to inspect raw data.

Evidence locations, relative to the implementation checkout:

| Local artifact | Contents checked |
| --- | --- |
| `work/m7.3/profiling/performance-investigation.md` | Final interpretation, methodology, limitations, future candidates and correctness gates |
| `work/m7.3/profiling/results.csv` | 54 measured Release/Profile rows; elapsed/CPU time, nodes, evaluations, TT statistics, exact result checksums and final PVs |
| `work/m7.3/profiling/counters.csv` | Actual counters for 12 diagnostic invocations, including warm-table population and ordinary/speculative preparation attribution; not header-only |
| `work/m7.3/profiling/sampling.csv` | Exclusive/self, overlapping inclusive and exclusive owner-category samples; primary 20 ms sampling pass |
| `work/m7.3/profiling/cpu-breakdown.json` | TT-off/cold category percentages, estimated Profile CPU ms/search, nominal sampling uncertainty and batch ranges |
| `work/m7.3/profiling/environment.json` | Toolchain, OS/CPU, compiler flags and artifact/PDB SHA-256 identities |
| `work/m7.3/profiling/diagnostics/results.json`, `samples-lowoverhead/results.json`, `samples/results.json` | Raw diagnostic/sample result attribution and checks; original higher-rate sampling retained separately |
| `work/m7.3/profiling/tool-validation.json`, `ctest-release.log` | 145 validation checks, including 13 negative cases; local native Release 12/12 pass |
| `work/m7.3/profiling/reproduce.ps1`, diagnostic sources and scripts | Serial reproduction commands, checked instrumentation anchors, source hashes and sampling policy |

Workload: initial FEN with complete starting history, iterative depths 4/5/6, MultiPV=1 PLAY-only root, previous-PV ordering and alpha-beta enabled, default material evaluator, requested numeric TT budget 8 MiB. Actual table allocation is 4,522,172 bytes / 4,096 entries. Canonical M7.3 runs use one warmup plus three measured repetitions; warm mode also explicitly populates the table. Historical M7.2 depth-six timings used zero additional warmups. Table modes are independent; cold clears outside timing.

Windows x64 10.0.26200, Intel Core i7-14700F, MSVC 19.44.35229.0, CMake 4.4.4, Ninja 1.13.2, Node 24.22.0. The desktop was not isolated or pinned to a CPU/frequency. Release and Profile have different inlining/link settings; sampled Profile milliseconds are not canonical Release timings.

| Depth | M7.2 Release off, historical | Earlier M7.3 Release off | Repeated M7.3 Release off | Repeated cold | Repeated warm |
| --- | ---: | ---: | ---: | ---: | ---: |
| 4 | 99.330 ms | 9.366 ms | **9.060 ms** | 11.140 ms | 1.113 ms |
| 5 | 1,580.016 ms | 145.757 ms | **151.720 ms** | 150.702 ms | 151.096 ms |
| 6 | 17,862.088 ms | 1,944.673 ms | **1,953.221 ms** | 2,295.142 ms | 2,288.014 ms |

These are medians of three runs. Repeated M7.3 medians differ from the supplied M7.3 baseline by -3.28% to +5.56% across workloads. Earlier cold/warm depth-six medians were 2,174.328 / 2,182.477 ms. The new TT-off speedup over historical M7.2 is about **9.14x**; cold/warm are approximately **17.5% / 17.1% slower than current TT off** in this opening/material workload, not universally.

Depth-six off visits **381,938** nodes and evaluates **328,475** times in both M7.2 and M7.3. Cold visits **355,879** nodes and evaluates **301,184** times. All completed-depth checksum/PV comparisons match across canonical, counter and sampled runs. Checksums for depths 4/5/6 are `14153966329163974846`, `12170758485630949694`, `6361699534327624292`; they include exact structured scores, decisions, PV endings/intended claims and complete PVs. The depth-six PV remains `a2a3 b7b6 a1a2 c8a6 a2a1 a6e2`.

Release executable SHA-256: `263e83ff39451a8a5fe87e762402740653a30fa35fbc766d5162a8339b9e95f7`.

Release material SHA-256: `4b9c491bb12441fcc450a21d4437466ecb3024273df032d41201438d89dfabd8`.

These match the supplied M7.3 baseline. Baseline evidence is local `work/m7.3/benchmark/results.json` / `results.csv`; historical M7.2 evidence is in the preserved, untracked `docs/search-performance-*` files. Source/artifact SHA-256 identity and result consistency checksums serve different purposes.

### Significant observed operation reductions

| Depth-six operation | M7.2 off, historical | M7.3 off | M7.2 cold, historical | M7.3 cold |
| --- | ---: | ---: | ---: | ---: |
| Full underlying legal generations | 88,751,792 | **385,132** | 82,963,166 | **356,926** |
| `require_legal` validations | 85,734,948 | **0** | 80,142,285 | **0** |
| Move encodings | 75,912,579 | 9,507,358 | 71,006,204 | 8,802,266 |
| Speculative intended-claim children | 9,440,437 | **3,199** | 8,780,208 | **1,052** |
| Snapshot allocations | 19,644,748 | 385,135 | 18,272,172 | 356,929 |
| TT history push/pop, each | 0 | 0 | 9,136,081 | 355,873 |
| Evaluator ABI conversions | 328,477 | 328,477 | 1,012,932 | 1,012,932 |

Every actual full generation is attributed to one preparation. Generations per visited node are **1.008362614 off** / **1.002942011 cold**: ordinary children plus exceptional speculative children plus one prepared root, with that root reused across six iterations. No extra generation comes from status, encode/make legality checks or independent EP normalization in this measured search. No eligible intended claim was found by these exceptional opening probes; that is not a rule that intended claims never occur.

**Depth zero remains significant.** Off has 328,475 leaf entries; cold has 302,740, of which 301,184 evaluate. Preparation, legal-list encoding/sorting and required rule metadata occur before recursive TT probing or leaf evaluation. Leaf preparation encodes 8,210,720 / 7,558,366 moves. This is measured work and inspected control flow; the benefit and correctness of deferring it have not yet been established.

### Measured CPU breakdown and limits

Primary sampling used two batches of 20 depth-six searches per TT state at a nominal 20 ms wait: **4,459 off / 4,983 cold samples**, zero unwalkable stacks, about 4.6–4.7% suspended wall time. All 80 primary sampled searches, 40 retained higher-rate searches and 12 counter invocations were independently checked against uninstrumented results. Existing tool-validation evidence records **145 passing checks**, including 13 intentional failure cases; this documentation task read the evidence and did not rerun profiling.

Each owner sample is assigned once to the nearest recognized operation on its ordered stack. These exclusive categories sum to 100%; inclusive paths overlap and must not be added. CPU milliseconds below are estimates from the sampled Profile main-thread CPU, **not Release elapsed time**.

| Exclusive owner category | TT off | Estimated Profile CPU ms/search | Cold TT | Estimated Profile CPU ms/search |
| --- | ---: | ---: | ---: | ---: |
| Legal generation and move-list construction | **68.27%** | 1,489.9 | **58.58%** | 1,398.3 |
| Make/undo | 1.86% | 40.6 | 1.87% | 44.6 |
| Snapshots/conversion | 3.41% | 74.4 | 5.56% | 132.7 |
| Repetition/claim preparation | 7.29% | 159.1 | 4.27% | 102.0 |
| TT/history | 0% | 0 | **14.69%** | 350.7 |
| Evaluation | 1.95% | 42.6 | 0.96% | 23.0 |
| Other/unattributed | **17.22%** | 375.9 | **14.07%** | 335.8 |

The largest legal-list category has nominal sampling uncertainty about +/-1.37 percentage points; systematic error from inlining, scheduling and attribution is not captured by that estimate. Full batch ranges and uncertainty are in `cpu-breakdown.json` and the report. Unknown subcomponents remain unmeasured. An earlier 3 ms sampling pass paused the target for roughly 24–25% of wall time; it is retained for sensitivity comparison, not pooled into the primary breakdown.

Notable self-sample groups (off/cold): heap allocation/free exports **21.8% / 18.9%**, coordinate-string conversion **8.2% / 6.9%**, move sorting **8.2% / 6.6%**, `ordered_moves` body **4.8% / 3.8%**, and cold TT hashing plus history tuple comparison **7.8%**. These are components of the categories above, not additional time. OS export-only symbol attribution is approximate. Underlying movegen stack unions are only about **2.56% / 2.83%**, versus much larger list materialization/encoding/sorting paths. Exact TT history verification is about 1.4 ms in the canonical cold run; broader history/hash bookkeeping is the larger observed TT cost.

The historical M7.2 `Traversal::claim` share of about 84.7% was **inclusive**, overlapping and measured before M7.3. It is not a present-day hotspot share.

## 4. Local CI and performance milestone checkpoints

**Historical local CI implementation snapshot:** the following infrastructure
task and its validation are retained with their original provenance. The current
M7.5b documentation-only handoff is recorded later in this section.

The current authorized implementation task is local CI infrastructure, not search
optimization. See [local-ci.md](local-ci.md) for the new entrypoint, coverage map,
source-identity rules and reports. Initial inspection found Windows and WSL clean
at the same baseline SHA. Subsequent uncommitted infrastructure/documentation work
must be disclosed in validation; it cannot produce a clean-commit acceptance pass.
The existing M7.3 profiling artifacts and measurements remain unchanged.

The following initial implementation results precede the review hardening below.
They remain historical evidence, including the then-current 31 harness checks.
Executed on Windows 11 x64 / PowerShell 5.1 / MSVC 19.44.35229 / Node 24.22.0 /
CMake 4.4.4 / Ninja 1.13.2, and WSL2 Ubuntu 24.04 / GCC 13.3.0 / Node 24.10.0 /
CMake 3.28.3 / Ninja 1.11.1. WASM used pinned emsdk 4.0.10 and SDK Node 22.16.0.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/ci/run-all.ps1 -Mode Full
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/ci/run-all.ps1 -Mode Quick -Areas infrastructure
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/ci/run-all.ps1 -Mode Quick -Areas wasm
```

| Executed check | Windows | WSL Ubuntu |
| --- | --- | --- |
| Native Debug CTest | 12/12, 92.413 s | 12/12, 35.692 s |
| Native Release CTest | 12/12, 4.610 s | 12/12, 2.765 s |
| Native Profile CTest | 12/12, 4.868 s | 12/12, 2.944 s |
| Controller locked install/build/typecheck/lint/test | Passed; 107/107 tests | Passed; 107/107 tests |
| GUI locked install/typecheck/lint/build/test | Passed; 14/14 tests | Passed; 14/14 tests |
| Desktop static-assets/registration/orientation/IPC smoke | 2/2 | Not a Linux gate |
| Playwright Chromium installation / E2E | Not a Windows gate | Passed; 5/5 E2E tests |
| WASM configure/build/CTest | Not a Windows gate | 11/11, 52.700 s |
| Harness regression checks | 31/31 | 31/31 |

Full evidence: ignored, local-only
`work/ci/20261022T211452435Z-61e84ee1/report.json` and `report.md`, with every
command, tool version, duration, test count and full step log. **54/54 gates
passed**, zero failed/blocked/skipped; recorded combined elapsed time **433.424 s**.
Both checkouts retained the same SHA and unchanged working contents/index during
the run. Windows was dirty; Linux was clean. The honest combined verdict was
**`non_authoritative`, exit 2**, not a clean-commit acceptance pass.

Subsequent reporting/source-fingerprint refinements (MSVC's stderr banner,
BOM-free missing-Node reports with the SHA, and dangling-link handling) were
revalidated with infrastructure quick mode on both platforms, **31/31 each**;
evidence: `work/ci/20261022T212256800Z-fbe0d11f/`. The full command matrix and
production sources were unchanged. The isolated WASM quick run also passed
11/11 in 53.529 s (`work/ci/20261022T211243420Z-3882a169/`). Quick results never
constitute milestone acceptance.

`node --check scripts/ci/suite.mjs`, PowerShell AST parsing, and
`wsl.exe -d Ubuntu-24.04 --exec bash -n /mnt/c/cursor/chess-engine-lab/scripts/ci/run-linux.sh`
passed. An additional Linux Node 24 fixture check
(`work/ci/verify-symlink.mjs`) confirmed that changing a dangling symlink invalidates
the source fingerprint. Final diff/whitespace review includes all six new files
as well as the three modified documentation files.

Intentional negative runs returned blocked exit 2 for missing Linux Node
(`-LinuxNodeVersion 99.0.0`, `work/ci/20261022T211437425Z-1a37bea8/`), missing SDK
(`-Mode Quick -Areas wasm -EmsdkRoot /nonexistent/chess-lab-ci-sdk`,
`work/ci/20261022T211040003Z-0529c5ed/`), and Windows Node removed from the child
process PATH (`work/ci/20261022T212352343Z-6e8b63e4/`); no tools were uninstalled.
Harness regressions also cover different commits, index/working-tree mutations,
missing gates/platforms, skipped tests and nonzero process exits.

Earlier attempts are retained: `20261022T210118532Z-63d5e424` found an inventory
parser bug caused by SDK stderr; `20261022T211117607Z-fafedd12` was deliberately
interrupted to correct Windows CTest summary parsing. Neither is reported as a
pass. Both bugs were fixed before the completed full run above. No engine/test
assertions, existing timeouts or bounded WASM selections were changed.

The checkouts were not synchronized, pulled or reset. Three user-authored,
untracked handoff-prompt files remain outside this change. Existing profiling
artifacts, stashes and the separate documentation worktree were preserved.
There is no environmental blocker in the completed local matrix. It used
installed OS libraries and existing build/browser caches; this does not establish
fresh-machine provisioning, hosted Windows Server 2022, macOS or remote required
statuses. GitHub workflows and protection rules remain unchanged. Review and
separate publication authorization are still required.

### Local CI review hardening: completed 2026-10-22

Three findings were corrected in `scripts/ci/suite.mjs`, `suite.test.mjs` and
`run-all.ps1`; guidance is updated in `local-ci.md` and this status file.

- Reviewed minimum counts are controller 107 and GUI 14 per platform,
  Playwright 5, Windows smoke 2, and harness 50 per platform (31 existing plus
  19 new regression cases). Additions remain allowed. Both summary parsing and
  combined acceptance reject reduced/missing coverage; reports include the floors.
- Snapshots record `assume-unchanged` and `skip-worktree` flags. Any flagged path
  prevents authoritative full acceptance, even if unchanged. Content and flag
  changes remain detectable during validation. Snapshot Git reads disable optional
  index writes; temporary-repository regressions verified index bytes unchanged
  on Windows and Linux, including modified files concealed from Git diff.
- The coordinator persists `worker-exits.json` immediately after each worker.
  Both exits must be zero for acceptance, independent of successful report files.
  Missing/malformed exits block acceptance. Abnormal exits fail; an exit-2 worker
  with an explicitly blocked report retains blocked semantics.

Executed commands:

```powershell
node scripts/ci/suite.test.mjs
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/ci/run-all.ps1 -Mode Quick -Areas infrastructure
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/ci/run-all.ps1 -Mode Full
```

The full rerun used the same Windows/WSL toolchains and same unchanged baseline
SHA as above. All **54/54 command gates passed**, zero failed/blocked/skipped,
with worker exits **Windows 0 / WSL 0**. Recorded combined duration: **443.871 s**.

| Test coverage | Windows | WSL Ubuntu |
| --- | --- | --- |
| Native Debug/Release/Profile | 12/12 each; 92.599 / 4.768 / 4.979 s | 12/12 each; 36.016 / 2.878 / 3.066 s |
| Controller build/typecheck/lint/test | Passed; 107/107 | Passed; 107/107 |
| GUI typecheck/lint/build/test | Passed; 14/14 | Passed; 14/14 |
| Desktop smoke | 2/2 | Not a Linux gate |
| Chromium E2E | Not a Windows gate | 5/5 |
| WASM configure/build/CTest | Not a Windows gate | 11/11; 52.625 s |
| Harness regressions | 50/50 | 50/50 |

Ignored, local-only evidence:

- Full rerun: `work/ci/20261023T025538833Z-1f33b1b7/report.json` / `report.md`.
  This includes required coverage floors, observed counts, both zero worker exits,
  source/index/flag snapshots, tool versions and complete command logs.
- Quick infrastructure: `work/ci/20261023T025436275Z-9e4e27e6/`, exit 0,
  `quick_pass`, with 50/50 regressions per platform.
- Negative coordinator fixtures:
  `work/ci/hardening-20261022/worker-exit-negatives/{windows,linux}/`.
  The actual PowerShell invocation/persistence helpers ran a controlled Windows
  Node worker and a WSL Node worker. Each wrote a synthetic successful report,
  then exited **7**; the helpers captured **7**, and the actual combiner returned
  **failed, exit 1, authoritative=false**. Reproduction scripts are retained in
  that ignored hardening directory. These are deliberate negative fixtures, not
  failed application tests or real clean-commit passes.

The full combined verdict is **non_authoritative, exit 2** because Windows remains
dirty/untracked; Linux is clean. Both source snapshots stayed unchanged during
the run, neither had special index flags, and no checkouts were synchronized.
Authoritative end-to-end acceptance still requires clean checkouts at the same
commit. The conservative flag policy also excludes unchanged flagged/sparse
checkouts. There were no environmental blockers in this rerun.

Node syntax and PowerShell AST parsing passed. Final whitespace/diff review covers
new files as well as tracked changes. Profiling evidence and prior review/log
artifacts are preserved; production code, existing test commands/assertions,
timeouts, the bounded WASM matrix and GitHub Actions are unchanged. Nothing has
been staged, committed, pushed, published as a PR or merged.

### Historical publication checkpoint: 2026-10-23 UTC, before PR #21 merge

At this earlier checkpoint, two commits were pushed to `origin/feature/local-ci-infrastructure`: the hardened
runner (`2a1949f`) and approved handoff-document update (`6a0b384`). PR #21 is open
against `main`; it has not been merged and auto-merge was not enabled.

The approved handoff document was preserved. The WSL feature checkout was safely
fast-forwarded to `6a0b3848f317c8f16b0f5fdee4878aa039d7b304` before the final full
run. Both checkouts were clean and unchanged at that same SHA. All 54 gates passed
in 435.208 s; both workers and the overall process exited 0. The combined report
records `passed` and authoritative `true`. Evidence remains local-only under
`work/ci/20261023T034049466Z-19715372/` (`report.md`, `report.json`, and full logs).

This post-publication status update remains local and uncommitted; the published
PR head is still exactly the validated SHA. Hosted workflow outcomes are separate
from the verified local result. Disabling GitHub Actions, changing protection
rules, committing this note, or merging requires separate authorization.

### Workflow retirement: 2026-10-23 UTC

PR #21's merge is verified at `bae9da7`. The user reports that all four hosted
workflows were manually disabled. This cleanup removes the four YAML definitions;
their historical contents remain in Git, without duplicate archives. GitHub
settings and branch protection are outside this cleanup's authorization.

The only runtime dependency found was unconditional workflow hashing in
`scripts/ci/suite.mjs`. Reports now record deterministic ordered path/status
evidence for all four historical definitions: `absent`, or `present` with SHA-256.
Unexpected read failures still block validation. Mandatory harness hashes, source
identity, coverage floors, worker exits and Full/Quick acceptance remain intact.
Four added regressions cover complete absence, retained hashes/order, partial
retirement and unexpected read errors; the reviewed harness floor is now 54.

Executed cleanup validation:

```powershell
node scripts/ci/suite.test.mjs
node --check scripts/ci/suite.mjs
node --check scripts/ci/suite.test.mjs
wsl.exe -d Ubuntu-24.04 --exec bash -n /mnt/c/cursor/chess-engine-lab/scripts/ci/run-linux.sh
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/ci/run-all.ps1 -Mode Quick -Areas infrastructure
git diff --check
```

Standalone Windows regressions passed **54/54**, exit 0. Both JavaScript syntax
checks, Bash syntax and PowerShell AST parsing passed, exit 0. Quick infrastructure
passed **54/54 regressions on each platform**, with worker exits **0 / 0** and
overall exit **0**, verdict **`quick_pass`**, authoritative **false**. The two
selected gates passed; the other 52 gates were explicitly `not_selected`.
Combined worker duration was **5.010 s** (Windows harness 2.451 s, Linux 0.396 s).
Local-only evidence: `work/ci/20261023T044451237Z-3aa7e217/report.json` and
`report.md`, plus platform reports and complete harness logs. Both reports record
all four historical definitions as `absent` and retain four mandatory harness
hashes. Both HEADs are `bae9da7`; both working trees are dirty, with exactly the
four YAML deletions in Linux. Linux ran the revised harness through the Windows
mount; the other Windows documentation edits were not copied into Linux.

No new authoritative Full pass is claimed: the source tree is uncommitted. After
a separately authorized commit, align both clean checkouts to that exact commit
before Full-mode acceptance. Production behavior and profiling data are unchanged;
the profiling section above and sampled report/results/counter hashes were
verified unchanged. Final whitespace review passed. No commit, push, PR, merge or
GitHub-settings change was made.

### M7.4 baseline and lazy-leaf design investigation: 2026-10-23 UTC

Investigation completed against fetched merged `main` at `b04a198`. Engine,
vendored rules, CMake and benchmark/runner sources are unchanged from profiled
M7.3 `54ec7d9`. A fresh uninstrumented Windows/MSVC Release build used depths
4/5/6, TT off/cold/warm, default material evaluator, single-PV PLAY-only root,
alpha-beta/previous-PV ordering, 8 MiB TT request, serial execution, **five measured
repetitions and one warmup** per configuration. Warm explicitly populates first.

| Depth | Off median ms | Cold median ms | Warm median ms |
| --- | ---: | ---: | ---: |
| 4 | 9.562 | 10.982 | 1.215 |
| 5 | 147.896 | 148.233 | 150.883 |
| 6 | 2,089.650 | 2,235.407 | 2,302.892 |

All 45 measured rows match historical checksums/best moves/PVs; all 27 overlapping
records match deterministic work statistics. An untimed read-only inspector matched
225 complete-depth decision/hexadecimal-score/PV/end records across modes and all
45 final work records. Depth-six nodes/evals remain 381,938/328,475 off and
355,879/301,184 cold/warm. All **12/12 fresh Release CTest suites passed**, exit 0,
5.36 s. Timing snapshots were clean and unchanged; this is a performance baseline,
not a newly executed Full local CI pass. No Linux/Profile/WASM timings were taken.

Environment matches reported M7.3 OS/CPU/compiler versions, but the build directory,
whole-artifact hashes and repetition count differ. Executable/material `.text`
hashes match the prior binaries; PE timestamps and `.rdata` differ. Desktop
scheduling/thermal state was not isolated. Timing changes are observations, not
measured M7.4 speedups. Two metadata setup attempts stalled before timing; bounded
Node collection resolved setup. Historical profiling files were hash-verified
unchanged; no old output was overwritten.

Local-only report and evidence: `work/m7.4/baseline-20261023T152516Z/`:
`investigation.md`, `baseline-summary.csv`, `canonical/results.json` / `results.csv`,
`validation.json`, `completed-depths.json`, toolchain/artifact/source evidence and
logs. Fresh benchmark SHA-256:
`2cd6e91808e5ebf34a556afa6790c8a6de2b65825bc38fac4518ae97f0f4fde1`;
material SHA-256:
`424e3fb4ac9081ceeea489638858d861d0ec9583829432fb742b54526b273b51`.
These ignored artifacts must be supplied separately for review outside this machine.

**Proposed smallest first implementation:** skip redundant depth-zero sorting and
unused previous-PV/TT rotations, preserving canonical claims, legal TT hint
validation/counts, probe/store/bound semantics and all result/work statistics.
No prepared-node representation or adapter change is needed. A subsequent
increment would defer text/facts/order only for actual native depth-zero children
with no active TT, no raw EP, halfmove clock <99 and no repeated
target in the active history including the just-entered child. Retain full legal
generation, snapshot, terminal precedence, exact repetition identity, cancellation
and restoration. Reuse the raw list on fallback; keep roots, speculative lookahead,
synthetic adapters and TT/EP/claim-sensitive leaves eager. The historical counters
suggest 266,606–266,741 eligible depth-six off leaves; this is a derived opportunity,
not measured savings. TT-enabled laziness and TT bookkeeping remain later proposals.
Review the detailed proof/fixtures before authorizing production implementation.

### M7.4a.1 depth-zero ordering: 2026-10-23 UTC

This is the earlier implementation/grouped-timing checkpoint. The controlled
crossover below supplies the subsequent performance assessment; retain these
original measurements and limitations as provenance.

Implemented only within `Traversal::node()`: depth-zero nodes reuse the initial
canonical list without another sort, retain its cancellation boundary, skip
previous-PV ordering and skip TT move rotation. Legal hint lookup/membership and
`hint_hits` remain unchanged. Positive-depth/root ordering, initial move encoding/
validation, terminal/claim/evaluation and TT probe/store behavior are retained.

The existing M7.2 suite adds **358 focused searches** covering both colors,
fixed/iterative exact results, horizon claims/terminals, canonical ties, previous-PV
on/off, legacy/MultiPV/root policy, valid/invalid leaf hints and wrong-depth numeric
entries, TT hint/numeric cold/warm, actual repetitions, native clocks, synthetic
encoding failures, cancellation and evaluator failures. New assertions passed
against the unchanged search first. One initial fixture mistakenly compared its
make/undo count against zero after replay setup; the corrected test compares with
the post-setup count, and the failed log is preserved. No engine defect was found.

Changed-source validation, all exit 0:

- Native M3/M4/M5/M7.2: **4/4**, 3.73 s; complete Release CTest **12/12**, 4.88 s.
- Pinned emsdk `62a853cd3b3134398ce85cde8bb5cbb2ef0194cb`, Emscripten 4.0.10,
  SDK Node 22.16.0: affected WASM suites **4/4**, 33.07 s; complete WASM **11/11**,
  52.02 s, built from the modified Windows source through WSL without changing
  the Linux checkout. M7.2 totals are 600 bounded / 2,566 native; timeout remains
  300 s. The added group took 0.170 s WASM / 0.007 s native Release.
- All **45 candidate benchmark rows**, plus **90** frozen control rows, match
  baseline checksums, final PVs and deterministic work fields. Untimed differential
  inspection directly matches **225 completed-depth exact results** and **225
  cumulative counter prefixes**, including every deterministic TT field.

Serial uninstrumented Release, five measurements plus one warmup, same material/
initial position/TT budget/options as the approved baseline:

| Depth | Candidate off ms | Candidate cold ms | Candidate warm ms |
| --- | ---: | ---: | ---: |
| 4 | 9.082 | 10.560 | 1.120 |
| 5 | 139.296 | 134.946 | 137.586 |
| 6 | 2,173.709 | 2,422.264 | 2,480.441 |

Depth-five medians are roughly 4–6% lower than both same-session frozen controls.
Depth-four off is slightly slower than controls; warm changes direction.
Depth-six results overlap broad control distributions: its warm median is +0.80%
versus the first control and -3.46% versus the ending control. Against the earlier
approved baseline, candidate depth-six times are **4.02% / 8.36% / 7.71% higher**.
These mixed observations and uncontrolled desktop/grouped run order make overall
performance **inconclusive**; no stable overall speedup or attributable regression
is established. Keep this limitation visible during review.

Ignored local evidence: `work/m7.4a1/validation-20261023T163313Z/`, especially
`report.md`, `comparison.json` / `comparison.csv`, all raw configuration logs,
completed-depth comparisons and `m7.4a1-source-tests.patch`. All 403 files from
M7.3 profiling and the approved M7.4 baseline were verified unchanged. Existing
status work is preserved in `CURRENT_STATUS-before.md`. Only tracked documentation changed
after measurements; source identity was unchanged throughout timing.

This dirty implementation is **not authoritative Full CI acceptance**. Native
Debug/Profile and the full controller/GUI matrix were not rerun; no coordinated
Quick pass is claimed. Full local CI requires a separately authorized commit and
aligned clean checkouts. No source changes were made to chase timing results.
No commit, push, PR, merge or GitHub-settings change was performed.

### M7.4a.1 controlled crossover: 2026-10-23 UTC

After independent review approved the production/regression diff, the frozen
baseline and candidate Release artifacts ran **144 fresh-process invocations**:
six four-run blocks per configuration, three ABBA and three BAAB. Configuration
order rotated between rounds. Each invocation retained the unchanged benchmark's
one warmup, one measured search, initial position/full history, material evaluator,
single-PV PLAY-only options and 8 MiB TT request. Warm TT had explicit population
before warmup; cold clearing remained outside timing. No observation was excluded.

The paired estimate is the median of six within-block geometric B/A time ratios
(two adjacent A/B pairs per block); percentages below express time reduction,
not comparisons with historical unpaired medians.

| Depth / TT | Median paired time reduction | Faster blocks | Block B/A range |
| --- | ---: | ---: | ---: |
| 5 / off | 3.69% | 6/6 | 0.9336–0.9745 |
| 5 / cold | 3.88% | 6/6 | 0.9551–0.9743 |
| 5 / warm | 3.31% | 6/6 | 0.9503–0.9680 |
| 6 / off (primary) | 4.68% | 6/6 | 0.8645–0.9796 |
| 6 / cold | 3.85% | 6/6 | 0.9546–0.9816 |
| 6 / warm | 2.54% | 4/6 | 0.9567–1.0300 |

Depth-six off/cold also had lower measured CPU time in all six blocks. Depth-five
CPU measurements are coarse (15.625 ms units); cold's median CPU ratio was 1.0541
despite consistent wall-time reductions. Depth-six warm reversed direction in
two blocks, so its apparent median benefit is **inconclusive**. A 2,603.041 ms
baseline depth-six off observation with 2,531.25 ms CPU remains included. Neither
thermal state nor hybrid-core residency was measured; desktop/OS effects remain
possible. These results support retaining this separate optimization for review,
not a universal speedup or an attributable regression in warm TT.

All **144** invocations matched the established completed-depth checksums, final
PVs, nodes, evaluations and emitted deterministic TT counters. Direct completed-
depth inspection also passed: each frozen companion produced **45 records / 225
exact completed-depth results and counter prefixes**, matching the established
reference. These untimed results are retained alongside the timing results;
the canonical executable exposes checksum evidence rather than raw per-depth
scores. Executable/DLL hashes were checked before and after every invocation.
Production code, regression tests and the canonical benchmark were not edited.

New ignored evidence: `work/m7.4a1/ab-20261023T204000Z/`, including `report.md`,
`timings.csv`, `observations.jsonl`, `blocks.csv`, `summary.csv`, `artifacts.json`,
all raw logs, the predeclared schedule and a complete four-file review patch.
The timed crossover took **398.784 s**, exit 0. All **646** existing files across
M7.3 profiling, the M7.4 baseline and prior M7.4a.1 validation were verified
unchanged. No commit/publication occurred; this dirty-tree benchmark investigation
does not claim authoritative Full CI acceptance or new Linux/WASM performance.

### M7.4a.2 guarded native leaf preparation: 2026-10-24 UTC

**Historical pre-commit snapshot:** the implementation and measurements below
are retained unchanged. The subsequent completion checkpoint records PR #24 and
committed Full CI; the uncommitted acceptance statements in this snapshot do not
describe the current M7.5b branch.

**Reviewed decision:** retain the original implementation unchanged on
`feature/m7.4a2-guarded-leaf`, base
`1d461dfab38e2f105ecb67529192c34b880f3efc`. The source/test patch for
`engine/src/search/search.cpp` and `tests/search/m72_search.cpp` has SHA-256
`a23441a795db11d9aa19699529f9f6258b4fb5456b318f9ff699d88b35c33e47`.
The experimental in-place signature variation was not adopted.

Genuine depth-zero native search children, including exact-PV re-search, may
retain the complete legal set as raw move owners only with no effective TT
session, no raw EP square, child clock below 99, and pairwise-distinct exact
prospective history. Before physical history push, the guard checks
`duplicate(H + [r]) = duplicate(H) || contains(H, r)` with cancellation polling. Active hint-only/
numeric TT, EP-sensitive, claim-sensitive and synthetic-adapter cases use eager
preparation. Roots and positive-depth ordering remain eager. Legal generation,
snapshots, terminal precedence, draw claims, evaluation, ownership/restoration,
external interfaces, evaluator ABI and deterministic search behavior are preserved.

Recorded implementation validation, all final exits 0; these are checked existing
results, **not suites rerun for this documentation handoff**:

| Check | Passed | Elapsed |
| --- | ---: | ---: |
| Native Release | 12/12 | 6.17 s |
| Native Debug | 12/12 | 127.95 s |
| Native Profile | 12/12 | 8.57 s |
| Complete pinned WASM, Emscripten 4.0.10 / SDK Node 22.16.0 | 11/11 | 81.55 s |

The 1,461 new regression searches preserve earlier matrices: 4,027 native full
and 2,061 bounded WASM searches. Frozen/candidate comparisons match 1,703 direct
structured differential records **per platform**, including exact decisions,
scores, full PVs/endings/intended moves and deterministic counters. Native
canonical inspection matches 225 completed-depth results and 225 cumulative work
prefixes from 45 invocations, including skipped stores. All canonical checksums
and deterministic work remain identical. Separate copied-source diagnostics passed
2,000 cancellation injections, checking board/history/path restoration and
subsequent usable searches; those hooks are not production APIs.

Measured work for one initial-position iterative depth-six TT-off invocation:

| Quantity | Recorded count |
| --- | ---: |
| Raw leaf preparations | 266,606 |
| Eliminated move encodings | 6,703,200 |
| Eliminated initial sorts | 266,606 |
| Actual legal generations, unchanged | 385,132 |
| Visited nodes, unchanged | 381,938 |
| Evaluator calls, unchanged | 328,475 |

The original 216-invocation serial Release crossover used six ABBA/BAAB blocks
per depth/TT configuration, fresh processes, one warmup, initial position,
complete history, material evaluator, iterative single-PV PLAY-only root and an
8 MiB TT request. Warm tables had explicit population; cold clearing was outside
timing. Estimates use the median of six within-block geometric candidate/baseline
ratios, not historical unpaired medians. Instrumented counters are separate from
canonical timing, and no observations or outliers were excluded.

| TT-off depth | Median paired time reduction | Faster blocks |
| --- | ---: | ---: |
| 4 | 29.61% | 6/6 |
| 5 | 41.38% | 6/6 |
| 6 | 40.18% | 6/6 |

That experiment also observed depth-five TT-cold 0.64% slower in all six blocks
and depth-six TT-warm 2.77% slower in five of six. Follow-up independent balanced
experiments (54 invocations each) used normal evaluator identity/ABI checks with
a common frozen DLL, then compared an isolated in-place signature variation.
The retained original candidate's depth-six TT-off reductions were 42.35% and
44.04%, each favoring it in all six blocks. TT-enabled directions were mixed:
warm was 0.56% faster then 3.59% slower; cold was 0.87% slower then 0.54% faster.
TT-enabled searches remained exclusively eager and all result/work checks matched.
Common-DLL controls did not establish an evaluator-artifact cause. The in-place
variation's favorable warm median favored it in only three of six blocks and
did not establish a consistent fix.

**TT-enabled neutrality has not been demonstrated; the root cause of the observed
regressions remains unresolved.** Additional eager-path storage and a temporary
signature copy were confirmed in MSVC assembly; their timing contributions and
code-layout/OS effects remain hypotheses. These are single-machine Windows/MSVC,
initial-position, workload-specific findings, not universal engine speedups.
Thermal state, core residency and desktop scheduling were not isolated.

Valid 49-entry distinct and 113-entry repeated histories were replayed at depths
1/2 in 96 balanced TT-off invocations with the frozen material DLL. Direct
completed-depth results and deterministic work matched.

| History / depth | Baseline median ms | Candidate median ms | Median paired candidate/baseline |
| --- | ---: | ---: | ---: |
| Distinct / 1 | 0.39820 | 0.23905 | 0.60971 |
| Distinct / 2 | 1.55205 | 1.05115 | 0.67969 |
| Repeated / 1 | 2.40030 | 2.37155 | 0.99465 |
| Repeated / 2 | 9.15105 | 9.23310 | 1.00150 |

The distinct-history guard replaces much of the pre-existing pairwise eager claim
scan; its entire quadratic cost is not newly added work. Repeated histories reject
early and retain existing intended-claim lookahead. No pathological incremental
cost was demonstrated, so no evidence supports a fallback threshold and none was
added. Longer distinct histories remain unmeasured; quadratic worst-case behavior
and these short fixture timings remain limitations.

Ignored local-only evidence, unavailable from a fresh clone without a separate
artifact handoff:

- `work/m7.4a2/investigation-20261024T014138Z/`: approved design, reference values
  and frozen baseline binaries.
- `work/m7.4a2/implementation-20261024T050939Z/`: `report.md`, `differential.json`,
  diagnostics/cancellation records, native/WASM logs, original `ab/timings.csv`,
  `ab/artifacts.json` and original source/test review patch.
- `work/m7.4a2/tt-investigation-20261024T055228Z/`: `report.md`, `results.json`,
  `common-dll/` and `inplace-ab/` raw timings/hashes, `long-history/`, rejected
  variation and `retained-two-file-review.patch`. Its `final-audit.json` records
  3,743 historical files unchanged; preserve that audit and its manifest.

The rejected variation also passed affected native and pinned WASM suites 4/4
each; those checks do not substitute for acceptance of a new production variant.
Neither investigation nor this documentation handoff is authoritative Full CI.
A separately authorized commit and clean, identical Windows/Linux checkouts are
required before the complete 54-gate acceptance run. No commit, push, PR or merge
is authorized by this handoff.

### M7.4a.2 completion and M7.5a accepted investigation: 2026-10-24 UTC

[PR #24](https://github.com/yctekmen-sudo/chess-engine-lab/pull/24) merged M7.4a.2
into main at `f3aaee0a284b206a347786a8e5418c3773654a40` on 2026-10-24.
Its approved feature commit `8b68e241717a8e205d86904fc2d26f9077dca76f` passed
authoritative Full local CI: **54/54** command gates, Windows **24/24**, Linux
**30/30**, worker/coordinator exits **0/0/0**, verdict `passed` and authoritative
full pass `true`, with clean aligned checkouts. Checked local-only evidence:
`work/ci/20261024T185729687Z-1e5cefff/report.md` and `report.json`, plus
`work/m7.4a2/publication-20261024T185446Z/`. These are historical M7.4a.2 results,
not M7.5b acceptance. M7.4a.2's unresolved TT-performance uncertainty remains
historical and unresolved; merging did not demonstrate TT-enabled neutrality.

**M7.5a is complete, reviewed and accepted.** Its separate baseline session at
`f3aaee0` measured initial-position depth-six uninstrumented native Release
TT-off throughput of **348,774 NPS**. Sampling of TT-off execution classified
**60.86%** of sampled CPU stacks under the exclusive move/list owner category;
the **41.76%** inclusive heap-path stack union overlaps those owner categories
and must not be added to them. Evaluator stacks accounted for **2.20%**.
Provenance: `work/m7.5a/investigation-20261024T202503Z/report.md`,
`throughput.csv`, `cpu-breakdown.json`, `artifacts.json` and
`canonical-release/results.json`. These single-machine Windows/MSVC,
material-evaluator measurements describe that workload/session; sampling
categories are not independent elapsed-time savings estimates.

### M7.5b approved native leaf count handoff: 2026-10-24 UTC

The original implementation replaces unused native move-wrapper allocation with
an **adapter-private complete native legal-count path**, only at the previously
guarded depth-zero leaves. Full legal generation remains required. TT-enabled,
EP-sensitive, claim-sensitive and synthetic-adapter cases retain eager handling.
No public ChessCore, evaluator ABI, controller, GUI or dependency changes are
included. The original source/test patch remains approved and unchanged; no
experimental variant is adopted.

At frozen initial-position depth six with TT off, **6,703,200 unused native move
wrappers** are avoided across 266,606 guarded leaves. Actual full legal-generation
calls remain **385,132**, visited nodes **381,938** and evaluations **328,475**.
Decisions, exact scores, complete PVs/endings, claims and deterministic statistics
match the frozen merged M7.4a.2 baseline. Instrumented counters are separate from
uninstrumented Release timings; fewer public boxing calls are not fewer actual
legal generations.

Checked existing correctness evidence, not rerun for this documentation task:

- **132 additional regression searches**, with a **43-position** complete-count
  corpus, retaining all earlier assertions and matrices.
- Native **Release / Debug / Profile 12/12 each**; complete pinned Emscripten
  **4.0.10 / SDK Node 22.16.0 WASM 11/11**, all final exits 0.
- **1,855 direct structured differential records**, **225 completed-depth
  comparisons** and corresponding deterministic counter prefixes. Native/WASM
  records agree after lossless hexadecimal-float spelling normalization, with
  no numerical tolerance; the earlier 1,703 records per target remain intact.
- **2,000 diagnostic cancellation injections**, plus targeted helper/evaluator
  failures and restoration checks; no diagnostic hooks enter public interfaces.

The controlled **408-invocation** crossover compares the frozen merged baseline
against the original candidate with the same frozen evaluator DLL through normal
identity/ABI checks. It covers 17 configurations, each with six four-run blocks
(three ABBA, three BAAB), rotating configuration order, equivalent warmup and
warm-TT population, and cold clearing outside timing. All raw observations,
including outliers, and exact result/work checks are retained. Reductions below
are medians of contemporaneous paired block ratios, not historical unpaired
median comparisons.

| TT-off workload | Median paired time reduction | Faster blocks |
| --- | ---: | ---: |
| Initial position, depth 4 | 22.36% | 6/6 |
| Initial position, depth 5 | 29.75% | 6/6 |
| Initial position, depth 6 | 31.71% | 6/6 |
| Tactical, depth 4 | 39.43% | 6/6 |
| Middlegame, depth 4 | 42.84% | 6/6 |

Descriptive initial-position depth-six TT-off throughput in **this crossover**
was approximately **320K baseline versus 467K candidate NPS**. It is distinct
from the separate M7.5a baseline session's 348,774 NPS; do not use that historical
value to attribute the paired improvement. **TT-enabled neutrality remains
unproven:** depth-six TT-warm was **0.89% slower**, with **four of six blocks
favoring the baseline**. TT-enabled count-path activations are zero; the cause
of small timing differences is unresolved. These are single-machine,
workload-specific findings without thermal/frequency/core-affinity or desktop
isolation, not universal speedups or playing-strength claims.

Original ignored, local-only evidence (not available through GitHub or a fresh
clone): `work/m7.5b/implementation-20261024T210345Z/`. Preserve its `report.md`,
`final-audit.json`, `review-identity.json`, `artifacts.json`,
`diagnostic-results.json`, `differential.json`, `wasm-differential.json`,
cancellation/native/WASM logs, and `ab/` raw timings, block summaries and artifact
identities. Do not overwrite its frozen binaries or earlier M7.3/M7.4 evidence.
The implementation audit verified **5,555 historical files** and **213 frozen
local artifacts** unchanged; this documentation handoff rechecks preservation.

**Acceptance at that historical checkpoint:** ChatGPT approved the original source/tests and controlled
performance evidence. The three implementation/test files and two documentation
updates remain **uncommitted**, index empty. **No authoritative 54-gate Full CI
has run for M7.5b.** Linux remains clean on `main` at the merged baseline.
Commit and publication require separate authorization; aligned clean-commit Full
CI remains pending. No benchmark or correctness suite was rerun for this
documentation-only handoff.

### M7.4 investigation directions (earlier planning snapshot)

The following pre-implementation directions are retained as historical context.
The reviewed M7.4a.1 implementation and its measured scope are recorded above;
deferred encoding/allocation and TT bookkeeping still require separate approval.

M7.3's architectural optimization and completed profiling investigation have been reviewed and accepted, followed by PR #19's merge. M7.4 is the next investigation direction; its concrete implementation design, correctness proof and expected benefit still require review. No M7.4 code or new speedup is established by this documentation update.

1. **Investigate lazy depth-zero move preparation first.** Determine which move text, canonical ordering, hint rotation or metadata work can safely be deferred at the horizon. Full legal availability, mate/stalemate and automatic-terminal precedence, legal EP identity, optional draw actions and exact TT/PV obligations remain required. The measured leaf work motivates this proposal; its saving has not been measured.
2. **Investigate reduced move-allocation and encoding overhead.** Assess compact internal move/fact/text representation, appropriate vector reservation and avoiding repeated coordinate conversion. Preserve adapter/public interfaces, certificates and make/undo restoration. The measured allocation/encoding/sorting costs identify an opportunity, not a validated replacement design.
3. **Subsequently investigate TT bookkeeping.** After measuring the earlier changes independently, review repeated signature hashing, occurrence counts, persistent-history operations and ABI conversions. Retain bounded storage, exact collision/history verification, evaluator/depth/policy isolation and cancellation behavior; do not attribute the whole cold-TT penalty to the small exact-verification path.
4. If raw evidence is needed outside this machine, explicitly arrange a separate handoff or authorize publication. Do not commit ignored profiling artifacts or the existing untracked M7.2 work as part of documentation maintenance.
5. Agree the M7.4 design and scoped implementation request with ChatGPT before coding. Review exact-score/PV, claim/terminal, EP, clock 99/100, synthetic-adapter, certificate lifetime, cancellation/error and TT-history regression gates. Preserve the M7.3 evidence and benchmark each proposed change against the same uninstrumented baseline. Local CI implementation is separate; do not commit, push, create a PR, disable GitHub workflows or change protection rules without separate authorization.

## 5. Recovery and reproduction

From the implementation checkout, inspect before acting:

```powershell
git status --short --branch
git branch -vv
git worktree list
git stash list
```

For reproduction, read `work/m7.3/profiling/reproduce.ps1` and the report first. Its generated outputs overwrite files in that profiling directory; preserve the current evidence before rerunning. Use a fresh output directory for an independent canonical comparison, after building the intended M7.3 revision:

```powershell
cmake --preset native-release
cmake --build --preset native-release
ctest --preset native-release --output-on-failure
node tests/search/run_performance.mjs build/native-release work/m7.3/recheck-YYYYMMDD 4,5,6 3 1
```

`search_performance` and this runner are now available on `main` and on the updated documentation branch through the M7.3 merge. For comparable runs, explicitly choose and record the intended source revision, build directory and evaluator artifact. Use a dedicated implementation/benchmark worktree rather than running benchmarks as part of documentation maintenance, and do not overwrite `work/m7.3/benchmark` / `profiling` without preserving existing results. Profiling and performance benchmarks were not rerun for the local CI task; current correctness-suite results are recorded in section 4.

## 6. New-session handoff and maintenance

> Read `AGENTS.md`, `docs/PROJECT_CONTEXT.md` and this current checkpoint; verify actual branch/worktree/stash/GitHub/CI state. Local baseline is M7.5b PR #25 merge `5f3654c80cdc7ad3f7c01a9c0f70877a1bd531e2`. ChatGPT accepted original M7.5c.2 unchanged after M7.5c.3 (Choice 1), retaining default-policy repetition and TT-off middlegame regressions as known tradeoffs; their precise cause remains unresolved. Windows is on `feature/m7.5c2-native-tt-leaf-batch` with the prospective six-file change uncommitted, private header untracked, index empty. Linux is clean on main at the same SHA. Focused correctness and controlled performance evidence are local-only; no authoritative M7.5c Full CI or publication yet. Preserve all frozen patches and evidence. Commit, clean aligned Full validation and publication require applicable separate authorization. Do not adopt diagnostic variants or silently add fallback guards. Preserve rule/history, evaluator ABI, exact result/PV and restoration contracts.

Update this file when milestones conclude, profiling becomes available, or PR/CI states change. Include verification date/SHA, distinguish executed results from checked logs, user reports and CI, and label local-only evidence. Modify `PROJECT_CONTEXT.md` only for enduring architecture/workflow decisions. Documentation maintenance is not standing permission to commit, push, create PRs or merge.

## E3 accepted research / integration candidate (2026-11-29)

Accepted research baseline: PR #59 `c9975d4b0c9e94ddc343914a66e953ec2cc1d071`. E3 qualification: 1,114 searches per platform, zero semantic differences; NNUE A scored 27 wins, 2 draws, 0 losses and 3 unresolved against C1 at 100 ms/move. A is selected; C/I/J rejected for NNUE. See [E3 report](e3-nnue-a.md) for evidence and limitations. Optional native packaging and local registration candidate prepared; integration performance, committed Full CI and publication remain pending review. The independent mate-distance controller patch and Windows persistence investigation are not included.

### Standalone v2 final-score mate-distance repair (2026-12-09)

- Base: PR69 `840636516dd7295c14b36fe46533e7bf3571ef56`. The trusted v2 controller now accepts positive integer mate distances through the engine's `SearchScore::mate_distance_limit` (1,000,000), independent of nominal depth. Legacy v1 depth validation is unchanged.
- Regression covers the recorded depth-7 envelopes with white mate 11 plies and black mate 8 plies, plus malformed and out-of-range distances.
- Reviewed local WSL evidence: `CELab-mate-distance-repair-evidence-20261210T000233Z-8a29a393.zip`, SHA-256 `39f4378a146ee566fcadd01f487bb80a348d2ad50060ddf6b3e36ba8f44e8483` (17 verified manifest entries). Baseline regression failed as expected; repaired regression, typecheck, lint, 110 controller tests and six tournament tests passed.
- No engine/evaluator policy changes. S4.2 remains a separate experimental stack. Full CI and publication require their own recorded results; this entry does not claim those results.

### S4.2 production search integration (2026-12-10)

Accepted dynamic LMR, B2 ordering, single quiet-history promotion and quarter-strength malus; see [production search policy](s42-production-search.md). Exact pre-integration main PR70 `4b8eb281ac8f9e552814ea0a30908a4eca522a9e`. Final Standard evidence `CELab-S42-final-standard-evidence-20261210T060543Z-f9bdc2d9.zip`, SHA-256 `dd276938d470204eb5c6fb1d4f44a255d1c2d830743e7ada1b77a29f3833c2ee` (20,105 manifest hashes checked). Fixed-depth totals (sum of per-case median engine times):

| Platform | Arm | Cases | Nodes | Seconds | Evaluator calls |
|---|---|---:|---:|---:|---:|
| windows | main | 340 | 199561325 | 137.668 | 161295052 |
| windows | integrated | 340 | 58928978 | 36.861 | 47007814 |
| wsl | main | 340 | 199561325 | 118.792 | 161295052 |
| wsl | integrated | 340 | 58928978 | 31.777 | 47007814 |

Previously accepted COMP1, WASM and paired self-play qualifications remain historical evidence. Six known fixed-depth mate-discovery regressions remain accepted; no S5 or neural research changes. Full CI and publication are separate gates.
