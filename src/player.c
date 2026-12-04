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
 *   3. 不同地块踩上去的后果不一样：
 *        地板   —— 正常速度
 *        草地   —— 下一步的冷却变长（走起来更慢）
 *        熔岩   —— 第一次只惩罚停顿，累计第二次判负
 *        终点   —— 立刻置胜利标志
 *   4. 本模块只产出"状态"，不决定胜负：
 *      dead / reachedGoal 两个标志交给 game.c 去流转状态机。
 * ============================================================ */
#include "maze.h"

/* ---------------- 手感参数（调这三个数就能改难度） ---------------- */

/* 走一格需要的时间（秒）。数值越小，手感越快。 */
#define MOVE_TIME_NORMAL 0.14f

/* 草地上的冷却：普通地面的 3 倍，也就是"速度降到三分之一" */
#define MOVE_TIME_GRASS (MOVE_TIME_NORMAL * 3.0f)

/* 踩进熔岩后的惩罚停顿：1 秒，约等于普通地面的 7 倍。
   说明书里熔岩的行走代价是 1000（最贵的地块），原来只给 2 倍停顿
   会出现"熔岩比平地走得还快"的矛盾，答辩容易被问。 */
#define MOVE_TIME_LAVA 1.0f

/* 踩几次熔岩判定失败（说明书要求：第一次不死，第二次失败） */
#define LAVA_LIMIT 2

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
    p->hp           = PLAYER_MAX_HP;
    p->invincibleTimer = 0.0f;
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
    p->hp          = PLAYER_MAX_HP;
    p->invincibleTimer = 0.0f;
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
 * ApplyTileEffect —— 踩上某块地之后的结算
 *
 * 分成"冷却收尾"和"状态判定"两件事，逻辑集中在这里，
 * 以后要加新地块（比如冰面、传送门），只改这一个函数。
 * ------------------------------------------------------------ */
static void ApplyTileEffect(Player *p, TileType tile)
{
    switch (tile) {
    case TILE_GRASS:
        /* 草地：踩上去之后，下一步要等更久 */
        p->moveTimer = MOVE_TIME_GRASS;
        break;

    case TILE_LAVA:
        p->lavaHits++;
        MZ_LOG_INFO("[Player] 踩到熔岩，第 %d 次", p->lavaHits);

        if (p->lavaHits >= LAVA_LIMIT) {
            /* 第二次：直接判负 */
            p->dead = true;
            MZ_LOG_INFO("[Player] 熔岩踩满 %d 次，判负", LAVA_LIMIT);
        } else {
            /* 第一次：不死，但要停顿一下作为惩罚 */
            p->moveTimer = MOVE_TIME_LAVA;
            MZ_LOG_INFO("[Player] 熔岩惩罚停顿 %.2fs", (double)MOVE_TIME_LAVA);
        }
        break;

    case TILE_END:
        /* 终点：置胜利标志，game.c 会切到 WIN 状态 */
        p->reachedGoal = true;
        p->moveTimer   = MOVE_TIME_NORMAL;
        MZ_LOG_INFO("[Player] 到达终点 (steps 由 game.c 统计)");
        break;

    default:
        /* 地板等：正常速度 */
        p->moveTimer = MOVE_TIME_NORMAL;
        break;
    }
}

/* ------------------------------------------------------------
 * Player_Update —— 每帧更新
 * ------------------------------------------------------------ */
void Player_Update(Player *p, const Map *map, float dt)
{
    if (p == NULL || map == NULL) return;

    /* 已经死掉或已经赢了，就不再处理输入，人物定在原地 */
    if (p->dead || p->reachedGoal) return;

    /* 被怪物撞过之后的短暂无敌计时 */
    if (p->invincibleTimer > 0.0f) p->invincibleTimer -= dt;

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

    /* ---- 6. 终点判定：跟 map->end 比坐标，不能只看地块类型 ★★
     * 地图加载时会把文件里的 -2（终点）转成普通地板存进数组，
     * 只在 map->end 里留下坐标（见 map.h 的接口说明）。
     * 所以这里必须用坐标比对，否则永远判不出胜利。            */
    if (nx == map->end.x && ny == map->end.y) {
        p->reachedGoal = true;
        p->moveTimer   = MOVE_TIME_NORMAL;
        MZ_LOG_INFO("[Player] 到达终点 (%d,%d)，判胜", nx, ny);
        return;
    }

    /* ---- 7. 其余地块结算冷却与状态 ---- */
    ApplyTileEffect(p, target);
}
