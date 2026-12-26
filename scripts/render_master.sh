#!/usr/bin/env bash
# Resumable parallel Stage 2 full-res (1920x804, optional 1920x1080 2.39:1 letterbox) renderer.
# Skips existing non-empty frames so interrupted runs resume cleanly.
# Usage: bash scripts/render_master.sh [--workers N] [--letterbox] [--shots '01 02'] [--mux] [--out PATH]
set -euo pipefail

PI_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=scripts/env.sh
source "$PI_ROOT/scripts/env.sh"

W=1920
H=804
FPS=24
WORKERS="$(nproc)"
LETTERBOX=0
MUX=0
FORCE=0
FRAMES_DIR="$PI_ROOT/target/frames_master"
AUDIO_WAV="$PI_ROOT/target/audio/master_mix.wav"
OUT_MP4="$PI_ROOT/target/primary_ignition_master.mp4"
SHOT_FILTER=""
CHUNK=8

while [[ $# -gt 0 ]]; do
  case "$1" in
    --workers) WORKERS="$2"; shift 2 ;;
    --letterbox) LETTERBOX=1; shift ;;
    --shots) SHOT_FILTER="$2"; shift 2 ;;
    --mux) MUX=1; shift ;;
    --force) FORCE=1; shift ;;
    --chunk) CHUNK="$2"; shift 2 ;;
    --frames-dir) FRAMES_DIR="$2"; shift 2 ;;
    --audio) AUDIO_WAV="$2"; shift 2 ;;
    --out) OUT_MP4="$2"; shift 2 ;;
    -h|--help)
      echo "Usage: $0 [--workers N] [--letterbox] [--shots '01 02'] [--chunk N] [--mux] [--force] [--out PATH]"
      exit 0
      ;;
    *) echo "render_master.sh: unknown arg: $1" >&2; exit 2 ;;
  esac
done

mkdir -p "$FRAMES_DIR" "$(dirname "$OUT_MP4")"

BEATS=(
  "01|pi_shot_01|0|336"
  "02|pi_shot_02|336|672"
  "03|pi_shot_03|672|1008"
  "04|pi_shot_04|1008|1392"
  "05|pi_shot_05|1392|1728"
  "06a|pi_shot_06a|1728|1872"
  "06b|pi_shot_06b|1872|2040"
  "06c|pi_shot_06c|2040|2136"
  "07|pi_shot_07|2136|2400"
  "08|pi_shot_08|2400|2712"
  "09|pi_shot_09|2712|3072"
  "10|pi_shot_10|3072|3360"
)

find_bin() {
  local name="$1"
  for cand in "$PI_ROOT/target/bin/$name" "$PI_ROOT/target/bin/${name#pi_}"; do
    if [[ -x "$cand" ]]; then
      echo "$cand"
      return 0
    fi
  done
  return 1
}

shot_selected() {
  local id="$1"
  [[ -z "$SHOT_FILTER" ]] && return 0
  for s in $SHOT_FILTER; do
    [[ "$s" == "$id" ]] && return 0
  done
  return 1
}

# Build per-frame or small-chunk task list skipping any already rendered non-empty frames.
TASK_FILE="$(mktemp)"
trap 'rm -f "$TASK_FILE"' EXIT

SKIPPED=0
QUEUED=0
for entry in "${BEATS[@]}"; do
  IFS='|' read -r id bin_name f0 f1 <<< "$entry"
  shot_selected "$id" || continue
  if ! bin_path="$(find_bin "$bin_name")"; then
    echo "render_master.sh: ERROR missing binary $bin_name (shot $id)" >&2
    exit 1
  fi

  run_start=-1
  for ((f=f0; f<f1; f++)); do
    printf -v fp "%s/frame_%04d.png" "$FRAMES_DIR" "$f"
    if [[ "$FORCE" -eq 0 && -s "$fp" ]]; then
      SKIPPED=$((SKIPPED + 1))
      if [[ "$run_start" -ge 0 ]]; then
        echo "$bin_path $run_start $f $W $H $FRAMES_DIR" >> "$TASK_FILE"
        run_start=-1
      fi
    else
      QUEUED=$((QUEUED + 1))
      if [[ "$run_start" -lt 0 ]]; then
        run_start="$f"
      fi
      if [[ $((f - run_start + 1)) -ge "$CHUNK" ]]; then
        echo "$bin_path $run_start $((f + 1)) $W $H $FRAMES_DIR" >> "$TASK_FILE"
        run_start=-1
      fi
    fi
  done
  if [[ "$run_start" -ge 0 ]]; then
    echo "$bin_path $run_start $f1 $W $H $FRAMES_DIR" >> "$TASK_FILE"
  fi
done

echo "render_master.sh: queued=$QUEUED frame(s), skipped=$SKIPPED existing, workers=$WORKERS, res=${W}x${H}"
T_START="$(date +%s)"

if [[ "$QUEUED" -gt 0 ]]; then
  xargs -a "$TASK_FILE" -P "$WORKERS" -n 6 bash -c '
    bin="$1"; s="$2"; e="$3"; w="$4"; h="$5"; out="$6"
    "$bin" --start "$s" --end "$e" --step 1 --w "$w" --h "$h" --out-dir "$out"
  ' _
fi

T_END="$(date +%s)"
echo "render_master.sh: render pass done in $((T_END - T_START))s"

if [[ "$MUX" -eq 1 ]]; then
  MISSING=0
  for ((f=0; f<3360; f++)); do
    printf -v fp "%s/frame_%04d.png" "$FRAMES_DIR" "$f"
    [[ -s "$fp" ]] || MISSING=$((MISSING + 1))
  done
  if [[ "$MISSING" -gt 0 ]]; then
    echo "render_master.sh: ERROR cannot mux; $MISSING / 3360 frames missing" >&2
    exit 1
  fi
  if [[ ! -s "$AUDIO_WAV" ]]; then
    echo "render_master.sh: ERROR cannot mux; missing $AUDIO_WAV" >&2
    exit 1
  fi

  VF_ARGS=()
  if [[ "$LETTERBOX" -eq 1 ]]; then
    VF_ARGS=(-vf "pad=1920:1080:0:138:color=black")
  fi

  echo "render_master.sh: muxing $OUT_MP4 (letterbox=$LETTERBOX)..."
  ffmpeg -y -v error -stats \
    -framerate "$FPS" -start_number 0 -i "$FRAMES_DIR/frame_%04d.png" \
    -i "$AUDIO_WAV" \
    "${VF_ARGS[@]}" \
    -c:v libx264 -preset slow -crf 15 -pix_fmt yuv420p -r "$FPS" \
    -c:a aac -b:a 320k -ar 48000 -ac 2 \
    -movflags +faststart -t 140.000 \
    "$OUT_MP4"
  echo "render_master.sh: ready -> $OUT_MP4"
fi
