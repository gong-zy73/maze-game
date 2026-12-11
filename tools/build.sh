#!/usr/bin/env bash
# ============================================================
#  build.sh  —— 实际编译脚本（成员D 维护，C++ 版）
#
#  产物： bin/maze_game.exe
#
#  ★ 工具链自动探测（按优先级）★
#    1. 工程自带的 sdk/（raylib.h + libraylib.a）—— 免安装，开箱即用
#    2. MSYS2 的 /ucrt64 或 /mingw64
#    3. 系统 PATH 里的 g++
#
#  ★ B 的模块还没交付时的处理 ★
#    src/map.cpp、src/path.cpp 还不存在，
#    脚本会自动用 reference/reference_map.cpp、reference/reference_path.cpp 顶替；
#    等 B 交付后（文件出现），自动改用正式实现，不用改脚本。
# ============================================================
set -e

cd "$(dirname "$0")/.."
PROJECT_DIR="$(pwd)"
echo "工程目录: $PROJECT_DIR"

mkdir -p bin build

# ---- 1. 定位编译器与 raylib ----
CXX="${CXX:-g++}"
RAYLIB_INC=""
RAYLIB_LIB=""
RAYLIB_STATIC=0
PREFIX=""

if [ -f "sdk/raylib.h" ] && [ -f "sdk/libraylib.a" ]; then
    RAYLIB_INC="-Isdk"
    RAYLIB_LIB="sdk/libraylib.a"
    RAYLIB_STATIC=1
    echo "[1/4] 使用工程自带 SDK: sdk/libraylib.a"
else
    for cand in /ucrt64 /mingw64; do
        if [ -f "$cand/bin/g++.exe" ] || [ -f "$cand/bin/g++" ]; then
            PREFIX="$cand"
            break
        fi
    done
    if [ -n "$PREFIX" ]; then
        export PATH="$PREFIX/bin:$PATH"
        RAYLIB_INC="-I$PREFIX/include"
        RAYLIB_LIB="-L$PREFIX/lib -lraylib"
        echo "[1/4] 使用 MSYS2 工具链: $PREFIX"
    else
        echo "[1/4] 使用系统 PATH 里的 g++"
    fi
fi

if ! command -v "$CXX" >/dev/null 2>&1; then
    echo "[错误] 找不到 C++ 编译器 (g++)。"
    echo "请安装 MSYS2: winget install MSYS2.MSYS2"
    echo "  然后 pacman -S mingw-w64-ucrt-x86_64-g++ mingw-w64-ucrt-x86_64-raylib"
    exit 1
fi

# ---- 2. 选源文件 ----
# D 的模块：engine / game / main（组长）+ player（C）+ monster / ui / random_maze（D）
SOURCES="src/engine.cpp src/game.cpp src/main.cpp src/player.cpp src/monster.cpp src/ui.cpp src/random_maze.cpp src/cell_maze.cpp"

# B 的模块：正式实现优先，没有就用 reference 顶替
if [ -f "src/map.cpp" ] && [ -f "src/path.cpp" ]; then
    echo "[2/4] B 的模块：用正式实现 src/map.cpp src/path.cpp"
    SOURCES="$SOURCES src/map.cpp src/path.cpp"
else
    echo "[2/4] B 的模块：暂用 reference 顶替（B 交付后自动切换）"
    SOURCES="$SOURCES reference/reference_map.cpp reference/reference_path.cpp"
fi

# ---- 3. 编译 ----
echo "[3/4] 编译中..."
# shellcheck disable=SC2086
"$CXX" -std=gnu++17 -Wall -Wextra -O2 \
    -Iinclude $RAYLIB_INC \
    $SOURCES \
    -o bin/maze_game.exe \
    $RAYLIB_LIB -lopengl32 -lgdi32 -lwinmm -lpthread

# ---- 4. 收尾 ----
if [ "$RAYLIB_STATIC" = "1" ]; then
    # 静态库版本的 raylib 仍然需要 glfw3.dll
    [ -f "sdk/glfw3.dll" ] && cp -f sdk/glfw3.dll bin/ 2>/dev/null || true
else
    for dll in "$PREFIX/bin/libraylib.dll" "$PREFIX/bin/glfw3.dll"; do
        [ -f "$dll" ] && cp -f "$dll" bin/ 2>/dev/null || true
    done
fi

echo "[4/4] 完成"
echo ""
echo "============================================================"
echo " 编译成功！"
echo " 产物: bin/maze_game.exe"
echo " 运行: bin/maze_game.exe assets/maze_20x20.txt"
echo "============================================================"
