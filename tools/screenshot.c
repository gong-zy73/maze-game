/* ============================================================
 * tools/screenshot.c —— 离屏渲染验证程序
 *
 * 用途：不打开真实窗口，直接把游戏画面渲染到 PNG 图片，
 *       用来验证"地图贴图、精灵图动画、HUD 是否正常"。
 *       这也是答辩前检查画面是否有错的好办法。
 *
 * 编译：见 tools/run_screenshot.sh
 * ============================================================ */
#include "maze.h"
#include <stdio.h>

/* 把整个游戏画面渲染一帧（不调用 BeginDrawing/EndDrawing） */
static void DrawScene(Map *map, Player *player, Monster *monster,
                      Path *hint, bool showHint, Assets *assets,
                      SpriteState *pSprite, SpriteState *mSprite)
{
    /* 1. 地图地块 */
    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = Map_GetTile(map, x, y);
            Texture2D tex;
            switch (t) {
                case TILE_WALL:  tex = assets->wall;  break;
                case TILE_GRASS: tex = assets->grass; break;
                case TILE_LAVA:  tex = assets->lava;  break;
                default:         tex = assets->floor; break;
            }
            Engine_DrawTextureAt(tex, x, y);
        }
    }

    /* 2. 起点 / 终点贴图（老师资源） */
    Engine_DrawTextureAt(assets->start, map->start.x, map->start.y);
    Engine_DrawTextureAt(assets->end,   map->end.x,   map->end.y);

    /* 3. 路径提示 */
    if (showHint && hint != NULL && hint->count > 0) {
        for (int i = 0; i < hint->count; i++) {
            Engine_DrawSolidCell(hint->points[i].x, hint->points[i].y, Fade(GOLD, 0.45f));
        }
    }

    /* 4. 角色与史莱姆（精灵图逐帧） */
    Engine_DrawSpriteFrame(assets->character, pSprite, player->pos.x, player->pos.y);
    Engine_DrawSpriteFrame(assets->slime,     mSprite, monster->pos.x, monster->pos.y);

    /* 5. HUD */
    DrawRectangle(0, 0, Engine_GetScreenW(), 60, (Color){ 18, 20, 28, 255 });
    DrawText("Lava: 0/2", 20, 20, 22, GRAY);
    DrawText("Hint: ON", 200, 20, 22, GOLD);
    DrawText("H: hint   R: restart   ESC: quit", 560, 22, 18, (Color){ 110, 120, 140, 255 });
}

/* 渲染一帧并抓取屏幕
 *
 * ★ 抓帧时机的关键 ★
 *   OpenGL 是双缓冲的：EndDrawing() 之后画面才被交换到前台缓冲，
 *   而 LoadImageFromScreen() 读的是前台缓冲。
 *   所以正确姿势是：画一帧 -> EndDrawing() -> 空转一帧 -> 再读。
 *   如果画完就抓，只会拿到上一帧（纯背景色）的画面。
 */
static void RenderAndCapture(Map *map, Player *player, Monster *monster,
                              Path *hint, bool showHint, Assets *assets,
                              SpriteState *pSprite, SpriteState *mSprite,
                              const char *outFile)
{
    /* 先空转几帧，让 OpenGL 上下文和交换链稳定下来 */
    for (int i = 0; i < 5; i++) {
        BeginDrawing();
        ClearBackground((Color){ 25, 28, 38, 255 });
        EndDrawing();
    }

    /* 正式渲染场景 */
    BeginDrawing();
    ClearBackground((Color){ 25, 28, 38, 255 });
    DrawScene(map, player, monster, hint, showHint, assets, pSprite, mSprite);
    EndDrawing();

    /* 空转一帧，把刚才的画面交换到前台缓冲 */
    BeginDrawing();
    ClearBackground((Color){ 25, 28, 38, 255 });
    EndDrawing();

    /* 现在读到的就是刚才渲染的场景 */
    Image img = LoadImageFromScreen();
    ExportImage(img, outFile);
    UnloadImage(img);

    Image chk = LoadImage(outFile);
    Color px = GetImageColor(chk, chk.width / 2, chk.height / 2);
    printf("截图已保存: %s  (%dx%d) 中心像素=(%d,%d,%d)\n",
           outFile, chk.width, chk.height, px.r, px.g, px.b);
    UnloadImage(chk);
}

int main(int argc, char **argv)
{
    const char *mazeFile = (argc > 1) ? argv[1] : "assets/maze0.txt";
    const char *outFile  = (argc > 2) ? argv[2] : "build_test/screenshot.png";

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);

    /* 与 game.c 同样的顺序：先读地图 -> 算窗口尺寸 -> 再开窗。
       这样窗口一开出来就是贴合地图的尺寸。 */
    Map map;
    if (!Map_LoadFromFile(&map, mazeFile)) {
        printf("加载地图失败\n");
        return 1;
    }
    Map_FindStartEnd(&map);

    Engine_ResizeForMap(map.cols, map.rows);

    InitWindow(Engine_GetScreenW(), Engine_GetScreenH(), "screenshot");

    Assets assets;
    Engine_LoadAssets(&assets);

    Player player;
    Player_Init(&player, &map, map.start);

    Monster monster;
    Monster_Init(&monster, &map, map.end);

    SpriteState pSprite, mSprite;
    Engine_InitSpriteState(&pSprite, 0.12f);
    Engine_InitSpriteState(&mSprite, 0.16f);
    pSprite.facing = DIR_DOWN;
    mSprite.facing = DIR_DOWN;
    pSprite.animFrame = 1;
    mSprite.animFrame = 2;

    Path hint;
    Path_Clear(&hint);
    bool hasHint = Path_FindShortest(&map, map.start, map.end, &hint);
    printf("地图 %s: %dx%d, 路径点数=%d 总代价=%d\n",
           mazeFile, map.cols, map.rows, hint.count, hint.totalCost);

    RenderAndCapture(&map, &player, &monster, &hint, hasHint, &assets,
                     &pSprite, &mSprite, outFile);

    /* 第二张：开始界面 */
    const char *startShot = "build_test/screenshot_start.png";
    for (int i = 0; i < 5; i++) {
        BeginDrawing();
        ClearBackground((Color){ 20, 24, 34, 255 });
        EndDrawing();
    }
    BeginDrawing();
    ClearBackground((Color){ 20, 24, 34, 255 });
    DrawText("MAZE GAME", Engine_GetScreenW() / 2 - 155, 400, 60, RAYWHITE);
    DrawText("迷宫游戏", Engine_GetScreenW() / 2 - 80, 470, 30, GOLD);
    DrawText("Press SPACE to start", Engine_GetScreenW() / 2 - 130, 550, 26, GREEN);
    EndDrawing();
    BeginDrawing();
    ClearBackground((Color){ 20, 24, 34, 255 });
    EndDrawing();
    {
        Image img = LoadImageFromScreen();
        ExportImage(img, startShot);
        UnloadImage(img);
        printf("截图已保存: %s\n", startShot);
    }

    Engine_UnloadAssets(&assets);
    Map_Free(&map);
    CloseWindow();
    return 0;
}
