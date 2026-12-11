/* ============================================================
 * ui.cpp —— 界面 / HUD 模块实现
 * 归属：成员D（AI、界面与测试）
 *
 * 本文件实现 ui.h 里声明的函数：
 *   UI_DrawStartScreen / UI_DrawHUD / UI_DrawWinScreen / UI_DrawLoseScreen
 *   UI_SetStepCount / UI_DrawHintPath
 *
 * ★ 需求对照（成员D 的任务书）★
 *   1) 开始界面：显示提示，按空格开始
 *   2) HUD：步数、当前地块状态、提示开关状态
 *      （提示开关的按键与 C 的路径开关统一，就是 H）
 *   3) 路径提示显示：读 B 算出的路径，用 DrawLine / DrawCircle 高亮
 *
 * 三个设计要点：
 *
 * 1) 中文字体
 *    raylib 的默认字体只有 ASCII，直接 DrawText("迷宫游戏") 会画成 "????"。
 *    所以这里在第一次绘制时用 LoadFontEx 从 Windows 自带字体
 *    （黑体 / 微软雅黑 / 宋体）里按"本界面用到的所有汉字"烘焙一套字库。
 *    字表由 kTexts[] 自动拼出来，画什么字就加载什么字，不会漏。
 *    找不到字体时降级回默认字体并打警告（画面会是问号，但不会崩）。
 *
 * 2) 自适应布局
 *    窗口宽度由地图尺寸决定：10x10 是 520 像素，20x20 是 1000 像素。
 *    所有字号、间距都按 W < 700 分成"紧凑 / 标准"两档，
 *    这样两种地图下 HUD 都不会挤在一起或溢出窗口。
 *
 * 3) 界面只负责"画"
 *    本文件不判断胜负、不改玩家状态，只读 Map / Player / Monster 的字段。
 *    胜负由 game.c 唯一裁决，符合"单一裁决点"的分层设计。
 * ============================================================ */
#include "maze.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * 一、界面上的全部文字
 *
 * ★ 全部集中在这里定义 ★
 *   绘制时用宏，加载字库时把 kTexts[] 拼起来取码点，
 *   保证"写出来的字"和"烘焙的字"永远是同一套。
 * ============================================================ */
#define T_TITLE      "迷宫游戏"
#define T_TITLE_EN   "MAZE GAME"
#define T_SUB        "软件工程实验"

#define T_RULE1      "方向键 / WASD：移动小人"
#define T_RULE2      "H：开 / 关路径提示"
#define T_RULE3      "G：随机生成一张地图"
#define T_RULE4      "草地会减速，熔岩踩两次判负"
#define T_RULE5      "被怪物抓到扣 1 格血，共 3 格"
#define T_START_KEY  "按 空格 开始游戏"
#define T_FOOT       "R 重开    G 换图    ESC 退出"

#define F_STEP       "步数 %d"
#define F_TILE       "地块 %s"
#define F_LAVA       "熔岩 %d/2"
#define T_HINT_ON    "提示 开（H）"
#define T_HINT_OFF   "提示 关（H）"
#define F_MON        "怪物 %d 格"
#define T_HP         "血量"

#define T_WIN        "通关成功"
#define F_WIN_STEPS  "你用 %d 步走到了终点"
#define F_WIN_INFO   "踩熔岩 %d 次 · 剩余血量 %d/%d"
#define T_WIN_KEY    "按 R 重新开始    G 换一张地图    ESC 退出"

#define T_LOSE        "挑战失败"
#define T_LOSE_LAVA   "踩到熔岩两次，生命耗尽"
#define T_LOSE_MON    "被怪物抓住，生命耗尽"
#define F_LOSE_STEPS  "本次走了 %d 步"
#define T_LOSE_KEY    "按 R 重新开始    G 换一张地图    ESC 退出"

#define T_TILE_START "起点"
#define T_TILE_FLOOR "地板"
#define T_TILE_GRASS "草地"
#define T_TILE_LAVA  "熔岩"
#define T_TILE_END   "终点"
#define T_TILE_WALL  "墙"

