/* ============================================================
 * reference_player.c —— 【参考实现 · 非编译产物】
 * 归属：成员C（玩法与角色）
 *
 * ★★★ 不参与主工程编译 ★★★
 *
 * 要实现的规则：
 *   1. 方向键控制小人上下左右移动，一次走一格
 *   2. 不能穿墙
 *   3. 草地：移动变慢
 *   4. 熔岩：第一次踩不死，第二次踩判定失败
 *   5. 走到终点：胜利
 * ============================================================ */
#include "maze.h"
#include "log.h"

/* 移动速度常量：普通格子走一格要多久（秒） */
#define MOVE_TIME_NORMAL 0.14f
#define MOVE_TIME_GRASS  0.42f   /* 草地慢 3 倍 */
#define LAVA_LIMIT       2       /* 踩第 2 次熔岩才死 */

/* ------------------------------------------------------------
 * Player_Init —— 初始化
 * ------------------------------------------------------------ */
void Player_Init(Player *p, const Map *map, Vec2i start)
{
    if (p == NULL) return;
    (void)map;

    p->pos          = start;
    p->moveTimer    = 0.0f;
    p->lavaHits     = 0;
    p->dead         = false;
    p->reachedGoal  = false;
}

/* ------------------------------------------------------------
 * Player_Reset —— 复位到起点
 * ------------------------------------------------------------ */
void Player_Reset(Player *p)
{
    if (p == NULL) return;
    p->moveTimer   = 0.0f;
    p->lavaHits    = 0;
    p->dead        = false;
    p->reachedGoal = false;
    /* 注意：pos 由调用方（game.c）设回 map.start，
       因为 Player 自己不知道起点在哪。 */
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
 * Player_Update —— 每帧更新
 *
 * 关键点：moveTimer 是"节流"，让小人不是按住方向键就瞬间跑到底，
 *         而是每 MOVE_TIME_NORMAL 秒走一格。草地上走得更慢。
 * ------------------------------------------------------------ */
void Player_Update(Player *p, const Map *map, float dt)
{
    if (p == NULL || map == NULL) return;
    if (p->dead || p->reachedGoal) return;

    /* ---- 1. 计时器推进 ---- */
    p->moveTimer -= dt;

    /* ---- 2. 判断当前是否想移动（有方向键按下） ---- */
    Vec2i dir = VEC2I(0, 0);
    if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W))    dir = VEC2I( 0, -1);
    if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S))  dir = VEC2I( 0,  1);
    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))  dir = VEC2I(-1,  0);
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) dir = VEC2I( 1,  0);

    /* 没按方向键，或者还在冷却中 -> 不动 */
    if (dir.x == 0 && dir.y == 0) return;
    if (p->moveTimer > 0.0f) return;

    /* ---- 3. 目标格是否合法 ---- */
    int nx = p->pos.x + dir.x;
    int ny = p->pos.y + dir.y;

    if (!Map_IsInBounds(map, nx, ny)) return;          /* 出界，不动 */

    TileType t = Map_GetTile(map, nx, ny);
    if (t == TILE_WALL) return;                       /* 撞墙，不动 */

    /* ---- 4. 走过去 ---- */
    p->pos.x = nx;
    p->pos.y = ny;

    /* ---- 5. 落地判定 ---- */
    if (t == TILE_GRASS) {
        /* 草地：走得慢 */
        p->moveTimer = MOVE_TIME_GRASS;
    } else {
        p->moveTimer = MOVE_TIME_NORMAL;
    }

    if (t == TILE_LAVA) {
        p->lavaHits++;
        MZ_LOG_INFO( "[Player] 踩到熔岩，第 %d 次", p->lavaHits);
        if (p->lavaHits >= LAVA_LIMIT) {
            p->dead = true;
            MZ_LOG_INFO( "[Player] 熔岩踩满 %d 次，失败！", LAVA_LIMIT);
        } else {
            /* 第一次踩到：不死，但也别立刻能继续跑，给个惩罚停顿 */
            p->moveTimer = MOVE_TIME_NORMAL * 2.0f;
        }
    }

    if (t == TILE_END) {
        p->reachedGoal = true;
        MZ_LOG_INFO( "[Player] 到达终点，胜利！");
    }
}
