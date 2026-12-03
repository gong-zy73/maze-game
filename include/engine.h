/* ============================================================
 * engine.h  —— 引擎层：窗口、资源加载、渲染辅助
 * 归属：成员A（组长）独占实现 —— src/engine.c
 *
 * 引擎层是"外壳"，负责：
 *   1. 创建游戏窗口
 *   2. 加载图片资源（地块贴图 + 角色精灵图）
 *   3. 绘制辅助：画格子、画贴图、画精灵图的某一帧
 *   4. 帧率控制
 *
 * ★ 资源全部来自老师下发的 资源文件.zip ★
 *   floor.png / wall.png / grass.png / lava.png / start.png / end.png
 *       —— 48x48 单张地块贴图
 *   character.png / slime.png
 *       —— 144x192 精灵图，3列 x 4行，每帧 48x48
 *          行 0=下 行 1=右 行 2=左 行 3=上，每行 3 帧行走循环
 *
 * 引擎层不认识"玩家""怪物""迷宫"这些业务概念，
 * 只认识"贴图""格子""坐标"。这样各模块解耦。
 * ============================================================ */
#ifndef MAZE_ENGINE_H
#define MAZE_ENGINE_H

#include "raylib.h"
#include "types.h"
#include "log.h"

/* ---------- 游戏窗口参数 ----------
 * 老师的资源是 48x48 的地块贴图，所以 CELL_SIZE 直接取 48，
 * 贴图 1:1 显示不会模糊。
 *
 * ★ 窗口大小按地图尺寸动态调整 ★
 *   地图加载后调用 Engine_ResizeForMap(cols, rows)，
 *   窗口正好贴合地图，不会留大片空白。
 *   下面两个常量是"最大尺寸"，用于限制不超过屏幕。
 */
#define MAX_SCREEN_W 1000
#define MAX_SCREEN_H 1070
#define GAME_TITLE   "Maze Game - 软件工程实验"

/* ---------- 网格绘制参数 ---------- */
#define CELL_SIZE      48      /* 每个格子多少像素（与老师贴图 1:1） */
#define GRID_ORIGIN_X  20      /* 网格左上角在窗口里的位置 */
#define GRID_ORIGIN_Y  80      /* 网格左上角在窗口里的位置（上方留给 HUD） */

/* ---------- 精灵图布局（依据老师资源） ---------- */
#define SPRITE_FRAME_SIZE 48   /* 单帧 48x48 */
#define SPRITE_COLS       3    /* 每行 3 帧（行走循环） */
#define SPRITE_ROWS       4    /* 4 行 = 4 个朝向 */

/* 资源句柄集合。A 负责加载和维护，其他模块只读使用。 */
typedef struct {
    Texture2D floor;      /* 地板 */
    Texture2D wall;       /* 墙 */
    Texture2D grass;      /* 草地 */
    Texture2D lava;       /* 熔岩 */
    Texture2D start;      /* 起点 */
    Texture2D end;        /* 终点 */
    Texture2D character;  /* 角色精灵图（整张） */
    Texture2D slime;      /* 史莱姆精灵图（整张） */
    bool     loaded;      /* 是否加载成功 */
} Assets;

/* 打开窗口。失败会直接 exit。 */
void Engine_InitWindow(void);

/* ★ 按地图尺寸调整窗口大小 ★
 * 地图加载完之后调用，让窗口正好贴合地图。
 * 宽度 = GRID_ORIGIN_X + cols*CELL_SIZE + 右边留白
 * 高度 = GRID_ORIGIN_Y + rows*CELL_SIZE + 下边留白
 * 不会超过 MAX_SCREEN_W / MAX_SCREEN_H。 */
void Engine_ResizeForMap(int cols, int rows);

/* 当前窗口的实际尺寸（ui.c 画界面时要用） */
int Engine_GetScreenW(void);
int Engine_GetScreenH(void);

/* 关闭窗口（程序退出前调用） */
void Engine_CloseWindow(void);

/* 加载 assets/ 目录下的所有贴图。
 * 若某个文件缺失，会用程序生成的纯色方块代替，保证游戏仍能跑，
 * 并在终端打印警告（不会崩溃）。 */
void Engine_LoadAssets(Assets *assets);

/* 释放贴图 */
void Engine_UnloadAssets(Assets *assets);

/* 按网格坐标取格子左上角的像素坐标 */
Vec2i Engine_CellToPixel(int cellX, int cellY);

/* 在指定格子绘制一张贴图（自动按 CELL_SIZE 缩放） */
void Engine_DrawTextureAt(Texture2D tex, int cellX, int cellY);

/* 画一个纯色格子（用于路径提示等不需要美术资源的东西） */
void Engine_DrawSolidCell(int cellX, int cellY, Color color);

/* ★ 精灵图绘制 ★
 * 从整张精灵图里取出 (facing 行, animFrame 列) 这一帧，
 * 缩放后画到指定格子。 */
void Engine_DrawSpriteFrame(Texture2D sheet, const SpriteState *s,
                            int cellX, int cellY);

/* 初始化一个精灵状态（老师的资源：3列4行，每帧48x48） */
void Engine_InitSpriteState(SpriteState *s, float frameTime);

/* 推进动画计时器。animFrame 在 0..cols-1 之间循环。
 * moving 为 false 时不推进（静止不播动画）。 */
void Engine_UpdateSpriteState(SpriteState *s, float dt, bool moving);

/* 统一的帧率限制：限制到 60 FPS，返回本帧实际耗时(秒) */
float Engine_LimitFPS(void);

/* 资源目录路径（默认 "assets"） */
const char *Engine_GetAssetDir(void);

#endif /* MAZE_ENGINE_H */
