/* ============================================================
 * tools/selftest.c —— 无窗口逻辑自检程序
 *
 * 用途：验证 map / path 两个模块的**逻辑正确性**，
 *       不依赖图形界面，可以在任何命令行环境跑。
 *
 * 编译（在 MSYS2 UCRT64 终端里）：
 *     gcc -std=c11 -Wall -Wextra -Iinclude \
 *         tools/selftest.c src/../reference/reference_map.c ... \
 *         -o build_test/selftest.exe
 *
 * 简单用法（本仓库已提供脚本）：
 *     ./tools/run_selftest.sh
 * ============================================================ */
#include "maze.h"
#include <stdio.h>

static int g_pass = 0;
static int g_fail = 0;

static void Check(bool cond, const char *desc)
{
    if (cond) {
        printf("  [PASS] %s\n", desc);
        g_pass++;
    } else {
        printf("  [FAIL] %s\n", desc);
        g_fail++;
    }
}

/* ---------- 测试 1：加载老师提供的原版地图 ---------- */
static void Test_MapLoad(void)
{
    printf("\n[测试 1] 地图文件加载（老师原版 maze0.txt）\n");

    Map map;
    bool ok = Map_LoadFromFile(&map, "assets/maze0.txt");
    Check(ok, "成功加载 assets/maze0.txt");
    if (!ok) return;

    Check(map.cols == 10 && map.rows == 10, "尺寸为 10x10");
    Check(map.tiles != NULL, "tiles 数组已分配");

    /* 统计各地块 */
    int wall = 0, floorCnt = 0, grass = 0, lava = 0, startCnt = 0, endCnt = 0;
    for (int y = 0; y < map.rows; y++) {
        for (int x = 0; x < map.cols; x++) {
            switch (Map_GetTile(&map, x, y)) {
                case TILE_WALL:  wall++;    break;
                case TILE_FLOOR: floorCnt++; break;
                case TILE_GRASS: grass++;   break;
                case TILE_LAVA:  lava++;    break;
                case TILE_START: startCnt++; break;
                case TILE_END:   endCnt++;   break;
                default: break;
            }
        }
    }
    printf("    统计: 墙=%d 地板=%d 草地=%d 熔岩=%d\n",
           wall, floorCnt, grass, lava);

    /* ★ 老师编码的关键点：起点(-1)/终点(-2)读入后转成 TILE_FLOOR，
       真实坐标单独记录在 map.start / map.end。 */
    Check(startCnt == 0 && endCnt == 0, "起点/终点已转成地板存储");
    Check(map.start.x == 1 && map.start.y == 1,
          "起点坐标正确读出 (1,1)");
    Check(map.end.x == 8 && map.end.y == 8,
          "终点坐标正确读出 (8,8)");

    /* 与老师原始文件逐格比对，确认解析完全正确 */
    Check(wall == 54, "墙数量 = 54（与老师文件一致）");
    /* 老师文件里地板 30 格，起点(-1)和终点(-2)读入后各转成 1 格地板，
       所以数组里地板总数 = 30 + 2 = 32 */
    Check(floorCnt == 32, "地板数量 = 32（30 原始 + 起点终点各转 1）");
    Check(grass == 11, "草地数量 = 11（与老师文件一致）");
    Check(lava == 3, "熔岩数量 = 3（与老师文件一致）");

    /* 外框必须全是墙 */
    bool frameOk = true;
    for (int x = 0; x < map.cols; x++) {
        if (Map_GetTile(&map, x, 0) != TILE_WALL) frameOk = false;
        if (Map_GetTile(&map, x, map.rows - 1) != TILE_WALL) frameOk = false;
    }
    for (int y = 0; y < map.rows; y++) {
        if (Map_GetTile(&map, 0, y) != TILE_WALL) frameOk = false;
        if (Map_GetTile(&map, map.cols - 1, y) != TILE_WALL) frameOk = false;
    }
    Check(frameOk, "外框全部是墙");

    Check(Map_GetTile(&map, -1, -1) == TILE_WALL, "越界访问返回墙（安全兜底）");
    Check(Map_GetTile(&map, 999, 999) == TILE_WALL, "超大坐标访问返回墙");

    Map_Free(&map);
    Check(map.tiles == NULL, "Map_Free 释放了内存");
}

