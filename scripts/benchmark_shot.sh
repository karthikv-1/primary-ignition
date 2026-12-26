#!/usr/bin/env bash
# Benchmarks 24 full-res 1920x804 frames on Shot 07 or Shot 09 and estimates Stage 2 total render time.
# Usage: bash scripts/benchmark_shot.sh [07|09] [--frames N] [--workers W]
set -euo pipefail

PI_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=scripts/env.sh
source "$PI_ROOT/scripts/env.sh"

SHOT="07"
NUM_FRAMES=24
WORKERS=1
W=1920
H=804
TOTAL_FILM_FRAMES=3360

while [[ $# -gt 0 ]]; do
  case "$1" in
    07|shot_07|pi_shot_07) SHOT="07"; shift ;;
    09|shot_09|pi_shot_09) SHOT="09"; shift ;;
    --shot) SHOT="${2#shot_}"; SHOT="${SHOT#pi_}"; shift 2 ;;
    --frames) NUM_FRAMES="$2"; shift 2 ;;
    --workers) WORKERS="$2"; shift 2 ;;
    -h|--help)
      echo "Usage: $0 [07|09] [--frames N] [--workers W]"
      exit 0
      ;;
    *) echo "benchmark_shot.sh: unknown arg: $1" >&2; exit 2 ;;
  esac
done

case "$SHOT" in
  07) BIN_NAME="pi_shot_07"; START_F=2148 ;;
  09) BIN_NAME="pi_shot_09"; START_F=2724 ;;
  *) echo "benchmark_shot.sh: supported shots are 07 or 09 (got '$SHOT')" >&2; exit 2 ;;
esac

BIN_PATH=""
for cand in "$PI_ROOT/target/bin/$BIN_NAME" "$PI_ROOT/target/bin/${BIN_NAME#pi_}"; do
  if [[ -x "$cand" ]]; then
    BIN_PATH="$cand"
    break
  fi
done
if [[ -z "$BIN_PATH" ]]; then
  echo "benchmark_shot.sh: ERROR missing binary $BIN_NAME" >&2
  exit 1
fi

END_F=$((START_F + NUM_FRAMES))
OUT_DIR="$PI_ROOT/target/bench_shot_${SHOT}"
rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR"

NPROC="$(nproc)"
echo "benchmark_shot.sh: benchmarking shot_${SHOT} f${START_F}..f$((END_F - 1)) (${NUM_FRAMES} frames @ ${W}x${H}, workers=${WORKERS}, host_cpus=${NPROC})..."

T0_NS="$(date +%s%N)"
if [[ "$WORKERS" -le 1 ]]; then
  "$BIN_PATH" --start "$START_F" --end "$END_F" --step 1 --w "$W" --h "$H" --out-dir "$OUT_DIR"
else
  TASK_FILE="$(mktemp)"
  trap 'rm -f "$TASK_FILE"' EXIT
  for ((f=START_F; f<END_F; f++)); do
    echo "$BIN_PATH $f $((f + 1)) $W $H $OUT_DIR" >> "$TASK_FILE"
  done
  xargs -a "$TASK_FILE" -P "$WORKERS" -n 6 bash -c '
    "$1" --start "$2" --end "$3" --step 1 --w "$4" --h "$5" --out-dir "$6"
  ' _
fi
T1_NS="$(date +%s%N)"

COUNT="$(find "$OUT_DIR" -maxdepth 1 -name 'frame_*.png' -size +0c | wc -l)"
if [[ "$COUNT" -ne "$NUM_FRAMES" ]]; then
  echo "benchmark_shot.sh: ERROR expected $NUM_FRAMES frames, got $COUNT" >&2
  exit 1
fi

python3 - "$SHOT" "$START_F" "$END_F" "$NUM_FRAMES" "$WORKERS" "$NPROC" "$T0_NS" "$T1_NS" "$TOTAL_FILM_FRAMES" <<'PYEOF'
import sys
shot, f0, f1, n, workers, nproc, t0, t1, total = sys.argv[1:]
n = int(n); workers = int(workers); nproc = int(nproc); total = int(total)
wall_s = (int(t1) - int(t0)) / 1e9
per_frame = wall_s / n
est_this_s = per_frame * total
est_1w_s = est_this_s * workers
est_par_s = est_1w_s / max(nproc, 1)

def fmt(sec):
    h = int(sec // 3600)
    m = int((sec % 3600) // 60)
    s = sec % 60
    return f"{h}h {m:02d}m {s:04.1f}s"

print(f"--- Primary Ignition Stage 2 Benchmark Report (Shot {shot}) ---")
print(f"Frames:                 f{f0}..f{int(f1)-1} ({n} frames @ 1920x804)")
print(f"Workers used:           {workers} (host CPUs: {nproc})")
print(f"Total wall time:        {wall_s:.2f} s")
print(f"Per-frame wall time:    {per_frame:.3f} s/frame ({1.0/per_frame:.2f} fps)")
print(f"Est. 3,360f ({workers}w):       {fmt(est_this_s)} ({est_this_s:.0f} s)")
print(f"Est. 3,360f (1w):       {fmt(est_1w_s)} ({est_1w_s:.0f} s)")
print(f"Est. 3,360f ({nproc}w ideal): {fmt(est_par_s)} ({est_par_s:.0f} s)")
PYEOF
