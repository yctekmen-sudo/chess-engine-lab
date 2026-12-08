# TKE — Transformer Knowledge Efficiency

Research-only checkpoint, 2026-12-07 (America/New_York). TKE-0 and TKE-0a accepted; QKAll16 selected; TKE-1 next, not yet executed. See [numerical architecture](tke-numerical-architecture.md), [research source](../research/tke/README.md) and [AGENTS.md](../AGENTS.md). Historical research base `28ef92c55aa3e56eb29641fc203ab35453206827`; foundation candidate base `8727e29bf98ff41ee5acbe015c7c9407e0fe9053` (PR #67).

Maximize useful chess knowledge per unit of measured transformer computation. Jointly optimize residual/embedding width, FFN width, attention rank, head count and dimensions, geometric attention bias and depth. Test whether narrower layers permit useful additional depth at comparable cost. Leverage pretrained chess knowledge and established methods; prefer parameter reuse and distillation over training from scratch. Fail fast with inexpensive functional experiments before substantial training. Variance, singular-value energy, parameter count and theoretical MACs alone are insufficient.

TKE is independent of CG-NNUE (formerly IART). Separate budgets, workspaces, evidence and acceptance decisions; no concurrent heavy GPU workloads. Use qualified environment read-only, no training, commit, push, PR, merge or Full CI without explicit authorization. No production evaluator, ABI, default or search policy changes.

| Stage | Research question |
| --- | --- |
| TKE-0 | BT4 computational cost audit (complete). |
| TKE-0a | Native FP8 numerical architecture (complete). |
| TKE-1 | Shared residual-channel and embedding projection, width sensitivity. |
| TKE-2 | FFN width, channel importance and sparsity. |
| TKE-3 | Attention rank, head capacity and GAB. |
| TKE-4 | Joint resource sensitivity and measured-cost allocation. |
| TKE-5 | Actual reduced-width student, pretrained reuse and distillation. |
| TKE-6 | Reinvest savings into additional depth, matched compute/training. |
| TKE-7 | Knowledge–computation Pareto frontier. |
| TKE-8 | Further numerical/runtime optimization only if justified. |
| TKE-9 | Independent chess accuracy, search workloads, equal-time strength. |

TKE-1 initial proposal: fit shared residual PCA using embedding and all 15 block outputs; 384 fit / 128 held-out positions with pairs/root groups together where feasible; widths 768/512/384/256/128/64 vs 1024. Measure functional effects through later layers rather than reconstruction alone. Include full-width projection control and no-intervention reference. A full-width projection oracle does not establish actual deployment speed or a trained narrow network. Handle LayerNorm, bias, residual interfaces and nonlinear layers explicitly when building genuinely narrow networks. Use fresh validation/test data before final architecture selection, not the sealed Stage I holdout for tuning. Initial 30-minute proposal requires specific experiment plan; no training authorized here.

Measure legal top-1, top-3 set agreement and teacher-best-in-top-3 separately, policy TV/regret, expected-score MAE/P95/max, WDL/MLH. Distinguish teacher fidelity and actual playing strength. Test independent chess references, tactical/quiet/endgame/search positions and paired equal-time games before production acceptance. Preserve exact fixed-configuration replay; measure cross-batch differences. Every future production engine integration requires direct performance comparison against exact pre-integration main. For this research-only foundation, compare rebuilt native binaries against sealed research binaries, and prove production source/build graph unchanged.

Accept residual numerical errors and revisit only if subsequent actual research requires it. Approximately 51m03s charged preparation/execution through I (excludes analysis/packaging); no training; do not spend CG-NNUE's original 12.5-hour allocation.
