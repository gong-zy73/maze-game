/* ============================================================
 * stub_map.c —— 【临时存根】迷宫地图模块
 * 归属：成员B
 *
 * ★★★ 重要 ★★★
 * 这个文件是 A 搭骨架时写的"临时存根"，只为了让工程能编译能跑。
 * 你（B）实现真正的 src/map.c 时，必须：
 *   1. 新建 src/map.c，把 map.h 里 7 个函数全部实现
 *   2. 删除本文件 src/stub_map.c（否则链接会报"重复定义"）
 *   3. 提交信息写：feat(map): 实现迷宫加载与随机生成
 * 做完这三步，git log 里就有你清晰的一条提交。
 * ============================================================ */
#include "maze.h"
#include <stdio.h>

bool Map_LoadFromFile(Map *map, const char *path)
{
    (void)map;
    (void)path;
    printf("[stub] Map_LoadFromFile 尚未实现，由成员B 负责\n");
    return false;
}

bool Map_GenerateRandom(Map *map, int cols, int rows)
{
    (void)map; (void)cols; (void)rows;
    printf("[stub] Map_GenerateRandom 尚未实现，由成员B 负责\n");
    return false;
}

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
    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = map->tiles[y * map->cols + x];
            if (t == TILE_START) map->start = VEC2I(x, y);
            if (t == TILE_END)   map->end   = VEC2I(x, y);
        }
    }
}
