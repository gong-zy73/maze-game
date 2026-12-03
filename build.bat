@echo off
REM ============================================================
REM  build.bat  —— Windows 一键编译脚本（成员A 维护）
REM
REM  用法：
REM    双击运行本文件，或在终端执行  build.bat
REM  产物：
REM    bin\maze_game.exe
REM
REM  依赖：MSYS2 UCRT64 工具链 + raylib
REM    安装见 docs\环境搭建教程.md 第 1 章
REM ============================================================
setlocal

echo ============================================================
echo   迷宫游戏 - 一键编译
echo ============================================================
echo.

REM ---- 1. 找 MSYS2 的 UCRT64 环境 ----
if exist "C:/msys64/ucrt64.exe" goto :found
if exist "C:/msys64/msys2.exe" goto :found
echo [错误] 没有找到 MSYS2。
echo.
echo 请先按 docs\环境搭建教程.md 第 1 章安装 MSYS2：
echo   winget install MSYS2.MSYS2
echo 或者到 https://www.msys2.org/ 下载安装。
echo.
pause
exit /b 1

:found
echo [1/3] 使用 MSYS2 UCRT64 工具链
echo.

REM ---- 2. 调用 bash 编译 ----
set MSYSTEM=UCRT64
set CHERE_INVOKING=1
call C:/msys64/usr/bin/bash.exe -lc "cd '$(cygpath -u %~dp0)' && ./tools/build.sh"

if errorlevel 1 goto :failed

echo.
echo [3/3] 编译成功！
echo.
echo 运行方式：双击 bin\maze_game.exe
echo 或在终端执行：bin\maze_game.exe
echo.
pause
exit /b 0

:failed
echo.
echo [错误] 编译失败，请查看上面的错误信息。
echo 常见原因：
echo   1. 没装 raylib：在 MSYS2 UCRT64 终端执行 pacman -S mingw-w64-ucrt-x86_64-raylib
echo   2. 没装 gcc：    pacman -S mingw-w64-ucrt-x86_64-gcc
echo.
pause
exit /b 1
