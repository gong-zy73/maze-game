/* ============================================================
 * reference_monster.c —— 【参考实现 · 非编译产物】
 * 归属：成员D（AI、界面与测试）
 *
 * ★★★ 不参与主工程编译 ★★★
 *
 * 怪物规则：每走一步都沿着"朝小人当前的最短路方向"移动。
 *
 * 实现思路（最简单且符合规则的做法）：
 *   每到怪物该动的时刻：
 *     1. 用 B 的 Path_FindShortest 算出"从怪物当前位置到小人位置"的最短路
 *     2. 取这条路的第 2 个点（points[1]）作为下一步方向
 *     3. 移动过去
 *   这种"每步重算"的方式最直白，且天然满足规则。
 *
 * 性能说明：每步算一次 Dijkstra，20x20=400 格，O(V^2)=16万次运算，
 *           怪物每 0.3 秒走一步，CPU 占用极低，完全够用。
 * ============================================================ */
#include "maze.h"
#include "log.h"

/* 怪物移动间隔（秒）—— 比玩家慢，玩家有逃跑机会
   玩家 0.14 秒一格，这里 0.75 秒一格，大约慢五倍；
   之前 0.30 / 0.45 时怪物贴得太紧，新手反应不过来。 */
#define MONSTER_MOVE_TIME 0.75f

/* ------------------------------------------------------------
 * Monster_Init —— 初始化
 * ------------------------------------------------------------ */
void Monster_Init(Monster *m, const Map *map, Vec2i spawn)
{
    if (m == NULL) return;
    (void)map;

    m->pos           = spawn;
    m->moveTimer     = 0.0f;
    m->active        = false;   /* 开始界面时不行动 */
    m->caughtPlayer  = false;
}

/* ------------------------------------------------------------
 * Monster_Reset —— 复位
 * ------------------------------------------------------------ */
void Monster_Reset(Monster *m)
{
    if (m == NULL) return;
    m->moveTimer    = 0.0f;
    m->active       = false;
    m->caughtPlayer = false;
    /* pos 由 game.c 设置回出生点 */
}

/* ------------------------------------------------------------
 * Monster_Update —— 每帧更新
 * ------------------------------------------------------------ */
void Monster_Update(Monster *m, const Map *map, const Player *player, float dt)
{
    if (m == NULL || map == NULL || player == NULL) return;
    if (!m->active || m->caughtPlayer) return;

    /* --- 1. 已经抓到人就不用动了 --- */
    if (m->pos.x == player->pos.x && m->pos.y == player->pos.y) {
        m->caughtPlayer = true;
        MZ_LOG_INFO( "[Monster] 抓到小人了！");
        return;
    }

    /* --- 2. 计时器 --- */
    m->moveTimer -= dt;
    if (m->moveTimer > 0.0f) return;
    m->moveTimer = MONSTER_MOVE_TIME;

    /* --- 3. 算从怪物到小人的最短路 --- */
    static Path route;              /* static 避免反复分配栈空间 */
    Path_Clear(&route);

    if (!Path_FindShortest(map, m->pos, player->pos, &route)) {
        /* 走不到（理论上不会，因为地图连通）*/
        MZ_LOG_WARN( "[Monster] 无路可走，原地等待");
        return;
    }

    /* --- 4. 沿路径走一步 --- */
    if (route.count >= 2) {
        Vec2i next = route.points[1];      /* points[0] 是当前位置 */
        m->pos = next;
    } else if (route.count == 1) {
        /* 已经在同一格（上面已判过，兜底）*/
        m->caughtPlayer = true;
        return;
    }

    /* --- 5. 移动后立刻检查是否抓到人 --- */
    if (m->pos.x == player->pos.x && m->pos.y == player->pos.y) {
        m->caughtPlayer = true;
        MZ_LOG_INFO( "[Monster] 抓到小人了！");
    }
}
