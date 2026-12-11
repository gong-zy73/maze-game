/* ============================================================
 * reference_map.c —— 【参考实现 · 非编译产物】
 * 归属：成员B（迷宫与算法）
 *
 * ★★★ 这份文件不参与主工程编译 ★★★
 *   它放在 reference/ 目录里，是给你的"标准答案"和教学样例。
 *   正确用法：读懂它 → 自己写 src/map.c → 删掉 src/stub_map.c
 *
 * 建议做法：直接复制本文件为 src/map.c，把函数名后面的
 *          "参考实现"注释改成自己的思路，再逐行优化。
 * ============================================================ */
#include "maze.h"
#include "log.h"
#include <time.h>   /* 随机生成用时间做种子 */

/* ------------------------------------------------------------
 * 1. Map_LoadFromFile —— 从 txt 读取迷宫
 *
 * 文件格式：
 *   第 1 行：  20 20              (cols rows)
 *   第 2 行起：每行 cols 个数字，空格分隔
 *               数字含义见 types.h 的 TileType
 * ------------------------------------------------------------ */
bool Map_LoadFromFile(Map *map, const char *path)
{
    if (map == NULL || path == NULL) return false;

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        MZ_LOG_ERR( "[Map] 无法打开文件: %s", path);
        return false;
    }

    int cols = 0, rows = 0;
    if (fscanf(fp, "%d %d", &cols, &rows) != 2) {
        MZ_LOG_ERR( "[Map] 文件头格式错误（应为: cols rows）: %s", path);
        fclose(fp);
        return false;
    }

    if (cols <= 0 || rows <= 0 || cols > MAZE_MAX_COLS || rows > MAZE_MAX_ROWS) {
        MZ_LOG_ERR( "[Map] 尺寸非法: %d x %d", cols, rows);
        fclose(fp);
        return false;
    }

    /* 分配一维数组存所有格子 */
    TileType *tiles = (TileType *)calloc((size_t)cols * rows, sizeof(TileType));
    if (tiles == NULL) {
        MZ_LOG_ERR( "[Map] 内存分配失败");
        fclose(fp);
        return false;
    }

    /* 逐个读数字 */
    Vec2i startPos = VEC2I(-1, -1);
    Vec2i endPos   = VEC2I(-1, -1);

    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            int v = 0;
            if (fscanf(fp, "%d", &v) != 1) {
                MZ_LOG_ERR( "[Map] 数据不足，期望 %d 行 x %d 列", rows, cols);
                free(tiles);
                fclose(fp);
                return false;
            }
            /* 校验数值合法性。★ 老师编码的合法值是 -2,-1,0,1,2,3 ★
               注意起点(-1)和终点(-2)是负数，但它们是合法地块，
               落在格子里的就是普通地板（会被 start/end 贴图覆盖显示）。 */
            if (v != TILE_START && v != TILE_END &&
                v != TILE_FLOOR && v != TILE_WALL &&
                v != TILE_GRASS && v != TILE_LAVA) {
                MZ_LOG_WARN( "[Map] 非法地块值 %d at (%d,%d)，按墙处理", v, x, y);
                v = TILE_WALL;
            }
            /* 起点/终点格子在地图数组里存为普通地板，
               它们的坐标另外记下来。 */
            if (v == TILE_START) {
                startPos = VEC2I(x, y);
                tiles[y * cols + x] = TILE_FLOOR;
            } else if (v == TILE_END) {
                endPos = VEC2I(x, y);
                tiles[y * cols + x] = TILE_FLOOR;
            } else {
                tiles[y * cols + x] = (TileType)v;
            }
        }
    }

    fclose(fp);

    /* 填入 map 结构体 */
    map->cols  = cols;
    map->rows  = rows;
    map->tiles = tiles;

    /* 记录起点终点。文件里没有显式标记时，退回用兜底扫描。 */
    if (startPos.x >= 0 && endPos.x >= 0) {
        map->start = startPos;
        map->end   = endPos;
    } else {
        Map_FindStartEnd(map);
    }

    MZ_LOG_INFO( "[Map] 加载成功: %dx%d, 起点(%d,%d) 终点(%d,%d)",
             cols, rows, map->start.x, map->start.y, map->end.x, map->end.y);
    return true;
}

/* ------------------------------------------------------------
 * 2. Map_FindStartEnd —— 扫描全图找起点和终点
 * ------------------------------------------------------------ */
