#!/usr/bin/env bash
# ============================================================
#  tools/run_selftest.sh —— 编译并运行成员D 的离线自测（无需图形界面）
#
#  覆盖：起终点裁决（两个终点 bug 回归）/ 随机迷宫 / 怪物 AI / 路径提示
#  用法：./tools/run_selftest.sh
#  期望：28 项断言全部通过，退出码 0
# ============================================================
set -e
cd "$(dirname "$0")/.."

CXX="${CXX:-g++}"
RAYLIB_INC="-Isdk"
RAYLIB_LIB=""
if [ ! -f "sdk/raylib.h" ]; then
    PREFIX=""
    for cand in /ucrt64 /mingw64; do
        [ -f "$cand/bin/g++.exe" ] && { PREFIX="$cand"; break; }
    done
    [ -n "$PREFIX" ] && export PATH="$PREFIX/bin:$PATH"
    RAYLIB_INC="-I$PREFIX/include"
    RAYLIB_LIB="-L$PREFIX/lib -lraylib"
fi

mkdir -p bin build_test

# B 的模块
if [ -f "src/map.cpp" ] && [ -f "src/path.cpp" ]; then
    MAPSRC="src/map.cpp src/path.cpp"
else
    MAPSRC="reference/reference_map.cpp reference/reference_path.cpp"
fi

echo "编译成员D 自测..."
# shellcheck disable=SC2086
"$CXX" -std=gnu++17 -Wall -Wextra -O2 \
    -DMAZE_NO_RAYLIB \
    -Iinclude $RAYLIB_INC \
    tools/d_selftest.cpp src/random_maze.cpp src/cell_maze.cpp src/monster.cpp $MAPSRC \
    -o bin/d_selftest.exe \
    $RAYLIB_LIB -lopengl32 -lgdi32 -lwinmm -lpthread

echo ""
./bin/d_selftest.exe