/* ---------- 测试 1b：20x20 地图（B 设计的正式地图） ---------- */
static void Test_MapLoad20(void)
{
    printf("\n[测试 1b] 20x20 正式地图加载\n");

    Map map;
    bool ok = Map_LoadFromFile(&map, "assets/maze_20x20.txt");
    Check(ok, "成功加载 assets/maze_20x20.txt");
    if (!ok) return;

    Check(map.cols == 20 && map.rows == 20, "尺寸为 20x20");
    Check(map.tiles != NULL, "tiles 数组已分配");
    Check(map.start.x >= 0 && map.start.x < 20, "起点坐标在范围内");
    Check(map.end.x >= 0 && map.end.x < 20, "终点坐标在范围内");

    /* 统计各地块 */
    int wall = 0, floorCnt = 0, grass = 0, lava = 0;
    for (int y = 0; y < map.rows; y++) {
        for (int x = 0; x < map.cols; x++) {
            switch (Map_GetTile(&map, x, y)) {
                case TILE_WALL:  wall++;    break;
                case TILE_FLOOR: floorCnt++; break;
                case TILE_GRASS: grass++;   break;
                case TILE_LAVA:  lava++;    break;
                default: break;
            }
        }
    }
    printf("    统计: 墙=%d 地板=%d 草地=%d 熔岩=%d\n",
           wall, floorCnt, grass, lava);

    Check(wall > 0, "包含墙");
    Check(floorCnt > 0, "包含地板");
    Check(grass > 0, "包含草地地块");
    Check(lava > 0, "包含熔岩地块");

    Map_Free(&map);
}

/* ---------- 测试 2：Dijkstra 最短路 ---------- */
static void Test_PathFind(void)
{
    printf("\n[测试 2] Dijkstra 最短路\n");

    Map map;
    if (!Map_LoadFromFile(&map, "assets/maze0.txt")) {
        printf("  [SKIP] 地图加载失败，跳过\n");
        return;
    }

    Path path;
    bool ok = Path_FindShortest(&map, map.start, map.end, &path);
    Check(ok, "找到起点到终点的路径");
    if (ok) {
        printf("    路径点数=%d 总代价=%d\n", path.count, path.totalCost);
        Check(path.count > 0, "路径点数大于 0");
        Check(path.totalCost > 0, "总代价大于 0");

        /* 路径首尾必须是起点和终点 */
        Check(path.points[0].x == map.start.x && path.points[0].y == map.start.y,
              "路径首点 = 起点");
        Check(path.points[path.count - 1].x == map.end.x &&
              path.points[path.count - 1].y == map.end.y,
              "路径末点 = 终点");

        /* 路径上不能穿墙，且每一步都是四邻接 */
        bool noWall = true, adjacent = true;
        for (int i = 0; i < path.count; i++) {
            TileType t = Map_GetTile(&map, path.points[i].x, path.points[i].y);
            if (t == TILE_WALL) noWall = false;
            if (i > 0) {
                int dx = abs(path.points[i].x - path.points[i - 1].x);
                int dy = abs(path.points[i].y - path.points[i - 1].y);
                if (dx + dy != 1) adjacent = false;
            }
        }
        Check(noWall, "路径不穿墙");
        Check(adjacent, "路径每一步都是上下左右相邻");

        /* 手工核算代价：普通=1，草地=3，熔岩=1000 */
        int manual = 0;
        for (int i = 1; i < path.count; i++) {
            manual += Path_GetTileCost(Map_GetTile(&map, path.points[i].x, path.points[i].y));
        }
        printf("    手工核算代价=%d\n", manual);
        Check(manual == path.totalCost, "总代价与逐格累加一致");
    }

    /* 起点终点相同 -> 路径长度为 1 */
    Path p2;
    Check(Path_FindShortest(&map, map.start, map.start, &p2), "起点=终点也能返回路径");
    Check(p2.count == 1, "起点=终点时路径点数为 1");

    /* 不可达的情况：把终点围死 */
    Map dead = map;
    int tx = map.end.x, ty = map.end.y;
    dead.tiles[ty * dead.cols + tx] = TILE_WALL;
    Path p3;
    bool reach = Path_FindShortest(&dead, dead.start, dead.end, &p3);
    Check(!reach, "终点被墙封住时返回失败");

    Map_Free(&map);
}

