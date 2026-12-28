#!/bin/sh
# ブラウザ用: clangとwasm-ldだけで作れる（emscripten不要）
set -e
cd "$(dirname "$0")/.."
out=${1:-build}; mkdir -p "$out"
clang++ --target=wasm32 -std=c++17 -O3 -ffreestanding -fno-builtin-memset -fno-builtin-memcpy -fno-exceptions -fno-rtti -fno-threadsafe-statics -nostdlib \
  -fvisibility=hidden -Wall -Wextra -Wl,--no-entry -Wl,--export-dynamic -Wl,--export=__wasm_call_ctors -Wl,--strip-all -Wl,-z,stack-size=65536 \
  core/*.cpp sim/ft81x_raster.cpp sim/wasm_main.cpp -o "$out/gauge.wasm"
# ページ用に文字列へ埋め込む
{ printf '// 自動生成: tools/build_wasm.sh  core/ と sim/ をWebAssemblyにしたもの\nvar GAUGE_WASM="'; base64 -w0 "$out/gauge.wasm"; printf '";\n'; } > web/gauge-wasm.js
