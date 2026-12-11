@echo off
REM ============================================================
REM  启动游戏.bat —— 双击即玩（成员D）
REM
REM  之前要玩这个游戏得在命令行里敲：
REM      bin\maze_game.exe assets\maze_20x20.txt
REM  现在直接双击本文件就行，它会自己：
REM      1. 切到工程目录（assets 资源用的是相对路径）
REM      2. 检查地图文件在不在
REM      3. 检查游戏 exe 在不在；不在就自动调用 build.bat 编译一次
REM      4. 检查运行库 dll 在不在；不在就从 sdk 复制过去
REM      5. 启动游戏，并把操作说明打在前面
REM
REM  可以带参数启动指定地图：
REM      启动游戏.bat assets\maze_random_20x20.txt
REM
REM  ★★ 编码说明（改这个文件前务必看一下）★★
REM    本文件必须存成 GBK + CRLF。
REM    存成 UTF-8 的话，中文版 cmd.exe 会把脚本解析崩：
REM    它按"字符"而不是"字节"记文件偏移，多字节字符一多整行就被截断。
REM    改完请跑 python tools\write_bat.py 重新生成，别手动另存。
REM ============================================================
setlocal
REM 先记下当前控制台码页，游戏结束后还原回去
for /f "tokens=2 delims=:" %%a in ('chcp') do set "OLDCP=%%a"
set "OLDCP=%OLDCP: =%"
cd /d "%~dp0"
title 迷宫游戏 - 启动器

set "EXE=bin\maze_game.exe"
set "MAP=assets\maze_20x20.txt"
if not "%~1"=="" set "MAP=%~1"

echo ============================================================
echo   迷宫游戏 - 一键启动
echo ============================================================
echo.
echo   地图文件 : %MAP%
echo   操作     : 空格开始 / 方向键或 WASD 移动 / H 路径提示
echo              G 换一张地图 / R 重开 / ESC 退出
echo.

REM ---------- 1. 地图文件 ----------
if not exist "%MAP%" (
  echo [错误] 找不到地图文件: %MAP%
  echo.
  echo 请确认解压时把 assets 目录一起解出来了。
  echo 如果地图文件被杀毒软件隔离了，去"安全中心 - 允许列表"放行一下。
  echo.
  pause
  exit /b 1
)

REM ---------- 2. 游戏程序 ----------
if not exist "%EXE%" (
  echo [提示] 没找到已编译的游戏，正在自动编译一次...
  echo.
  call build.bat
  if not exist "%EXE%" (
    echo.
    echo [错误] 编译失败。
    echo 没有 g++ 的话请先装 MSYS2： winget install MSYS2.MSYS2
    echo 然后在 MSYS2 里执行：
    echo     pacman -S mingw-w64-ucrt-x86_64-g++ mingw-w64-ucrt-x86_64-raylib
    echo.
    pause
    exit /b 1
  )
  echo.
)

REM ---------- 3. 运行库 dll ----------
if exist sdk\glfw3.dll if not exist bin\glfw3.dll copy /y sdk\glfw3.dll bin\ >nul
if exist sdk\libraylib.dll if not exist bin\libraylib.dll copy /y sdk\libraylib.dll bin\ >nul

REM ---------- 4. 启动 ----------
echo [启动] %EXE% %MAP%
echo.
REM 游戏自己的日志是 UTF-8 的中文，这里切一下码页免得乱码
chcp 65001 >nul
"%EXE%" "%MAP%"
set "RC=%errorlevel%"

if not "%RC%"=="0" (
  echo.
  echo [错误] 游戏异常退出，错误码 %RC%。
  echo 常见原因：
  echo   1^) 缺少 dll - 把 sdk 目录里的 dll 复制到 bin 目录即可
  echo   2^) 被杀毒软件拦截 - 在"安全中心 - 允许列表"里把 exe 放行
  echo   3^) 显卡驱动不支持 OpenGL 2.1 - 升级一下显卡驱动
  echo.
  pause
  chcp %OLDCP% >nul
  exit /b %RC%
)

chcp %OLDCP% >nul
echo.
echo [完成] 游戏已正常退出。
pause
endlocal
