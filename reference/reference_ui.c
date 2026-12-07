/* ============================================================
 * reference_ui.c —— 【参考实现 · 非编译产物】
 * 归属：成员D（AI、界面与测试）
 *
 * ★★★ 不参与主工程编译 ★★★
 *
 * UI 要做的事：
 *   1. 开始界面：提示按空格开始
 *   2. HUD：显示步数、熔岩次数、路径提示开关
 *   3. 胜利 / 失败界面
 * ============================================================ */
#include "maze.h"
#include "log.h"

/* ------------------------------------------------------------
 * UI_DrawStartScreen —— 开始界面
 * ------------------------------------------------------------ */
void UI_DrawStartScreen(void)
{
    /* 半透明黑底，把游戏盖住 */
    DrawRectangle(0, 0, Engine_GetScreenW(), Engine_GetScreenH(), (Color){ 20, 24, 34, 255 });

    DrawText("MAZE GAME", Engine_GetScreenW() / 2 - 155, 200, 60, RAYWHITE);
    DrawText("迷宫游戏", Engine_GetScreenW() / 2 - 80, 270, 30, GOLD);

    DrawText("Press SPACE to start", Engine_GetScreenW() / 2 - 130, 350, 26, GREEN);

    DrawText("Move: Arrow Keys / WASD", Engine_GetScreenW() / 2 - 110, 420, 20, GRAY);
    DrawText("Toggle Hint: H", Engine_GetScreenW() / 2 - 60, 450, 20, GRAY);
    DrawText("Restart: R", Engine_GetScreenW() / 2 - 40, 480, 20, GRAY);

    DrawText("Made by Software Engineering - Group 4",
             Engine_GetScreenW() / 2 - 145, 600, 18, (Color){ 120, 130, 150, 255 });
}

/* ------------------------------------------------------------
 * UI_DrawHUD —— 游戏内信息栏
 * ------------------------------------------------------------ */
void UI_DrawHUD(const Map *map, const Player *p, const Monster *m, bool hintOn)
{
    (void)map;
    (void)m;

    /* 顶部信息条 */
    DrawRectangle(0, 0, Engine_GetScreenW(), 60, (Color){ 18, 20, 28, 255 });

    char buf[128];

    snprintf(buf, sizeof(buf), "Lava: %d/2", p->lavaHits);
    DrawText(buf, 20, 20, 22, (p->lavaHits >= 1) ? ORANGE : GRAY);

    snprintf(buf, sizeof(buf), "Hint: %s", hintOn ? "ON" : "OFF (H)");
    DrawText(buf, 200, 20, 22, hintOn ? GOLD : GRAY);

    snprintf(buf, sizeof(buf), "Goal: (%d,%d)", p->pos.x, p->pos.y);
    DrawText(buf, 420, 20, 22, (Color){ 160, 170, 190, 255 });

    DrawText("H: hint   R: restart   ESC: quit", 640, 22, 18, (Color){ 110, 120, 140, 255 });
}

/* ------------------------------------------------------------
 * UI_DrawWinScreen —— 胜利
 * ------------------------------------------------------------ */
void UI_DrawWinScreen(const Player *p)
{
    DrawRectangle(0, 0, Engine_GetScreenW(), Engine_GetScreenH(), (Color){ 0, 0, 0, 190 });

    DrawText("YOU WIN!", Engine_GetScreenW() / 2 - 140, 280, 60, GREEN);
    DrawText("恭喜通关！", Engine_GetScreenW() / 2 - 80, 350, 30, RAYWHITE);

    char buf[64];
    snprintf(buf, sizeof(buf), "Lava hits: %d", p->lavaHits);
    DrawText(buf, Engine_GetScreenW() / 2 - 55, 400, 22, GRAY);

    DrawText("Press R to restart", Engine_GetScreenW() / 2 - 90, 460, 22, GRAY);
}

/* ------------------------------------------------------------
 * UI_DrawLoseScreen —— 失败
 * ------------------------------------------------------------ */
void UI_DrawLoseScreen(const Player *p)
{
    DrawRectangle(0, 0, Engine_GetScreenW(), Engine_GetScreenH(), (Color){ 40, 0, 0, 190 });

    DrawText("GAME OVER", Engine_GetScreenW() / 2 - 150, 280, 60, RED);
    DrawText("游戏结束", Engine_GetScreenW() / 2 - 60, 350, 30, RAYWHITE);

    const char *reason = (p->lavaHits >= 2) ? "You touched lava twice"
                                              : "The monster caught you";
    DrawText(reason, Engine_GetScreenW() / 2 - 100, 400, 22, GRAY);

    DrawText("Press R to restart", Engine_GetScreenW() / 2 - 90, 460, 22, GRAY);
}
