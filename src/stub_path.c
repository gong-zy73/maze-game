/* ============================================================
 * stub_path.c —— 【临时存根】最短路径模块
 * 归属：成员B
 *
 * ★★★ 重要 ★★★
 * B 同学请：
 *   1. 新建 src/path.c 实现 path.h 里 3 个函数（Dijkstra）
 *   2. 删除本文件 src/stub_path.c（否则链接重复定义）
 *   3. 提交信息：feat(path): 实现 Dijkstra 带权最短路与路径提示
 * ============================================================ */
#include "maze.h"

bool Path_FindShortest(const Map *map, Vec2i start, Vec2i end, Path *out)
{
    (void)map; (void)start; (void)end;
    if (out != NULL) Path_Clear(out);
    return false;
}

int Path_GetTileCost(TileType tile)
{
    switch (tile) {
        case TILE_FLOOR: return 1;
        case TILE_GRASS: return 3;
        case TILE_LAVA:  return 1000;
        default:         return 1;
    }
}

void Path_Clear(Path *p)
{
    if (p == NULL) return;
    p->count = 0;
    p->totalCost = 0;
}
