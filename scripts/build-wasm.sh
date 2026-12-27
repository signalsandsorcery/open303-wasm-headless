#!/usr/bin/env bash
# Reproducible Emscripten build script for headless Open303 WebAssembly.
# Upstream DSP Copyright (c) 2009 Robin Schmidt (MIT License).

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build-wasm}"

if ! command -v emcmake >/dev/null 2>&1; then
  if [ -n "${EMSDK:-}" ] && [ -f "${EMSDK}/emsdk_env.sh" ]; then
    # shellcheck source=/dev/null
    source "${EMSDK}/emsdk_env.sh" >/dev/null
  elif [ -f "${HOME}/emsdk/emsdk_env.sh" ]; then
    # shellcheck source=/dev/null
    source "${HOME}/emsdk/emsdk_env.sh" >/dev/null
  else
    echo "Error: emcmake not found on PATH. Source your emsdk_env.sh first." >&2
    exit 1
  fi
fi

GEN_ARGS=()
if command -v ninja >/dev/null 2>&1; then
  GEN_ARGS=(-G Ninja)
fi

COMMIT="$(git -C "${ROOT_DIR}" rev-parse HEAD 2>/dev/null || echo unknown)"

emcmake cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" "${GEN_ARGS[@]}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DOPEN303_WASM_SOURCE_COMMIT="${COMMIT}"

cmake --build "${BUILD_DIR}" --target open303_headless -j"$(nproc)"
