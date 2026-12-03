/* ============================================================
 * stub_player.c —— 【临时存根】小人角色模块
 * 归属：成员C
 *
 * ★★★ 重要 ★★★
 * C 同学请：
 *   1. 新建 src/player.c 实现 player.h 里 4 个函数
 *   2. 删除本文件 src/stub_player.c（否则链接重复定义）
 *   3. 提交信息：feat(player): 实现方向键移动与草地熔岩机制
 * ============================================================ */
#include "maze.h"

void Player_Init(Player *p, const Map *map, Vec2i start)
{
    (void)map;
    if (p == NULL) return;
    p->pos = start;
    p->moveTimer = 0.0f;
    p->lavaHits = 0;
    p->dead = false;
    p->reachedGoal = false;
}

void Player_Update(Player *p, const Map *map, float dt)
{
    (void)p; (void)map; (void)dt;
}

void Player_Reset(Player *p)
{
    if (p == NULL) return;
    p->moveTimer = 0.0f;
    p->lavaHits = 0;
    p->dead = false;
    p->reachedGoal = false;
}

bool Player_IsAlive(const Player *p)
{
    if (p == NULL) return false;
    return !p->dead && !p->reachedGoal;
}
