#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Unterwerk in the browser: firmware/src/unterwerk.c against a simulated FM-1 (web/host_web.c), compiled to WebAssembly
# with plain clang (no Emscripten), embedded into one self-contained page.
#   sh web/build.sh            ->  build/web/index.html (open it in Chrome, Edge, Firefox or Safari), build/web/unterwerk.wasm,
#                                  build/web/editor.html (the editor for the real FM-1, Chrome or Edge; web/editor.html)
# Needs clang with the wasm32 target and wasm-ld (LLVM), python3.
set -e
cd "$(dirname "$0")/.."
CLANG="${CLANG:-clang}"
VERSION="${APP_VER:-$(git describe --tags --always 2>/dev/null || echo dev)}"
mkdir -p build/web
"$CLANG" --target=wasm32 -O2 -ffreestanding -nostdlib -Wall -Wno-unused-function \
    -DDINGHY_HOST -DFM1_WEB -DAPP_VER="\"web\"" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
    -Wl,--no-entry -Wl,--export-dynamic -Wl,-z,stack-size=262144 -Wl,--initial-memory=4194304 \
    -o build/web/unterwerk.wasm firmware/src/unterwerk.c
python3 - "$VERSION" <<'PY'
import base64, sys
from pathlib import Path
wasm = Path("build/web/unterwerk.wasm").read_bytes()
for name in ("index.html", "editor.html"):
    page = Path("web", name).read_text()
    page = page.replace("@WASM_B64@", base64.b64encode(wasm).decode()).replace("@VERSION@", sys.argv[1])
    Path("build/web", name).write_text(page)
    print(f"web: build/web/{name} ({len(page)} B, wasm {len(wasm)} B)")
PY
