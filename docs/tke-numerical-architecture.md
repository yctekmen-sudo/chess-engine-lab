# TKE-0a — Qualified numerical architecture

QKAll16 (`qkall`) accepted as research baseline; QKVAll16 (`qkvall`) qualified alternative; All16 (`all`) historical comparison. No production changes. [Source](../research/tke/native), [policy](../research/tke/configs/policy.json), [qualification fingerprints](../research/tke/configs/qualification.json), [evidence index](../research/tke/configs/evidence-index.json). Original archives remain local-only. Foundation rebuild qualification is distinct from historical acceptance.

BT4 `BT4-1024x15x32h-swa-6147500.pb.gz` SHA256 `66e6c1b5308c34230801dc171df580d7a66ec916dc2211246a485ef8e545c67e`, 64 tokens, 15 blocks, width 1024, FFN 1536, 32 heads x 32 channels. ChessformerLens `077c970a9481a33407232be48d52dc7cf6a919fc`. RTX 4060 SM89, CUDA 12.9.1 (nvcc V12.9.86), CUTLASS 4.2.1 `f3fde58372d33e9a5650ba7b80fc48b3b49d40c8`. Native E4M3 matrix operands/weights, uninterrupted FP16 Tensor Core accumulators, FP16 post-bias Q/K in every block, E4M3 V/AV; FP32 CUDA-core QK/softmax/AV reduction. Selective E5M2 GAB coefficient second raw boundary all blocks and FFN contraction raw boundary layers 9–11. Deferred rounding through activation/normalization as implemented. No dynamic scaling, segmented accumulation, standalone conversion passes or training. Retain original SIMT diagnostic paths without making them default.

| Investigation | Finding |
| --- | --- |
| Uniform FP8 | Diagnostic policy TV 17.94%. |
| Selective E5M2 | 9.131%; address range. |
| Deferred rounding (All16) | 5.851%; preserve FP8 computation. |
| FP32 accumulator | Little benefit; retain FP16. |
| FP32 embedding/heads | Modest benefit; defer. |
| FP32 final block | Attention accounts for most of the benefit; FFN little. |
| Attention components | QKV dominates; GAB/AV/O alone small. |
| QKV factorial | Same final-block input: pre-round FP8-vs-FP32 relative L2 0.147%, E4M3 output rounding 2.799%. Specific to sampled QKV. |
| FP16 Q/K | Direct FP16 rounding about 0.0205%; recovers almost all final-block wide QKV improvement. |
| Layer sweep | Late layers dominate policy gain; all-layer Q/K TV 4.189%, value MAE 0.718 pp on 512 diagnostic positions. |
| Stage I | Generalizes; QKAll16 accepted. |

## Stage I independent qualification

2,048 unique positions, 1,024 parent/child pairs, 728 roots; no diagnostic endpoint/root overlap, same pinned collection, game-disjointness not guaranteed. B1/B8 full corpus, B32/B64 matched 256 positions. Native FP32 parity, exact fixed-configuration replay, All16/Rebuild16 prediction equality. 80 configurations, 23,040 evaluations before replay, 400 timing observations, 3,840 sampled attention checks. Manifest 564 entries; 31 protocol entries; 3 binaries, 521 private export hashes. Each FP8 binary has 336 intended static PTX/SASS FP16 accumulation instructions. Full tensors, binaries, and weights local-only. Historical raw predictions and timings independently checked; not all full tensor computations independently repeated.

| B8 metric | All16 | QKAll16 | QKVAll16 |
| --- | ---: | ---: | ---: |
| Top-1 agreement | 93.51% | 95.51% | 95.41% |
| Top-3 set agreement | 71.73% | 75.78% | 77.44% |
| Teacher best in top 3 | 99.71% | 99.85% | 100% |
| Policy TV | 5.084% | 3.447% | 3.350% |
| Teacher regret (pp) | 0.384 | 0.163 | 0.165 |
| Value MAE (pp) | 1.000 | 0.613 | 0.604 |
| Value P95 (pp) | 4.716 | 3.059 | 3.071 |
| Max value error (pp) | 36.876 | 16.135 | 19.147 |

