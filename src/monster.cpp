/* ============================================================
 * monster.cpp —— 怪物 AI 模块实现
 * 归属：成员D（AI、界面与测试）
 *
 * 本文件实现 include/monster.h 里声明的函数：
 *   Monster_Init / Monster_Update / Monster_Reset
 *   Monster_ChooseSpawn（成员D 新增）/ Monster_SetStepTime
 *
 * ★ 需求对照（成员D 的任务书）★
 *   1) 怪物每 0.3～0.5 秒移动一步
 *      -> MONSTER_MOVE_MIN / MONSTER_MOVE_MAX，每步在区间里随机取
 *   2) 调用 B 的最短路函数（起点=怪物，终点=小人），取路径的第 1 步走过去
 *      -> Path_FindShortest(map, m->pos, player->pos, &route)，走 route.points[1]
 *   3) 小人走到同格触发失败（和 C 的状态机对接）
 *      -> 置 m->caughtPlayer，由 game.c 统一裁决（扣血 / 判负）
 *   4) 无路可走就原地等待
 *      -> 找不到路径时 return，日志只打第一次，避免刷屏
 *   5) 不能穿墙
 *      -> 落点再查一次 Map_GetTile，墙和熔岩都不踩
 *   6) 用图片素材把怪物画出来，每帧 DrawTexture
 *      -> 引擎层 Engine_DrawSpriteFrame 用 slime.png 精灵图；
 *         贴图缺失时引擎自动降级成纯色方块，不会白屏
 *
 * 实现要点（答辩可能被问）：
 *   1. 为什么"每步重算"而不是缓存一条路径？
 *      小人随时改变方向，缓存路径立刻过期。每步重算一次 Dijkstra
 *      在 20x20 = 400 格上是 O(V^2) = 16 万次比较，
 *      0.4 秒一次，CPU 占用可以忽略，
 *      换来的是"怪物永远贴着小人当前的最短路走"。
 *   2. 为什么步长间隔要随机？
 *      固定 0.4 秒会让怪物像节拍器，玩家很容易数拍子，
 *      随机间隔则每次都要重新判断。
 *   3. 为什么怪物不踩熔岩、也不占终点格？
 *      熔岩踩两次判负，怪物站在岩浆里等于把玩家唯一的路变成"必死格"；
 *      怪物占住终点，玩家就到不了终点，这一关废了。
 * ============================================================ */
#include "maze.h"
#include "log.h"

#include <time.h>
#include <stdlib.h>
#include <math.h>

/* ---------------- 可调参数 ---------------- */

/* ★ 怪物每走一格的耗时区间（秒）★
 * 说明书要求 0.3～0.5，这里就按要求实现，
 * 每一步在区间里随机取一个值（不是固定节拍器）。
 * 想整体放慢：把下面两个数改大即可，例如 0.45f / 0.75f。 */
#define MONSTER_MOVE_MIN 0.30f
#define MONSTER_MOVE_MAX 0.50f

/* 是否禁止怪物踏进终点格（1 = 禁止，保证这一关一定通得了） */
#ifndef MONSTER_AVOID_GOAL
#define MONSTER_AVOID_GOAL 1
#endif

/* 开局缓冲：game.cpp 里怪物开局先停 2.5 秒，这里保持一致 */
#define MONSTER_SPAWN_GRACE 2.5f

/* 小人走一格的时间（和 player.cpp 的 MOVE_TIME_NORMAL 一致） */
#define MONSTER_SPAWN_PLAYER_STEP 0.14f

/* 出生点离起点至少多少步（BFS 步数），不贴脸 */
#define MONSTER_SPAWN_MIN_DIST 6

/* 出生点与起点的直线距离下限（曼哈顿距离）：
 * 防止"隔着一面墙"的出生点 —— 按步数算很远，看起来却像贴脸 */
#define MONSTER_SPAWN_MIN_MANHATTAN 4

/* 出生点离"小人的主路线"至少要这么远（步）
 * —— 这条硬约束保证怪物开局不会压在玩家的必经之路上 */
