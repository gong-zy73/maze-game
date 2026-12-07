/* ============================================================
 * monster.h  —— 怪物 AI 模块接口（D 负责实现）
 * 归属：接口由成员A 定义，**实现由成员D 完成**（src/monster.c）
 *
 * 规则（说明书要求）：
 *   - 怪物每走一步都沿着"朝小人当前的最短路方向"移动
 *   - 也就是说：怪物每步都重新算一次 Dijkstra，
 *     然后朝 cost 更低的那个相邻格走一步（实现简单、可预测）
 *   - 怪物和小人占据同一格 => 玩家失败
 * ============================================================ */
#ifndef MAZE_MONSTER_H
#define MAZE_MONSTER_H

#include "types.h"
#include "map.h"
#include "player.h"

typedef struct {
    Vec2i pos;         /* 当前所在格 */
    float  moveTimer;  /* 移动冷却计时器（秒） */
    bool   active;     /* 是否开始行动（开始界面时为 false） */
    bool   caughtPlayer;/* 是否已经抓到小人 */
} Monster;

/* 初始化：放到出生点 */
void Monster_Init(Monster *m, const Map *map, Vec2i spawn);

/* 每帧调用。内部负责朝小人方向走一步，并检查是否抓到小人 */
void Monster_Update(Monster *m, const Map *map, const Player *player, float dt);

/* 复位到出生点 */
void Monster_Reset(Monster *m);

#endif /* MAZE_MONSTER_H */