/* 需要烘焙进字库的全部文字（顺序无所谓，重复也没关系） */
static const char *const kTexts[] = {
    T_TITLE, T_TITLE_EN, T_SUB,
    T_RULE1, T_RULE2, T_RULE3, T_RULE4, T_RULE5, T_START_KEY, T_FOOT,
    F_STEP, F_TILE, F_LAVA, T_HINT_ON, T_HINT_OFF, F_MON, T_HP,
    T_WIN, F_WIN_STEPS, F_WIN_INFO, T_WIN_KEY,
    T_LOSE, T_LOSE_LAVA, T_LOSE_MON, F_LOSE_STEPS, T_LOSE_KEY,
    T_TILE_START, T_TILE_FLOOR, T_TILE_GRASS, T_TILE_LAVA, T_TILE_END, T_TILE_WALL,
    "0123456789 /:%()[]-.,!?HPESCGRWASD"
};

/* ============================================================
 * 二、配色
 * ============================================================ */
#define COL_BG_TOP    (Color){  26,  30,  40, 255 }
#define COL_BG_BOTTOM (Color){  16,  19,  26, 255 }
#define COL_BAR       (Color){  17,  20,  28, 238 }
#define COL_PANEL     (Color){  20,  26,  36, 246 }
#define COL_BORDER    (Color){  74,  92, 118, 255 }
#define COL_TEXT      (Color){ 228, 234, 242, 255 }
#define COL_DIM       (Color){ 150, 161, 178, 255 }
#define COL_FAINT     (Color){ 104, 114, 132, 255 }
#define COL_GOLD      (Color){ 240, 196, 106, 255 }
#define COL_GREEN     (Color){ 124, 216, 150, 255 }
#define COL_RED       (Color){ 226, 112, 112, 255 }
#define COL_ORANGE    (Color){ 236, 158,  86, 255 }

/* ============================================================
 * 三、字库加载
 * ============================================================ */
static Font g_uiFont;
static bool g_uiFontReady = false;   /* 是否已经尝试过加载 */
static bool g_uiFontIsCJK = false;   /* 是否真的加载到了中文字体 */

static void LoadUIFont(void)
{
    if (g_uiFontReady) return;
    g_uiFontReady = true;

    /* --- 1. 把 kTexts[] 拼成一个大字符串，外加 ASCII 全表 --- */
    static const char ASCII_SET[] =
        " !\"#$%&'()*+,-./0123456789:;<=>?@"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
        "abcdefghijklmnopqrstuvwxyz{|}~";

    size_t total = sizeof(ASCII_SET);
    int n = (int)(sizeof(kTexts) / sizeof(kTexts[0]));
    for (int i = 0; i < n; i++) total += strlen(kTexts[i]);

    char *pool = (char *)malloc(total + 1);
    if (pool == NULL) {
        g_uiFont = GetFontDefault();
        g_uiFontIsCJK = false;
        return;
    }
    pool[0] = '\0';
    for (int i = 0; i < n; i++) strcat(pool, kTexts[i]);
    strcat(pool, ASCII_SET);

    int  cpCount = 0;
    int *cps = LoadCodepoints(pool, &cpCount);
    free(pool);

    /* --- 2. 依次尝试本机可用的中文字体 ---
       工程自带字体优先（assets/fonts/），没有就用 Windows 系统字体。
       64 是"烘焙字号"，实际绘制时可以缩小，比直接烘 16px 清晰得多。

       ★ 踩过的坑 ★
         C:/Windows/Fonts/msyh.ttc 是"字体集合（TTC）"，
         raylib 底层用的 stb_truetype 读不了 TTC 的集合头，
         会打印 "Font is not supported ... reverted to default font"，
         然后**返回默认字体**（texture.id 仍非 0，容易被误判为成功）。
         所以这里：
           1. 优先用 simhei.ttf（黑体，单字体 TTF，一定能读）
           2. 判断成功时同时比较 texture.id 和 glyphCount，
              避免把"退回默认字体"当成加载成功。 */
    static const char *const candidates[] = {
        "assets/fonts/simhei.ttf",
        "assets/fonts/msyh.ttf",
        "C:/Windows/Fonts/simhei.ttf",
        "C:/Windows/Fonts/Deng.ttf",
        "C:/Windows/Fonts/msyh.ttf",
        "C:/Windows/Fonts/msyh.ttc",
        "C:/Windows/Fonts/simsun.ttc",
        NULL
    };

    Font def = GetFontDefault();

    for (int i = 0; candidates[i] != NULL; i++) {
        if (!FileExists(candidates[i])) continue;

        Font f = LoadFontEx(candidates[i], 64, cps, cpCount);

        /* 判据：texid 不能是默认字体的，而且确实烘焙出了字形 */
        if (f.texture.id != 0 && f.texture.id != def.texture.id && f.glyphCount > 0) {
            /* 缩小绘制时用双线性过滤，字边缘不会锯齿 */
            SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
            g_uiFont      = f;
            g_uiFontIsCJK = true;
            MZ_LOG_INFO("[UI] 中文字体已加载: %s（%d 个字形）", candidates[i], f.glyphCount);
            if (cps != NULL) UnloadCodepoints(cps);
            return;
        }

        /* 加载失败时 raylib 返回的是默认字体，不能 Unload，否则会崩 */
        MZ_LOG_WARN("[UI] 字体不可用，换下一个：%s", candidates[i]);
    }

    if (cps != NULL) UnloadCodepoints(cps);

    /* --- 3. 全部失败：降级 --- */
    g_uiFont      = GetFontDefault();
    g_uiFontIsCJK = false;
    MZ_LOG_WARN("[UI] 没找到中文字体，界面中文会显示为问号（不影响游戏逻辑）");
}

