/* ============================================================
 * map.c —— 迷宫地图模块实现
 * 归属：成员B（迷宫与算法）
 *
 * 功能：
 *   1. 从 .txt 文件加载迷宫（数字格式，见 include/map.h）
 *   2. 随机生成迷宫（进阶任务，DFS 回溯法，保证连通）
 *   3. 地图查询辅助（取地块 / 是否可走 / 是否越界）
 * ============================================================ */
#include "maze.h"
#include <time.h>

/* ---------------- 内部辅助 ---------------- */

/* 把索引坐标写入 start/end，-1/-2 在数组里统一存成 TILE_FLOOR */
static void SetCell(Map *map, int x, int y, int value)
{
    int idx = y * map->cols + x;
    if (value == -1) {
        map->start = VEC2I(x, y);
        map->tiles[idx] = TILE_FLOOR;
    } else if (value == -2) {
        map->end = VEC2I(x, y);
        map->tiles[idx] = TILE_FLOOR;
    } else {
        map->tiles[idx] = (TileType)value;
    }
}

/* ---------------- 文件加载 ---------------- */
bool Map_LoadFromFile(Map *map, const char *path)
{
    if (map == NULL || path == NULL) return false;

    map->tiles = NULL;
    map->cols  = 0;
    map->rows  = 0;
    map->start = VEC2I(-1, -1);
    map->end   = VEC2I(-1, -1);

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        MZ_LOG_ERR("[Map] 文件打不开: %s", path);
        return false;
    }

    int cols = 0, rows = 0;
    if (fscanf(fp, "%d %d", &cols, &rows) != 2) {
        MZ_LOG_ERR("[Map] 第1行应为: cols rows");
        fclose(fp);
        return false;
    }
    if (cols <= 0 || rows <= 0 || cols > MAZE_MAX_COLS || rows > MAZE_MAX_ROWS) {
        MZ_LOG_ERR("[Map] 尺寸非法: %dx%d (上限 %dx%d)",
                   cols, rows, MAZE_MAX_COLS, MAZE_MAX_ROWS);
        fclose(fp);
        return false;
    }

    map->cols  = cols;
    map->rows  = rows;
    map->tiles = (TileType *)malloc(sizeof(TileType) * cols * rows);
    if (map->tiles == NULL) {
        MZ_LOG_ERR("[Map] 内存分配失败");
        fclose(fp);
        return false;
    }

    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            int v = 0;
            if (fscanf(fp, "%d", &v) != 1) {
                MZ_LOG_ERR("[Map] 数据不足: 读到 (%d,%d) 时文件已结束", x, y);
                Map_Free(map);
                fclose(fp);
                return false;
            }
            if (v < -2 || v > 3) {
                MZ_LOG_ERR("[Map] 非法地块值 %d，位置 (%d,%d)", v, x, y);
                Map_Free(map);
                fclose(fp);
                return false;
            }
            SetCell(map, x, y, v);
        }
    }
    fclose(fp);

    /* 没标起点/终点时兜底：取第一个 / 最后一个可通行格 */
    Map_FindStartEnd(map);

    MZ_LOG_INFO("[Map] 加载成功: %s (%dx%d) start=(%d,%d) end=(%d,%d)",
                path, cols, rows, map->start.x, map->start.y,
                map->end.x, map->end.y);
    return true;
}

/* ---------------- 随机生成（进阶） ---------------- */

/* DFS 回溯挖墙。grid 里 1 表示墙，0 表示已挖通的通道。
   迷宫通道放在奇数坐标上，每隔一格挖一次，保证任意通道连通。 */
static void DigMaze(TileType *tiles, int cols, int rows, int x, int y)
{
    const int dx[4] = { 0, 0, -2, 2 };
    const int dy[4] = { -2, 2, 0, 0 };
    int order[4] = { 0, 1, 2, 3 };

    /* 洗牌，随机方向顺序 */
    for (int i = 3; i > 0; i--) {
        int j = rand() % (i + 1);
        int t = order[i]; order[i] = order[j]; order[j] = t;
    }

    for (int k = 0; k < 4; k++) {
        int nx = x + dx[order[k]];
        int ny = y + dy[order[k]];
        if (nx < 1 || ny < 1 || nx >= cols - 1 || ny >= rows - 1) continue;
        if (tiles[ny * cols + nx] != TILE_WALL) continue; /* 已挖过 */

        /* 打通中间墙，继续递归 */
        tiles[(y + dy[order[k]] / 2) * cols + (x + dx[order[k]] / 2)] = TILE_FLOOR;
        tiles[ny * cols + nx] = TILE_FLOOR;
        DigMaze(tiles, cols, rows, nx, ny);
    }
}

