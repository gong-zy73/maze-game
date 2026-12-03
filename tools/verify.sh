#!/usr/bin/env bash
# ============================================================
#  tools/verify.sh —— A 的自检脚本（不参与正式构建）
#  作用：把 reference/ 里的参考实现接进主工程，
#        验证"接口契约 + 引擎层"这套设计确实能跑通全链路。
#  用法：./tools/verify.sh
# ============================================================
set -e
cd "$(dirname "$0")/.."

PREFIX="/ucrt64"
[ -d /mingw64 ] && [ ! -d "$PREFIX" ] && PREFIX="/mingw64"
export PATH="$PREFIX/bin:/usr/bin:/bin"

echo "工具链: $PREFIX"

rm -rf build_test
mkdir -p build_test

# 参考实现改名为正式文件名参与编译
cp reference/reference_map.c     build_test/map.c
cp reference/reference_path.c    build_test/path.c
cp reference/reference_player.c  build_test/player.c
cp reference/reference_monster.c build_test/monster.c
cp reference/reference_ui.c      build_test/ui.c

echo "编译全链路（引擎 + 参考实现）..."
gcc -std=c11 -Wall -Wextra -O2 \
    -Iinclude \
    src/engine.c src/game.c src/main.c \
    build_test/map.c build_test/path.c build_test/player.c \
    build_test/monster.c build_test/ui.c \
    -o build_test/maze_test.exe \
    -L"$PREFIX/lib" -lraylib -lopengl32 -lgdi32 -lwinmm

echo "编译成功！"
echo ""
echo "接下来运行无窗口自检（headless）..."
echo "（若你的机器是纯命令行环境，可跳过图形验证）"
