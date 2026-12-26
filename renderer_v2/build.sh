#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT/target/bin"
g++ -std=c++20 -O3 -march=native -fopenmp -DNDEBUG -Wall -Wextra -Wno-unused-parameter \
  "$ROOT/renderer_v2/main.cpp" -lz -lm -o "$ROOT/target/bin/pi_v2_render"
echo "Built -> $ROOT/target/bin/pi_v2_render"
