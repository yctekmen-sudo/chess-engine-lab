#!/usr/bin/env bash
set -euo pipefail
KIT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
WORK="$HOME/celab-tke0a2e2i-v1"
TOOL="$HOME/celab-tke-cuda0-v1"
QUAL=${IART0B_V1_WORK:-$HOME/celab-iart0b-v1}
[[ ! -L "$WORK" && -d "$TOOL" && -d "$QUAL" ]] || { echo 'Missing qualification or symlinked work directory'; exit 2; }
w=$(realpath -m "$WORK"); for source in "$TOOL" "$QUAL"; do o=$(realpath -m "$source"); [[ "$w" != "$o" && "$w" != "$o/"* && "$o" != "$w/"* ]] || exit 2; done
(cd "$KIT"; sha256sum -c fingerprints.sha256)
PRIOR="$HOME/celab-tke0a2e2h2-v1"
PRIVATE="$HOME/celab-tke0a2b-v1"
[[ ! -L "$PRIVATE" && -d "$PRIVATE/local" && -f "$PRIVATE/run.lock" ]] || exit 2
exec 7<"$PRIVATE/run.lock"; flock -s -n 7 || { echo "Private export workspace is active"; exit 2; }
[[ -d "$PRIOR/build" && ! -L "$PRIOR" && -f "$PRIOR/run.lock" ]] || { echo "Missing prior qualified workspace"; exit 2; }
exec 8<"$PRIOR/run.lock"; flock -s -n 8 || { echo "Prior experiment is active"; exit 2; }
for source in "$PRIOR" "$PRIVATE"; do o=$(realpath -m "$source"); [[ "$w" != "$o" && "$w" != "$o/"* && "$o" != "$w/"* ]] || exit 2; done
mkdir -p "$WORK"
exec 9>"$WORK/run.lock"; flock -n 9 || { echo 'TKE-0a2e2i already running'; exit 2; }
export PYTHONDONTWRITEBYTECODE=1 PIP_DISABLE_PIP_VERSION_CHECK=1
unset CUDA_HOME CUDA_PATH LD_LIBRARY_PATH PYTHONPATH CPATH CPLUS_INCLUDE_PATH LIBRARY_PATH NVCC_PREPEND_FLAGS NVCC_APPEND_FLAGS
export OPENBLAS_NUM_THREADS=2 OMP_NUM_THREADS=2 MKL_NUM_THREADS=2 CUBLAS_WORKSPACE_CONFIG=:4096:8 CHESSFORMER_NO_DOWNLOAD=1
if pgrep -af '[p]ython.*(iart0b\.py|iart0c\.py|iart1\.py|iart2[^ /]*\.py|iartn[^ /]*\.py|cg[-_]?nnue[^ /]*\.py|cg0[^ /]*\.py)'; then echo "IART activity detected; do not interrupt it"; exit 2; fi
if pgrep -afi '[p]ython.*(iart|cg[-_]?nnue|/cg0|tke0a)' | grep -vE 'run-wsl\.sh|pgrep'; then echo 'Possible competing research workload; inspect without interrupting it'; exit 2; fi
if pgrep -ax 'layerprobe16|halfprobe16|qkvprobe16|components16|split16|final16|heads16|embed16|defer16|defer32|mixed16|mixed32|e4a16|e4a32|fp32'; then echo 'Possible competing native inference; inspect without interrupting it'; exit 2; fi
exec python3 -u "$KIT/run.py" "$WORK" "${1:?Windows Downloads path required}" "$TOOL" "$QUAL" "${2:-resume}"
