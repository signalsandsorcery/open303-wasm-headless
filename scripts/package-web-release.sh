#!/usr/bin/env bash
# Packages the headless Open303 WebAssembly build and presets as a reproducible release archive.
# Upstream DSP Copyright (c) 2009 Robin Schmidt (MIT License).

set -euo pipefail

VERSION="${1:?usage: package-web-release.sh <version> [out-dir]}"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="$(mkdir -p "${2:-${ROOT_DIR}/dist-web}" && cd "${2:-${ROOT_DIR}/dist-web}" && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build-wasm}"
DATA_DIR="${ROOT_DIR}/presets"
NAME="open303-web-${VERSION}"
STAGE="${OUT_DIR}/${NAME}"

for f in open303_headless.mjs open303_headless.wasm open303_headless.worklet.mjs; do
  [ -f "${BUILD_DIR}/${f}" ] || { echo "missing ${BUILD_DIR}/${f}: run scripts/build-wasm.sh first" >&2; exit 1; }
done

rm -rf "${STAGE}"
mkdir -p "${STAGE}/plugins" "${STAGE}/patches"
cp "${BUILD_DIR}"/open303_headless.{mjs,wasm,worklet.mjs} "${STAGE}/plugins/"

python3 "${ROOT_DIR}/scripts/build_preset_manifest.py" --data-dir "${DATA_DIR}" --compact \
  --output "${STAGE}/patches/preset-manifest.json"

python3 - "${STAGE}/patches" "${DATA_DIR}" <<'EOF'
import hashlib, json, os, shutil, sys

dest, data = sys.argv[1], sys.argv[2]
with open(os.path.join(dest, "preset-manifest.json"), encoding="utf-8") as f:
    m = json.load(f)

for p in m["presets"]:
    rel = p["fxpPath"]
    want = p["sha256"]
    if os.path.isabs(rel) or ".." in rel.split("/"):
        sys.exit(f"unsafe path in manifest: {rel}")
    src = os.path.join(data, rel)
    with open(src, "rb") as f:
        got = hashlib.sha256(f.read()).hexdigest()
    if got != want:
        sys.exit(f"hash mismatch for {rel}: manifest {want}, file {got}")
    out = os.path.join(dest, rel)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    shutil.copyfile(src, out)
print(f"copied {len(m['presets'])} presets named by the manifest")
EOF

cp "${ROOT_DIR}/License.txt" "${STAGE}/LICENSE"
COMMIT="$(git -C "${ROOT_DIR}" rev-parse HEAD 2>/dev/null || echo unknown)"
EMCC="$(emcc --version 2>/dev/null | head -1 || echo unknown)"
cat > "${STAGE}/SOURCE.md" <<EOF
# open303-web ${VERSION}

Independent headless WebAssembly port of Open303 (Copyright Robin Schmidt, MIT License).
Not affiliated with or endorsed by Robin Schmidt.

- License: MIT (see LICENSE)
- Source: https://github.com/signalsandsorcery/open303-wasm-headless/tree/${COMMIT}
- Commit: ${COMMIT}
- Compiler: ${EMCC}

Rebuild from that commit:

    python3 scripts/build_preset_manifest.py
    ./scripts/build-wasm.sh
    ./scripts/package-web-release.sh ${VERSION}
EOF

(cd "${STAGE}" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS)
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime='@0' -C "${OUT_DIR}" -czf "${OUT_DIR}/${NAME}.tar.gz" "${NAME}"
(cd "${OUT_DIR}" && sha256sum "${NAME}.tar.gz" > "${NAME}.tar.gz.sha256")
echo "${OUT_DIR}/${NAME}.tar.gz"