void Map_FindStartEnd(Map *map)
{
    if (map == NULL || map->tiles == NULL) return;

    /* ★★★ 修掉的 bug：起点/终点被无条件覆盖 ★★★
     *
     * 原来的实现是"扫全图找第一个可走格当起点、最后一个可走格当终点"，
     * 而且**无条件覆盖** map->start / map->end。
     * 但 include/map.h 里对这个函数的定位是：
     *   "主要用于『文件里没有显式标记起点终点』时的兜底"。
     * 也就是说，只有在**拿不到**标记时才该用兜底逻辑。
     *
     * 这个语义错位造成两个实际的 bug：
     *   1) Map_LoadFromFile 已经把 -1 / -2 的坐标记进了 map->start/end，
     *      紧接着 game.c 又调本函数，于是终点被改成"最后一个可走格"。
     *      只要文件里的 -2 不在最后一行，**终点门就画到别的格子去了**，
     *      而胜利判定也跟着落在错误的格子上 —— 这一局根本赢不了。
     *   2) 运行时生成的地图里 tiles 带 TILE_END 标记时，
     *      绘制循环会画一扇终点门，overlay 又按 map->end 画一扇 ——
     *      **画面上出现两个终点**（用户实际反馈过这个现象）。
     *
     * 现在的语义（和 map.h 的契约对齐）：
     *   1) tiles 里有 TILE_START / TILE_END 标记 -> 用标记；
     *   2) 否则 map->start / map->end 现值合法可走 -> 保留现值；
     *   3) 都没有 -> 才退回"第一个/最后一个可走格"。
     */
    Vec2i markedStart = VEC2I(-1, -1);
    Vec2i markedEnd   = VEC2I(-1, -1);

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = map->tiles[y * map->cols + x];
            if (t == TILE_START && markedStart.x < 0) markedStart = VEC2I(x, y);
            if (t == TILE_END   && markedEnd.x   < 0) markedEnd   = VEC2I(x, y);
        }
    }

    Vec2i start = map->start;
    Vec2i end   = map->end;

    /* --- 优先级 1：tiles 里的标记 --- */
    if (markedStart.x >= 0) start = markedStart;
    if (markedEnd.x   >= 0) end   = markedEnd;

    /* --- 优先级 2：现值合法就保留 --- */
    if (markedStart.x < 0 &&
        !(start.x >= 0 && start.y >= 0 &&
          start.x < map->cols && start.y < map->rows &&
          map->tiles[start.y * map->cols + start.x] != TILE_WALL)) {
        start = VEC2I(-1, -1);
    }
    if (markedEnd.x < 0 &&
        !(end.x >= 0 && end.y >= 0 &&
          end.x < map->cols && end.y < map->rows &&
          map->tiles[end.y * map->cols + end.x] != TILE_WALL)) {
        end = VEC2I(-1, -1);
    }

    /* --- 优先级 3：兜底（第一个 / 最后一个可走格）--- */
    if (start.x < 0 || end.x < 0) {
        Vec2i first = VEC2I(-1, -1);
        Vec2i last  = VEC2I(-1, -1);
        for (int y = 0; y < map->rows; y++) {
            for (int x = 0; x < map->cols; x++) {
                if (map->tiles[y * map->cols + x] == TILE_WALL) continue;
                if (first.x < 0) first = VEC2I(x, y);
                last = VEC2I(x, y);
            }
        }
        if (start.x < 0) start = first;
        if (end.x   < 0) end   = last;
    }
    if (start.x < 0) start = VEC2I(0, 0);
    if (end.x   < 0) end   = VEC2I(map->cols - 1, map->rows - 1);

    map->start = start;
    map->end   = end;
}

/* ------------------------------------------------------------
 * 3. Map_GetTile —— 取某格地块（越界返回墙，安全兜底）
 * ------------------------------------------------------------ */
TileType Map_GetTile(const Map *map, int x, int y)
{
    if (map == NULL || map->tiles == NULL) return TILE_WALL;
    if (!Map_IsInBounds(map, x, y))         return TILE_WALL;
    return map->tiles[y * map->cols + x];
}

/* ------------------------------------------------------------
 * 4. Map_IsInBounds —— 坐标是否在范围内
 * ------------------------------------------------------------ */
bool Map_IsInBounds(const Map *map, int x, int y)
{
    if (map == NULL) return false;
    return (x >= 0 && y >= 0 && x < map->cols && y < map->rows);
}

/* ------------------------------------------------------------
 * 5. Map_IsWalkable —— 该格能否站人
 *    墙不能走；熔岩"能踩但会死"，这里返回 false 让玩家碰不得。
 *    （如果你的实现想允许踩熔岩再判死，把 TILE_LAVA 那行去掉。）
 * ------------------------------------------------------------ */
