# Evaluator catalog

These are the canonical **human-facing evaluator family names**. They are not replacements for the versioned evaluator module identities, artifact hashes, configuration, or experiment IDs. Existing UCI/plugin selectors, workspace profile names and historical evidence retain their meaning. A user can label a new workspace engine profile with the canonical name; existing profiles are not migrated automatically.

| Name | Architecture | Implementation / status |
|---|---|---|
| **MAT** | Material-only | `org.chesslab.material` 2.0.0; packaged default; `material_evaluator` |
| **H-PST** | Handcrafted static PST | E1-C1, `org.chesslab.experimental.e1.materialpst` 1.0.0; `material_pst_evaluator` |
| **L-PST** | Learned static PST | PS5.3 `H53-n05-q10-k20`, `org.chesslab.experimental.r8strength.h53-n05-q10-k20` 1.0.0; `learned_pst_evaluator` (native integration candidate) |
| **H-CPST** | Contextual PST, handcrafted base | Reserved name for the separate contextual research; not a packaged implementation |
| **L-CPST** | Contextual PST, learned base | Reserved name for the separate contextual research; not a packaged implementation |
| **NNUE-A** | HalfKP NNUE | E3 accepted optional local recipe; `org.chesslab.experimental.e3.nnueprobe` 1.0.0; see [NNUE A recipe](../evaluators/nnue-a/README.md) |
| **CG-NNUE** | Context-gated NNUE with local spatial features | Approved research family name only; no packaged implementation, module identity or qualified policy; see [architecture roadmap](cg-nnue-architecture-roadmap.md) |

H/L in a contextual family refers to the **base tables**, not necessarily the source of its contextual coefficients. The MAT, H-PST and NNUE-A existing binary metadata and existing registrations are deliberately left unchanged in this integration; old labels are compatibility aliases. L-PST's new module display name is `L-PST`.

## Native L-PST selection

Standard native CMake builds produce `learned_pst_evaluator.dll` on Windows and `liblearned_pst_evaluator.so` on Linux (macOS uses `.dylib`). For example, after a native Release build, pass the **absolute** library path as the existing UCI process's evaluator argument, or select the library using the existing `Evaluator` option. Use `{}` for `EvaluatorConfig`, `NumericTT=true` when reproducing the qualified tournament, and label the engine profile `L-PST` in the GUI. No automatic workspace registration or default change is made. Use the packaged `chess_lab_uci` from the same source revision. The existing bundled/WASM provider choices remain unchanged; L-PST is native-only in this integration. Existing MAT/H-PST incremental fast paths are unchanged. L-PST now has an exact native incremental fast path for qualified artifacts and identity; snapshot remains the reference/fallback. See [L5R.1 validation](lpst-fastpath-validation.md). Historical integration results below retain their original snapshot-only scope.

## L-PST provenance and arithmetic

Source table: `engine/src/evaluation/learned_pst_tables.hpp` (768 frozen integer coefficients, 2 phases × 6 piece types × 64 squares, White rank 8 to rank 1, files a to h). The two separately learned bishop color classes are folded into the corresponding reachable squares of each runtime bishop table. Use `square ^ 56` for White ABI a1=0 indexing and the unmodified index for Black. Fixed material cp P=100, N=300, B=325, R=500, Q=900. Sum signed MG and EG coefficients over all pieces, then apply a single truncating signed division: `(p*mg+(24-p)*eg)/24`, with `p=min(24,N+B+2R+4Q)` counting both sides. Add material. No runtime calibration multiplication, symmetry constraint, smoothing or contextual term.

| Piece | MG multiplier | EG multiplier |
|---|---:|---:|
| Pawn | 0.5 | 4 |
| Knight | 0.25 | 2 |
| Bishop | 0.5 | 4 |
| Rook | 0.5 | 4 |
| Queen | 0.5 | 4 |
| King | 1 | 8 |

Multipliers were applied to original floating-point coefficients before rounding. R8.5d used independently trained phase tables from material-balanced Lichess positions and Stockfish 19 static PSQT labels. R8.5e/e.2 learned MG king ranks 1–2 from natural positions, ranks 3–8 from controlled artificial relocations. PS5.1 established phase scaling and PS5.3 selected the frozen knight reduction / king amplification. PS5.1 and R8.2 remain historical comparators, not additional packaged defaults. The source Stockfish binary/network, Lichess corpus and training pipeline were not added to the product; this records research provenance, not a legal determination concerning redistribution of learned coefficients. Review applicable third-party terms before redistribution.

Qualified policy: exact ABI 2 / module ID above / version 1.0.0 / `{}` selects existing SEE and delta policy 18 (inclusive SEE cutoff 0 cp, delta margin 0 cp). Unknown identities/configurations fail open. No other policy changes. Do not grant the same policy to future contextual/NNUE modules based on family name alone.

## Qualification results (PS6, independent curated openings)

64 unused opening pairs per match, 128 games per budget. The same openings recur across budgets; these are not independent samples across budgets. Equal-time 100 ms/move was the predefined primary metric.

