# NNUE A — accepted E3 research evaluator

**IE4 qualified local integration candidate:** `build.py --certify-engine` opts into a separate native engine bound to the SHA-256 of the newly built module. Without this option, the ordinary public ABI remains available. See [IE4 consolidation](../../docs/ie4-incremental-nnue.md). The original E3 description below is historical. For optional COMP1 builds with mixed MAT/H-PST and NNUE training, see the [NNUE-aware PGO recipe](../../docs/ie4-incremental-nnue.md#optional-comp1-build-with-nnue-aware-pgo).

This native optional evaluator is the exact E3.3 A adapter, with unmodified NNUE evaluation and the existing generic external-evaluator search path. `org.chesslab.experimental.e3.nnueprobe`, 1.0.0, ABI v2, configuration `{}`. Its friendly profile name is **NNUE A**. The module returns White-perspective integer centipawns from the frozen HalfKP network. It uses SEE ordering in QS but neither SEE nor delta pruning; normal quiescence remains enabled. No experimental pruning switches are installed. Material remains the default and computational reference; C1 remains the native positional control. No incremental NNUE, WASM/mobile support, or public redistribution is claimed.

## Build on the machine where it will run

Native x86-64 with AVX2, Windows MSVC x64 or WSL Linux GCC, Git, Python 3.11+, CMake/Ninja. On Windows, the optional builder initializes an installed VS x64 toolchain if necessary. From the CELab repository root, with the regular native build prerequisites active:

```powershell
cmake --preset native-release
cmake --build --preset native-release --target chess_lab_uci
python evaluators/nnue-a/build.py --out build/nnue-a
```

Linux: use `python3` instead of `python`. Use a new output directory for every rebuild. `--engine` selects a different existing native executable, `--network-file` supplies an existing copy of the exact network instead of downloading. No network access occurs during ordinary CELab CMake builds. The builder checks upstream commit, full SHA-256/length of the network, runs the six-position ABI/FEN oracle and creates `profile.json` (including the actual executable, library and network digests). The adapter embeds the absolute network location: do not move or replace this directory, or edit the network in place. Rebuild and re-register when relocating or changing artifacts. Keep the network immutable while using the evaluator. The existing controller pins the executable and module, not the separately embedded network; registration checks all three. Before a research run, re-verify the network hash against the profile. No `CELAB_E32_POLICY` selector is recognized by the integrated search.

## Select and register

Native UCI accepts the absolute evaluator library path as its single argument, as with C1. The generated `profile.json` records the actual absolute argv. In the GUI Engines panel, use the friendly name NNUE A, `config.path`, `config.args`, `config.options`, and Trusted Chess Lab executable; explicitly confirm trust. Alternatively, build the controller and register in a **closed** workspace via its existing API:

```powershell
npm.cmd --prefix controller ci --ignore-scripts
npm.cmd --prefix controller run build
node evaluators/nnue-a/register.mjs build/nnue-a/profile.json C:/path/to/closed/workspace --trust
```

Use `npm` on Linux. Registration does not change any engine default or live process. Opening an existing closed workspace follows normal CELab recovery (revision advances and interrupted work is paused). Back up existing workspace state first. A duplicate identical profile is reused; a conflicting label is rejected rather than overwritten. Registration validates the artifact hashes before opening the workspace. The workspace lock is respected; never take it over while running the GUI. Registration in an actual workspace is an explicit action; the integration runner only registers in an isolated test workspace.

## Pinned dependencies / licensing

- [NNUE Probe](https://github.com/dshawul/nnue-probe/tree/edcd97e998b0299f952786c68fe37f04a7ed7f0d), GPL-3.0; local clone retains upstream license/source and patch. The local patch checks mapping failure, exposes initialization and accumulator refresh/update bridges, and restricts upstream visibility for the private module protocol. The evaluation algorithm is unchanged.
- [Stockfish network collection](https://github.com/official-stockfish/networks), `nn-04cf2b4ed1da.nnue`, 21,022,697 bytes, SHA-256 `04cf2b4ed1da5af054bbba92d559b43d41be8fdbc174b63a4bdaaec140a465c2`. This local research build fetches it separately and does not grant redistribution rights.
- No upstream code, compiled module or weights are committed or included in the integration package. Do not distribute the resulting combined module or weights without resolving applicable GPL and network rights/obligations. CELab's existing original-source licensing is unchanged.
