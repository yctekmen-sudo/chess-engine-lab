# TKE — Transformer Knowledge Efficiency

Research-only checkpoint, 2026-12-08 (America/New_York). TKE-0 and TKE-0a accepted; QKAll16 selected; TKE-1a through TKE-1b investigated, TKE-1c completed with final experiment disposition pending. Next proposed experiment: TKE-2a. See [numerical architecture](tke-numerical-architecture.md), [research source](../research/tke/README.md) and [AGENTS.md](../AGENTS.md). Historical research base `28ef92c55aa3e56eb29641fc203ab35453206827`; foundation candidate base `8727e29bf98ff41ee5acbe015c7c9407e0fe9053` (PR #67).

Maximize useful chess knowledge per unit of measured transformer computation through joint, layer-specific architectural optimization. Reject architectural uniformity as a default constraint: each block should have the computational dimensions best suited to its role. Distillation should embody pretrained chess knowledge in the student's own optimized architecture, not merely compensate for deviations from or reproduce the teacher's internal computations. Heterogeneous architecture as applied to chess engines is a candidate research contribution, not a verified priority/novelty claim or demonstrated playing-strength improvement. Jointly optimize residual/embedding width, FFN width, attention rank, head count and dimensions, geometric attention bias and depth. Test whether narrower layers permit useful additional depth at comparable cost. Leverage pretrained chess knowledge and established methods; prefer parameter reuse and distillation over training from scratch. Fail fast with inexpensive functional experiments before substantial training. Variance, singular-value energy, parameter count and theoretical MACs alone are insufficient.

TKE is independent of CG-NNUE (formerly IART). Separate budgets, workspaces, evidence and acceptance decisions; no concurrent heavy GPU workloads. Use qualified environment read-only, no training, commit, push, PR, merge or Full CI without explicit authorization. No production evaluator, ABI, default or search policy changes.

## Roadmap

| Stage | Research question / disposition |
| --- | --- |
| TKE-0 | BT4 computational cost audit (complete). |
| TKE-0a | Native FP8 numerical architecture (complete; QKAll16). |
| TKE-1a / 1a.1 / 1a.2 | Residual projection, alternative PCA bases and grouped bases (accepted and closed). |
| TKE-1b | Independent layer-specific residual-width sensitivity (completed; proceeded to 1c). |
| TKE-1c | Heterogeneous residual allocations at matched width and modeled cost (completed; acceptance proposed). |
| TKE-2a | Individual FFN intermediate width sensitivity; compare structured neuron importance methods at full residual width. Next proposed experiment. |
| TKE-2b | Residual-width × FFN-width interaction; condition neuron importance on projected representations. |
| TKE-3a | Individual attention-head count and head selection sensitivity. |
| TKE-3b | Individual Q/K and V dimensions, projected rank and head-local capacity. |
| TKE-3c | Individual geometric attention bias (GAB) capacity sensitivity. |
| TKE-3d | Joint head count, Q/K, V and GAB interaction sampling. |
| TKE-4a | Sparse cross-component and neighboring-layer interaction sampling. |
| TKE-4b | Joint functional-quality and hardware-cost surrogate, with uncertainty and validation. |
| TKE-4c | Multiobjective constrained heterogeneous architecture search and Pareto candidates. |
| TKE-5a | Native narrow student construction, transformed pretrained weights and residual/normalization handling. |
| TKE-5b | Matched-budget local adaptation and end-to-end distillation; measure learning efficiency. |
| TKE-6 | Joint depth and per-layer capacity optimization; reinvest computational savings in additional processing. |
| TKE-7 | Native inference and equal-time engine qualification; knowledge–computation Pareto frontier, external search vs internal depth. |
| TKE-8 | Further numerical/runtime optimization only if actual evidence justifies reopening it. |
| TKE-9 | Final independent chess accuracy, search workloads and equal-time strength / production integration gates. |

Stage numbering retains the prior TKE-8/9 conditional optimization and final qualification gates. These stages are plans, not authorization to execute training, publish code or integrate an evaluator. Collect useful interaction observations during TKE-2 and TKE-3 rather than delaying all interactions to TKE-4.

## TKE-1 evidence and disposition

All TKE-1 experiments were full-width FP32 functional projection oracles, not reduced-width deployed inference. The fixed development split has 384 fit / 128 evaluation positions (source-root pairs together); never use the independent Stage I 2,048-position holdout for fitting, tuning or architecture selection. Use fresh development/qualification data before final selection. Full-rank, identity and no-intervention controls and historical deterministic replay constrain implementation error.

| Experiment | Principal result |
| --- | --- |
| TKE-1a | Pooled PCA energy is not sufficient to measure functional fidelity; final-boundary energy dominates pooled variance. |
| TKE-1a.1 | G16 independent boundary bases outperform pooled/global bases across tested widths. |
| TKE-1a.2 | Increasing representational specialization improves policy TV; G8 retains much of G16 benefit but G16 is preferred. |
| TKE-1b | 96 single-boundary width measurements (six widths × 16 boundaries) reveal different local compression sensitivities; embedding and final output are generally more tolerant than middle/later processing boundaries. |
| TKE-1c | 23 configurations completed, including uniform controls and heterogeneous allocations. At 768-equivalent modeled MAC cost, HC improves policy TV from 5.355% to 4.115% and expected-score MAE from 1.069 to 0.623 pp; both paired root-bootstrap intervals favor HC. At 512/384 gains are mixed or less conclusive; at 256 policy improves while value worsens. |

HC768 is the leading moderate-compression candidate (6.377 G modeled MACs vs 8.231 G original, approximately 22.5% saved; 95.31% top-1 and 99.22% teacher-best-in-candidate-top-3 agreement). Retain HC512 and more aggressive candidates for transfer research; G16 preferred, G8 secondary. Local sensitivity is not a bound on network error; additive error surrogates are only candidate generators. Equal total residual dimensions are not equal cost; dense width-changing skip adapters are included in the current MAC model as a conservative design assumption. No actual narrow inference speedup, student capacity, additional chess knowledge or playing-strength benefit has been demonstrated.

Local-only evidence archives (SHA-256; not committed; preserve original evidence and executable protocols):

| Archive | SHA-256 |
| --- | --- |
| TKE1a-v1-evidence.zip | d625e025f3e5bec62da39a97cc83e9725799165486c9f58cfe6b4d3207ae21b7 |
| TKE1a1-v1-evidence.zip | 3f4cafd9d20c6cba0302093ab41e71bc2391cb32760e84afb5dc105de8d28957 |
| TKE1a2-v1-evidence.zip | d82af105764198aa7e458e3cee518a48c10df2b35aabeb631bd75ee7fde94d2a |
| TKE1b-v1-evidence.zip | dddebe04766f4c095313a5b75efcc16c5b411c0f401c75ecf31097e3cb52e0c3 |
| TKE1c-v1-evidence.zip | dc32ca62eef611003e1bbb451605c37477e972fe20c22440c705a46f849544cf |

TKE-1c completion record: base 818ab29c6f26693907ed0ccad8b981337bf17c62 (merged PR #68), 58.27 s charged, cumulative TKE approximately 3862.72 s (1h 4m 23s), training 0 s; no native performance claim. Local main may lag origin/main; identify source revisions without silently repairing checkouts.

## Architectural variables and computational coupling

For each block l, optimize residual boundary dimensions d, FFN intermediate width f, number of attention heads h, query/key dimension k, value dimension v, and GAB capacity g. Independently optimize embedding and output head dimensions, interface/adaptor design, and total depth L. Per-head dimensions and layer insertion/repetition are optional finer-grained variables. FFN expansion ratio and projected Q/K and V widths (h*k and h*v) are derived, not independent redundant variables. Distinguish linear projection rank from the expressive capacity of distinct softmax attention maps.

For 64 tokens and equal residual input/output d, the core MAC model is FFN = 2*N*d*f, Q/K/V/output projections = 2*N*d*h*(k+v), and QK/AV = N*N*h*(k+v). Actual unequal interfaces require exact matrix shapes, both residual sublayer widths, GAB, embedding/heads and adapter terms. Do not sum independent percentage savings; joint changes alter the same products. LayerNorm, centering, nonlinearities, width transitions and native tensor alignment must be handled explicitly. Different PCA bases alone do not mandate inference-time basis changes: transformed linear weights can be precomputed; preserving an exact projected residual skip may require a dense overlap matrix, whereas a conventional student may learn its own identity skips at equal widths. Distillation is not constrained to reproduce projected skips.

## Interaction hypotheses and experimental priorities

| Interaction | Question |
| --- | --- |
| Residual × FFN (first) | Does residual compression render FFN neurons redundant, or require more nonlinear expansion? |
| Residual × attention rank | Does a narrower representation support smaller attention projections without losing useful separate heads? |
| Heads × Q/K × V | Compare head count against scoring rank and transported information, including equal projected-width controls. |
| Q/K × GAB | Can geometric and content-based attention substitute for each other, or are they complementary? |
| Attention × FFN | Can inter-square and per-square processing capacity be redistributed across blocks? |
| Adjacent residual widths/bases | Does coordinated compression and expansion avoid redundant information loss and transition cost? |
| Depth × all capacities | Can additional sequential processing replace width at matched measured inference and training budget? |

For error E measured against the same baseline and positions, define pair interaction I_AB = E_AB - E_A - E_B + E_0. Negative indicates subadditive degradation; positive indicates superadditive degradation. Neither proves redundancy or substitutability. Measure policy and value separately, with paired root-level uncertainty and matched cost controls. Refit conditional bases/importance on fitting data where appropriate; distinguish fixed transforms from reoptimized transforms. Check higher-order and cross-layer interactions when predictions fail. Additional compression mechanisms include multiplicative MAC savings (mathematical), conditional redundancy, functional substitution and depth substitution (hypotheses).

## Joint architecture optimization methodology

1. Collect individual sensitivity maps per layer/parameter, using deterministic references, structured pretrained reuse and cheap no-training functional interventions. Start TKE-2a at d=1024 with activation, weight and functional output contribution-based FFN selection; measure individual and repeated FFN compression.
2. Sample high-priority interactions through small grids, fractional factorial designs and adaptive sampling, avoiding exhaustive Cartesian products. TKE-2b should include selected early/middle/late layers, residual–FFN combinations and direct comparisons against independent sensitivity predictions.
3. Fit separate policy/value quality surrogates with individual sensitivities plus measured pair interactions; add higher orders only when warranted. Validate out-of-sample candidate predictions, track uncertainty, and use exact shape-based MAC cost initially, then measured native latency/throughput across relevant batches and GPU shapes, memory/launch/interface costs included.
4. Generate Pareto candidates at multiple budgets with deterministic discrete optimization/beam search and, when useful, hardware-aware evolutionary search. Keep homogeneous matched-cost controls, independently optimized combinations, joint interaction-aware combinations and policy/value tradeoffs. Compare joint search directly against independently stacked choices at the same cost.
5. Qualify complete forward passes, feed prediction residuals back to the surrogate, and allocate further sampling where uncertainty or expected benefit is greatest. Freeze selection before fresh qualification. Projection oracles are cheap screens, not native cost or capacity estimates.
6. Construct genuinely narrow students, compare pretrained initialization strategies and equal-budget adaptation/distillation. Measure initial fidelity, knowledge learned per training cost and final chess quality per measured inference cost separately. New depth requires actual trainable blocks and matched training controls. Compare more nodes, more internal layers and hybrid resource allocation at equal measured time, including independent chess targets and paired games.

Leverage established methods rather than reinventing them: [HAT: Hardware-Aware Transformers for Efficient Natural Language Processing](https://arxiv.org/abs/2005.14187) (heterogeneous hardware-aware architecture search) and [Structured Pruning Learns Compact and Accurate Models (CoFi)](https://arxiv.org/abs/2204.00408) (joint coarse/fine structured pruning and distillation). These are methodological precedents, not evidence of chess-engine novelty or TKE effectiveness.

TKE-2a initial proposed cap: five minutes, no training. Each subsequent experiment needs its own authorized cumulative budget, isolated workspace, read-only qualified CUDA environment, hashed resumable evidence and direct comparisons. No production source changes or numerical mitigation in this roadmap update.

Measure legal top-1, top-3 set agreement and teacher-best-in-top-3 separately, policy TV/regret, expected-score MAE/P95/max, WDL/MLH. Distinguish teacher fidelity and actual playing strength. Test independent chess references, tactical/quiet/endgame/search positions and paired equal-time games before production acceptance. Preserve exact fixed-configuration replay; measure cross-batch differences. Every future production engine integration requires direct performance comparison against exact pre-integration main. For this research-only foundation, compare rebuilt native binaries against sealed research binaries, and prove production source/build graph unchanged.

Accept residual numerical errors and revisit only if subsequent actual research requires it. Approximately 51m03s charged preparation/execution through I (historical checkpoint; excludes analysis/packaging); cumulative TKE through TKE-1c approximately 1h 4m 23s; no training; do not spend CG-NNUE's original 12.5-hour allocation.
