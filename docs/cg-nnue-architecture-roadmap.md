# CG-NNUE — Context-Gated Neural Network with Efficient Updating

**Research architecture and development roadmap — 2026-12-07 (America/New_York)**

**Current checkpoint:** CG0–CG1.3 accepted; CG1.4 native policy inference next. See section 10 for the latest decisions, budget and coordination with Part16. Earlier proposed stage descriptions are retained as historical context.

Status: approved family name and research roadmap; no production implementation or evaluator replacement accepted. This document records the transition from the IART research program to CG-NNUE. Historical IART experiment IDs are immutable. TKE (Transformer Knowledge Efficiency) remains independent. Repository context inspected at `28ef92c55aa3e56eb29641fc203ab35453206827` on `main`; this is a documentation reference, not the future integration benchmark baseline. Follow [AGENTS.md](../AGENTS.md), [project context](PROJECT_CONTEXT.md), [current status](CURRENT_STATUS.md), [evaluator catalog](evaluators.md), [incremental NNUE](ie4-incremental-nnue.md) and [playing-strength validation](playing-strength.md).

## 1. Purpose and enduring decisions

Develop a CELab-native incrementally updated neural network that maximizes useful chess knowledge per unit of actual computation, ultimately improving playing strength at equal wall-clock time. Do not reinvent accumulated chess knowledge: leverage existing pretrained chess models, established NNUE features/training methods, distillation, existing labeled datasets and pretrained weight reuse where suitable. Innovate where controlled evidence identifies a useful architectural advantage. Favor inexpensive, fail-fast experiments, then scale only the promising candidates. Neither training from scratch at massive scale nor a transformer inside every search node is a prerequisite.

Stockfish and Leela are knowledge sources and competitive references, not target deployment architectures. BT4 provides a distribution over moves and WDL; Stockfish provides static evaluations and, separately, search-derived move rankings and values. Search strength does not establish standalone neural prediction quality. Matching a teacher is a distillation metric, not proof of beating that teacher. The long-term target is a competitive or superior accuracy/cost tradeoff versus modern production NNUE, with CELab equal-time playing strength as the ultimate criterion. The immediate target is improvement over CELab's actual current qualified NNUE-A implementation and search baseline (reverify at integration), not a claim that Stockfish or BT4 has already been surpassed.

Three complementary CELab research directions remain: throughput (NPS and incremental work), selective search (nodes required), and neural knowledge (quality of evaluation and guidance). CG-NNUE is principally a high-frequency CPU-oriented evaluator/policy architecture. TKE independently investigates economical transformer depth/width/head/rank/FFN allocation and could later provide teachers or selectively invoked guidance; no TKE success is required for CG-NNUE. Keep budgets, work directories, evidence and acceptance decisions separate. Avoid concurrent GPU-heavy runs when measuring comparable performance.

## 2. Research history: how IART became CG-NNUE

IART (Incrementally Accumulated Relational Transformer) began with the idea of using a small incrementally maintained network to predict changing inter-token relationships, rather than recomputing transformer attention. An additive accumulator is reversible and independent of the path by which a position was reached. Incremental prediction of relational coefficients was investigated, but it is not equivalent to making an entire conventional transformer incremental: globally contextualized layers, history and side-to-move transforms change many representations. Low rank of pre-softmax QK does not imply low rank of normalized attention, and per-position SVD is an oracle, not an economical deployment mechanism.

