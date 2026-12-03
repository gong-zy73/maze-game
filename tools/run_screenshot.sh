#!/usr/bin/env bash
# ============================================================
#  tools/run_screenshot.sh —— 离屏渲染验证，输出 PNG
#
#  用法：
#    ./tools/run_screenshot.sh                        默认截图 20x20 地图
#    ./tools/run_screenshot.sh assets/maze0.txt        截图老师原版 10x10 地图
#    ./tools/run_screenshot.sh <地图> <输出路径>
# ============================================================
set -e
cd "$(dirname "$0")/.."

PREFIX="/ucrt64"
[ -d /mingw64 ] && [ ! -d "$PREFIX" ] && PREFIX="/mingw64"
export PATH="$PREFIX/bin:/usr/bin:/bin"

MAZE="${1:-assets/maze_20x20.txt}"
OUT="${2:-build_test/screenshot.png}"

mkdir -p build_test

gcc -std=c11 -Wall -Wextra -O2 \
    -Iinclude \
    tools/screenshot.c \
    src/engine.c \
    build_test/map.c build_test/path.c build_test/player.c build_test/monster.c \
    -o build_test/screenshot.exe \
    -L"$PREFIX/lib" -lraylib -lopengl32 -lgdi32 -lwinmm -lm

cp -f "$PREFIX/bin/libraylib.dll" build_test/ 2>/dev/null || true

./build_test/screenshot.exe "$MAZE" "$OUT"
