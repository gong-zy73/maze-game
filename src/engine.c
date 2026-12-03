/* ============================================================
 * engine.c —— 引擎层实现
 * 归属：成员A（组长）
 *
 * 职责：
 *   1. 开窗 / 关窗
 *   2. 加载贴图（缺图时自动生成占位色块，保证能跑）
 *   3. 网格坐标 <-> 像素坐标 换算
 *   4. 帧率限制
 *
 * 本文件不包含任何"迷宫游戏"业务逻辑，只做通用图形工作。
 * ============================================================ */
#include "engine.h"
#include <stdio.h>
#include <string.h>

/* ---------------- 内部状态 ---------------- */
static bool g_windowReady = false;
static int  g_screenW = MAX_SCREEN_W;
static int  g_screenH = MAX_SCREEN_H;

/* ---------------- 窗口 ---------------- */
void Engine_InitWindow(void)
{
    if (g_windowReady) return;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    /* g_screenW/H 可能已被 Engine_ResizeForMap 按地图尺寸预先算好 */
    InitWindow(g_screenW, g_screenH, GAME_TITLE);
    SetTargetFPS(60);
    /* ESC 直接退出：截图里一直写着 ESC: quit，但之前根本没实现 */
    SetExitKey(KEY_ESCAPE);
    g_windowReady = true;

    MZ_LOG_INFO( "[Engine] window initialized: %dx%d", g_screenW, g_screenH);
}

/* 按地图尺寸调整窗口，让窗口正好贴合地图（不留大片空白） */
void Engine_ResizeForMap(int cols, int rows)
{
    if (cols <= 0 || rows <= 0) return;

    int w = GRID_ORIGIN_X + cols * CELL_SIZE + 20;   /* 右边留白 20 */
    int h = GRID_ORIGIN_Y + rows * CELL_SIZE + 30;   /* 下边留白 30 */

    if (w > MAX_SCREEN_W) w = MAX_SCREEN_W;
    if (h > MAX_SCREEN_H) h = MAX_SCREEN_H;

    g_screenW = w;
    g_screenH = h;

    /* 窗口还没创建时只记录尺寸，等 InitWindow 时用；
       已经创建了才真正调整窗口大小。 */
    if (g_windowReady) {
        SetWindowSize(w, h);
    }
    MZ_LOG_INFO( "[Engine] window sized for %dx%d map: %dx%d", cols, rows, w, h);
}

int Engine_GetScreenW(void) { return g_screenW; }
int Engine_GetScreenH(void) { return g_screenH; }

void Engine_CloseWindow(void)
{
    if (!g_windowReady) return;
    CloseWindow();
    g_windowReady = false;
}

/* ---------------- 资源路径 ---------------- */
const char *Engine_GetAssetDir(void)
{
    return "assets";
}

/* 生成一张纯色占位贴图（当美术资源缺失时使用，避免程序崩溃） */
static Texture2D MakePlaceholder(Color color)
{
    /* 老师的资源是 48x48，占位图用同样尺寸 */
    Image img = GenImageColor(CELL_SIZE, CELL_SIZE, color);
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

/* 优先加载真实图片；失败则退回占位色块 */
static Texture2D LoadOrFallback(const char *file, Color fallback, const char *label)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", Engine_GetAssetDir(), file);

    if (FileExists(path)) {
        Texture2D tex = LoadTexture(path);
        if (tex.id != 0) {
            MZ_LOG_INFO( "[Engine] loaded texture: %s", path);
            return tex;
        }
    }

    MZ_LOG_WARN( "[Engine] missing texture '%s' (%s) -> using solid placeholder", path, label);
    return MakePlaceholder(fallback);
}

void Engine_LoadAssets(Assets *assets)
{
    if (assets == NULL) return;

    /* ---- 地块贴图：老师资源，均为 48x48 单张 ---- */
    assets->floor = LoadOrFallback("floor.png", (Color){ 207, 206, 181, 255 }, "floor");
    assets->wall  = LoadOrFallback("wall.png",  (Color){ 143, 147, 149, 255 }, "wall");
    assets->grass = LoadOrFallback("grass.png", (Color){  90, 118,  63, 255 }, "grass");
    assets->lava  = LoadOrFallback("lava.png",  (Color){ 148,  84,  63, 255 }, "lava");
    assets->start = LoadOrFallback("start.png", (Color){ 209, 192, 100, 255 }, "start");
    assets->end   = LoadOrFallback("end.png",   (Color){ 200, 185, 106, 255 }, "end");

    /* ---- 角色精灵图：144x192，3列x4行，每帧 48x48 ---- */
    assets->character = LoadOrFallback("character.png", (Color){ 230, 150,  40, 255 }, "character");
    assets->slime     = LoadOrFallback("slime.png",     (Color){  60, 170, 210, 255 }, "slime");

    assets->loaded = true;
    MZ_LOG_INFO( "[Engine] all assets ready (teacher resource pack)");
}

