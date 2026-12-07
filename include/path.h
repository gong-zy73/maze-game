/* ============================================================
 * path.h  —— 最短路径 / 路径提示模块接口（B 负责实现）
 * 归属：接口由成员A 定义，**实现由成员B 完成**（src/path.c）
 *
 * 成本规则（说明书要求，全组统一，不得私自更改）：
 *   普通地板 TILE_FLOOR  代价 1
 *   草地     TILE_GRASS  代价 3
 *   熔岩     TILE_LAVA   代价 1000（等价于"几乎不可走"）
 *   墙       不可通行
 * 算法：Dijkstra（带权最短路，优先队列）
 * ============================================================ */
#ifndef MAZE_PATH_H
#define MAZE_PATH_H

#include "types.h"
#include "map.h"

/* 路径点最大数量 = 地图格子总数上限 */
#define PATH_MAX_POINTS (MAZE_MAX_COLS * MAZE_MAX_ROWS)

/* 一条路径。points[0] 是起点，points[count-1] 是终点。 */
typedef struct {
    Vec2i points[PATH_MAX_POINTS];
    int   count;       /* 有效点数，0 表示没找到路径 */
    int   totalCost;   /* 路径总代价 */
} Path;

/* 求从 start 到 end 的最小代价路径。
 * 找到返回 true 并填充 out；走不通返回 false（out->count 置 0）。
 * 注意：只走"可通行"的地块（草地算可通行，只是代价高）。 */
bool Path_FindShortest(const Map *map, Vec2i start, Vec2i end, Path *out);

/* 取某地块的行走代价。墙/越界返回极大值（表示禁止通行）。 */
int Path_GetTileCost(TileType tile);

/* 清空一条路径 */
void Path_Clear(Path *p);

#endif /* MAZE_PATH_H */