Root-cluster 10,000-resample bootstrap: QKAll16 minus All16 TV −1.637 pp (95% interval −1.795 to −1.485), value MAE −0.387 pp (−0.470 to −0.306). Additional V widening yields modest top-3 gain but other principal improvements inconclusive; retain alternative.

| Batch | Native FP32 ms | All16 ms | QKAll16 ms | QKVAll16 ms |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 14.788 | 4.120 | 4.159 | 4.119 |
| 8 | 34.412 | 16.583 | 15.949 | 15.751 |
| 32 | 113.318 | 61.508 | 58.513 | 58.529 |
| 64 | 225.292 | 119.994 | 116.770 | 117.053 |

Larger-batch timings favorable in all four shards; B1 variable. FP32 reference is SIMT, not optimized FP16 tensor. Additional scratch 128 KiB/resident position (8 MiB B64). Continuous GPU isolation not established. B1/B8 QKAll16 policy TV difference 3.811%, value MAE difference 0.612 pp, max 23.279 pp. Fixed configuration deterministic; cross-batch discrepancy real. Advisory top-1 ≥95% and regret ≤0.5 pp met; top-3 ≥90%, TV ≤3%, value MAE ≤0.5 pp, P95 ≤2 pp not met. These are advisory; no claim of chess strength equivalence. Numerical mitigation closed by user approval; revisit only on actual evidence.

## Foundation integration validation (accepted, 2026-12-08 UTC)

Local-only evidence `TKE-foundation-v1-evidence.zip`, SHA-256 `be6c60b3c722827dfffb9f94ceccb87a24b8dceb3e1b3c0829ebd429eb4bb7f6`. Exact base `8727e29bf98ff41ee5acbe015c7c9407e0fe9053`. 179 evidence entries, 58 protocol files, 52 changed files, 3 fresh CUDA builds, 32 configurations, 9,216 positions evaluated before replay, 96 historical prediction hashes and 140 trace hashes matched, deterministic replay passed as recorded. All three SASS files byte-identical to Stage I, each FP8 executable has 336 intended instructions. PTX differences limited to internal compiler symbol identifiers. Production sources/build/CI unchanged. No Full CI, commit, push or merge performed.

| Mode | Batch | Qualified GPU ms | Rebuild GPU ms | Latency change |
| --- | ---: | ---: | ---: | ---: |
| fp32 | 1 | 15.607 | 16.838 | +7.89% |
| fp32 | 8 | 36.378 | 36.060 | -0.87% |
| fp32 | 32 | 117.868 | 116.462 | -1.19% |
| fp32 | 64 | 224.941 | 224.781 | -0.07% |
| all16 | 1 | 4.221 | 3.907 | -7.44% |
| all16 | 8 | 19.367 | 19.533 | +0.86% |
| all16 | 32 | 61.387 | 61.285 | -0.17% |
| all16 | 64 | 119.778 | 120.270 | +0.41% |
| qkall16 | 1 | 4.180 | 5.137 | +22.89% |
| qkall16 | 8 | 18.178 | 16.533 | -9.05% |
| qkall16 | 32 | 58.424 | 58.541 | +0.20% |
| qkall16 | 64 | 117.308 | 117.240 | -0.06% |
| qkvall16 | 1 | 4.664 | 4.894 | +4.93% |
| qkvall16 | 8 | 17.442 | 17.479 | +0.21% |
| qkvall16 | 32 | 58.462 | 59.766 | +2.23% |
| qkvall16 | 64 | 116.769 | 116.785 | +0.01% |

QKAll16 B1 slowdown (+22.89%) persisted across samples; identical SASS and preserved predictions do not establish host/runtime performance equivalence. Other B1 modes varied in both directions; shutdown GPU utilization was 100%, continuous isolation unverified. Accepted for research source preservation with this limitation, not proof of B1 neutrality. B32/B64 QKAll16 essentially unchanged. New raw predictions remain local; archived hashes were checked against Stage I. Preparation 38.59 s, execution 144.66 s. No further GPU benchmarking required for this accepted research-only checkpoint.
