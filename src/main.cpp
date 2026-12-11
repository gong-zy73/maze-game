/* ============================================================
 * main.c —— 程序入口
 * 归属：成员A（组长）
 *
 * 整个程序就做三件事：
 *   1. 初始化游戏
 *   2. 主循环：每帧 Update + Draw
 *   3. 退出前清理资源
 *
 * ★ 组的其他人不需要改这个文件 ★
 * ============================================================ */
#include "maze.h"
#include <stdio.h>

/* 默认加载的地图文件。
 * assets/maze0.txt 是老师提供的原版地图（10x10）；
 * assets/maze_20x20.txt 是 B 设计的 20x20 正式地图。
 * 可在命令行传入别的路径：
 *     ./maze_game.exe assets/maze_20x20.txt
 */
#define DEFAULT_MAZE_FILE "assets/maze0.txt"

int main(int argc, char **argv)
{
    const char *mazeFile = (argc > 1) ? argv[1] : DEFAULT_MAZE_FILE;

    MZ_LOG_INFO("[Main] starting maze game, maze file = %s", mazeFile);

    Game game;

    if (!Game_Init(&game, mazeFile)) {
        MZ_LOG_ERR("[Main] initialization failed, exiting.");
        Engine_CloseWindow();
        return 1;
    }

    /* 主循环：WindowShouldClose() 返回 true 时退出（点右上角 X） */
    while (!WindowShouldClose()) {
        Game_Update(&game);
        Game_Draw(&game);
    }

    MZ_LOG_INFO("[Main] game exited normally.");
    Game_Shutdown(&game);
    return 0;
}