/* ============================================================
 * 四、文字绘制小工具
 * ============================================================ */

/* 一段文字的像素宽度 */
static float TW(const char *text, float size)
{
    return MeasureTextEx(g_uiFont, text, size, 0.0f).x;
}

/* 左上角对齐 */
static void TX(const char *text, float x, float y, float size, Color color)
{
    DrawTextEx(g_uiFont, text, (Vector2){ x, y }, size, 0.0f, color);
}

/* 水平居中（cx 是中心点） */
static void TXC(const char *text, float cx, float y, float size, Color color)
{
    TX(text, cx - TW(text, size) / 2.0f, y, size, color);
}

/* 右对齐（rightX 是右边界） */
static void TXR(const char *text, float rightX, float y, float size, Color color)
{
    TX(text, rightX - TW(text, size), y, size, color);
}

/* ============================================================
 * 五、通用：背景与面板
 * ============================================================ */

/* 整屏渐变底色 + 淡淡的网格，避免大片纯黑显得空 */
static void DrawBackdrop(void)
{
    int W = Engine_GetScreenW();
    int H = Engine_GetScreenH();

    DrawRectangleGradientV(0, 0, W, H, COL_BG_TOP, COL_BG_BOTTOM);

    Color grid = Color{ 255, 255, 255, 10 };
    for (int x = 0; x < W; x += 40) DrawLine(x, 0, x, H, grid);
    for (int y = 0; y < H; y += 40) DrawLine(0, y, W, y, grid);
}

/* 居中面板 */
static void DrawPanel(float cx, float cy, float w, float h)
{
    Rectangle r = { cx - w / 2.0f, cy - h / 2.0f, w, h };
    DrawRectangleRec(r, COL_PANEL);
    DrawRectangleRec(r, COL_BORDER);
}

/* ============================================================
 * 六、开始界面
 * ============================================================ */
void UI_DrawStartScreen(void)
{
    LoadUIFont();

    int W = Engine_GetScreenW();
    int H = Engine_GetScreenH();

    DrawBackdrop();

    bool compact = (W < 700);
    float titleSize = compact ? 40.0f : 52.0f;
    float lineSize  = compact ? 15.0f : 18.0f;

    float panelW = compact ? (float)W - 40.0f : 560.0f;
    float panelH = compact ? 320.0f : 400.0f;
    float cx = W / 2.0f;
    float cy = H / 2.0f;

    DrawPanel(cx, cy, panelW, panelH);

    /* ★ 纵向用"游标"排版 ★
       之前是每段文字各算各的 y，标题块和说明行会撞在一起
       （副标题压在第一条说明上）。
       现在改成从上往下依次排版，每写一行就把游标往下推，
       这样加一行说明也不会重叠。 */
    float top   = cy - panelH / 2.0f;
    float cur   = top + (compact ? 26.0f : 30.0f);
    float gap   = compact ? 26.0f : 30.0f;

    TXC(T_TITLE, cx, cur, titleSize, COL_GOLD);
    cur += titleSize + 4.0f;

    TXC(T_TITLE_EN, cx, cur, lineSize, COL_FAINT);
    cur += lineSize + 4.0f;

    TXC(T_SUB, cx, cur, lineSize, COL_DIM);
    cur += gap + 4.0f;

    TXC(T_RULE1, cx, cur, lineSize, COL_TEXT);  cur += gap;
    TXC(T_RULE2, cx, cur, lineSize, COL_TEXT);  cur += gap;
    TXC(T_RULE3, cx, cur, lineSize, COL_TEXT);  cur += gap;
    TXC(T_RULE4, cx, cur, lineSize, COL_DIM);   cur += gap;
    TXC(T_RULE5, cx, cur, lineSize, COL_DIM);   cur += gap + 6.0f;

    /* 开始提示（呼吸闪烁） */
    float blink = 0.6f + 0.4f * (float)sin((double)GetTime() * 3.0);
    TXC(T_START_KEY, cx, cur, lineSize + 4.0f,
        Color{ (unsigned char)(124 + 100 * blink),
               (unsigned char)(216 * blink + 30),
               (unsigned char)(150 * blink + 20), 255 });

    /* 底部按键提示 */
    TXC(T_FOOT, cx, cy + panelH / 2.0f - 28.0f, lineSize - 2.0f, COL_FAINT);
}

