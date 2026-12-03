#!/usr/bin/env bash
# ============================================================
#  tools/run_selftest.sh —— 编译并运行逻辑自检（无需图形界面）
#  用法：./tools/run_selftest.sh
# ============================================================
set -e
cd "$(dirname "$0")/.."

PREFIX="/ucrt64"
[ -d /mingw64 ] && [ ! -d "$PREFIX" ] && PREFIX="/mingw64"
export PATH="$PREFIX/bin:/usr/bin:/bin"

mkdir -p build_test

echo "编译自检程序..."
gcc -std=c11 -Wall -Wextra -O2 \
    -DMAZE_NO_RAYLIB \
    -Iinclude \
    tools/selftest.c \
    build_test/map.c build_test/path.c \
    -o build_test/selftest.exe \
    -lm

echo "运行自检..."
echo ""
./build_test/selftest.exe
