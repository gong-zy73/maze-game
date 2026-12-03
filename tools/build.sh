#!/usr/bin/env bash
# ============================================================
#  build.sh  —— 实际编译脚本
#  可由 build.bat 调用，也可在 MSYS2 终端直接运行：./tools/build.sh
#
#  产物： bin/maze_game.exe
#
#  本脚本会自动定位 MSYS2 的 UCRT64 工具链，因此
#  不要求你先手动切换终端环境。
# ============================================================
set -e

cd "$(dirname "$0")/.."
PROJECT_DIR="$(pwd)"
echo "工程目录: $PROJECT_DIR"

# ---- 1. 定位 MSYS2 的 UCRT64 工具链 ----
PREFIX=""
for cand in /ucrt64 /mingw64; do
    if [ -f "$cand/bin/gcc.exe" ] || [ -f "$cand/bin/gcc" ]; then
        PREFIX="$cand"
        break
    fi
done

if [ -z "$PREFIX" ]; then
    echo "[错误] 找不到 MSYS2 工具链 (gcc)。"
    echo "请先安装："
    echo "    pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib"
    exit 1
fi

export PATH="$PREFIX/bin:$PATH"
echo "[1/4] 使用工具链: $PREFIX"

# ---- 2. 检查 raylib ----
if [ ! -f "$PREFIX/include/raylib.h" ]; then
    echo "[错误] 找不到 $PREFIX/include/raylib.h"
    echo "请执行: pacman -S mingw-w64-ucrt-x86_64-raylib"
    exit 1
fi
echo "[2/4] raylib 已就绪: $PREFIX/lib/libraylib.a"

# ---- 3. 清理 ----
echo "[3/4] 清理旧产物"
rm -rf build bin
mkdir -p build bin

# ---- 4. 编译 ----
echo "[4/4] 编译所有源文件"
SOURCES=$(find src -name "*.c" | sort)
echo "  源文件列表:"
for f in $SOURCES; do echo "    - $f"; done

gcc -std=c11 -Wall -Wextra -O2 \
    -Iinclude \
    $SOURCES \
    -o bin/maze_game.exe \
    -L"$PREFIX/lib" \
    -lraylib -lopengl32 -lgdi32 -lwinmm \
    -mwindows

# 把 raylib.dll 拷到 bin 旁边，双击 exe 也能跑
if [ -f "$PREFIX/bin/libraylib.dll" ]; then
    cp -f "$PREFIX/bin/libraylib.dll" bin/ 2>/dev/null || true
    echo "  已复制 libraylib.dll 到 bin/"
fi

echo ""
echo "============================================================"
echo " 编译成功！"
echo "============================================================"
echo " 产物: bin/maze_game.exe"
echo " 运行: ./bin/maze_game.exe"
echo "============================================================"