#define MONSTER_SPAWN_MIN_ROUTE_DIST 3

/* 运行时可调的步长（默认取上面的宏） */
static float g_stepMin = MONSTER_MOVE_MIN;
static float g_stepMax = MONSTER_MOVE_MAX;

void Monster_SetStepTime(float minSec, float maxSec)
{
    if (minSec < 0.05f) minSec = 0.05f;
    if (maxSec < minSec) maxSec = minSec;
    g_stepMin = minSec;
    g_stepMax = maxSec;
}

/* ------------------------------------------------------------
 * 内部工具：随机出一个移动间隔
 *
 * 用 rand() 而不是每次都 srand，否则同一毫秒内产生的间隔会一模一样。
 * 这里只在第一次调用时播种一次。
 * ------------------------------------------------------------ */
static bool g_rngSeeded = false;

/* "走不通"的日志只报一次，避免刷屏 */
static bool g_hasWarnedNoPath = false;

static float NextStepInterval(void)
{
    if (!g_rngSeeded) {
        srand((unsigned)time(NULL));
        g_rngSeeded = true;
    }
    float t = (float)rand() / (float)RAND_MAX;      /* 0.0 ~ 1.0 */
    return g_stepMin + (g_stepMax - g_stepMin) * t;
}

/* ------------------------------------------------------------
 * 内部工具：从 from 出发做 BFS，把"最少走几步"写进 steps
 *
 * 墙和熔岩都视为不可通行，因为怪物这两种格子都不会踏进去。
 * 为什么要用"步数"而不是"直线距离"：
 *   迷宫里隔着两面墙的两格，直线距离是 1，实际要绕 20 步。
 *   玩家感受到的"怪物离我多远"是步数，不是直线。
 * ------------------------------------------------------------ */
static void BfsSteps(const Map *map, Vec2i from, int *steps)
{
    int total = map->cols * map->rows;
    for (int i = 0; i < total; i++) steps[i] = -1;

    int *queue = (int *)malloc(sizeof(int) * (size_t)total);
    if (queue == NULL) return;

    int head = 0, tail = 0;
    int s = from.y * map->cols + from.x;
    if (s < 0 || s >= total) { free(queue); return; }

    steps[s] = 0;
    queue[tail++] = s;

    const int DX[4] = { 0, 0, -1, 1 };
    const int DY[4] = { -1, 1,  0,  0 };

    while (head < tail) {
        int cur = queue[head++];
        int cx = cur % map->cols;
        int cy = cur / map->cols;

        for (int k = 0; k < 4; k++) {
            int nx = cx + DX[k];
            int ny = cy + DY[k];
            if (!Map_IsInBounds(map, nx, ny)) continue;
            TileType t = Map_GetTile(map, nx, ny);
            if (t == TILE_WALL || t == TILE_LAVA) continue;
            int ni = ny * map->cols + nx;
            if (steps[ni] != -1) continue;
            steps[ni] = steps[cur] + 1;
            queue[tail++] = ni;
        }
    }
    free(queue);
}

/* ------------------------------------------------------------
 * 内部工具：最短路第一步不可走时，用 BFS 距离场绕一下
 *
 * 什么时候会用到：
 *   Path_FindShortest 求的是"代价最小"，熔岩代价 1000 看着很贵，
 *   但如果绕路要 1000 步以上，它仍然可能把熔岩放进路径里。
 *   这时第一步就是熔岩，怪物不能踩，又不能原地卡死，
 *   于是改用"从玩家倒推的步数场"：挑一个邻居，让它的步数最小。
 *   这等价于"在能走的格子里往玩家方向挪一步"。
 * ------------------------------------------------------------ */