/* ---------- 测试 3：代价规则 ---------- */
static void Test_CostRules(void)
{
    printf("\n[测试 3] 代价规则\n");
    Check(Path_GetTileCost(TILE_FLOOR) == 1, "普通地板代价 = 1");
    Check(Path_GetTileCost(TILE_GRASS) == 3, "草地代价 = 3");
    Check(Path_GetTileCost(TILE_LAVA) == 1000, "熔岩代价 = 1000");
    Check(Path_GetTileCost(TILE_WALL) >= 1000, "墙的代价为禁止通行级");
}

/* ---------- 测试 4：随机迷宫生成 ---------- */
static void Test_RandomGen(void)
{
    printf("\n[测试 4] 随机迷宫生成\n");

    Map g;
    bool ok = Map_GenerateRandom(&g, 20, 20);
    Check(ok, "生成 20x20 随机迷宫");
    if (!ok) return;

    /* 随机迷宫必须连通：从起点 BFS 应能到终点 */
    static bool visited[MAZE_MAX_COLS * MAZE_MAX_ROWS];
    for (int i = 0; i < g.cols * g.rows; i++) visited[i] = false;

    int queue[MAZE_MAX_COLS * MAZE_MAX_ROWS];
    int head = 0, tail = 0;
    int si = g.start.y * g.cols + g.start.x;
    queue[tail++] = si;
    visited[si] = true;

    while (head < tail) {
        int cur = queue[head++];
        int cx = cur % g.cols, cy = cur / g.cols;
        const int dx[4] = {0, 0, -1, 1}, dy[4] = {-1, 1, 0, 0};
        for (int d = 0; d < 4; d++) {
            int nx = cx + dx[d], ny = cy + dy[d];
            if (!Map_IsInBounds(&g, nx, ny)) continue;
            int ni = ny * g.cols + nx;
            if (visited[ni]) continue;
            TileType t = Map_GetTile(&g, nx, ny);
            if (t == TILE_WALL) continue;
            visited[ni] = true;
            queue[tail++] = ni;
        }
    }

    int ei = g.end.y * g.cols + g.end.x;
    Check(visited[ei], "随机迷宫中终点可达（地图连通）");

    Map_Free(&g);
}

/* ---------- 测试 5：越界安全 ---------- */
static void Test_BoundsSafety(void)
{
    printf("\n[测试 5] 越界安全\n");
    Map map;
    if (!Map_LoadFromFile(&map, "assets/maze0.txt")) return;

    Check(!Map_IsInBounds(&map, -1, 0), "负坐标判定为越界");
    Check(!Map_IsInBounds(&map, 0, -1), "负坐标判定为越界");
    Check(!Map_IsInBounds(&map, 10, 0), "超出右边界判定为越界");
    Check(!Map_IsInBounds(&map, 0, 10), "超出下边界判定为越界");
    Check(Map_IsInBounds(&map, 0, 0), "(0,0) 在范围内");

    Map_Free(&map);
}

int main(void)
{
    printf("============================================================\n");
    printf("  迷宫游戏 · 逻辑自检\n");
    printf("============================================================\n");

    Test_MapLoad();
    Test_MapLoad20();
    Test_PathFind();
    Test_CostRules();
    Test_RandomGen();
    Test_BoundsSafety();

    printf("\n============================================================\n");
    printf("  结果: %d 通过, %d 失败\n", g_pass, g_fail);
    printf("============================================================\n");

    return (g_fail == 0) ? 0 : 1;
}
