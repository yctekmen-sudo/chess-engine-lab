# TKE research foundation (opt-in only)

See [roadmap](../../docs/tke-architecture-roadmap.md) and [numerical architecture](../../docs/tke-numerical-architecture.md). This directory has no relationship to default CMake, controller, GUI, WASM or production CI. No build/install runs by default. No model, corpus, external dependencies, binary, raw evidence or exported tensors are stored here.

## Source and execution

- `native/`: exact H2/Stage I native sources (FP32 reference, All16, layerprobe16). Do not refactor before preserving parity. `configs/source-sha256.json` pins the historical source files.
- `configs/`: sealed source, model, toolchain, artifact and policy fingerprints. `qualification.json` references local-only data and executable hashes, not committed artifacts. Evidence index covers available later archives; older research evidence is retained in original continuity bundles.
- `experiments/qualification/`: original Stage I protocol source, unchanged. It requires its historical `prior/` input metadata and CUDA-0 evidence ZIP, and expects a specific local workspace. Do not run these historical launchers in place; materialize the original protocol outside the checkout if needed (see below).
- `experiments/h2-source-history/`: generated-source ancestry (historical `mixed_kernel.inc` has only a trailing blank line removed for Git whitespace hygiene; original SHA-256 `d186f4a199c25b154890803a34b49327e5b836eaeaf85c95834c5323544fc0fd`, normalized SHA-256 `bf186ae4c7f8c5026a2edc44adad0f1063e4a77e9af81694cf627db0f62f0dcf`). Generators historically expected a flat protocol directory (original source and includes adjacent); reconstruct from original H2 archive rather than running from this folder.
- `tools/historical-export/`: original TKE exporter, numerical encoder and its historical IART adapter helper dependency. The helper is preserved for reproducibility only, not an instruction to rerun IART or change CG-NNUE. Restore `positions.json` from the original diagnostic root histories, e.g. Stage I archive `protocol/prior/original-positions.json`. Export requires a fresh local work directory with `evidence/`, the pinned teacher and adapter; invoke `prepare.py WORK WEIGHTS` with the qualified Python. Never overwrite the accepted private export. Revalidate all hashes and weight parity before reuse.
- `validation/`: standalone foundation rebuild and parity validation; see the integration instructions.

Qualified paths (WSL defaults): `~/celab-tke-cuda0-v1/{cuda-12.9.1,cutlass-4.2.1}`, `~/celab-tke0a2b-v1/local`, `~/celab-tke0a2e2i-v1/{build,inputs/s0}`, `~/celab-iart0b-v1/.venv`. These are existing, read-only dependencies. See original qualification record for exact compiler, adapter, package and hardware fingerprints. No package installation/download in validation. Teacher weights: https://storage.lczero.org/files/networks-contrib/big-transformers/BT4-1024x15x32h-swa-6147500.pb.gz (verify hash before use; downloading not part of integration). Keep toolchain/teacher caches separate from source.

To reconstruct original Stage I protocol from its retained ZIP, run `python3 tools/restore_protocol.py /path/TKE0a2e2i-v1-evidence.zip /new/outside-repo/directory`. It verifies the archive hash and all manifest entries before writing a fresh protocol directory. This is archival restoration, not permission to rerun Stage I or reset its budget. Use the qualified existing native inputs for foundation validation. Future experiments should use new workspaces, resume hashed checkpoints with cumulative independent caps, preserve original evidence, and report direct matched quality and performance.

## External provenance and licensing

Source-only private research review, 2026-12-08 UTC. CUDA Toolkit 12.9.1 is governed by the [versioned NVIDIA SDK terms](https://docs.nvidia.com/cuda/archive/12.9.1/eula/index.html); CUTLASS 4.2.1 [LICENSE.txt](https://github.com/NVIDIA/cutlass/blob/v4.2.1/LICENSE.txt) identifies the C++ code as BSD-3-Clause (CuTeDSL has separate terms and is not used here). No toolkit, headers, or compiled libraries are bundled. PyTorch, NumPy, python-chess and other packages remain external to this repository.

The exact [ChessformerLens pinned LICENSE](https://github.com/chessformer-lens/chessformer_lens/blob/077c970a9481a33407232be48d52dc7cf6a919fc/LICENSE), Git blob `714c8015448f80a32cae32d327c5e422ac89800b`, is MIT, copyright 2026 David Litman. Its third-party notices distinguish chess artwork, ported searchless-chess Apache-2.0 code, GPL/AGPL dependencies and separately licensed model weights. TKE uses the pinned adapter externally; the native source reconstructs the BT4 computational graph and the export helper references adapter APIs. No upstream adapter, artwork, corpus or model files are intentionally vendored. The notice below is retained conservatively because the graph implementation was developed against that adapter. This is not a new license for CELab original code or a full independent derivation audit.

BT4 is available from the [official Leela network list](https://lczero.org/play/networks/bestnets/) and [official Hugging Face repository](https://huggingface.co/LeelaChessZero/BT4), which has no model card establishing a redistribution grant. The exact BT4 weight license remains unresolved; public availability is not permission to redistribute. Do not distribute model weights, derived tensors, corpora, CUDA/CUTLASS artifacts or combined binaries under this research checkpoint. Any future distribution of these artifacts, upstream-dependent bundles or public release requires separate provenance and license review. No license is assigned to CELab original code. Private source-only integration is recommended; this is not legal clearance for other distribution.

### ChessformerLens MIT notice (upstream source only)

```text
MIT License

Copyright (c) 2026 David Litman

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```