static bool StepAroundHazards(const Map *map, Vec2i from, Vec2i target, Vec2i *out)
{
    int total = map->cols * map->rows;
    int *dist = (int *)malloc(sizeof(int) * (size_t)total);
    if (dist == NULL) return false;

    BfsSteps(map, target, dist);          /* 以玩家为源点算全图步数 */

    const int DX[4] = { 0, 0, -1, 1 };
    const int DY[4] = { -1, 1,  0,  0 };

    int curIdx = from.y * map->cols + from.x;
    int bestIdx = -1;
    int bestDist = dist[curIdx] < 0 ? 0x7fffffff : dist[curIdx];

    for (int k = 0; k < 4; k++) {
        int nx = from.x + DX[k];
        int ny = from.y + DY[k];
        if (!Map_IsInBounds(map, nx, ny)) continue;
        TileType t = Map_GetTile(map, nx, ny);
        if (t == TILE_WALL || t == TILE_LAVA) continue;

        int ni = ny * map->cols + nx;
        if (dist[ni] < 0) continue;
        if (dist[ni] < bestDist) {           /* 严格变小，避免来回横跳 */
            bestDist = dist[ni];
            bestIdx  = ni;
        }
    }

    free(dist);
    if (bestIdx < 0) return false;

    *out = VEC2I(bestIdx % map->cols, bestIdx / map->cols);
    return true;
}

/* ------------------------------------------------------------
 * Monster_ChooseSpawn —— 选一个"不会把玩家堵死"的出生点
 *
 * 判据（详见 monster.h 里的说明）：
 *   硬约束 1：离小人的主路线 >= 3 步
 *   硬约束 2：离起点 >= 6 步、曼哈顿距离 >= 4
 *   排序：合格格里挑离小人最近的（既有追逐感，又不会开局贴脸）
 *
 * "主路线"就是游戏里按 H 能看到的那条提示路径（B 的 Dijkstra 算出来的）。
 * ------------------------------------------------------------ */
Vec2i Monster_ChooseSpawn(const Map *map, Vec2i start)
{
    if (map == NULL || map->tiles == NULL) return start;

    int total = map->cols * map->rows;

    /* Path 结构有 32KB，放栈上会撑爆线程栈，用 static 缓冲区 */
    static Path route;
    Path_Clear(&route);

    bool haveRoute = Path_FindShortest(map, start, map->end, &route)
                  && route.count >= 2;

    int *ds = (int *)malloc(sizeof(int) * (size_t)total);   /* 候选点 -> 起点 */
    int *de = (int *)malloc(sizeof(int) * (size_t)total);   /* 候选点 -> 终点 */
    if (ds == NULL || de == NULL) {
        free(ds); free(de);
        return start;
    }
    BfsSteps(map, start, ds);
    BfsSteps(map, map->end, de);

    /* 每个候选格离"主路线"最近有多少步 */
    int *routeDist = (int *)malloc(sizeof(int) * (size_t)total);
    if (routeDist == NULL) {
        free(ds); free(de);
        return start;
    }
    for (int i = 0; i < total; i++) routeDist[i] = 1 << 29;

    if (haveRoute) {
        for (int i = 0; i < route.count; i++) {
            Vec2i c = route.points[i];
            int ci = c.y * map->cols + c.x;
            for (int y = 0; y < map->rows; y++) {
                for (int x = 0; x < map->cols; x++) {
                    int idx = y * map->cols + x;
                    if (map->tiles[idx] == TILE_WALL || map->tiles[idx] == TILE_LAVA) continue;
                    int d = abs(x - c.x) + abs(y - c.y);
                    if (d < routeDist[idx]) routeDist[idx] = d;
                }
            }
            (void)ci;
        }
    }

    Vec2i best = start;
    int bestScore = -1;
    int bestFar = -1;

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            int idx = y * map->cols + x;
            if (x == start.x && y == start.y) continue;             /* 不占起点 */
            if (x == map->end.x && y == map->end.y) continue;       /* 不占终点 */

            TileType tile = map->tiles[idx];
            if (tile == TILE_WALL || tile == TILE_LAVA) continue;   /* 必须能站 */

            if (ds[idx] < MONSTER_SPAWN_MIN_DIST) continue;         /* 不贴脸 */
            if (abs(x - start.x) + abs(y - start.y) < MONSTER_SPAWN_MIN_MANHATTAN)
                continue;

            /* 硬约束：不能压在玩家的主路线上 */
            if (routeDist[idx] < MONSTER_SPAWN_MIN_ROUTE_DIST) continue;

            /* 排序：离小人近的优先（*1000 让"近"压过"远"的小差别） */
            int score = (1000 - ds[idx]) * 1000 + routeDist[idx];
            if (score > bestScore) {
                bestScore = score;
                bestFar = routeDist[idx];
                best = VEC2I(x, y);
            }
        }
    }

    /* 兜底：整张图都找不到合格格（地图太小）时，
       挑一个"离主路线最远"的格子 —— 最不坏的选择。 */
    if (bestScore < 0) {
        for (int y = 0; y < map->rows; y++) {
            for (int x = 0; x < map->cols; x++) {
                int idx = y * map->cols + x;
                if (map->tiles[idx] == TILE_WALL || map->tiles[idx] == TILE_LAVA) continue;
                if (x == start.x && y == start.y) continue;
                if (x == map->end.x && y == map->end.y) continue;
                if (routeDist[idx] > bestFar) {
                    bestFar = routeDist[idx];
                    best = VEC2I(x, y);
                }
            }
        }
        if (bestFar < 0) best = start;   /* 实在没有就退回起点 */
    }

    MZ_LOG_INFO("[Monster] 出生点 (%d,%d)：离起点 %d 步，离主路线 %d 步",
                best.x, best.y, ds[best.y * map->cols + best.x], bestFar);

    free(ds);
    free(de);
    free(routeDist);
    return best;
}

