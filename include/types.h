/* ============================================================
 * types.h  —— 全局公共基础类型
 * 归属：成员A（组长）维护。任何成员需要新增公共类型，必须先在
 *       组内群里提出，经 A 确认后统一加到本文件。
 * 规则：本文件只放"纯类型和常量"，不放任何函数实现。
 * ============================================================ */
#ifndef MAZE_TYPES_H
#define MAZE_TYPES_H

/* C11 标准下 bool 是宏定义在 stdbool.h 里的，本文件是所有头文件的基础，
   所以在这里统一引入，后面谁都不用再单独 include。 */
#include <stdbool.h>

/* NULL 指针常量同样在 stddef.h 里，统一在这里引入。 */
#include <stddef.h>

/* 常用标准库也一并引入，避免每个人写代码时反复踩 include 缺失的坑。
   malloc / free 属于 stdlib.h，printf 属于 stdio.h。 */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

/* 迷宫最大行列上限（防止越界的安全阀） */
#define MAZE_MAX_COLS 64
#define MAZE_MAX_ROWS 64

/* 二维整数坐标（格子坐标系，不是像素坐标系） */
typedef struct {
    int x;   /* 列号，0 ~ cols-1，从左往右 */
    int y;   /* 行号，0 ~ rows-1，从上往下 */
} Vec2i;

/* 地块类型。
 *
 * ★ 数值即 .txt 迷宫文件里写的数字，务必与老师提供的资源完全一致 ★
 *   （依据老师下发的 资源文件/maze0.txt）
 *
 *   -1 = 起点 (start)   例：(1,1)
 *    0 = 地板 (floor)   可通行的普通地面
 *    1 = 墙   (wall)    不可通行
 *    2 = 草地 (grass)   可通行，但移动速度变慢
 *    3 = 熔岩 (lava)    可踩，但会累计失败次数
 *   -2 = 终点 (end)     例：(8,8)
 */
typedef enum {
    TILE_START = -1,
    TILE_FLOOR =  0,
    TILE_WALL  =  1,
    TILE_GRASS =  2,
    TILE_LAVA  =  3,
    TILE_END   = -2
} TileType;

/* 全局游戏状态（由 A 的 game.c 状态机使用） */
typedef enum {
    GAME_STATE_START   = 0,  /* 开始界面，等空格 */
    GAME_STATE_PLAYING = 1,  /* 游戏中 */
    GAME_STATE_WIN     = 2,  /* 胜利 */
    GAME_STATE_LOSE    = 3   /* 失败 */
} GameState;

/* 角色朝向（对应精灵图的 4 行）
 *
 * ★ 依据老师资源 character.png / slime.png 的排布 ★
 *   精灵图 144x192 = 3 列 x 4 行，每帧 48x48
 *     行 0 = 向下 (face down)   行 1 = 向右 (face right)
 *     行 2 = 向左 (face left)   行 3 = 向上 (face up)
 *   每行的 3 列是同一个朝向下的行走循环动画（3 帧）。
 */
typedef enum {
    DIR_DOWN  = 0,
    DIR_RIGHT = 1,
    DIR_LEFT  = 2,
    DIR_UP    = 3
} Facing;

/* 精灵图（Sprite Sheet）状态。
 * 引擎层负责贴图加载与逐帧绘制，业务模块只管改 facing 和推进动画。
 */
typedef struct {
    int  frameW;      /* 单帧宽高（老师的资源是 48x48） */
    int  frameH;
    int  cols;        /* 每行帧数（老师的资源是 3） */
    int  rows;        /* 行数 / 朝向数（老师的资源是 4） */
    int  animFrame;   /* 当前动画帧号 0 .. cols-1 */
    float animTimer;  /* 动画计时器 */
    float frameTime;  /* 每帧持续秒数 */
    Facing facing;    /* 当前朝向，决定取第几行 */
} SpriteState;

/* 快捷构造坐标的宏，避免到处写大括号 */
#define VEC2I(x, y) ((Vec2i){ (x), (y) })

#endif /* MAZE_TYPES_H */
