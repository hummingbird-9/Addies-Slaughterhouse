#!/usr/bin/env bash
# Build Addie's Slaughterhouse (C++ / HummingbirdSRC engine) to WebAssembly + WebGL2.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

EMSDK_ENV="${EMSDK_ENV:-tools/emsdk/emsdk_env.sh}"
if [ -f "$EMSDK_ENV" ]; then
  # shellcheck disable=SC1090
  source "$EMSDK_ENV" >/dev/null 2>&1 || true
fi

python3 engine/scripts/embed_shaders.py

ENGINE_SRC=$(find engine/src -name '*.cpp' | sort)
GAME_SRC=$(find src/game -name '*.cpp' | sort)

em++ -std=c++17 -O2 \
  -I engine/src \
  src/main.cpp $GAME_SRC \
  $ENGINE_SRC \
  -o index.html \
  --shell-file shell.html \
  -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 \
  -sFORCE_FILESYSTEM=1 -sUSE_ZLIB=1 \
  -sENVIRONMENT=web \
  -sASSERTIONS=0 \
  -sEXPORTED_FUNCTIONS='["_main"]' \
  -sEXPORTED_RUNTIME_METHODS='["UTF8ToString","stringToUTF8","stringToNewUTF8"]' \
  --preload-file assets

mkdir -p build_tmp/web
cp index.html index.js index.wasm index.data build_tmp/web/
