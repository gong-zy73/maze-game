@echo off
REM ============================================================
REM  创建桌面快捷方式.bat —— 在桌面放一个"迷宫游戏"图标
REM
REM  双击本文件，会在桌面创建一个快捷方式，图标名"迷宫游戏"，
REM  以后想玩就双击桌面那个图标，不用再翻工程目录。
REM
REM  ★ 两个坑（都踩过）★
REM    1) 本文件必须存成 GBK + CRLF，否则 cmd.exe 会把脚本解析崩。
REM    2) 中文路径不能直接塞进 powershell -Command 的命令行 ——
REM       那条路走的是 ANSI 码页，中文会被弄乱码。
REM       所以这里把中文路径放进环境变量再由 PowerShell 读，
REM       环境变量走 Unicode 通道，保证路径一个字符都不丢。
REM ============================================================
setlocal
cd /d "%~dp0"
title 创建桌面快捷方式

if not exist "启动游戏.bat" (
  echo [错误] 找不到 启动游戏.bat，请在本工程目录下运行本脚本。
  pause
  exit /b 1
)

REM ---- 用环境变量把中文路径交给 PowerShell（Unicode 安全）----
REM  ★ 整条命令必须写在一行 ★
REM    之前用 ^ 换行续接，结果 ^ 被原样传进了 PowerShell：
REM    cmd 在双引号里不处理 ^ 转义，报 "^ 不是 cmdlet"。
REM    另外中文路径不能直接进命令行（那条路走 ANSI 码页，中文会乱码），
REM    所以中文路径一律通过环境变量传（环境变量走 Unicode 通道）。
set "LAUNCH_BAT=%~dp0启动游戏.bat"
set "LAUNCH_DIR=%~dp0"
set "LAUNCH_NAME=迷宫游戏"

powershell -NoProfile -ExecutionPolicy Bypass -Command "$d=[Environment]::GetFolderPath('Desktop'); $p=Join-Path $d ($env:LAUNCH_NAME + '.lnk'); $s=(New-Object -ComObject WScript.Shell).CreateShortcut($p); $s.TargetPath=$env:LAUNCH_BAT; $s.WorkingDirectory=$env:LAUNCH_DIR; $s.Description='Maze Game'; $s.Save(); Write-Host ('Shortcut created: ' + $p)"

if errorlevel 1 (
  echo.
  echo [错误] 创建快捷方式失败（PowerShell 被系统策略限制了）。
  echo 替代做法：右键 启动游戏.bat - 发送到 - 桌面快捷方式。
  echo.
  pause
  exit /b 1
)

echo.
echo 以后双击桌面上的"迷宫游戏"图标就能直接开玩。
echo.
pause
endlocal