/* ============================================================
 * 七、HUD
 * ============================================================ */

/* 步数由 game.c 通过 UI_SetStepCount 传进来 */
static int g_stepCount = 0;

void UI_SetStepCount(int steps)
{
    g_stepCount = (steps < 0) ? 0 : steps;
}

/* 当前所在地块的名字（需求：HUD 要显示"当前地块状态"） */
static const char *TileName(const Map *map, const Player *p)
{
    if (map == NULL || p == NULL) return T_TILE_FLOOR;

    if (p->pos.x == map->start.x && p->pos.y == map->start.y) return T_TILE_START;
    if (p->pos.x == map->end.x   && p->pos.y == map->end.y)   return T_TILE_END;

    switch (Map_GetTile(map, p->pos.x, p->pos.y)) {
        case TILE_GRASS: return T_TILE_GRASS;
        case TILE_LAVA:  return T_TILE_LAVA;
        case TILE_WALL:  return T_TILE_WALL;
        default:         return T_TILE_FLOOR;
    }
}

/* 地块对应的颜色 */
static Color TileColor(const Map *map, const Player *p)
{
    const char *name = TileName(map, p);
    if (strcmp(name, T_TILE_GRASS) == 0) return COL_GREEN;
    if (strcmp(name, T_TILE_LAVA)  == 0) return COL_ORANGE;
    if (strcmp(name, T_TILE_START) == 0) return COL_GOLD;
    if (strcmp(name, T_TILE_END)   == 0) return COL_GOLD;
    return COL_TEXT;
}

void UI_DrawHUD(const Map *map, const Player *p, const Monster *m, bool hintOn)
{
    LoadUIFont();

    int W = Engine_GetScreenW();
    bool compact = (W < 700);

    float size = compact ? 15.0f : 19.0f;
    float small = compact ? 12.0f : 14.0f;

    /* 顶部信息条 */
    DrawRectangle(0, 0, W, compact ? 66 : 76, COL_BAR);
    DrawLine(0, compact ? 66 : 76, W, compact ? 66 : 76, COL_BORDER);

    /* --- 第一行：步数 / 地块 / 熔岩 / 血量 / 提示开关 --- */
    float x = 14.0f;
    float y = 12.0f;

    char buf[64];

    /* 步数 */
    snprintf(buf, sizeof(buf), F_STEP, g_stepCount);
    TX(buf, x, y, size, COL_TEXT);
    x += TW(buf, size) + (compact ? 12.0f : 20.0f);

    /* 当前地块状态 */
    snprintf(buf, sizeof(buf), F_TILE, TileName(map, p));
    TX(buf, x, y, size, TileColor(map, p));
    x += TW(buf, size) + (compact ? 12.0f : 20.0f);

    /* 熔岩次数 */
    snprintf(buf, sizeof(buf), F_LAVA, p->lavaHits);
    TX(buf, x, y, size, (p->lavaHits >= 1) ? COL_ORANGE : COL_DIM);
    if (!compact) {
        x += TW(buf, size) + 20.0f;

        /* 血量：满血绿色，掉血变红 */
        TX(T_HP, x, y, size, COL_DIM);
        x += TW(T_HP, size) + 8.0f;
        for (int i = 0; i < PLAYER_MAX_HP; i++) {
            Color c = (i < p->hp) ? COL_GREEN : Color{ 70, 78, 92, 255 };
            DrawCircleV((Vector2){ x + 6.0f, y + size * 0.45f }, 5.0f, c);
            x += 14.0f;
        }
    }

    /* 提示开关状态（右侧） */
    TXR(hintOn ? T_HINT_ON : T_HINT_OFF, W - 14.0f, y, size,
        hintOn ? COL_GOLD : COL_DIM);

    /* --- 第二行：怪物距离 / 按键提示 --- */
    float y2 = y + size + 8.0f;

    if (m != NULL) {
        int dist = abs(p->pos.x - m->pos.x) + abs(p->pos.y - m->pos.y);
        snprintf(buf, sizeof(buf), F_MON, dist);
        TX(buf, 14.0f, y2, small, COL_DIM);
    }

    if (!compact) {
        TXR("H 路径提示    R 重开    G 换图    ESC 退出", W - 14.0f, y2, small, COL_FAINT);
    }
}

