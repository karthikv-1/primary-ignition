#!/usr/bin/env bash
# Renders the full 140.0s (3,360 frames, 640x268, 24fps) animatic across all 12 shots/sub-shots,
# muxes target/audio/master_mix.wav cleanly via ffmpeg (libx264 + aac) into target/animatic_preview.mp4.
# Usage: bash scripts/render_animatic.sh [--workers N] [--step S] [--force] [--no-audio-build] [--out PATH]
set -euo pipefail

PI_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=scripts/env.sh
source "$PI_ROOT/scripts/env.sh"

W=640
H=268
FPS=24
WORKERS="$(nproc)"
STEP=1
FORCE=0
BUILD_AUDIO=1
FRAMES_DIR="$PI_ROOT/target/frames_animatic"
AUDIO_WAV="$PI_ROOT/target/audio/master_mix.wav"
OUT_MP4="$PI_ROOT/target/animatic_preview.mp4"
SHOT_FILTER=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --workers) WORKERS="$2"; shift 2 ;;
    --step) STEP="$2"; shift 2 ;;
    --force) FORCE=1; shift ;;
    --no-audio-build) BUILD_AUDIO=0; shift ;;
    --frames-dir) FRAMES_DIR="$2"; shift 2 ;;
    --audio) AUDIO_WAV="$2"; shift 2 ;;
    --out) OUT_MP4="$2"; shift 2 ;;
    --shots) SHOT_FILTER="$2"; shift 2 ;;
    -h|--help)
      echo "Usage: $0 [--workers N] [--step S] [--force] [--no-audio-build] [--shots '01 02'] [--out PATH]"
      exit 0
      ;;
    *) echo "render_animatic.sh: unknown arg: $1" >&2; exit 2 ;;
  esac
done

mkdir -p "$FRAMES_DIR" "$(dirname "$OUT_MP4")" "$(dirname "$AUDIO_WAV")"

if [[ "$FORCE" -eq 1 && -z "$SHOT_FILTER" ]]; then
  rm -f "$FRAMES_DIR"/frame_*.png
fi

# Canonical 12-beat frame ranges matching shared/continuity.blood pi_shot_span()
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

# Step 1: Ensure master soundtrack exists
if [[ ! -s "$AUDIO_WAV" && "$BUILD_AUDIO" -eq 1 ]]; then
  AUDIO_BIN="$PI_ROOT/target/bin/pi_master_soundtrack"
  if [[ ! -x "$AUDIO_BIN" ]]; then
    echo "render_animatic.sh: building pi_master_soundtrack..."
    bash "$PI_ROOT/scripts/build_pi.sh" pi_master_soundtrack audio/master_soundtrack.blood
  fi
  echo "render_animatic.sh: rendering master soundtrack -> $AUDIO_WAV"
  "$AUDIO_BIN" --out "$AUDIO_WAV"
fi

# Step 2: Build task list of missing contiguous sub-ranges across all selected shots
TASK_FILE="$(mktemp)"
trap 'rm -f "$TASK_FILE"' EXIT

for entry in "${BEATS[@]}"; do
  IFS='|' read -r id bin_name f0 f1 <<< "$entry"
  shot_selected "$id" || continue
  if ! bin_path="$(find_bin "$bin_name")"; then
    echo "render_animatic.sh: ERROR missing shot binary $bin_name (for shot $id)" >&2
    exit 1
  fi
  # Scan missing frames and emit contiguous ranges (split into chunks of ~24 frames for balanced parallelism)
  chunk_size=24
  f="$f0"
  while [[ "$f" -lt "$f1" ]]; do
    c_end=$((f + chunk_size * STEP))
    [[ "$c_end" -gt "$f1" ]] && c_end="$f1"
    need=0
    if [[ "$FORCE" -eq 1 ]]; then
      need=1
    else
      check_f="$f"
      while [[ "$check_f" -lt "$c_end" ]]; do
        printf -v fp "%s/frame_%04d.png" "$FRAMES_DIR" "$check_f"
        if [[ ! -s "$fp" ]]; then
          need=1
          break
        fi
        check_f=$((check_f + STEP))
      done
    fi
    if [[ "$need" -eq 1 ]]; then
      echo "$bin_path $f $c_end $STEP $W $H $FRAMES_DIR" >> "$TASK_FILE"
    fi
    f="$c_end"
  done
done

TOTAL_TASKS="$(wc -l < "$TASK_FILE")"
T_START="$(date +%s)"
echo "render_animatic.sh: rendering $TOTAL_TASKS chunk(s) at ${W}x${H} with ${WORKERS} worker(s)..."

if [[ "$TOTAL_TASKS" -gt 0 ]]; then
  xargs -a "$TASK_FILE" -P "$WORKERS" -n 7 bash -c '
    bin="$1"; s="$2"; e="$3"; st="$4"; w="$5"; h="$6"; out="$7"
    "$bin" --start "$s" --end "$e" --step "$st" --w "$w" --h "$h" --out-dir "$out"
  ' _
fi

T_END="$(date +%s)"
echo "render_animatic.sh: frames finished in $((T_END - T_START))s"

if [[ -n "$SHOT_FILTER" ]]; then
  echo "render_animatic.sh: partial shot render complete (skipping full MP4 mux)."
  exit 0
fi

# Verify all expected frames exist before muxing
EXPECTED=0
MISSING=0
for ((f=0; f<3360; f+=STEP)); do
  EXPECTED=$((EXPECTED + 1))
  printf -v fp "%s/frame_%04d.png" "$FRAMES_DIR" "$f"
  if [[ ! -s "$fp" ]]; then
    MISSING=$((MISSING + 1))
  fi
done
if [[ "$MISSING" -gt 0 ]]; then
  echo "render_animatic.sh: ERROR $MISSING / $EXPECTED frames missing in $FRAMES_DIR" >&2
  exit 1
fi

if [[ ! -s "$AUDIO_WAV" ]]; then
  echo "render_animatic.sh: ERROR missing master audio $AUDIO_WAV" >&2
  exit 1
fi

echo "render_animatic.sh: muxing $OUT_MP4 (libx264 + aac 48kHz, 140.000s @ ${FPS}fps)..."
IN_FPS="$(awk -v fps="$FPS" -v st="$STEP" 'BEGIN { printf "%.6f", fps / st }')"
ffmpeg -y -v error -stats \
  -framerate "$IN_FPS" -start_number 0 -i "$FRAMES_DIR/frame_%04d.png" \
  -i "$AUDIO_WAV" \
  -c:v libx264 -preset medium -crf 18 -pix_fmt yuv420p -r "$FPS" \
  -c:a aac -b:a 192k -ar 48000 -ac 2 \
  -movflags +faststart -t 140.000 \
  "$OUT_MP4"

echo "render_animatic.sh: ready -> $OUT_MP4"
