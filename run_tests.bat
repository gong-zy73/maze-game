@echo off
chcp 65001 >nul
cd /d %~dp0

rem Player module offline test: no window, no GPU needed.
rem -DMAZE_NO_RAYLIB + tests\fake_input.c feed arrow keys directly.
rem Run from repo root, because the test reads assets\maze0.txt.

gcc tests\player_unit.c tests\fake_input.c src\player.c reference\reference_map.c -DMAZE_NO_RAYLIB -I include -I C:\mingw64\include -o tests\player_unit.exe

if errorlevel 1 (
  echo [FAIL] compile error
  exit /b 1
)

tests\player_unit.exe
echo.
echo [exit code] %errorlevel%   ^(0 = all passed^)