void Engine_UnloadAssets(Assets *assets)
{
    if (assets == NULL || !assets->loaded) return;

    UnloadTexture(assets->floor);
    UnloadTexture(assets->wall);
    UnloadTexture(assets->grass);
    UnloadTexture(assets->lava);
    UnloadTexture(assets->start);
    UnloadTexture(assets->end);
    UnloadTexture(assets->character);
    UnloadTexture(assets->slime);

    assets->loaded = false;
}

/* ---------------- 坐标换算 ---------------- */
Vec2i Engine_CellToPixel(int cellX, int cellY)
{
    Vec2i p;
    p.x = GRID_ORIGIN_X + cellX * CELL_SIZE;
    p.y = GRID_ORIGIN_Y + cellY * CELL_SIZE;
    return p;
}

void Engine_DrawTextureAt(Texture2D tex, int cellX, int cellY)
{
    Vec2i p = Engine_CellToPixel(cellX, cellY);
    Rectangle src = { 0.0f, 0.0f, (float)tex.width, (float)tex.height };
    Rectangle dst = { (float)p.x, (float)p.y, (float)CELL_SIZE, (float)CELL_SIZE };
    Vector2   org = { 0.0f, 0.0f };
    DrawTexturePro(tex, src, dst, org, 0.0f, WHITE);
}

void Engine_DrawSolidCell(int cellX, int cellY, Color color)
{
    Vec2i p = Engine_CellToPixel(cellX, cellY);
    DrawRectangle(p.x, p.y, CELL_SIZE, CELL_SIZE, color);
}

/* ---------------- 精灵图 ---------------- */

/* 初始化一个精灵状态
 *
 * 老师资源的精灵图是 144x192，切成 3列 x 4行，每帧 48x48：
 *   行 0 = 向下   行 1 = 向右   行 2 = 向左   行 3 = 向上
 *   每行的 3 列是同一朝向下的行走循环
 */
void Engine_InitSpriteState(SpriteState *s, float frameTime)
{
    if (s == NULL) return;
    s->frameW     = SPRITE_FRAME_SIZE;
    s->frameH     = SPRITE_FRAME_SIZE;
    s->cols       = SPRITE_COLS;
    s->rows       = SPRITE_ROWS;
    s->animFrame  = 0;
    s->animTimer  = 0.0f;
    s->frameTime  = (frameTime > 0.0f) ? frameTime : 0.15f;
    s->facing     = DIR_DOWN;
}

/* 推进动画：只有 moving 为 true 时才循环切帧 */
void Engine_UpdateSpriteState(SpriteState *s, float dt, bool moving)
{
    if (s == NULL) return;

    if (!moving) {
        s->animTimer = 0.0f;
        return;
    }

    s->animTimer += dt;
    while (s->animTimer >= s->frameTime) {
        s->animTimer -= s->frameTime;
        s->animFrame = (s->animFrame + 1) % s->cols;
    }
}

/* 绘制精灵图的某一帧到指定格子
 *
 * src 矩形 = (animFrame 列, facing 行) 那一格 48x48
 * dst 矩形 = 目标格子的 CELL_SIZE x CELL_SIZE
 */
void Engine_DrawSpriteFrame(Texture2D sheet, const SpriteState *s,
                            int cellX, int cellY)
{
    if (s == NULL) return;

    Vec2i p = Engine_CellToPixel(cellX, cellY);

    int col = s->animFrame;
    if (col < 0) col = 0;
    if (col >= s->cols) col = s->cols - 1;

    int row = (int)s->facing;
    if (row < 0) row = 0;
    if (row >= s->rows) row = s->rows - 1;

    Rectangle src = {
        (float)(col * s->frameW),
        (float)(row * s->frameH),
        (float)s->frameW,
        (float)s->frameH
    };
    Rectangle dst = { (float)p.x, (float)p.y, (float)CELL_SIZE, (float)CELL_SIZE };
    Vector2   org = { 0.0f, 0.0f };

    DrawTexturePro(sheet, src, dst, org, 0.0f, WHITE);
}

/* ---------------- 帧率 ---------------- */
float Engine_LimitFPS(void)
{
    /* raylib 的 SetTargetFPS(60) 已经处理了大部分节流，
       这里额外做一次手动等待，保证在低性能机器上也不会掉帧过快。 */
    double t = GetTime();
    while (GetTime() - t < 1.0 / 120.0) { /* 忙等一小会儿 */ }
    return GetFrameTime();
}
