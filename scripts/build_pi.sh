#!/usr/bin/env bash
# Compiles a Primary Ignition Blood program against the local Bloodshot 0.1.x SDK
# (keeping .bloodshot/ source tree untouched except temporary pi_*.blood links in flagship/).
set -euo pipefail

PI_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=scripts/env.sh
source "$PI_ROOT/scripts/env.sh"

TARGET_NAME="${1:-pi_wave1}"
MAIN_FILE="${2:-shared/wave1_lookdev.blood}"

if [[ ! -f "$PI_ROOT/$MAIN_FILE" ]]; then
  echo "build_pi.sh: file not found: $PI_ROOT/$MAIN_FILE" >&2
  exit 1
fi

mkdir -p "$PI_ROOT/target/bin"
LOCK_FILE="$PI_ROOT/target/.build_pi.lock"
exec 9>"$LOCK_FILE"
flock -x 9

FLAGSHIP_DIR="$BLOODSHOT_ROOT/src/examples/flagship"
cleanup_staged() {
  rm -f "$FLAGSHIP_DIR"/pi_*.blood "$FLAGSHIP_DIR/${TARGET_NAME}.blood"
}
trap cleanup_staged EXIT

cleanup_staged
cp -f "$PI_ROOT/shared/continuity.blood" "$FLAGSHIP_DIR/pi_continuity.blood"
cp -f "$PI_ROOT/shared/station.blood" "$FLAGSHIP_DIR/pi_station.blood"
cp -f "$PI_ROOT/shared/planet.blood" "$FLAGSHIP_DIR/pi_planet.blood"
cp -f "$PI_ROOT/shared/fx.blood" "$FLAGSHIP_DIR/pi_fx.blood"
cp -f "$PI_ROOT/shared/audio_palette.blood" "$FLAGSHIP_DIR/pi_audio_palette.blood"
cp -f "$PI_ROOT/$MAIN_FILE" "$FLAGSHIP_DIR/${TARGET_NAME}.blood"

"$BLOODSHOT_ROOT/scripts/bloodshot" build "$TARGET_NAME"
cp -f "$BLOODSHOT_ROOT/target/$TARGET_NAME" "$PI_ROOT/target/bin/$TARGET_NAME"
echo "build_pi.sh: ready -> target/bin/$TARGET_NAME"
