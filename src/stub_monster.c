/* ============================================================
 * stub_monster.c —— 【临时存根】怪物 AI 模块
 * 归属：成员D
 *
 * ★★★ 重要 ★★★
 * D 同学请：
 *   1. 新建 src/monster.c 实现 monster.h 里 3 个函数
 *   2. 删除本文件 src/stub_monster.c（否则链接重复定义）
 *   3. 提交信息：feat(monster): 实现怪物追踪 AI 与碰撞判定
 * ============================================================ */
#include "maze.h"

void Monster_Init(Monster *m, const Map *map, Vec2i spawn)
{
    (void)map;
    if (m == NULL) return;
    m->pos = spawn;
    m->moveTimer = 0.0f;
    m->active = false;
    m->caughtPlayer = false;
}

void Monster_Update(Monster *m, const Map *map, const Player *player, float dt)
{
    (void)m; (void)map; (void)player; (void)dt;
}

void Monster_Reset(Monster *m)
{
    if (m == NULL) return;
    m->moveTimer = 0.0f;
    m->active = false;
    m->caughtPlayer = false;
}
