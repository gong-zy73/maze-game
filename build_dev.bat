@echo off
chcp 65001 >nul
cd /d %~dp0

rem ============================================================
rem  build_dev.bat -- dev build that actually runs (maintained by Member C)
rem
rem  Why: B's map/path and D's monster in src\ are still stubs,
rem       so a build from src\ only cannot load a map and the monster
rem       never moves. This script links reference\ implementations
rem       for those modules so the repo always has a playable exe.
rem
rem  NOT the final deliverable. Once B and D commit real modules,
rem  build from src\ only (see build.bat).
rem ============================================================

gcc src\engine.c src\game.c src\main.c src\player.c src\stub_ui.c reference\reference_map.c reference\reference_path.c reference\reference_monster.c -o bin\maze_game_dev.exe -I include -I C:\mingw64\include -L C:\mingw64\lib -lraylibdll -lopengl32 -lgdi32 -lwinmm

if errorlevel 1 (
  echo [FAIL] compile error
  exit /b 1
)

if not exist bin\raylib.dll copy C:\mingw64\bin\raylib.dll bin\ >nul

echo [OK] bin\maze_game_dev.exe
echo run: bin\maze_game_dev.exe assets\maze0.txt
echo run: bin\maze_game_dev.exe assets\maze_20x20.txt
