/* ============================================================
 * player.c  —— 小人（玩家角色）模块实现
 * 归属：成员C（玩法与角色）
 *
 * 本文件只实现 include/player.h 里声明的 4 个函数：
 *   Player_Init / Player_Update / Player_Reset / Player_IsAlive
 *
 * 设计要点：
 *   1. 一次只走一格：用 moveTimer 做节流，冷却没走完不许动，
 *      所以按住方向键也不会一帧窜出去好几格。
 *   2. 能不能走由"目标格"决定：越界、墙 一律不动；
 *      其余地块（地板/草地/熔岩/终点）都可以踩进去。
 *   3. 本模块只产出"状态"，不决定胜负：
 *      dead / reachedGoal 两个标志交给 game.c 去流转状态机。
 * ============================================================ */
#include "maze.h"

/* 走一格需要的时间（秒）。数值越小，手感越快。 */
#define MOVE_TIME_NORMAL 0.14f

/* ------------------------------------------------------------
 * Player_Init —— 出生在起点
 * ------------------------------------------------------------ */
void Player_Init(Player *p, const Map *map, Vec2i start)
{
    if (p == NULL) return;
    (void)map;   /* 出生位置由调用方给，本模块不需要地图 */

    p->pos          = start;
    p->moveTimer    = 0.0f;
    p->lavaHits     = 0;
    p->dead         = false;
    p->reachedGoal  = false;
}

/* ------------------------------------------------------------
 * Player_Reset —— 重开时清空计数
 *
 * 注意：pos 不在这里设回起点，因为 Player 结构里没存起点坐标，
 *       game.c 会在 Player_Reset 之后自己写 pos = map.start。
 * ------------------------------------------------------------ */
void Player_Reset(Player *p)
{
    if (p == NULL) return;

    p->moveTimer   = 0.0f;
    p->lavaHits    = 0;
    p->dead        = false;
    p->reachedGoal = false;
}

/* ------------------------------------------------------------
 * Player_IsAlive —— 是否还在游戏中
 * ------------------------------------------------------------ */
bool Player_IsAlive(const Player *p)
{
    if (p == NULL) return false;
    return !p->dead && !p->reachedGoal;
}

/* ------------------------------------------------------------
 * 读方向键。返回这一帧想走的方向（没按方向键返回 (0,0)）。
 *
 * 同时按下多个键时，按"上、下、左、右"的先后顺序取第一个，
 * 避免像简单 if 串联那样被最后一个判断覆盖掉。
 * ------------------------------------------------------------ */
static Vec2i ReadDirection(void)
{
    if (IsKeyDown(KEY_UP)    || IsKeyDown(KEY_W)) return VEC2I( 0, -1);
    if (IsKeyDown(KEY_DOWN)  || IsKeyDown(KEY_S)) return VEC2I( 0,  1);
    if (IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_A)) return VEC2I(-1,  0);
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) return VEC2I( 1,  0);
    return VEC2I(0, 0);
}

/* ------------------------------------------------------------
 * Player_Update —— 每帧更新
 * ------------------------------------------------------------ */
void Player_Update(Player *p, const Map *map, float dt)
{
    if (p == NULL || map == NULL) return;

    /* 已经死掉或已经赢了，就不再处理输入，人物定在原地 */
    if (p->dead || p->reachedGoal) return;

    /* ---- 1. 冷却计时器往前走 ---- */
    p->moveTimer -= dt;

    /* ---- 2. 这一帧有没有想走的方向 ---- */
    Vec2i dir = ReadDirection();
    if (dir.x == 0 && dir.y == 0) return;    /* 没按键，站着不动 */

    /* ---- 3. 冷却还没结束，这一帧不许动 ---- */
    if (p->moveTimer > 0.0f) return;

    /* ---- 4. 目标格合法性检查 ---- */
    int nx = p->pos.x + dir.x;
    int ny = p->pos.y + dir.y;

    /* 出地图一律不动（Map_GetTile 越界也会返回墙，双保险） */
    if (!Map_IsInBounds(map, nx, ny)) return;

    TileType target = Map_GetTile(map, nx, ny);
    if (target == TILE_WALL) return;         /* 撞墙，不动 */

    /* ---- 5. 走过去 ---- */
    p->pos.x = nx;
    p->pos.y = ny;

    /* ---- 6. 落地后按地块决定下一步的冷却 ---- */
    p->moveTimer = MOVE_TIME_NORMAL;
}
