/* ============================================================
 * path.c —— 最短路径 / 路径提示模块实现
 * 归属：成员B（迷宫与算法）
 *
 * 算法：Dijkstra（带权最短路）
 *
 * 为什么不能用 BFS？
 *   不同地块代价不同（普通=1，草地=3，熔岩=1000），
 *   BFS 求的是"步数最少"，不是"总代价最小"。
 *
 * 实现方式：朴素版 Dijkstra —— 每轮线性扫描找当前最小距离格。
 *   20x20 = 400 格，O(V^2) 只有约 16 万次比较，性能完全够用，
 *   代码短、逻辑直白，方便答辩讲解。
 *
 * 通行规则：
 *   墙不可通行；草地可走但代价 3；熔岩允许经过但代价 1000
 *   （等价于"只有实在没别的路才会踩"）。
 * ============================================================ */
#include "maze.h"

/* 寻路辅助数组大小 = 格子总数上限 */
#define N (MAZE_MAX_COLS * MAZE_MAX_ROWS)

/* "无穷大"距离：取一个足够大但不会 int 溢出的值 */
#define INF 1000000000

/* ------------------------------------------------------------
 * Path_GetTileCost —— 取某地块的行走代价
 * ------------------------------------------------------------ */
int Path_GetTileCost(TileType tile)
{
    switch (tile) {
        case TILE_FLOOR: return 1;      /* 普通地板 */
        case TILE_GRASS: return 3;      /* 草地，慢 */
        case TILE_LAVA:  return 1000;   /* 熔岩，几乎不可走 */
        case TILE_WALL:  return INF;    /* 墙：禁止通行 */
        default:         return 1;      /* 起点/终点已转成地板 */
    }
}

/* ------------------------------------------------------------
 * Path_Clear —— 清空路径
 * ------------------------------------------------------------ */
void Path_Clear(Path *p)
{
    if (p == NULL) return;
    p->count     = 0;
    p->totalCost = 0;
}

/* ------------------------------------------------------------
 * Path_FindShortest —— Dijkstra 求最小代价路径
 * ------------------------------------------------------------ */
bool Path_FindShortest(const Map *map, Vec2i start, Vec2i end, Path *out)
{
    if (map == NULL || map->tiles == NULL || out == NULL) return false;
    Path_Clear(out);

    if (!Map_IsInBounds(map, start.x, start.y)) return false;
    if (!Map_IsInBounds(map, end.x, end.y))     return false;
    /* 起点或终点在墙里，直接判定不可达 */
    if (Map_GetTile(map, start.x, start.y) == TILE_WALL) return false;
    if (Map_GetTile(map, end.x, end.y)     == TILE_WALL) return false;

    int cols  = map->cols;
    int rows  = map->rows;
    int total = cols * rows;

    /* dist[i]   : 起点到第 i 格的累计代价，INF 表示还没到达
     * prev[i]   : 到达第 i 格时从哪一格走来，-1 表示没有前驱
     * visited[i]: 第 i 格的最短距离是否已经确定 */
    static int  dist[N];
    static int  prev[N];
    static bool visited[N];

    for (int i = 0; i < total; i++) {
        dist[i]    = INF;
        prev[i]    = -1;
        visited[i] = false;
    }

    int startIdx = start.y * cols + start.x;
    int endIdx   = end.y   * cols + end.x;
    dist[startIdx] = 0;

    /* 四个方向：上、下、左、右 */
    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };

    for (int iter = 0; iter < total; iter++) {
        /* --- 步骤1：在未确定的格子里，挑累计代价最小的一个 --- */
        int u = -1;
        int best = INF;
        for (int i = 0; i < total; i++) {
            if (!visited[i] && dist[i] < best) {
                best = dist[i];
                u = i;
            }
        }

        if (u == -1) break;        /* 没有可达格子了 */
        if (u == endIdx) break;    /* 终点距离已确定，提前结束 */

        visited[u] = true;

        /* --- 步骤2：松弛（relax）—— 用 u 更新四个邻居的代价 --- */
        int ux = u % cols;
        int uy = u / cols;

        for (int d = 0; d < 4; d++) {
            int nx = ux + dx[d];
            int ny = uy + dy[d];

            if (!Map_IsInBounds(map, nx, ny)) continue;

            TileType t = Map_GetTile(map, nx, ny);
            if (t == TILE_WALL) continue;   /* 墙不可通行 */

            int v = ny * cols + nx;
            if (visited[v]) continue;

            int cost = Path_GetTileCost(t);
            if (dist[u] + cost < dist[v]) {
                dist[v] = dist[u] + cost;
                prev[v] = u;
            }
        }
    }

    /* --- 步骤3：回溯路径 --- */
    if (dist[endIdx] >= INF) {
        MZ_LOG_WARN("[Path] 终点不可达: (%d,%d) -> (%d,%d)",
                    start.x, start.y, end.x, end.y);
        return false;
    }

    int path[PATH_MAX_POINTS];
    int len = 0;
    int cur = endIdx;
    while (cur != -1 && len < PATH_MAX_POINTS) {
        path[len++] = cur;
        if (cur == startIdx) break;
        cur = prev[cur];
    }

    if (len == 0 || path[len - 1] != startIdx) {
        MZ_LOG_WARN("[Path] 路径回溯失败");
        return false;
    }

    /* path 数组是"终点 -> 起点"倒序的，反过来填进 out */
    for (int i = 0; i < len; i++) {
        int idx = path[len - 1 - i];
        out->points[i].x = idx % cols;
        out->points[i].y = idx / cols;
    }
    out->count     = len;
    out->totalCost = dist[endIdx];

    return true;
}
