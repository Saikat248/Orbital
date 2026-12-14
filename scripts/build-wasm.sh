#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${root}/build/wasm"

if ! command -v emcmake >/dev/null 2>&1; then
    echo "Emscripten SDK is required. Activate it, then rerun this script." >&2
    exit 1
fi

emcmake cmake -S "${root}" -B "${build_dir}" -DCMAKE_BUILD_TYPE=Release -DORBITAL_BUILD_TESTS=OFF
cmake --build "${build_dir}" --parallel