bool Map_GenerateRandom(Map *map, int cols, int rows)
{
    if (map == NULL) return false;
    if (cols < 5 || rows < 5 || cols > MAZE_MAX_COLS || rows > MAZE_MAX_ROWS) {
        MZ_LOG_ERR("[Map] 随机迷宫尺寸非法: %dx%d", cols, rows);
        return false;
    }

    map->cols  = cols;
    map->rows  = rows;
    map->tiles = (TileType *)malloc(sizeof(TileType) * cols * rows);
    if (map->tiles == NULL) return false;

    /* 全部填墙，从 (1,1) 开始挖 */
    for (int i = 0; i < cols * rows; i++) map->tiles[i] = TILE_WALL;
    map->tiles[1 * cols + 1] = TILE_FLOOR;

    srand((unsigned int)time(NULL));
    DigMaze(map->tiles, cols, rows, 1, 1);

    /* 随机撒一些草地（约8%）和熔岩（约3%），只撒在非边缘的普通地上 */
    for (int y = 1; y < rows - 1; y++) {
        for (int x = 1; x < cols - 1; x++) {
            int idx = y * cols + x;
            if (map->tiles[idx] != TILE_FLOOR) continue;
            int r = rand() % 100;
            if (r < 8)       map->tiles[idx] = TILE_GRASS;
            else if (r < 11) map->tiles[idx] = TILE_LAVA;
        }
    }

    /* 起点左上、终点右下，强制为普通地板 */
    /* 起点 (1,1)；终点取最靠右下的奇数坐标（偶数尺寸时右下两格是墙） */
    int ex = (cols - 2) % 2 == 1 ? cols - 2 : cols - 3;
    int ey = (rows - 2) % 2 == 1 ? rows - 2 : rows - 3;
    map->start = VEC2I(1, 1);
    map->end   = VEC2I(ex, ey);
    map->tiles[map->start.y * cols + map->start.x] = TILE_FLOOR;
    map->tiles[map->end.y   * cols + map->end.x]   = TILE_FLOOR;

    MZ_LOG_INFO("[Map] 随机迷宫生成: %dx%d", cols, rows);
    return true;
}

/* ---------------- 释放 ---------------- */
void Map_Free(Map *map)
{
    if (map == NULL) return;
    if (map->tiles != NULL) {
        free(map->tiles);
        map->tiles = NULL;
    }
    map->cols = 0;
    map->rows = 0;
}

/* ---------------- 查询 ---------------- */
TileType Map_GetTile(const Map *map, int x, int y)
{
    if (map == NULL || map->tiles == NULL) return TILE_WALL;
    if (x < 0 || y < 0 || x >= map->cols || y >= map->rows) return TILE_WALL;
    return map->tiles[y * map->cols + x];
}

bool Map_IsWalkable(const Map *map, int x, int y)
{
    TileType t = Map_GetTile(map, x, y);
    return (t != TILE_WALL) && (t != TILE_LAVA);
}

bool Map_IsInBounds(const Map *map, int x, int y)
{
    if (map == NULL) return false;
    return x >= 0 && y >= 0 && x < map->cols && y < map->rows;
}

void Map_FindStartEnd(Map *map)
{
    if (map == NULL || map->tiles == NULL) return;

    /* 情况1：数组里还留着 TILE_START / TILE_END 标记，直接读出来 */
    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = map->tiles[y * map->cols + x];
            if (t == TILE_START) map->start = VEC2I(x, y);
            if (t == TILE_END)   map->end   = VEC2I(x, y);
        }
    }

    /* 情况2：文件里没标（加载时已记录的不受影响），用可通行格兜底 */
    bool haveStart = Map_IsInBounds(map, map->start.x, map->start.y);
    bool haveEnd   = Map_IsInBounds(map, map->end.x, map->end.y);
    if (haveStart && haveEnd) return;

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            if (!Map_IsWalkable(map, x, y)) continue;
            if (!haveStart) { map->start = VEC2I(x, y); haveStart = true; }
            map->end = VEC2I(x, y); /* 一直扫到最后一个可通行格 */
        }
    }
}
