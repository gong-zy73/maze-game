/* ============================================================
 * stub_ui.c —— 【临时存根】界面 / HUD 模块
 * 归属：成员D
 *
 * ★★★ 重要 ★★★
 * D 同学请：
 *   1. 新建 src/ui.c 实现 ui.h 里 4 个函数
 *   2. 删除本文件 src/stub_ui.c（否则链接重复定义）
 *   3. 提交信息：feat(ui): 实现开始界面与 HUD 显示
 * ============================================================ */
#include "maze.h"
#include <stdio.h>

void UI_DrawStartScreen(void)
{
    DrawText("MAZE GAME", Engine_GetScreenW() / 2 - 110, 220, 40, RAYWHITE);
    DrawText("Press SPACE to start", Engine_GetScreenW() / 2 - 105, 300, 24, GOLD);
    DrawText("Move: Arrow Keys", Engine_GetScreenW() / 2 - 90, 350, 20, GRAY);
}

void UI_DrawHUD(const Map *map, const Player *p, const Monster *m, bool hintOn)
{
    (void)map; (void)m;
    char hp[32];
    /* 血量：满血绿色，掉血变红，让玩家一眼看到还剩几条命 */
    snprintf(hp, sizeof(hp), "HP %d/%d", p->hp, PLAYER_MAX_HP);
    DrawText(hp, 20, 18, 24, p->hp > 1 ? GREEN : RED);
    DrawText(hintOn ? "HINT: ON" : "HINT: OFF", 780, 20, 20, GRAY);
    DrawText("G random map   R restart   ESC quit", 20, 48, 18, (Color){ 150, 158, 172, 255 });
}

void UI_DrawWinScreen(const Player *p)
{
    (void)p;
    DrawRectangle(0, 0, Engine_GetScreenW(), Engine_GetScreenH(), Fade(BLACK, 0.7f));
    DrawText("YOU WIN!", Engine_GetScreenW() / 2 - 100, 300, 48, GREEN);
    DrawText("Press R to restart", Engine_GetScreenW() / 2 - 90, 380, 22, GRAY);
    DrawText("Press ESC to quit", Engine_GetScreenW() / 2 - 85, 415, 22, GRAY);
}

void UI_DrawLoseScreen(const Player *p)
{
    (void)p;
    DrawRectangle(0, 0, Engine_GetScreenW(), Engine_GetScreenH(), Fade(BLACK, 0.7f));
    DrawText("GAME OVER", Engine_GetScreenW() / 2 - 110, 300, 48, RED);
    DrawText("Press R to restart", Engine_GetScreenW() / 2 - 90, 380, 22, GRAY);
    DrawText("Press ESC to quit", Engine_GetScreenW() / 2 - 85, 415, 22, GRAY);
}
