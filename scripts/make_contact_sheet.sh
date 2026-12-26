#!/usr/bin/env bash
# Gathers all 12 full-res 1920x804 hero stills into target/stills/
# and composes labeled target/directors_contact_sheet.png (4x3 grid).
# Usage: bash scripts/make_contact_sheet.sh [--render-missing] [--force] [--out PATH]
set -euo pipefail

PI_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=scripts/env.sh
source "$PI_ROOT/scripts/env.sh"

RENDER_MISSING=0
FORCE=0
OUT_PATH="$PI_ROOT/target/directors_contact_sheet.png"
STILLS_DIR="$PI_ROOT/target/stills"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --render-missing) RENDER_MISSING=1; shift ;;
    --force) FORCE=1; RENDER_MISSING=1; shift ;;
    --out) OUT_PATH="$2"; shift 2 ;;
    --stills-dir) STILLS_DIR="$2"; shift 2 ;;
    -h|--help)
      echo "Usage: $0 [--render-missing] [--force] [--out PATH] [--stills-dir DIR]"
      exit 0
      ;;
    *) echo "make_contact_sheet.sh: unknown arg: $1" >&2; exit 2 ;;
  esac
done

mkdir -p "$STILLS_DIR" "$(dirname "$OUT_PATH")"

# Canonical 12-beat manifest: key|bin_name|f0|f1_excl|title
BEATS=(
  "shot_01|pi_shot_01|0|336|01 Approach & Eclipse (0.0-14.0s)"
  "shot_02|pi_shot_02|336|672|02 Hull Flyover (14.0-28.0s)"
  "shot_03|pi_shot_03|672|1008|03 Trench Dive (28.0-42.0s)"
  "shot_04|pi_shot_04|1008|1392|04 Dish Reveal (42.0-58.0s)"
  "shot_05|pi_shot_05|1392|1728|05 Orbital Align (58.0-72.0s)"
  "shot_06a|pi_shot_06a|1728|1872|06a Vector Lock (72.0-78.0s)"
  "shot_06b|pi_shot_06b|1872|2040|06b Emitter Spool (78.0-85.0s)"
  "shot_06c|pi_shot_06c|2040|2136|06c Pre-Ignition Hold (85.0-89.0s)"
  "shot_07|pi_shot_07|2136|2400|07 Primary Ignition (89.0-100.0s)"
  "shot_08|pi_shot_08|2400|2712|08 Atmospheric Entry (100.0-113.0s)"
  "shot_09|pi_shot_09|2712|3072|09 Core Rupture (113.0-128.0s)"
  "shot_10|pi_shot_10|3072|3360|10 Aftermath Drift (128.0-140.0s)"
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

MISSING=0
for entry in "${BEATS[@]}"; do
  IFS='|' read -r key bin_name f0 f1 title <<< "$entry"
  dst="$STILLS_DIR/${key}.png"
  if [[ "$FORCE" -eq 1 || ! -s "$dst" ]]; then
    if [[ "$RENDER_MISSING" -eq 1 ]]; then
      if bin_path="$(find_bin "$bin_name")"; then
        echo "make_contact_sheet.sh: rendering $key -> $dst"
        "$bin_path" --hero --out "$dst"
      else
        echo "make_contact_sheet.sh: WARN missing binary for $key ($bin_name)" >&2
        MISSING=$((MISSING + 1))
      fi
    else
      echo "make_contact_sheet.sh: WARN missing still $dst" >&2
      MISSING=$((MISSING + 1))
    fi
  fi
done

if [[ "$MISSING" -gt 0 ]]; then
  echo "make_contact_sheet.sh: $MISSING still(s) missing; composing placeholder tiles where absent" >&2
fi

# Compose 4x3 labeled contact sheet using ffmpeg filter_complex (zero Python Pillow dependency).
# Each tile: 640x268 (exact 2.39:1 aspect) + 34px dark slate label footer = 640x302.
# Grid: 4 columns x 3 rows with 16px dark gutters and 56px top title banner.
TILE_W=640
TILE_H=268
LABEL_H=34
CELL_H=$((TILE_H + LABEL_H))
PAD=16
HEADER_H=56
SHEET_W=$((4 * TILE_W + 5 * PAD))
SHEET_H=$((HEADER_H + 3 * CELL_H + 4 * PAD))

FONT_ARG=""
for fc in /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf \
          /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
          /usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf; do
  if [[ -f "$fc" ]]; then
    FONT_ARG="fontfile=${fc}:"
    break
  fi
done

INPUTS=()
FILTER="color=c=#0a0c10:s=${SHEET_W}x${SHEET_H}:d=1[base];"
FILTER+="[base]drawtext=${FONT_ARG}text='PRIMARY IGNITION  |  DIRECTORS CONTACT SHEET  (12 BEATS, 1920x804 2.39\:1, 140.0s @ 24fps)':fontcolor=#e2e8f0:fontsize=20:x=${PAD}:y=18[c0];"

PREV="c0"
IDX=0
for entry in "${BEATS[@]}"; do
  IFS='|' read -r key bin_name f0 f1 title <<< "$entry"
  still="$STILLS_DIR/${key}.png"
  col=$((IDX % 4))
  row=$((IDX / 4))
  x=$((PAD + col * (TILE_W + PAD)))
  y=$((HEADER_H + PAD + row * (CELL_H + PAD)))

  # Escape ':' for ffmpeg drawtext
  esc_title="${title//:/\\:}"
  esc_meta="f${f0}..f$((f1 - 1))"

  if [[ -s "$still" ]]; then
    INPUTS+=(-i "$still")
    FILTER+="[$IDX:v]scale=${TILE_W}:${TILE_H}:flags=lanczos,pad=${TILE_W}:${CELL_H}:0:0:color=#11151d,"
  else
    INPUTS+=(-f lavfi -i "color=c=#181c24:s=${TILE_W}x${TILE_H}:d=1")
    FILTER+="[$IDX:v]drawtext=${FONT_ARG}text='MISSING\\: ${key}':fontcolor=#f87171:fontsize=18:x=(w-text_w)/2:y=(h-text_h)/2,pad=${TILE_W}:${CELL_H}:0:0:color=#11151d,"
  fi
  FILTER+="drawbox=x=0:y=${TILE_H}:w=${TILE_W}:h=${LABEL_H}:color=#121620@1.0:t=fill,"
  FILTER+="drawtext=${FONT_ARG}text='${esc_title}':fontcolor=#e5e7eb:fontsize=14:x=10:y=$((TILE_H + 10)),"
  FILTER+="drawtext=${FONT_ARG}text='${esc_meta}':fontcolor=#6ee7b7:fontsize=12:x=${TILE_W}-text_w-10:y=$((TILE_H + 11))[t${IDX}];"
  NEXT="c$((IDX + 1))"
  FILTER+="[${PREV}][t${IDX}]overlay=x=${x}:y=${y}[${NEXT}];"
  PREV="$NEXT"
  IDX=$((IDX + 1))
done

# Strip trailing semicolon
FILTER="${FILTER%;}"

ffmpeg -y -v error "${INPUTS[@]}" -filter_complex "$FILTER" -map "[${PREV}]" -frames:v 1 -update 1 "$OUT_PATH"
echo "make_contact_sheet.sh: wrote $OUT_PATH (${SHEET_W}x${SHEET_H}, $((12 - MISSING))/12 beats present)"
