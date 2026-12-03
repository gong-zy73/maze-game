/* ============================================================
 * game.c —— 游戏总控 / 状态机
 * 归属：成员A（组长）
 *
 * 这是整个程序的"总导演"。它做四件事：
 *   1. 持有所有模块的对象（Map / Player / Monster / Path）
 *   2. 按 GameState 分派：开始界面 / 游戏中 / 胜利 / 失败
 *   3. 每帧依次调用各模块的 Update 与绘制
 *   4. 处理"提示路径"这个跨模块功能（需要 B 的最短路 + C 的位置）
 *
 * 关键设计：game.c 只调用 map.h / path.h / player.h / monster.h / ui.h
 * 里声明的函数，完全不关心它们内部怎么实现。
 * 这就是"接口先行"带来的好处 —— A 写完骨架后，
 * B/C/D 并行写自己的模块，谁也不影响谁。
 * ============================================================ */
#include "maze.h"
#include <stdio.h>
#include <string.h>

/* ---------------- 内部辅助 ---------------- */

/* 在地图上找一个离起点最远、且可通行的格子，作为怪物出生点 */
static Vec2i FindMonsterSpawn(const Map *map, Vec2i start)
{
    Vec2i best = start;
    int   bestDist = -1;

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = Map_GetTile(map, x, y);
            if (t != TILE_FLOOR && t != TILE_GRASS) continue;

            int dx = x - start.x;
            int dy = y - start.y;
            int d = dx * dx + dy * dy;
            if (d > bestDist) {
                bestDist = d;
                best = VEC2I(x, y);
            }
        }
    }
    return best;
}

/* 把地块类型对应到贴图（老师资源） */
static Texture2D TileTexture(const Assets *a, TileType t)
{
    switch (t) {
        case TILE_WALL:  return a->wall;
        case TILE_GRASS: return a->grass;
        case TILE_LAVA:  return a->lava;
        case TILE_START: return a->start;
        case TILE_END:   return a->end;
        case TILE_FLOOR: return a->floor;
        default:         return a->floor;
    }
}

/* ---------------- 初始化 ---------------- */
bool Game_Init(Game *g, const char *mazeFile)
{
    if (g == NULL) return false;
    memset(g, 0, sizeof(*g));

    /* ★ 顺序很重要 ★
       1. 先读地图（不需要窗口）
       2. 按地图尺寸算好窗口大小
       3. 再开窗 —— 这样窗口一开出来就是合适的尺寸，
          而不是先开一个默认大小的窗再拉伸（拉伸在隐藏窗口下会失效） */
    if (!Map_LoadFromFile(&g->map, mazeFile)) {
        MZ_LOG_ERR( "[Game] failed to load maze file: %s", mazeFile);
        MZ_LOG_ERR( "[Game] 请检查 assets/ 目录下是否存在该文件，以及成员B 是否已实现 Map_LoadFromFile");
        return false;
    }

    Map_FindStartEnd(&g->map);

    /* 窗口大小贴合地图尺寸（10x10 的地图不会留一大片空白） */
    Engine_ResizeForMap(g->map.cols, g->map.rows);

    /* 然后才开窗并加载贴图 */
    Engine_InitWindow();
    Engine_LoadAssets(&g->assets);

    MZ_LOG_INFO( "[Game] maze loaded: %dx%d, start=(%d,%d) end=(%d,%d)",
             g->map.cols, g->map.rows,
             g->map.start.x, g->map.start.y,
             g->map.end.x, g->map.end.y);

    Player_Init(&g->player, &g->map, g->map.start);

    Vec2i spawn = FindMonsterSpawn(&g->map, g->map.start);
    Monster_Init(&g->monster, &g->map, spawn);

    /* 初始化角色与怪物的动画状态（老师的精灵图：3列x4行，每帧48x48） */
    Engine_InitSpriteState(&g->playerSprite,  0.12f);
    Engine_InitSpriteState(&g->monsterSprite, 0.16f);

    Path_Clear(&g->hintPath);
    g->hintVisible  = false;
    g->hintDirty    = true;
    g->stepCount    = 0;
    g->state        = GAME_STATE_START;

    return true;
}

/* ---------------- 状态流转 ---------------- */
static void SwitchToPlaying(Game *g)
{
    g->state = GAME_STATE_PLAYING;
    g->monster.active = true;
    MZ_LOG_INFO( "[Game] state -> PLAYING");
}

static void SwitchToWin(Game *g)
{
    g->state = GAME_STATE_WIN;
    MZ_LOG_INFO( "[Game] state -> WIN (steps=%d)", g->stepCount);
}

static void SwitchToLose(Game *g)
{
    g->state = GAME_STATE_LOSE;
    MZ_LOG_INFO( "[Game] state -> LOSE (steps=%d)", g->stepCount);
}

