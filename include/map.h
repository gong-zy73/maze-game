/* ============================================================
 * map.h  —— 迷宫地图模块接口（B 负责实现）
 * 归属：接口由成员A 定义，**实现由成员B 完成**（src/map.c）
 *
 * ★ 成员B 注意：本文件是"契约"，你只实现 src/map.c 里的函数体，
 *   不要修改 include/map.h 的函数签名（改了全组都要跟着改）。
 *   如果确实需要改签名，先跟 A 确认。
 * ============================================================ */
#ifndef MAZE_MAP_H
#define MAZE_MAP_H

#include "types.h"

/* 迷宫数据结构。所有模块通过指针引用它，不要拷贝。 */
typedef struct {
    int       cols;    /* 列数（宽） */
    int       rows;    /* 行数（高） */
    TileType *tiles;   /* 一维数组，长度 = cols * rows，索引 = y*cols + x */
    Vec2i     start;   /* 起点格坐标 */
    Vec2i     end;     /* 终点格坐标 */
} Map;

/* 从 .txt 文件加载迷宫。成功返回 true。
 *
 * ★ 文件格式（严格依据老师下发的 资源文件/maze0.txt）★
 *   第 1 行：  cols rows      例如 "10 10"
 *   第 2 行起：rows 行，每行 cols 个整数，空格分隔
 *
 *   整数的含义（与 types.h 的 TileType 枚举值一一对应）：
 *      -1 = 起点    0 = 地板    1 = 墙
 *       2 = 草地    3 = 熔岩   -2 = 终点
 *
 *   示例（老师提供的 maze0.txt，10x10）：
 *        10 10
 *        1 1 1 1 1 1 1 1 1 1
 *        1 -1 0 0 0 1 2 2 2 1
 *        ...
 *        1 2 2 2 2 2 0 0 -2 1
 *        1 1 1 1 1 1 1 1 1 1
 *
 * 失败返回 false，并在终端打印原因（用 MZ_LOG_ERR）。 */
bool Map_LoadFromFile(Map *map, const char *path);

/* 随机生成迷宫（进阶任务）。cols/rows 建议用偶数，保证连通。
 * 成功后 map->start / map->end 会被填好。 */
bool Map_GenerateRandom(Map *map, int cols, int rows);

/* 释放 Map 内部动态分配的内存。程序退出前必须调用。 */
void Map_Free(Map *map);

/* 取某格的地块类型。越界返回 TILE_WALL（安全默认值） */
TileType Map_GetTile(const Map *map, int x, int y);

/* 该格是否可以站立（墙和熔岩除外）。
 * 熔岩可以走进去但会触发失败判定，所以这里返回 false。
 * 起点/终点在数组里存的就是 TILE_FLOOR，无需特判。 */
bool Map_IsWalkable(const Map *map, int x, int y);

/* 坐标是否在地图范围内 */
bool Map_IsInBounds(const Map *map, int x, int y);

/* 找到地图上起点与终点的位置，写进 map->start / map->end。
 * ★ 注意 ★
 *   Map_LoadFromFile 读入时已经把 -1 / -2 转成了 TILE_FLOOR，
 *   所以正常流程下起点终点坐标在读文件时就记好了。
 *   这个函数主要用于"文件里没有显式标记起点终点"时的兜底：
 *   取第一个可通行格作起点、最后一个作终点。 */
void Map_FindStartEnd(Map *map);

#endif /* MAZE_MAP_H */
