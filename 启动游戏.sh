#!/usr/bin/env bash
# ============================================================
#  启动游戏.sh —— Git Bash / MSYS2 / Linux 下的双击入口
#
#  和 启动游戏.bat 做同样的事：
#    1. 切到工程目录（assets 是相对路径）
#    2. 检查地图文件
#    3. 没编译就自动编译一次
#    4. 补齐运行库 dll
#    5. 启动游戏
#
#  用法：
#    ./启动游戏.sh                          # 默认地图
#    ./启动游戏.sh assets/maze_random_20x20.txt
# ============================================================
set -e
cd "$(dirname "$0")"

EXE="bin/maze_game.exe"
MAP="assets/maze_20x20.txt"
if [ -n "$1" ]; then MAP="$1"; fi

echo "============================================================"
echo "  迷宫游戏 · 一键启动"
echo "============================================================"
echo ""
echo "  地图文件 : $MAP"
echo "  操作     : 空格开始 / 方向键或 WASD 移动 / H 路径提示"
echo "            G 换一张地图 / R 重开 / ESC 退出"
echo ""

# ---- 1. 地图文件 ----
if [ ! -f "$MAP" ]; then
  echo "[错误] 找不到地图文件: $MAP"
  echo "       请确认 assets 目录已经完整解压出来。"
  exit 1
fi

# ---- 2. 游戏程序 ----
if [ ! -f "$EXE" ]; then
  echo "[提示] 没找到已编译的游戏，正在自动编译一次..."
  echo ""
  bash tools/build.sh || { echo "[错误] 编译失败"; exit 1; }
  echo ""
fi

# ---- 3. 运行库 dll ----
[ -f sdk/glfw3.dll ]      && [ ! -f bin/glfw3.dll ]      && cp -f sdk/glfw3.dll bin/ 2>/dev/null || true
[ -f sdk/libraylib.dll ]  && [ ! -f bin/libraylib.dll ]  && cp -f sdk/libraylib.dll bin/ 2>/dev/null || true

# ---- 4. 启动 ----
echo "[启动] $EXE $MAP"
echo ""
if [ -x "$EXE" ]; then
  "./$EXE" "$MAP"
else
  # 没有执行权限时（从 zip 解压常见）用 cmd 调起来
  cmd //c "$EXE" "$MAP"
fi
echo ""
echo "[完成] 游戏已正常退出。"