/* ---------------- 更新 ---------------- */
void Game_Update(Game *g)
{
    if (g == NULL) return;
    float dt = Engine_LimitFPS();

    switch (g->state) {
    case GAME_STATE_START:
        if (IsKeyPressed(KEY_SPACE)) {
            SwitchToPlaying(g);
        }
        break;

    case GAME_STATE_PLAYING:
        /* 输入：H 切换路径提示 */
        if (IsKeyPressed(KEY_H)) {
            g->hintVisible = !g->hintVisible;
            g->hintDirty   = true;
            MZ_LOG_INFO( "[Game] hint toggled: %s", g->hintVisible ? "ON" : "OFF");
        }

        /* 各模块更新 */
        Vec2i before = g->player.pos;
        Player_Update(&g->player, &g->map, dt);
        bool playerMoved = (g->player.pos.x != before.x || g->player.pos.y != before.y);
        if (playerMoved) {
            g->stepCount++;
            g->hintDirty = true;   /* 人动了，提示路径需要重算 */
        }

        /* 小人朝向：按移动方向切换精灵图的行 */
        if (playerMoved) {
            if (g->player.pos.y < before.y)      g->playerSprite.facing = DIR_UP;
            else if (g->player.pos.y > before.y) g->playerSprite.facing = DIR_DOWN;
            else if (g->player.pos.x > before.x) g->playerSprite.facing = DIR_RIGHT;
            else if (g->player.pos.x < before.x) g->playerSprite.facing = DIR_LEFT;
        }

        Vec2i monBefore = g->monster.pos;
        Monster_Update(&g->monster, &g->map, &g->player, dt);
        bool monsterMoved = (g->monster.pos.x != monBefore.x || g->monster.pos.y != monBefore.y);
        if (monsterMoved) {
            if (g->monster.pos.y < monBefore.y)      g->monsterSprite.facing = DIR_UP;
            else if (g->monster.pos.y > monBefore.y) g->monsterSprite.facing = DIR_DOWN;
            else if (g->monster.pos.x > monBefore.x) g->monsterSprite.facing = DIR_RIGHT;
            else if (g->monster.pos.x < monBefore.x) g->monsterSprite.facing = DIR_LEFT;
        }

        /* 推进动画（不动就不播动画） */
        Engine_UpdateSpriteState(&g->playerSprite,  dt, playerMoved);
        Engine_UpdateSpriteState(&g->monsterSprite, dt, monsterMoved);

        /* 重新计算提示路径（Path_FindShortest 由成员B 实现） */
        if (g->hintVisible && g->hintDirty) {
            if (Path_FindShortest(&g->map, g->player.pos, g->map.end, &g->hintPath)) {
                MZ_LOG_INFO( "[Game] hint path: %d points, cost=%d",
                         g->hintPath.count, g->hintPath.totalCost);
            } else {
                MZ_LOG_WARN( "[Game] no path found from (%d,%d)",
                         g->player.pos.x, g->player.pos.y);
            }
            g->hintDirty = false;
        }

        /* 胜负判定 */
        if (g->player.dead || g->monster.caughtPlayer) {
            SwitchToLose(g);
        } else if (g->player.reachedGoal) {
            SwitchToWin(g);
        }
        break;

    case GAME_STATE_WIN:
    case GAME_STATE_LOSE:
        if (IsKeyPressed(KEY_R)) {
            Game_Restart(g);
        }
        break;

    default:
        break;
    }
}

/* ---------------- 绘制 ---------------- */
static void DrawMapGrid(const Game *g)
{
    const Map *map = &g->map;

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = Map_GetTile(map, x, y);
            Engine_DrawTextureAt(TileTexture(&g->assets, t), x, y);
        }
    }
}

static void DrawHintPath(const Game *g)
{
    if (!g->hintVisible || g->hintPath.count <= 0) return;

    for (int i = 0; i < g->hintPath.count; i++) {
        Vec2i c = g->hintPath.points[i];
        Engine_DrawSolidCell(c.x, c.y, Fade(GOLD, 0.45f));
    }
}

void Game_Draw(Game *g)
{
    if (g == NULL) return;

    BeginDrawing();
    ClearBackground((Color){ 25, 28, 38, 255 });

    switch (g->state) {
    case GAME_STATE_START:
        UI_DrawStartScreen();
        break;

    case GAME_STATE_PLAYING:
        DrawMapGrid(g);
        DrawHintPath(g);

        /* 小人：用老师的精灵图，按当前朝向取行、按动画帧取列 */
        Engine_DrawSpriteFrame(g->assets.character, &g->playerSprite,
                               g->player.pos.x, g->player.pos.y);

        /* 怪物（史莱姆） */
        if (g->monster.active) {
            Engine_DrawSpriteFrame(g->assets.slime, &g->monsterSprite,
                                   g->monster.pos.x, g->monster.pos.y);
        }

        UI_DrawHUD(&g->map, &g->player, &g->monster, g->hintVisible);
        break;

    case GAME_STATE_WIN:
        DrawMapGrid(g);
        Engine_DrawSpriteFrame(g->assets.character, &g->playerSprite,
                               g->player.pos.x, g->player.pos.y);
        UI_DrawHUD(&g->map, &g->player, &g->monster, g->hintVisible);
        UI_DrawWinScreen(&g->player);
        break;

    case GAME_STATE_LOSE:
        DrawMapGrid(g);
        Engine_DrawSpriteFrame(g->assets.character, &g->playerSprite,
                               g->player.pos.x, g->player.pos.y);
        UI_DrawHUD(&g->map, &g->player, &g->monster, g->hintVisible);
        UI_DrawLoseScreen(&g->player);
        break;

    default:
        break;
    }

    EndDrawing();
}

/* ---------------- 重开 / 退出 ---------------- */
void Game_Restart(Game *g)
{
    if (g == NULL) return;

    Player_Reset(&g->player);
    g->player.pos = g->map.start;

    Monster_Reset(&g->monster);
    g->monster.pos = FindMonsterSpawn(&g->map, g->map.start);
    g->monster.active = true;

    Path_Clear(&g->hintPath);
    g->hintDirty   = true;
    g->stepCount   = 0;
    g->state       = GAME_STATE_PLAYING;

    MZ_LOG_INFO( "[Game] restarted");
}

void Game_Shutdown(Game *g)
{
    if (g == NULL) return;
    Map_Free(&g->map);
    Engine_UnloadAssets(&g->assets);
    Engine_CloseWindow();
}