/* ------------------------------------------------------------
 * Monster_Init —— 初始化，放到出生点
 *
 * 注意：这里不把 active 设成 true。开始界面阶段怪物必须静止，
 *       由 game.c 在玩家按下空格后置 active = true。
 * ------------------------------------------------------------ */
void Monster_Init(Monster *m, const Map *map, Vec2i spawn)
{
    if (m == NULL) return;

    m->pos          = spawn;
    m->moveTimer    = 0.0f;
    m->active       = false;
    m->caughtPlayer = false;

    /* 出生点兜底：万一调用方给了墙里（理论上不会），
       记录一条警告，免得联调时"怪物不动"却查不到原因。 */
    if (map != NULL && Map_GetTile(map, spawn.x, spawn.y) == TILE_WALL) {
        MZ_LOG_WARN("[Monster] 出生点 (%d,%d) 是墙，怪物会原地不动", spawn.x, spawn.y);
    }
}

/* ------------------------------------------------------------
 * Monster_Reset —— 复位（重开 / 换图时调用）
 *
 * 只清状态，不改 pos：pos 由 game.c 重新算出生点后写入。
 * ------------------------------------------------------------ */
void Monster_Reset(Monster *m)
{
    if (m == NULL) return;

    m->moveTimer    = 0.0f;
    m->active       = false;
    m->caughtPlayer = false;
}

/* ------------------------------------------------------------
 * Monster_Update —— 每帧更新
 *
 * 调用链：game.c 每帧调用一次（开始界面里也会调，但 active=false 直接返回）
 * ------------------------------------------------------------ */
