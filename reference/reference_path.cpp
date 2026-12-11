/* ============================================================
 * reference_path.c —— 【参考实现 · 非编译产物】
 * 归属：成员B（迷宫与算法）
 *
 * ★★★ 不参与主工程编译 ★★★
 *
 * 算法：Dijkstra（带权最短路）
 *
 * 为什么不能用 BFS？
 *   本项目不同地块代价不同（普通=1，草地=3，熔岩=1000）。
 *   BFS 求的是"步数最少"，不是"代价最小"。
 *   比如：走 20 步普通路（代价 20） vs 走 5 步草地（代价 15），
 *   BFS 会选前者，但真正省时的是后者。所以必须用 Dijkstra。
 *
 * Dijkstra 核心思想：
 *   每次从"还没确定最短距离的格子"里，挑一个当前累计代价最小的，
 *   把它的代价定死，然后尝试用它去更新邻居格子的代价。
 *
 * 数据结构选择说明（答辩可能被问）：
 *   - 朴素实现：每次遍历全部格子找最小值，O(V^2)，20x20=400 格完全够用
 *   - 优化实现：二叉堆优先队列，O(V log V)
 *   本实现用朴素版本，代码短、易读、易答辩；网格小性能无压力。
 * ============================================================ */
#include "maze.h"
#include "log.h"

/* 寻路过程用的辅助数组大小 = 格子总数 */
#define N (MAZE_MAX_COLS * MAZE_MAX_ROWS)

/* ------------------------------------------------------------
 * Path_GetTileCost —— 取某地块的行走代价
 * ------------------------------------------------------------ */
int Path_GetTileCost(TileType tile)
{
    switch (tile) {
        case TILE_FLOOR: return 1;      /* 普通地板 */
        case TILE_GRASS: return 3;      /* 草地，慢 */
        case TILE_LAVA:  return 1000;   /* 熔岩，几乎不可走 */
        case TILE_WALL:  return 1000000000;  /* 墙：禁止通行 */
        default:         return 1;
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
 * Path_FindShortest —— Dijkstra 求最短路
 * ------------------------------------------------------------ */
bool Path_FindShortest(const Map *map, Vec2i start, Vec2i end, Path *out)
{
    if (map == NULL || out == NULL) return false;
    Path_Clear(out);

    if (!Map_IsInBounds(map, start.x, start.y)) return false;
    if (!Map_IsInBounds(map, end.x, end.y))     return false;

    int cols = map->cols;
    int rows = map->rows;
    int total = cols * rows;

    /* dist[i]  : 从起点到第 i 格的累计代价，INT_MAX 表示还没到达 */
    /* prev[i]  : 到达第 i 格时是从哪一格走来的，-1 表示起点 */
    /* visited[i]: 第 i 格的最短距离是否已经确定 */
    static int dist[N];
    static int prev[N];
    static bool visited[N];

    for (int i = 0; i < total; i++) {
        dist[i]    = 1000000000;
        prev[i]    = -1;
        visited[i] = false;
    }

    int startIdx = start.y * cols + start.x;
    int endIdx   = end.y   * cols + end.x;
    dist[startIdx] = 0;

    /* 四个方向：上、下、左、右 */
    const int dx[4] = { 0,  0, -1,  1 };
    const int dy[4] = { -1, 1,  0,  0 };

    for (int iter = 0; iter < total; iter++) {
        /* --- 步骤1：在所有未确定的格子中，找累计代价最小的那个 --- */
        int u = -1;
        int best = 1000000000;
        for (int i = 0; i < total; i++) {
            if (!visited[i] && dist[i] < best) {
                best = dist[i];
                u = i;
            }
        }

        /* 找不到可达格子，或者已经走到终点 -> 结束 */
        if (u == -1) break;
        if (u == endIdx) break;

        visited[u] = true;

        /* --- 步骤2：用格子 u 去更新它四个邻居的代价 --- */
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
    if (dist[endIdx] >= 1000000000) {
        MZ_LOG_WARN( "[Path] 终点不可达");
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
        MZ_LOG_WARN( "[Path] 回溯失败");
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
