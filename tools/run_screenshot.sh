#!/usr/bin/env bash
# ============================================================
#  tools/run_screenshot.sh —— 离屏渲染截图（成员D）
#
#  产出 build_test/ 下的 PNG：开始界面 / HUD / 路径提示 / 胜利 / 失败
#  用法：./tools/run_screenshot.sh [输出目录]
# ============================================================
set -e
cd "$(dirname "$0")/.."

OUT="${1:-build_test}"
CXX="${CXX:-g++}"
RAYLIB_INC="-Isdk"
RAYLIB_LIB="sdk/libraylib.a"
if [ ! -f "sdk/raylib.h" ]; then
    PREFIX=""
    for cand in /ucrt64 /mingw64; do
        [ -f "$cand/bin/g++.exe" ] && { PREFIX="$cand"; break; }
    done
    [ -n "$PREFIX" ] && export PATH="$PREFIX/bin:$PATH"
    RAYLIB_INC="-I$PREFIX/include"
    RAYLIB_LIB="-L$PREFIX/lib -lraylib"
fi

mkdir -p bin "$OUT"

if [ -f "src/map.cpp" ] && [ -f "src/path.cpp" ]; then
    MAPSRC="src/map.cpp src/path.cpp"
else
    MAPSRC="reference/reference_map.cpp reference/reference_path.cpp"
fi

echo "编译截图工具..."
# shellcheck disable=SC2086
"$CXX" -std=gnu++17 -Wall -Wextra -O2 \
    -Iinclude $RAYLIB_INC \
    tools/d_screenshot.cpp src/engine.cpp src/ui.cpp src/monster.cpp src/random_maze.cpp src/cell_maze.cpp $MAPSRC \
    -o bin/d_screenshot.exe \
    $RAYLIB_LIB -lopengl32 -lgdi32 -lwinmm -lpthread

[ -f "sdk/glfw3.dll" ] && cp -f sdk/glfw3.dll bin/ 2>/dev/null || true

echo "渲染截图..."
./bin/d_screenshot.exe "$OUT"