void Monster_Update(Monster *m, const Map *map, const Player *player, float dt)
{
    if (m == NULL || map == NULL || player == NULL) return;

    /* ---- 0. 还没开始（开始界面）----
       这里要顺手把 caughtPlayer 清掉，否则上一局残留的 true
       会让新一局一开始就扣血。 */
    if (!m->active) {
        m->caughtPlayer = false;
        return;
    }

    /* ---- 1. 同步"是否抓到"：只有真的同格才算 ----
       每帧重算一次而不是"置 true 就不再管"，可以避免：
         - 玩家被撞后送回起点、怪物也被送回出生点，
           旧代码里 caughtPlayer 还是 true，导致连续扣血。
       注意：这里只负责"报告状态"，扣血/判负由 game.c 决定。 */
    bool sameCell = (m->pos.x == player->pos.x && m->pos.y == player->pos.y);
    if (sameCell && !m->caughtPlayer) {
        MZ_LOG_INFO("[Monster] 抓到小人了！位置 (%d,%d)", m->pos.x, m->pos.y);
    }
    m->caughtPlayer = sameCell;

    /* 已经贴脸站在一起，就不用再算了（等人被送回起点） */
    if (m->caughtPlayer) return;

    /* ---- 2. 移动冷却 ---- */
    m->moveTimer -= dt;
    if (m->moveTimer > 0.0f) return;

    /* 冷却到点：先按区间随机装填下一次的冷却，
       这样即使这一帧找不到路，也不会出现"每帧都重算"的空转。 */
    m->moveTimer = NextStepInterval();

    /* ---- 3. 调用 B 的最短路：怪物 -> 小人 ----
       Path 结构有 32KB（64*64 个坐标点），放栈上会撑爆线程栈，
       所以用 static 缓冲区；本程序只有一个怪物，不存在重入问题。 */
    static Path route;
    Path_Clear(&route);

    Vec2i next;
    bool haveNext = false;

    if (Path_FindShortest(map, m->pos, player->pos, &route) && route.count >= 2) {
        next = route.points[1];      /* points[0] 是怪物自己 */
        haveNext = true;
    } else if (route.count == 1) {
        /* 已经在同一格（上面已判过，这里兜底） */
        m->caughtPlayer = true;
        return;
    }

    /* ---- 4. 防御性检查：不能穿墙、不能站进熔岩 ----
       Path_FindShortest 给的是"代价最小"的路线，而熔岩的代价是 1000，
       绕路特别长的时候仍然可能被选进来。怪物一旦站进熔岩，
       玩家就被迫踩岩浆才能过去（踩两次直接判负），等于封路。
       所以这里把熔岩和墙一起挡掉，改走"绕开危险格"的 BFS 兜底。 */
    if (haveNext) {
        TileType t = Map_GetTile(map, next.x, next.y);
        if (t == TILE_WALL || t == TILE_LAVA) haveNext = false;
    }

    if (!haveNext) {
        /* 第一步不可走（或整条路都不存在）：
           用"从玩家倒推的步数场"找一格能走的邻居绕过去。
           绕不过去才原地等待。 */
        haveNext = StepAroundHazards(map, m->pos, player->pos, &next);
    }

    if (!haveNext) {
        /* 走不到：被墙隔死，或者地图本身不连通。
           原地等待是规则要求的行为，不要在这里"乱走"，
           否则会出现穿墙、卡进墙里之类的诡异现象。
           这条日志只在"第一次走不通"时打一次，避免每 0.4 秒刷屏。 */
        if (!g_hasWarnedNoPath) {
            MZ_LOG_WARN("[Monster] 从 (%d,%d) 到 (%d,%d) 无路可走，原地等待",
                        m->pos.x, m->pos.y, player->pos.x, player->pos.y);
            g_hasWarnedNoPath = true;
        }
        return;
    }
    g_hasWarnedNoPath = false;   /* 又通了，下次走不通可以再报一次 */

    /* ---- 5. 终点格禁入（保证这一关一定通得了）---- */
#if MONSTER_AVOID_GOAL
    if (next.x == map->end.x && next.y == map->end.y) {
        /* 不刷日志：怪物守在终点旁边时每 0.4 秒就会命中一次，会刷屏 */
        return;
    }
#endif

    /* ---- 6. 走过去 ---- */
    m->pos = next;

    /* ---- 7. 走到之后再判一次是否抓到 ----
       小人这一步刚走进怪物所在的格子时，顺序上可能先处理玩家，
       所以怪物移动后必须再检查一次，避免漏判一帧。 */
    if (m->pos.x == player->pos.x && m->pos.y == player->pos.y) {
        m->caughtPlayer = true;
        MZ_LOG_INFO("[Monster] 抓到小人了！位置 (%d,%d)", m->pos.x, m->pos.y);
    }
}