bool Map_IsWalkable(const Map *map, int x, int y)
{
    TileType t = Map_GetTile(map, x, y);
    return (t != TILE_WALL) && (t != TILE_LAVA);
}

/* ------------------------------------------------------------
 * 6. Map_Free —— 释放内存
 * ------------------------------------------------------------ */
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

/* ------------------------------------------------------------
 * 7. Map_GenerateRandom —— 随机生成迷宫（进阶任务）
 *
 * 思路：递归分割法（Recursive Division）
 *   - 一开始整个区域都是通路
 *   - 随机在区域中间竖一堵墙 / 横一堵墙，墙上留一个洞
 *   - 对墙两侧的子区域递归重复
 *   - 这样生成的迷宫保证任意两点连通，且只有一条通路（完美迷宫）
 *
 * 备选思路：随机深度优先（DFS）挖隧道，见 tools/gen_maze.py
 * ------------------------------------------------------------ */
static void DivideRegion(Map *map, int x, int y, int w, int h, unsigned *rng)
{
    if (w < 3 || h < 3) return;   /* 太小了没法再分 */

    /* xorshift 随机数：比 rand() 更可控，且不需要额外 seed 全局变量 */
    *rng ^= *rng << 13;
    *rng ^= *rng >> 17;
    *rng ^= *rng << 5;

    if (w < h) {
        /* 区域比高 => 竖着切 */
        int wx = x + 1 + (int)(*rng % (unsigned)(w - 2));
        *rng ^= *rng << 13; *rng ^= *rng >> 17; *rng ^= *rng << 5;
        int hole = y + (int)(*rng % (unsigned)h);

        for (int i = y; i < y + h; i++) {
            map->tiles[i * map->cols + wx] = TILE_WALL;
        }
        map->tiles[hole * map->cols + wx] = TILE_FLOOR;   /* 留洞 */

        DivideRegion(map, x, y, wx - x, h, rng);
        DivideRegion(map, wx + 1, y, x + w - wx - 1, h, rng);
    } else {
        /* 区域比宽 => 横着切 */
        int wy = y + 1 + (int)(*rng % (unsigned)(h - 2));
        *rng ^= *rng << 13; *rng ^= *rng >> 17; *rng ^= *rng << 5;
        int hole = x + (int)(*rng % (unsigned)w);

        for (int i = x; i < x + w; i++) {
            map->tiles[wy * map->cols + i] = TILE_WALL;
        }
        map->tiles[wy * map->cols + hole] = TILE_FLOOR;

        DivideRegion(map, x, y, w, wy - y, rng);
        DivideRegion(map, x, wy + 1, w, y + h - wy - 1, rng);
    }
}

bool Map_GenerateRandom(Map *map, int cols, int rows)
{
    if (map == NULL) return false;
    if (cols < 5 || rows < 5 || cols > MAZE_MAX_COLS || rows > MAZE_MAX_ROWS) {
        MZ_LOG_ERR( "[Map] 随机生成尺寸非法: %dx%d", cols, rows);
        return false;
    }

    TileType *tiles = (TileType *)calloc((size_t)cols * rows, sizeof(TileType));
    if (tiles == NULL) return false;

    /* 全部填成通路 */
    for (int i = 0; i < cols * rows; i++) tiles[i] = TILE_FLOOR;

    map->cols  = cols;
    map->rows  = rows;
    map->tiles = tiles;

    /* 外框设墙 */
    for (int x = 0; x < cols; x++) {
        tiles[x]                    = TILE_WALL;
        tiles[(rows - 1) * cols + x] = TILE_WALL;
    }
    for (int y = 0; y < rows; y++) {
        tiles[y * cols]                = TILE_WALL;
        tiles[y * cols + cols - 1]     = TILE_WALL;
    }

    /* 递归分割生成内部迷宫 */
    /* 用时间做种子：每按一次 G 都能看到不同的迷宫。
       如果报告里需要"固定种子复现"，把这一行换回 0x9E3779B9u 即可。 */
    unsigned rng = (unsigned)time(NULL);
    DivideRegion(map, 1, 1, cols - 2, rows - 2, &rng);

    /* 起点(1,1)、终点(cols-2, rows-2) */
    map->start = VEC2I(1, 1);
    map->end   = VEC2I(cols - 2, rows - 2);
    tiles[1 * cols + 1]                     = TILE_START;
    tiles[(rows - 2) * cols + (cols - 2)]   = TILE_END;

    MZ_LOG_INFO( "[Map] 随机迷宫生成成功: %dx%d", cols, rows);
    return true;
}
