#!/usr/bin/env bash
# Local environment setup for Primary Ignition (Blood 0.0.23 + Bloodshot 0.1.x).
# Usage: source scripts/env.sh

PI_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PI_ROOT

# Ensure standalone bloodshot CLI and FFmpeg 8.1 are on PATH
export PATH="$HOME/.local/bin:$HOME/.local/opt/ffmpeg-8.1/bin:$PATH"

# Runtime libraries for standalone bloodshot (FFmpeg 8.1) and wgpu-native v29
export WGPU_HOME="${WGPU_HOME:-$HOME/.local/opt/wgpu-29}"
export FFMPEG_HOME="${FFMPEG_HOME:-$HOME/.local/opt/ffmpeg-8.1}"
export LD_LIBRARY_PATH="$FFMPEG_HOME/lib:$WGPU_HOME/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PKG_CONFIG_PATH="$FFMPEG_HOME/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

# Local Bloodshot checkout & Blood 0.0.23 compiler (strictly inside this repo)
export BLOODSHOT_ROOT="$PI_ROOT/.bloodshot"
if [[ -d "$BLOODSHOT_ROOT/.toolchain" ]]; then
  _bs_sha9="$(cut -c1-9 "$BLOODSHOT_ROOT/scripts/BLOOD_SHA" 2>/dev/null || true)"
  if [[ -n "$_bs_sha9" && -x "$BLOODSHOT_ROOT/.toolchain/blood-0.0.23-$_bs_sha9/bin/blood" ]]; then
    export BLOOD_BIN="$BLOODSHOT_ROOT/.toolchain/blood-0.0.23-$_bs_sha9/bin/blood"
    export BLOOD_STD_STORE="$BLOODSHOT_ROOT/.toolchain/blood-0.0.23-$_bs_sha9/bin/std-store"
  fi
fi

# Clang-19 wrapper so Blood native links find wgpu-native v29 and FFmpeg 8.1
mkdir -p "$BLOODSHOT_ROOT/target/bin"
cat > "$BLOODSHOT_ROOT/target/bin/bloodshot-cc" <<'WRAP_EOF'
#!/usr/bin/env bash
WGPU_HOME="${WGPU_HOME:-$HOME/.local/opt/wgpu-29}"
FFMPEG_HOME="${FFMPEG_HOME:-$HOME/.local/opt/ffmpeg-8.1}"
REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
case " $* " in
  *" -c "*) exec clang-19 -I"$WGPU_HOME/include" -I"$FFMPEG_HOME/include" "$@" ;;
  *) exec clang-19 -I"$WGPU_HOME/include" -I"$FFMPEG_HOME/include" "$@" \
       -L"$REPO_ROOT/target/wgpu-link" -L"$WGPU_HOME/lib" -L"$FFMPEG_HOME/lib" \
       -Wl,-rpath,"$WGPU_HOME/lib" -Wl,-rpath,"$FFMPEG_HOME/lib" ;;
esac
WRAP_EOF
chmod +x "$BLOODSHOT_ROOT/target/bin/bloodshot-cc"
export BLOOD_CC="$BLOODSHOT_ROOT/target/bin/bloodshot-cc"
