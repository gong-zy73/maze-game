/* ============================================================
 * ui.h  —— 界面 / HUD 模块接口（D 负责实现）
 * 归属：接口由成员A 定义，**实现由成员D 完成**（src/ui.c）
 * ============================================================ */
#ifndef MAZE_UI_H
#define MAZE_UI_H

#include "types.h"
#include "map.h"
#include "player.h"
#include "monster.h"

/* 开始界面：提示"按空格开始游戏"。 */
void UI_DrawStartScreen(void);

/* 游戏内 HUD：步数、熔岩次数、路径提示开关状态、胜负提示文字。 */
void UI_DrawHUD(const Map *map, const Player *p, const Monster *m, bool hintOn);

/* 胜利界面 */
void UI_DrawWinScreen(const Player *p);

/* 失败界面 */
void UI_DrawLoseScreen(const Player *p);

#endif /* MAZE_UI_H */