/* ============================================================
 * 八、路径提示（需求：DrawLine 折线 + DrawCircle 节点）
 * ============================================================ */
void UI_DrawHintPath(const Path *path)
{
    if (path == NULL || path->count <= 0) return;

    const float half = CELL_SIZE / 2.0f;

    /* 先画一层"暗影"，再叠一层亮金色：
       地图地板是浅米色，纯金线太淡会看不清，
       加暗底之后在浅色地板和深色墙上都能看清。 */
    const Color shadow  = Color{ 60, 44, 12, 110 };
    const Color lineCol = Color{ 255, 198, 66, 225 };
    const Color dotRim  = Color{ 60, 44, 12, 160 };
    const Color dotCol  = Color{ 255, 214, 110, 240 };

    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i + 1 < path->count; i++) {
            Vec2i a = Engine_CellToPixel(path->points[i].x,     path->points[i].y);
            Vec2i b = Engine_CellToPixel(path->points[i + 1].x, path->points[i + 1].y);
            Vector2 pa = { a.x + half, a.y + half };
            Vector2 pb = { b.x + half, b.y + half };

            if (pass == 0) DrawLineEx(pa, pb, 5.0f, shadow);
            else           DrawLineEx(pa, pb, 2.5f, lineCol);
        }
    }

    /* 圆点：起点不画（那里站着小人），终点不画（那里是终点贴图） */
    for (int i = 1; i + 1 < path->count; i++) {
        Vec2i c = Engine_CellToPixel(path->points[i].x, path->points[i].y);
        Vector2 center = { c.x + half, c.y + half };
        DrawCircleV(center, 4.8f, dotRim);
        DrawCircleV(center, 3.2f, dotCol);
    }
}

/* ============================================================
 * 九、胜利 / 失败界面
 * ============================================================ */
void UI_DrawWinScreen(const Player *p)
{
    LoadUIFont();

    int W = Engine_GetScreenW();
    int H = Engine_GetScreenH();
    bool compact = (W < 700);
    float size = compact ? 15.0f : 19.0f;

    DrawRectangle(0, 0, W, H, Color{ 0, 0, 0, 190 });

    float cx = W / 2.0f;
    float cy = H / 2.0f;

    DrawPanel(cx, cy, compact ? (float)W - 40.0f : 460.0f, compact ? 220.0f : 250.0f);

    TXC(T_WIN, cx, cy - 96.0f, compact ? 34.0f : 42.0f, COL_GREEN);

    char buf[96];
    snprintf(buf, sizeof(buf), F_WIN_STEPS, g_stepCount);
    TXC(buf, cx, cy - 44.0f, size, COL_TEXT);

    snprintf(buf, sizeof(buf), F_WIN_INFO, p->lavaHits, p->hp, PLAYER_MAX_HP);
    TXC(buf, cx, cy - 14.0f, size, COL_DIM);

    TXC(T_WIN_KEY, cx, cy + 34.0f, size - 1.0f, COL_FAINT);
}

void UI_DrawLoseScreen(const Player *p)
{
    LoadUIFont();

    int W = Engine_GetScreenW();
    int H = Engine_GetScreenH();
    bool compact = (W < 700);
    float size = compact ? 15.0f : 19.0f;

    DrawRectangle(0, 0, W, H, Color{ 40, 0, 0, 190 });

    float cx = W / 2.0f;
    float cy = H / 2.0f;

    DrawPanel(cx, cy, compact ? (float)W - 40.0f : 460.0f, compact ? 220.0f : 250.0f);

    TXC(T_LOSE, cx, cy - 96.0f, compact ? 32.0f : 40.0f, COL_RED);

    const char *reason = (p->lavaHits >= 2) ? T_LOSE_LAVA : T_LOSE_MON;
    TXC(reason, cx, cy - 46.0f, size, COL_TEXT);

    char buf[96];
    snprintf(buf, sizeof(buf), F_LOSE_STEPS, g_stepCount);
    TXC(buf, cx, cy - 16.0f, size, COL_DIM);

    TXC(T_LOSE_KEY, cx, cy + 34.0f, size - 1.0f, COL_FAINT);
}