| Challenger / opponent | Depth 4 | 100 ms |
|---|---:|---:|
| L-PST / H-PST | 61 W / 14 D / 53 L (53.13%) | 62 W / 22 D / 44 L (57.03%, descriptive +49 Elo) |
| PS5.1 / H-PST | 69 W / 8 D / 51 L (57.03%) | 51 W / 21 D / 56 L (48.05%) |
| L-PST / PS5.1 | 42 W / 23 D / 62 L / 1 unresolved (41.80–42.58%) | 58 W / 23 D / 47 L (54.30%) |

Primary opening-pair approximate 95% interval: 47.49–66.57%. It crosses parity; statistically confirmed superiority was **not** established. Accepted for integration as a selectable research evaluator, not a change of default. PS5.3 development and PS6 were executed against historical base `00b349c56b258a9778a3685fc24a9e23aa6550a6`, with isolated policy registry and historical tournament controller mate-distance repair. This integration does not include that separate repair or any experimental selective-search stack. Exact integration baseline is `9e1d60c6ab803034097bcc62d8a3f59625e3ad85`. Integration validation and publication must be recorded separately.

Frozen header SHA-256: `f4a1cec5f1c8bb84000d17554eb3ddf3fda761640bf00fdeba9cb84200961392`; integer table JSON SHA-256: `aadd8e75102f4ccd39d6fc65b5fb5c45f17ecd69c3981deb95eaaf3e7da5e5a6`. Historical PS5.3 plugin SHA-256 `636cc19fa4e3c98422702f20a2aeab23f46a221e3e6ee24c5eaa5adbc512d568`; newly compiled artifacts have their own hashes. Evidence archive fingerprints:

| Archive | SHA-256 |
|---|---|
| `CELab-PST-PS5.3-depth-4-evidence-20261201T173427Z.zip` | `9bcf14e091cd2283412f7d52955f0b4d9ac6c02efe93dfbe4ec552981bbb45fb` |
| `CELab-PST-PS5.3-movetime-100-evidence-20261201T191516Z.zip` | `9f93dd403e28075fa551b72dd28a4c72da2d45634e8d105d1786fced68f8491b` |
| `CELab-PST-PS6-depth-4-evidence-20261202T030613Z.zip` | `0f251e5056a34843cf798848026b335500b6060d00a9e2876abda1de2552cc25` |
| `CELab-PST-PS6-movetime-100-evidence-20261202T011420Z.zip` | `827f47697285f70fc7219f721946a3deb9073e56f118ac8790d45914be457da9` |

## Integration validation (2026-12-02 UTC)

User accepted the isolated integration candidate and authorized local commit preparation and committed-revision Full CI. This checkpoint is **not** a Full CI pass or publication approval. Exact pre-integration main: `9e1d60c6ab803034097bcc62d8a3f59625e3ad85`. Windows and WSL Release builds and focused CTest passed (1 baseline and 2 candidate suites per platform). All 66 evidence hashes, 286 baseline and 291 candidate source fingerprints, 288 paired exact-main observations, 360 cross-platform deterministic observations, 3,720 ABI checks and 6 archived PS5.3 reproductions passed. The two validated patches are byte-identical. No score, PV, best-move, node or exported evaluator/TT metric drift in exact-main comparisons.

Aggregate NPS (sum of nodes / sum of median wall times, 24 configurations per evaluator, 3 repetitions; 6 positions, depths 5/6, numeric and hint-only TT):

| Platform | Evaluator | Exact main NPS | Candidate NPS | Change |
|---|---|---:|---:|---:|
| Windows | MAT | 1,837,817 | 1,810,630 | -1.48% |
| Windows | H-PST | 1,831,452 | 1,835,835 | +0.24% |
| Windows | L-PST | n/a | 1,593,604 | n/a |
| WSL | MAT | 1,919,148 | 1,943,552 | +1.27% |
| WSL | H-PST | 1,932,835 | 1,925,143 | -0.40% |
| WSL | L-PST | n/a | 1,665,419 | n/a |

The existing evaluators have no observed material systematic throughput regression. L-PST is approximately 13% slower in NPS than H-PST on these workloads; different search trees and snapshot versus incremental evaluation prevent attributing that difference solely to evaluation overhead. NNUE-A was not benchmarked. Windows rebuilt MAT/H-PST plugin hashes differ despite unchanged source and deterministic output; WSL hashes match. L-PST remains native-only, opt-in, with no incremental path. MAT remains the default. No controller mate-distance repair, contextual evaluator, or selective-search change is included.

Reviewed evidence (local-only archives; not committed):

| Archive | SHA-256 |
|---|---|
| `CELab-LPST-integration-windows-20261202T041108Z-e4527325-pass.zip` | `b9f6f6961efdfcc03a48e270e77e0eba7aeb4b6be034798192403e87e3ee6004` |
| `CELab-LPST-integration-linux-20261202T041206Z-ee17bbf9-pass.zip` | `dab6c74bfcdb454e55be8818292b94cb74ca3f6d374da6194b23b730ace9f82c` |

Validated patch SHA-256: `8c5abbd87007e2e7bc7d93fa8e2685fc1d958181119dd96b367d720d561cad32`. Commit preparation updates documentation only relative to the validated candidate. Committed Full CI and reference review, if required, are pending. Publication and merge require separate explicit approval.
