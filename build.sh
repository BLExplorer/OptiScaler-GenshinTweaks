#!/usr/bin/env bash
# Cross-compiles GenshinTweaks.asi for x86_64 Windows from Linux using llvm-mingw.
# Usage: ./build.sh [/path/to/llvm-mingw/bin]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TC_BIN="${1:-${LLVM_MINGW_BIN:-}}"
if [ -z "$TC_BIN" ]; then
    # Fall back to llvm-mingw on PATH
    TC_BIN="$(dirname "$(command -v x86_64-w64-mingw32-clang++ 2>/dev/null)" 2>/dev/null || true)"
fi
if [ -z "$TC_BIN" ] || [ ! -x "$TC_BIN/x86_64-w64-mingw32-clang++" ]; then
    echo "llvm-mingw not found. Pass its bin dir: ./build.sh /path/to/llvm-mingw/bin" >&2
    exit 1
fi

CC="$TC_BIN/x86_64-w64-mingw32-clang"
CXX="$TC_BIN/x86_64-w64-mingw32-clang++"

OUT_DIR="$ROOT/build"
OBJ_DIR="$OUT_DIR/obj"
mkdir -p "$OBJ_DIR" "$ROOT/dist"

CFLAGS=(-target x86_64-w64-windows-gnu -O2 -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE
        -I"$ROOT/src" -I"$ROOT/vendor/minhook/include" -Wall -Wno-unused-function)
CXXFLAGS=("${CFLAGS[@]}" -std=c++20 -fno-exceptions -fno-rtti)
LDFLAGS=(-target x86_64-w64-windows-gnu -shared -static -static-libgcc -static-libstdc++)

# MinHook (x64 only: hde64.c)
"$CC" "${CFLAGS[@]}" -c "$ROOT/vendor/minhook/src/buffer.c" -o "$OBJ_DIR/buffer.o"
"$CC" "${CFLAGS[@]}" -c "$ROOT/vendor/minhook/src/hook.c" -o "$OBJ_DIR/hook.o"
"$CC" "${CFLAGS[@]}" -c "$ROOT/vendor/minhook/src/trampoline.c" -o "$OBJ_DIR/trampoline.o"
"$CC" "${CFLAGS[@]}" -c "$ROOT/vendor/minhook/src/hde/hde64.c" -o "$OBJ_DIR/hde64.o"

# Plugin sources
"$CXX" "${CXXFLAGS[@]}" -c "$ROOT/src/scanner.cpp" -o "$OBJ_DIR/scanner.o"
"$CXX" "${CXXFLAGS[@]}" -c "$ROOT/src/patterns.cpp" -o "$OBJ_DIR/patterns.o"
"$CXX" "${CXXFLAGS[@]}" -c "$ROOT/src/hooks.cpp" -o "$OBJ_DIR/hooks.o"
"$CXX" "${CXXFLAGS[@]}" -c "$ROOT/src/plugin_main.cpp" -o "$OBJ_DIR/plugin_main.o"

# MASM-ported assembly (GNU as, Intel syntax)
"$CC" -target x86_64-w64-windows-gnu -c "$ROOT/src/anticensor_region.S" -o "$OBJ_DIR/anticensor_region.o"

"$CXX" "${LDFLAGS[@]}" \
    "$OBJ_DIR/plugin_main.o" "$OBJ_DIR/hooks.o" "$OBJ_DIR/patterns.o" "$OBJ_DIR/scanner.o" \
    "$OBJ_DIR/anticensor_region.o" \
    "$OBJ_DIR/buffer.o" "$OBJ_DIR/hook.o" "$OBJ_DIR/trampoline.o" "$OBJ_DIR/hde64.o" \
    -o "$ROOT/dist/GenshinTweaks.asi" \
    -Wl,--out-implib,"$OUT_DIR/libGenshinTweaks.a" -Wl,--output-def,"$OUT_DIR/GenshinTweaks.def" \
    -luser32 -lntdll -ladvapi32 -lkernel32

echo "Built: $ROOT/dist/GenshinTweaks.asi"