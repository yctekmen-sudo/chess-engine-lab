# Third-party license inventory

No license is assigned to this project's original code.

| Component | Revision | License | Bundled files / notices |
| --- | --- | --- | --- |
| [Disservin/chess-library](https://github.com/Disservin/chess-library) | 53e6a841dcda7059a2af363d85f785ef1817304a | MIT | third_party/chess-library/chess.hpp and LICENSE, both unmodified; retain copyright and permission notice with distributions. |

Pin provenance and checksums: [dependency record](third_party/chess-library/README.md).
The header is used privately by the replaceable adapter. No dependency is
downloaded during configure, build or runtime.

Compiler, CMake, Ninja, Emscripten/SDK and Node.js are external development tools
with their own licenses; none is vendored here. Record distributed runtime or
toolchain artifacts and their obligations when packaging is introduced.

## M2 evaluation utilities

- nlohmann/json v3.11.3, MIT: `third_party/nlohmann/LICENSE.MIT`.
  Provenance/checksum: `third_party/nlohmann/README.md`.
- PicoSHA2 commit `27fcf6979298949e8a462e16d09a0351c18fcaf2`, MIT:
  `third_party/picosha2/LICENSE`. Provenance/checksum:
  `third_party/picosha2/README.md`.

Both are vendored and require no build-time network access.

## M6 controller dependencies

Exact resolutions and registry integrity hashes are in `controller/package-lock.json`.

| Package | Version | License | Use |
| --- | --- | --- | --- |
| chess.js | 1.4.0 | BSD-2-Clause | Runtime legal move/board adapter; notice copied to `controller/CHESS_JS_LICENSE`. |
| TypeScript | 5.9.3 | Apache-2.0 | Build/typecheck/lint development tool; package LICENSE.txt. |
| @types/node | 24.10.0 | MIT | Development declarations; package LICENSE. |
| undici-types | 7.16.0 | MIT | Transitive development declarations; package LICENSE. |

Runtime is Node.js 24 (Node distribution license applies separately).
M6 adds no license grant to original repository source. Keep dependency notices
when distributing dependencies or generated controller bundles. There is no
runtime download or network service requirement after `npm ci` and native build.

## M7 GUI and local transport

Exact versions and integrity hashes are locked in `gui/package-lock.json` and
`controller/package-lock.json`. Runtime notice texts (including react-chessboard)
are retained in `gui/public/THIRD_PARTY_NOTICES.txt`, copied by Vite into the
served build; ws 8.18.3 (MIT) is retained in `controller/WS_LICENSE`.

| Browser runtime package | Locked version | License |
| --- | --- | --- |
| react | 19.2.0 | MIT |
| react-dom | 19.2.0 | MIT |
| scheduler | 0.27.0 | MIT |
| react-chessboard | 5.12.1 | MIT |
| @dnd-kit/core | 6.3.1 | MIT |
| @dnd-kit/modifiers | 9.0.0 | MIT |
| @dnd-kit/utilities | 3.2.2 | MIT |
| @dnd-kit/accessibility | 3.1.1 | MIT |
| tslib | 2.8.1 | 0BSD |

Build/test tools: Vite 7.3.7 and Vitest 4.0.18 (MIT), React Testing Library
16.3.0 and jest-dom 6.9.1 (MIT), jsdom 27.0.1 (MIT), Playwright 1.64.1
(Apache-2.0), TypeScript 5.9.3 (Apache-2.0), React/DOM declarations 19.2.0
(MIT), Node declarations 24.10.0 (MIT), ws declarations 8.18.1 (MIT). Their
transitive versions/licenses are recorded by the lockfiles and their installed
package notices; preserve these when redistributing development dependencies.
Browser binaries are external test tools under their distribution licenses.
No original source license is added by M7.

## E1-C1 piece-square table provenance

- Source: Tomasz Michniewski, [Simplified Evaluation Function](https://chessprogramming.org/Simplified_Evaluation_Function), Chess Programming Wiki (originally posted to progszach).
- Retained data: seven 64-entry numerical tables, unchanged in value and order, isolated in `engine/src/evaluation/material_pst_tables.hpp`. CELab's material weights, phase interpolation and evaluation code are separate original implementation work.
- The wiki states [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/); [legal code](https://creativecommons.org/licenses/by-sa/3.0/legalcode). The original author's grant has not been independently established, nor has the copyrightability of these functional numerical parameters been determined. No public-domain claim or new license grant over CELab original code is made.
- Retained for private development with attribution. Before public distribution of source or binaries containing the tables, resolve original-author reuse rights and applicable attribution/ShareAlike obligations; replace and revalidate the tables if needed. This notice does not itself establish permission.

## Optional E3 NNUE A

[NNUE Probe](https://github.com/dshawul/nnue-probe/tree/edcd97e998b0299f952786c68fe37f04a7ed7f0d) is GPL-3.0. The explicit local builder fetches its pinned source and the separately pinned Stockfish HalfKP network `nn-04cf2b4ed1da.nnue`; it retains upstream source, license and patch locally. No upstream source, network or resulting binary is vendored or distributed by CELab. Resolve applicable license and network redistribution obligations before distributing combined binaries or weights. See [build recipe](evaluators/nnue-a/README.md). No license is assigned to other CELab original source.

## Optional TKE research foundation

Native CUDA 12.9.1 and CUTLASS 4.2.1 (C++ headers, BSD-3-Clause) are external opt-in research dependencies; no CUDA/CUTLASS source, library or binary is vendored. Pinned ChessformerLens (MIT, exact pinned LICENSE reviewed; separate third-party notices), PyTorch, NumPy, python-chess and BT4 weights remain external and local-only. BT4 redistribution rights are not established. See [TKE provenance and licensing](research/tke/README.md#external-provenance-and-licensing) for pins, source references, and source-only review and remaining distribution restrictions. No license is assigned to CELab original code; no grant to redistribute model weights, corpora, derived tensors or combined binaries is asserted.