Teacher: Leela BT4 `BT4-1024x15x32h-swa-6147500.pb.gz`, SHA-256 `66e6c1b5308c34230801dc171df580d7a66ec916dc2211246a485ef8e545c67e`, 15 transformer layers (0–14), 64 square tokens, embedding width 1024, 32 heads, head dimension 32, FFN width 1536. Pinned [ChessformerLens](https://github.com/chessformer-lens/chessformer_lens/tree/077c970a9481a33407232be48d52dc7cf6a919fc) adapter. BT4 already uses a shared smolgen geometric attention-bias template bank; a shared basis per se is not a novelty. Teacher histories and side-to-move orientation were retained for labels. Students are current-position-only.

| Experiment | Finding | Disposition |
|---|---|---|
| IART-0 v1/v2 | 256 independent parent-child pairs in v2, all 15 layers; late-layer attention residuals often highly compressible (median R8 energy L11 95.0%, L14 94.2%; L7 62.3%). Parent-child changes not generally small. | Individual compressibility established; not a deployment path. |
| IART-0b | On 512 boards, native BT4 top-move agreement: all R32 96.48%, L11 R8 96.29%, L11–14 R8 91.60%, variable rank 90.63%, all R16 87.11%. | Oracle compression viable; rank alone insufficient to select layers. |
| IART-0c | Held-out 384 positions: optimized rank allocation at the same 44.040M attention-value MACs improved agreement 89.84% → 92.71%, expected-score MAE 1.142 → 0.900 pp, policy TV 7.518% → 5.300%. | Functional layer sensitivity matters; AV savings alone are a small fraction of total BT4 cost. |
| IART-1 | Position-specific R8 residual energy L11/L13 ~95%/90%, versus fixed rank-one R8 ~55%/20%; even R64 fixed dictionaries insufficient for many heads. | Existing relationships do not fit small fixed dictionaries well. |
| IART-1b | On 128 held-out positions, L11 SVD8 agreement 96.09%, fixed R64 88.28%; L13 SVD8 97.66%, fixed R64 85.94%. No shared candidate met 90% agreement and <2 pp mean expected-score error together. | Shared-basis oracle below threshold. |
| IART-D0 | Add trained refinement to frozen compressed BT4. D0 baseline 92.4% agreement, 0.870 pp MAE; best FFN MAE 0.756 pp. Dynamic R4/R8 coefficients replaced by their means with essentially no change. | Added relational layers not justified; appended after already-contextualized tokens. |
| IART-D1 | Replace L11 attention; retain pretrained V/output projections, FFN, other layers. Dynamic R16 87.7% agreement / 7.764% policy TV vs trained static 86.7% / 7.990%; shuffled 86.6% / 8.465%. Batch16 attention ~8.47× faster, batch1 nearly unchanged. | Dynamic coefficients carry useful information; architecture below 90% target. |
| IART-N0 | Standalone incrementally updated students. N1 predicts 42.89% of coefficient variance relative to mean; explicit relational policy improves vs matched dense control; coefficient supervision not necessary. | Partial original IART feasibility; need local-feature controls. |
| IART-N1 | Nine architectures, two sizes, two seeds, fresh test. Local square path with global gates outperforms all explicit relational alternatives in policy and is cheaper than dynamic attention. | Prioritize local contextual architecture; suspend explicit attention investigation. |

The IART-0c optimized allocation (native means original attention, not an R32 decomposition) is `[native,native,16,native,native,native,native,native,16,8,16,16,16,8,16]`. Individual SVD residuals used signed row-sum-preserving approximation `A = J/64 + R`; negative entries are possible. Fixed rank-one models used `A_h(P) = J/64 + sum_k c_hk(P) u_hk v_hk^T`. Distinguish attention matrix representation, operator effect, functional prediction and end-to-end cost.

## 3. Decisive competitive results

IART-N0: 30K training positions, two seeds, 2K fresh held-out games. Dense-direct / dense-matched / auxiliary coefficient supervision / explicit supervised relation / free relation top-1 agreement: 15.725 / 15.100 / 16.375 / 20.175 / 20.475%. Free relation vs matched dense +5.375 pp (paired bootstrap 95% interval +3.98 to +6.78 pp); mean expected-score MAE 18.26 vs 18.75 pp. The free relational student retains BT4-derived fixed factors but has no coefficient loss. It has a local-square path absent from dense controls. CPU reference latency 233.2 vs 134.1 us at equal modeled 1.110M MACs. Dedicated coefficient prediction explained 42.89% of variance; auxiliary/shared predictors only ~17%/~13.5%. None establishes practical playing strength. N0 constant ablation used teacher coefficient means, not an independently trained static student.

IART-N1: same common trunk and teacher loss; all spatial controls get identical local token inputs and global modulation. 36 models (9 architectures × 2 nested dataset sizes × 2 seeds), 432 epochs, fresh validation checkpoint selection, 2K previously unused game positions for final test, 2K earlier test positions for regression. All results below are two-seed means; policy TV is total variation distance on legal-move probabilities; expected-score MAE is absolute difference in `P(win)+0.5 P(draw)` expressed in percentage points. Top-3 means teacher top move in student top three. CPU timings are cached-accumulator PyTorch FP32 batch-1 single-thread median averages, not native engine timing.

| Architecture | Top-1 10K (%) | Top-1 30K (%) | Top-3 30K (%) | MAE (pp) | TV (%) | MACs (M) | CPU (us) |
|---|---:|---:|---:|---:|---:|---:|---:|
| Dense direct | 14.575 | 14.750 | 32.725 | 17.858 | 62.420 | 0.713 | 92.9 |
| Dense matched | 13.925 | 14.475 | 32.400 | 18.621 | 62.208 | 1.110 | 133.7 |
| Dense multiplicative | 14.075 | 14.550 | 32.450 | 18.339 | 62.312 | 1.110 | 149.3 |
| **Local (CG-NNUE prototype)** | 15.850 | 21.200 | 41.800 | 18.247 | 59.139 | 0.979 | 154.1 |
| Uniform | 15.100 | 17.275 | 36.850 | 17.998 | 61.382 | 0.979 | 165.1 |
| Static | 15.475 | 18.525 | 38.200 | 17.941 | 60.978 | 1.045 | 226.9 |
| Dynamic BT4 basis | 15.550 | 19.375 | 38.950 | 18.126 | 60.532 | 1.110 | 237.3 |
| Random dynamic basis | 15.800 | 19.075 | 38.750 | 18.100 | 60.445 | 1.110 | 245.0 |
| Learned dynamic basis | 16.425 | 19.400 | 39.450 | 18.183 | 60.271 | 1.110 | 289.2 |

The local prototype gains 6.725 pp top-1 vs dense matched (95% paired bootstrap interval +5.10 to +8.38) at 11.8% fewer modeled MACs, and +1.825 pp vs dynamic (+0.65 to +3.00), with 1.54× faster measured CPU readout. Yet it is 15% slower than dense matched and has worse value MAE than dense direct; no value superiority established. Local top-1 rises 15.85% → 21.20% with 10K → 30K training positions; dense matched rises only 13.925% → 14.475%. The increased data also increases optimization steps; two points do not establish a scaling law. Absolute accuracy remains low. These are teacher imitation metrics, not objective tactical accuracy or Elo.

Dynamic vs trained static +0.850 pp (interval +0.20 to +1.50); BT4 vs random basis +0.300 pp (−0.53 to +1.13); learned vs random +0.325 pp (−0.30 to +0.95). Replacing dynamic coefficients with their own mean: 19.40% top-1, 60.90% TV vs native dynamic 19.375%, 60.532%. Shuffling degrades TV to 61.01%; uniform to 62.22%; branch removal to 63.63%. Static folding reduces measured CPU latency 216.9 → 155.0 us, max full-logit discrepancy 1.67e-6. Independently trained local remains stronger in policy. Intervals describe test-game resampling averaged across two seeds, not full seed uncertainty; no multiplicity correction. Local and dynamic have different degrees of freedom; dense multiplicative controls generic multiplication but lacks square features. Therefore the evidence supports the combined local path/context gate in this pilot, not a definitive isolation of the gate alone. Include an ungated local control in future training.

**Decision:** suspend explicit dynamic attention and teacher relationship reconstruction, retain findings, and redirect resources to the simpler local contextual architecture. Do not claim that contextual gating is universally superior, that the specific architecture is unprecedented, or that it already beats BT4/Stockfish/NNUE-A. Familiar antecedents include NNUE, learned piece-square representations and multiplicative feature modulation. No novelty/patent determination has been made.

## 4. Architecture definition (CG-NNUE prototype)

The current prototype is IART-N1 `local`. No BT4 activations or relationship dictionaries are needed by the local computation at inference. Preserve its mathematical reference before changing execution.

1. Two fixed-perspective sparse feature accumulators of width 256 each. Shared weights; relative piece color, black rank mirror (xor 56), castling rights, effective EP file and bucketed halfmove count. Side to move selects the concatenation order; do not swap physical perspective slots each ply. The prototype clips accumulator values to [0,1] and squares them; global MLP 512 → 256 → 128 with ReLU.
2. Local square-token table: 64 × 13 embeddings (12 relative piece identities plus empty), each width H=32, side-to-move orientation. Empty tokens have learned embeddings too. Direct access to spatial information is distinct from a globally pooled accumulator.
3. Global gates `g(P) = 1 + tanh(W_g h(P) + b_g)` (32 outputs). Apply each gate across all squares in that channel. No pairwise attention, Q/K, softmax, smolgen or SVD.
4. Flatten channel-major modulated features and apply the bias-free 2048 → 128 readout; add residual to global hidden vector. Linear policy head (4288 logits, legal-move masking) and WDL head (3 logits). The current experiment uses BF16 autocast for training and FP32 inference. Training objective: policy KL + WDL KL + 2× expected-score MSE.

For square s, channel k, output o and piece/empty token t_s, define:

```text
h(P)      = MLP(SCReLU(concat(a_stm, a_other)))
g_k(P)    = 1 + tanh((W_g h(P) + b_g)_k)
e_ks(P)   = embedding[s,t_s,k]
z_o(P)    = h_o(P) + sum_k sum_s W[o,k,s] g_k(P) e_ks(P)
policy(P) = W_p z(P) + b_p
wdl(P)    = W_v z(P) + b_v
```

This is a global context-conditioned interpretation of local spatial knowledge. It is not a transformer. In the prototype, only the ordinary accumulator has a tested make/undo reference; the spatial readout is still recomputed. CG-NNUE is a family/design goal, not a stable ABI/module identity or an installed evaluator.

## 5. First optimization hypothesis: incremental spatial readout

Because `g_k` does not depend on s, algebraically rearrange the local readout:

```text
B[o,k](P) = sum_s W[o,k,s] e[s,t_s,k]
z_o(P)    = h_o(P) + sum_k g_k(P) B[o,k](P)
B'        = B + sum_{s changed} W[:,:,s] * (e[s,new] - e[s,old])
```

This is exact in real arithmetic, not a promise of bitwise FP32 equality. It reduces the spatial readout dot-product work from 128×32×64 = 262,144 MACs to 128×32 = 4,096 (64× for this operation only). The whole prototype's modeled 979,328 MACs (including full policy and WDL readout) would become 721,280 before update costs, a ~26.4% arithmetic reduction. Actual CPU performance could regress. Each 4,096-element FP32 perspective bank costs 16 KiB; two cost 32 KiB, before ordinary accumulator and stack storage. With 66 full dual-perspective slots, spatial banks alone would cost ~2.06 MiB per traversal; do not assume full per-ply copies are efficient. For a fixed orientation, a fully precomputed 64×13×4096 FP32 contribution table is 13 MiB; empty-relative tables can use 12 nonempty entries per square (12 MiB). Shared perspective orientation may avoid duplicated tables; verify addressing. Precomputed tables trade arithmetic for memory bandwidth/cache misses. Factorized on-the-fly products and in-place undo are alternatives. Update all changed squares, including source/destination, capture, EP, promotion and castling, for both perspectives. Empty-square terms must not be accidentally omitted.

Measure eager, lazy, hybrid, full rebuild, per-ply vs reversible delta, precomputed vs factorized updates and realistic evaluation frequency; instrument make/undo, state copies, refresh, readout, memory traffic and amortized cost. Keep independent snapshot reference. Use existing IE4 knowledge without forcing generalized runtime banks or modifying the public C ABI. FP32 reference parity first; deterministic quantized implementation requires exact integer reference, overflow bounds, defined rounding/scaling and cross-platform checks. Periodic rebasing or path-dependent drift may not silently change a numeric TT result.

Additional proposed optimization (not tested): since final value and policy heads are linear, fold the local readout into the WDL head for value-only inference. With output row j, `C[j,k,s] = sum_o W_v[j,o] W[o,k,s]`, then a value-specific bank `B_v[j,k] = sum_s C[j,k,s] e[s,t_s,k]` has only 3×32=96 entries per perspective; direct global WDL plus gated sum reproduces the mathematical output. This trades shared state for cheap value-only evaluation; test independently and measure numerical/quantized error. A policy-specific path may maintain larger state lazily or compute only legal logits. Do not maintain all 4288×32 projected policy banks eagerly without measured justification. Current full-head timings hide the actual value-only cost; separate value, legal-only policy, full policy, combined readouts and maintenance costs.

## 6. Training and benchmark strategy

Do not restrict training targets to BT4, but keep teacher ablations and independent tests. Reuse the verified teacher labels and position corpus for initial comparisons. Candidate and control receive identical input information, training/validation splits, optimizer budgets where appropriate, and independent seeds. Compare both equal data and equal optimization steps; also report total labeling/training time. Investigate modern king-relative/bucketed and threat features, quantization-aware training and established NNUE methods in both conventional and contextual candidates. Include basic dense, modern-feature dense, ungated square, gated square, and appropriate capacity/latency matched controls. Channel width, global width, output bottleneck, separate/shared value/policy representations and gate form are tunable, not architectural dogma.

Teacher choices: BT4 policy and WDL; Stockfish pretrained static NNUE (cheap inference and reference, not a ground truth), Stockfish search values and ranked move targets (separate teacher), a controlled combined objective and existing labeled corpora such as ChessBench (Stockfish 16 annotations; verify license, split, teacher version, quality and data format before use). No assumption that teacher scores share calibration or perspective. Preserve labels for mate/draw and legality; distinguish historical teacher planes from current-position-only student. Calibrate WDL to ABI v2 finite integer White-perspective cp only under a validated mapping. Avoid assigning mate scores to the evaluator. Tablebase and independent deeper-search evaluations, held-out game outcomes, tactical/mate suites and stratification by phase, material, king safety, tactical complexity, promotion/castling and teacher disagreement provide additional references. Hold out games/positions, prevent duplicates and transposition leakage as far as feasible; BT4 pretraining overlap is unknown. Fresh test only after checkpoint/variant selection. Train no policy to imitate illegal moves. Report mean, tails, rank/cutoff quality, uncertainty and timing, not just top-1.

Existing D0/D1 and N0/N1 corpora used one position per game from the checksum-pinned January 2013 Lichess archive (with move histories), and original IART pairs from August 2015. N1 used 30K training, 1K validation, 2K regression test, 2K fresh test; prior 2K legacy validation/test are separate. Do not represent these as modern competitive training scale. Dataset progression 100K → 300K → 1M conditional on benefit, budget and available labels. Later, larger datasets only when justified by learning curves. No unqualified GPU or package changes. Review upstream model/data/license and derivative artifact terms before publishing code, weights, binaries or training data. The research document and archive fingerprints alone do not authorize redistribution.

## 7. Integration into CELab: two independent output paths

The destination is CELab, not Stockfish or Leela. Preserve current architecture contracts, rules correctness, history/repetition/draw behavior, cancellation, scores/PVs and provider identity. MAT remains default until a separately approved change. Keep NNUE-A, H-PST and L-PST as applicable references; consult current `main` rather than stale status summaries. Retain existing evaluator C ABI v2 snapshot fallback, qualified artifact and exact identity/configuration dispatch. Maintain traversal-private state and independent reference; no shared mutable state across threads. No automatic inheritance of an existing evaluator's QS/TT/pruning policy. No generic runtime composition or unrelated architecture change required.

**Value fastpath:** cheap position-only evaluation for horizon, QS and approved search uses. Evaluate pure value without policy. Initially compare candidate snapshot vs exact incremental implementation for identical outputs/search trees; then compare the new trained evaluator vs existing NNUE-A under same search policy. Different trained evaluators may legitimately change trees/values, but deterministic correctness and appropriate oracle controls remain mandatory.

**Policy fastpath:** rank legal native binary moves without a global UCI-string sort or unnecessary inference. Map policy vocabulary including promotions and castling exactly, keep legality and deterministic tie-breaking, TT/PV and tactical handling. First use policy selectively at nodes where anticipated pruning benefit exceeds readout and update cost. Instrument calls, latency, first-move cutoff rate, searched nodes, depth reached and end-to-end time; compare against retained B2/other approved ordering. Later test calibrated guidance for reductions/extensions or selective search separately. Policy is guidance, not proof a move can be pruned. Preserve fail-open policies and correctness tests. Policy need not be evaluated at all static-eval leaves.

Possible integration outcomes: (a) replace NNUE-A if value quality/cost and equal-time strength justify it; (b) retain NNUE-A and integrate policy-only guidance if policy benefit repays separate state cost; (c) shared value/policy candidate if both benefit; (d) reject if no net playing-strength benefit. Do not mandate an evaluator replacement before evidence. Engine strength at equal time is primary; NPS alone, teacher imitation and fixed-depth puzzles are supporting diagnostics. Run paired color-swapped games on independent openings, sufficient sample sizes and multiple relevant budgets; report unresolved games and uncertainty. For every integration, direct matched performance comparison against exact pre-integration `main` is mandatory, including unchanged evaluator regressions; compare equivalent fast/reference paths with exact deterministic results. Windows and WSL local gates, native/WASM where applicable, explicit authorized committed-revision Full CI and historical-reference review; no hosted GitHub CI.

## 8. Gated roadmap

The original IART research allocation was 12.5 hours. Its recorded budget after N1 is approximately 2h42m used / 9h48m remaining (runner-ledger time, excludes some preparation/packaging and pre-budget IART-0 pilot work). Reallocation follows the user's decision to pursue local contextual architecture; it is not authorization for unlimited training or production integration. Preserve historical IDs; proposed CG stages below are new and map to earlier proposed IART-N2a/N2b. All stages after the immediate pilot are conditional.

| Stage | Work | Gate / decision |
|---|---|---|
| CG0 (formerly N2a) | No retraining: frozen N1 local model; exact reference algebra, two-perspective spatial bank, value-only folding hypothesis, special-move/make-undo, eager/lazy/hybrid and memory/latency measurements. Initial 30-minute ceiling. | Numerical parity and plausible net amortized saving; choose best implementation or cheaper variant, not a theoretical MAC victory. |
| CG1 (formerly N2b) | Data scaling at 100K then conditionally 300K/1M; local ungated/gated and dense controls, fixed-step and equal-data comparisons. | Reproducible out-of-sample policy and/or value improvements with cost accounting; stop or redesign if learning advantage disappears. |
| CG2 | Modern NNUE feature and architectural controls; widths, channels, quantization and policy/value decoupling; leverage existing training practices. | Improvements over a strong conventional NNUE-style control at comparable measured CPU cost. |
| CG3 | Stockfish/BT4/mixed teacher ablations and independent reference tests. Existing datasets and pretrained weights where appropriate. | Accuracy/calibration on independent targets; improvements not solely teacher agreement. |
| CG4 | Native C++ snapshot and exact incremental candidate; reference parity, fixed-point/SIMD, memory/throughput, compare actual NNUE-A and separately modern Stockfish static evaluator. | Competitive value-only or policy-only accuracy/latency; deterministic Windows/WSL correctness. |
| CG5 | Experimental CELab integration: value-only, policy-only, then combined if supported. Exact-main benchmark and equal-time games. | Net engine strength benefit, no unapproved correctness/throughput regressions; independently qualify search changes. |
| CG6 | Authorized production candidate consolidation, documentation, full local qualification and separate publication/merge gates. | Acceptance based on evidence and explicit user approvals; keep fallback and old selectors. |

Immediate next experiment is CG0. Do not restart IART-D0/D1 or build a new transformer. No need to consume the remaining budget automatically. Reassess after each stage; more advanced training may need a separate allocation. The 30-minute ceiling and later ordering are proposed based on the discussion, not a new user-approved execution or publication action.

## 9. Reproducibility and handoff

Research has used isolated Windows/WSL ZIP bundles: preserve exact input fingerprints, pinned dependencies and qualified CUDA environment (RTX 4060 8 GB, PyTorch 2.6.0+cu124, NumPy 2.2.6; verify before each run), no changes to existing caches, separate work directory per experiment, checkpoint/resume with cumulative budget ledger, local PowerShell launch and evidence ZIP directly in Windows Downloads. Run user-visible commands as one copyable block of uninterrupted PowerShell lines. Keep raw outputs, weight hashes, protocol versions, scripts, train/validation/test keys, actual timing and stage budget, paired comparisons, and failures. No commit/push/PR/merge/Full CI without the specific approvals required by AGENTS.md. Follow CAS2 monitoring for long ChatGPT sessions. Read [conversation-capacity-monitoring.md](conversation-capacity-monitoring.md) when starting a new research chat.

The N1 v1 loader initially failed on mixed int16/int64 legal move indices; repair v2 canonicalized bounded indices and retained the original design/caches/ledger. D0 initially failed because WSL lacked `zstd`; dependency was installed outside the qualified venv, then resumed. Both failures are part of provenance. Avoid rerunning completed stages; verify exact identities and reuse the local caches. Full caches, raw model weights and evidence archives are local-only, not tracked repository artifacts. For CG0 use the successful N1 repair-v2 evidence, `local-n30000-s20261207` and `local-n30000-s20261208` selected checkpoints (both seeds), matching prototype source and test arrays. The previous make/undo tests were FP32-tolerance reference updates using full feature diffs, not optimized native move callbacks. No native spatial bank has been benchmarked yet.

### Evidence archive index

SHA-256 fingerprints below were calculated from the uploaded archive bytes while preparing this roadmap. Numerical N1 table was recalculated from the archived per-seed report. Other findings summarize prior experiment analyses and reports; this is not a fresh end-to-end rerun or independent revalidation of all raw arrays. The raw evidence and checkpointed caches remain on the user's machine. Preserve filenames and hashes; keep large binaries outside Git.

| Archive (local-only) | SHA-256 |
|---|---|
| `IART0-v1-evidence.zip` | `e88096eedfcedffa3110b46e56ea7b1e558f375c09e2a68599bcfcb06435d86e` |
| `IART0-v2-evidence.zip` | `87f12c5d43f5cf058a7f238c710c7cc377569e9e7afe6b7dcaba34a772d16908` |
| `IART0b-v1-evidence.zip` | `949285b9390fb5fc6718f0635e18a62af51322957a2ed9b1a94a017ba9c05205` |
| `IART0c-v1-evidence.zip` | `9f0d6b1704321fb590630227969872c8d8a26be38d0084b3a4acea009c7b9ff5` |
| `IART1-v1-evidence.zip` | `07770e07888844b3537254e604be939505c8ce0e02ef82d8f7408650998630dd` |
| `IART1b-v1-evidence.zip` | `618a48da649341eb600a883ecd3ab415f577ba36643885dd426e99988c171a07` |
| `IARTD0-v1-evidence.zip` | `4a784ed37aa3b84335d563384142ea9f98b5c87c243f678364008c1cbe071fe3` |
| `IARTD1-v1-evidence.zip` | `4818ce493cb22584da50d6623073e720ed1860d76e73e2449643b10f0413447a` |
| `IARTN0-v1-evidence.zip` | `483d1d3ed3525eeb430793c90d0f18aab969783348dc859b3618e18f6decd059` |
| `IARTN1-v1-evidence.zip` | `1960f511aac9fab4718ebda1e6c9372e910577a514d4913475d968c77046ab0e` |

Supporting protocols: `CELab-IART-0-v1.zip`, `CELab-IART-0-v2.zip`, `CELab-IART-0b-v1.zip`, `CELab-IART-0c-v1.zip`, `CELab-IART-1-v1.zip`, `CELab-IART-1b-v1.zip`, `CELab-IART-D0-v1.zip`, `CELab-IART-D1-v1.zip`, `CELab-IART-N0-v1.zip`, `CELab-IART-N1-v1-repair-v2.zip`. Keep the original v1 and partial evidence for provenance. TKE handoff and evidence remain separate.


## 10. Accepted CG0–CG1.3 checkpoint and coordinated development (2026-12-07)

**Current decision:** CG0, CG1.1, CG1.2 and CG1.3 are accepted research findings, not production implementation acceptance. The immediate next experiment is CG1.4 (native policy inference), not CG0. Earlier sections preserve the IART-to-CG rationale and original proposed roadmap; this section supersedes their dated next-action and budget statements. CG-P (policy/search guidance) and CG-V (position evaluation) are distinct research objectives within CG-NNUE. The ungated local derivative is the leading CG-P candidate; retain the name CG-NNUE for the wider research family. Explicit transformer attention remains suspended; TKE is separate.

### 10.1 CG0 — value computation

Two frozen N1 local models, 4,000 archived position comparisons, 31 traversal roots and 900 traversal observations. Maximum folded WDL error about 1.91e-6 (FP32 tolerance, not exact integer parity). Folding the linear WDL head through the spatial projection reduces the additional value bank from 4,096 to 96 values per perspective. Value-only isolated spatial readout: original 15.44 us, folded direct 6.87 us, ready 96-value bank 2.02 us; the last excludes maintenance. Amortized paired speedups of direct/rebuilt folded paths versus original about 1.36–1.66x across simulated request frequencies. Eager maintenance generally loses; accept on-demand folded spatial value computation, retain direct and rebuilt controls, and defer persistent banks. Global accumulator remains incremental in the target architecture. Empty-square bias folding is a candidate optimization, not an automatic win.

### 10.2 CG1.1 — learning efficiency

Four architectures, 30K and 100K training positions, two seeds (20261207, 20261208), 16 models, 192 epochs, 113K unique sampled games/positions total, 76K new BT4 targets. Train BF16, validate FP32. Reuse 497 total label/cache chunks (200 prior plus 297 new). The 4K CG test set was fresh for this experiment; thereafter regression only. 2K validation and older test sets kept distinct. At 2,350 optimizer steps, both local variants gained ~4.38 pp in top-1 agreement from 30K to 100K versus ~1.23 pp for dense direct. This is not equal elapsed time. 100K gated versus dense direct paired bootstrap top-1 advantage +7.49 pp (95% position-bootstrap interval +6.28 to +8.69); ungated versus dense +8.11 pp (+6.90 to +9.35). Gated versus ungated −0.63 pp (−1.28 to +0.01); policy TV improved by 1.17 pp with gating. Only two seeds; no population-of-models confidence claim.

| Joint-trained model | 30K top-1 % | 100K top-1 % | 100K policy TV % | 100K expected-score MAE pp |
|---|---:|---:|---:|---:|
| Dense direct | 15.70 | 21.38 | 59.52 | 15.46 |
| Dense matched | 15.36 | 19.76 | 60.06 | 15.39 |
| CG32 | 21.64 | 28.86 | 53.92 | 15.84 |
| Ungated | 22.10 | 29.49 | 55.09 | 16.01 |

Local spatial branch yields stronger policy imitation than basic dense controls. No independent chess-strength or superior value claim. More width alone did not help the dense control. The ungated control demonstrates that gating is not necessary for most observed top-move gains.

### 10.3 CG1.2 — specialization and widths

Reused eight 100K joint checkpoints, trained 22 additional models (264 epochs), evaluated 30 total. Value-only, joint V+P and tested 4V+P; narrow 8/16-channel models. No new targets. Value-only objective = WDL KL + 2 times expected-score MSE. Joint uses value + policy KL. Tested weighted objective reduced policy quality without improving mean absolute value error; reject as preferred training objective (not all possible multitask weightings). Under identical value-only training CG16/32 reduce MAE by ~0.20 pp versus dense direct value, but neither beats the best dense joint MAE. Value-only can improve other loss/tail metrics, so CG-V remains open, not disproven.

| Architecture | Joint MAE pp | Value-only MAE pp | Joint top-1 % | Joint policy TV % |
|---|---:|---:|---:|---:|
| Dense direct | 15.46 | 15.91 | 21.38 | 59.52 |
| Dense matched | 15.39 | 15.90 | 19.76 | 60.06 |
| Ungated | 16.01 | 15.89 | 29.49 | 55.09 |
| CG8 | 16.00 | 15.77 | 28.36 | 54.66 |
| CG16 | 16.14 | 15.71 | 28.98 | 54.16 |
| CG32 | 15.84 | 15.70 | 28.86 | 53.92 |

CG8 preserves most CG32 policy accuracy; retain CG8 and CG16, deprioritize CG32 as automatic default. Three-value ungated value folding exactly eliminates channel gating: dual FP32 state 24 bytes; 9.75 KiB table. Ready inference 12.60 us vs conventional 13.24 us, but dual incremental Python update 5.71 us vs reconstruction 4.36 us. Six ungated checkpoints pass make/undo; retain both direct and incremental for native evaluation. Numerical discrepancies ~3.1e-6 or less. No production readiness or independent value benefit established. User accepted separating CG-V and CG-P; pursue CG-P first.

### 10.4 CG1.3 — policy inference without retraining

Both seeds of dense direct, dense matched, ungated and CG8/16/32. 48,000 archived position comparisons, 3,072 optimized readout positions, 31 legal roots, 700 traversal and 360 isolated readout timing observations. Pinned policy vocabulary includes exact castling and promotion conventions. FP32 max archived policy/WDL error 3.81e-6, folded ungated policy 2.38e-6, traversal output 1.91e-6. All validation passed. No WDL calculation in timed policy path; full probabilities/softmax unnecessary for ranking.

Ungated folding: T[s,t,o] = sum_c W[o,c,s] E[s,t,c], with 64 squares, 13 piece/empty states, 128 output dimensions. Build in FP64 then cast FP32. Runtime h = h_global + sum_s T[s,t_s,:]. For occupied-only variant subtract empty-square contribution offline and add constant bias. Table size 416 KiB (one full table); optional dual persistent state 1 KiB. Contextual variants remain mathematically distinct (gates cannot be folded away). Keep global nonlinear trunk separate from additive branch; shared feature update possible only with distinct slices, not by inserting spatial sum before nonlinearities.

| Architecture | Top-1 % | Policy TV % | All-legal readout us |
|---|---:|---:|---:|
| Dense direct | 21.38 | 59.52 | 22.83 |
| Dense matched | 19.76 | 60.06 | 73.55 |
| CG8 | 28.36 | 54.66 | 30.10 |
| CG16 | 28.98 | 54.16 | 28.44 |
| CG32 | 28.86 | 53.92 | 39.03 |
| Ungated folded | 29.49 | 55.09 | 22.21 |
| Ungated original | 29.49 | 55.09 | 41.55 |
| Ungated ready | 29.49 | 55.09 | 17.85 (maintenance excluded) |

Average of per-seed median times on prepared global state; these are reference WSL FP32 NumPy timings, not native NPS. Across the same traversal, original ungated per-transition costs (all, every 4th, every 16th, leaves) = 21.26/5.11/1.26/13.86 us; folded = 11.90/3.03/0.72/8.48 us; conventional = 10.37/2.77/0.71/7.74 us. Folded same-model paired speedups 1.71/1.65/1.75/1.61x. No-policy overhead folded 0.115 us versus eager 3.958 us and per-ply copy 2.345 us. Policy subset sizes 4, 8, all legal did not show consistent benefit; initially score all eligible legal moves after invocation. Retain folded on-demand primary, occupied-square as native control, CG8/16 alternatives; reject tested gated bank reconstruction as preferred, defer persistent spatial policy state, deprioritize further BT4 imitation until search utility established. Top-move gain ~38% relative to dense direct; policy TV is better with contextual gating, which could still improve downstream ordering. Timings exclude global feature extraction/maintenance, rule processing and legal-index generation; include these in native benchmarks. Compare full actual cost, not inference-only latency.

### 10.5 Training compute and budget

Keep existing BF16 training/FP32 validation; FP8 student training is deferred because measured training cost has not warranted implementation/qualification effort. TKE's qualified FP8 teacher inference may be reused when large-scale BT4 label generation becomes a real bottleneck; do not assume inference kernels implement backward/optimizer steps. Reassess by measured time-to-quality. Hardware-aware design and integer SIMD inference remain eventual goals, separate from training precision.

| Experiment | Actual runner seconds |
|---|---:|
| CG0 | 90.235 |
| CG1.1 | 1421.685 |
| CG1.2 | 1489.519 |
| CG1.3 | 34.985 |

Original approved 12.5-hour allocation; prior IART time approximately 2h42m. After CG1.3 approximately 3h33m consumed / 8h57m remaining, subject to rounding of earlier ledger. Actual runner time, not assistant prep time. Do not spend budget automatically. No further CG execution started at this checkpoint.

### 10.6 Coordinate with Part16 selective search

Shared destination: one CELab traversal, independent value provider and optional policy guidance; do not develop competing engines. Part16 owns heuristic/selective search (R3.6 dynamic LMR, B2, history preference, lazy ordering, later conventional pruning). CG-P owns native neural inference and policy ordering/invocation experiments. CG-V owns evaluation quality/efficiency with stronger feature and teacher controls. TKE owns transformer compute efficiency separately. The accepted Part16 candidate is not assumed merged. As of this handoff, retrieved discussion reports S4.1c.6b build qualification accepted, 6c COMP1 performance qualification kit prepared/pending; exact candidate SHA and completed performance evidence not retrieved. Recheck Part16 handoff/evidence before any search integration. GitHub main verified at PR #65 merge `c095457da9966578c10031c73cf85a134aa5e325` (documentation-only vs PR #64); no open PRs in inspection. Do not assume newer local experiments in main.

CG1.4 is standalone and may proceed now. CG1.5 is convergence point: establish fixed pure ordering controls without LMR, then repeat with exact qualified accepted Part16 stack. Keep NNUE-A value and other search policies fixed. Compare heuristic-only, dense-policy, ungated folded, CG8/16; isolate neural vs history preference, combined vs replacement, TT/previous PV/tactical priorities. Try strong preexisting hints first where supported by accepted lazy traversal; only invoke policy if earlier moves do not cut off and remaining depth/expected benefit justify it. Preserve legality, canonical deterministic ties, completed-depth and draw/cancel semantics. A policy probability is not proof for pruning. Move order can change the selective tree under LMR; measure rather than demand identical values across different selective policies. Require equivalent reference/optimized implementations to match exactly within their defined arithmetic/search contract.

| Next stage | Scope / gate |
|---|---|
| CG1.4 | Standalone native C++ FP32 policy inference, model export, legal binary-move encoding, independent reference and cross-platform parity; measure feature construction, global/spatial readout, legal logits, complete invocation, maintenance. No search policy changes yet. |
| CG1.5a | Pure ordering without LMR; exact unselective correctness controls, nodes/time/cutoffs. |
| CG1.5b | Same candidate on frozen, qualified Part16 selective stack; isolate LMR interactions. |
| CG1.6 | Lazy/selective invocation by remaining depth and hint/cutoff availability; end-to-end break-even, not NPS alone. |
| CG1.7 | History versus neural preference, replacement and combination; only after ordering benefit. |
| Joint selective experiments | Policy-conditioned reductions or pruning only as separately approved experiments after ordering qualification. |
| CG-V | Modern conventional NNUE features, independent Stockfish targets and matched-latency controls; no claim of evaluation replacement yet. |

For neural ordering, if baseline per-node cost c, neural call latency L, invocation fraction f, and unchanged ordinary per-node cost, break-even node reduction is fL/(c+fL). Include independent global state maintenance M: replace fL by M+fL. Measure real invocation rate, cutoff rate, distribution of depth, re-searches, node types, elapsed time and equal-time playing strength; fixed-depth node savings alone do not establish net gain. Native model inference should be separately selectable, default off, no public ABI changes unless separately authorized. Part16 implementation details must be rechecked against actual source; do not copy old local candidate blindly. Mandatory exact pre-integration main performance comparison plus qualified experimental-stack control; Windows/WSL Standard and relevant COMP1, deterministic score/PV/cancellation/draw tests, native/WASM where applicable, explicit Full CI and publication approvals per AGENTS.md. No hosted CI.

### 10.7 Evidence index — new checkpoints

Archive hashes computed from actual uploaded bytes during this handoff. Full ZIPs remain local-only; no model/data redistribution authorization. Preserve original archive names.

| Archive | SHA-256 |
|---|---|
| `CG0-v1-evidence.zip` | `9ebabfcd8a1d4c4e81283b518801f7b0a96669e93ed5bdcd00d266e1a1ef885c` |
| `CG1.1-v1-evidence.zip` | `dcac2801a05525349190f03ddb55155a5108fe47906c51c67279c1527fd32f0d` |
| `CG1.2-v1-evidence.zip` | `011dda25e9fbc5526ac5dcd6af352e7145ee1e01d8c6478bf17055c547fef883` |
| `CG1.3-v1-evidence.zip` | `5bf7b40b9f2f9d12d54d1920ac7108aab9a57f8ba9bd33a1f286f1272e3ac514` |

Kits: `CELab-CG0-v1.zip`, `CELab-CG1.1-v1.zip`, `CELab-CG1.2-v1.zip`, `CELab-CG1.3-v1.zip`. Continuity ZIP includes exact pinned checkpoint bytes for CG1.4, source and curated reports, not the full label caches. Preserve original local archives and WSL work directories; verify all input hashes.
