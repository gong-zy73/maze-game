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
#include <stdlib.h>
#include <string.h>

/* ---------------- 内部辅助 ---------------- */

/* 从 from 出发做一次广度优先遍历，把到每一格的步数写进 dist。
 * 墙不算通路，草地和熔岩都算能走（这里只关心"隔了多少格"）。 */
static void CellDistances(const Map *map, Vec2i from, int *dist)
{
    int n = map->rows * map->cols;
    for (int i = 0; i < n; i++) dist[i] = -1;

    int *queue = (int *)malloc(sizeof(int) * (size_t)n);
    if (queue == NULL) return;

    int head = 0, tail = 0;
    dist[from.y * map->cols + from.x] = 0;
    queue[tail++] = from.y * map->cols + from.x;

    static const int DX[4] = { 0, 0, -1, 1 };
    static const int DY[4] = { -1, 1, 0, 0 };

    while (head < tail) {
        int cur = queue[head++];
        int cx = cur % map->cols;
        int cy = cur / map->cols;

        for (int k = 0; k < 4; k++) {
            int nx = cx + DX[k];
            int ny = cy + DY[k];
            if (!Map_IsInBounds(map, nx, ny)) continue;
            if (Map_GetTile(map, nx, ny) == TILE_WALL) continue;
            int idx = ny * map->cols + nx;
            if (dist[idx] != -1) continue;
            dist[idx] = dist[cur] + 1;
            queue[tail++] = idx;
        }
    }
    free(queue);
}

/* 怪物出生点：离起点和终点都尽量远的可走格。
 * ★ 不能只按"离起点最远"来选：10×10 地图里离起点最远的格子
 *   就在终点旁边，怪物一出生就守着门口，玩家根本过不去。
 *   实测按"离两头都远"选点后，两张地图都能正常通关。 */
static Vec2i FindMonsterSpawn(const Map *map, Vec2i start)
{
    int n = map->rows * map->cols;
    int *ds = (int *)malloc(sizeof(int) * (size_t)n);
    int *de = (int *)malloc(sizeof(int) * (size_t)n);
    Vec2i best = start;
    int bestScore = -1;
    int bestDs = 0;

    if (ds == NULL || de == NULL) {
        free(ds); free(de);
        return start;
    }

    CellDistances(map, start, ds);
    CellDistances(map, map->end, de);

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            int idx = y * map->cols + x;
            if (ds[idx] < 0 || de[idx] < 0) continue;          /* 走不到 */
            if (x == start.x && y == start.y) continue;
            if (x == map->end.x && y == map->end.y) continue;   /* 不占终点 */

            int score = ds[idx] < de[idx] ? ds[idx] : de[idx];
            /* 同分时选“离起点更近”的那一个：
               这类格子离终点一样远，但靠玩家这一侧的那条走廊通常
               不是通往终点的必经通道，怪从侧面追过来才不会堵门。 */
            if (score > bestScore || (score == bestScore && ds[idx] < bestDs)) {
                bestScore = score;
                bestDs = ds[idx];
                best = VEC2I(x, y);
            }
        }
    }

    free(ds);
    free(de);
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
    MZ_LOG_INFO( "[Game] 怪物出生点 (%d,%d)", spawn.x, spawn.y);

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
    /* 开局给玩家 2.5 秒反应时间，怪物先不动 */
    g->monster.moveTimer = 2.5f;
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

/* ------------------------------------------------------------
 * G 键：随机生成一张同尺寸迷宫（进阶任务 3b）
 *
 * 做法：先生成到一个临时 Map，成功后再替换旧地图。
 * 这样生成失败时旧地图还在，不会把游戏搞成黑屏。
 * 生成后重新摆人、摆怪、清路径提示，直接进入可玩状态。
 * ------------------------------------------------------------ */
static bool LoadRandomMap(Game *g)
{
    Map fresh;
    memset(&fresh, 0, sizeof(fresh));

    if (!Map_GenerateRandom(&fresh, g->map.cols, g->map.rows)) {
        MZ_LOG_ERR( "[Game] 随机生成失败，继续用当前地图");
        return false;
    }

    Map_Free(&g->map);
    g->map = fresh;

    Player_Reset(&g->player);
    g->player.pos = g->map.start;

    Monster_Reset(&g->monster);
    g->monster.pos       = FindMonsterSpawn(&g->map, g->map.start);
    g->monster.active    = true;
    g->monster.moveTimer = 2.5f;

    Path_Clear(&g->hintPath);
    g->hintDirty = true;
    g->stepCount = 0;
    g->state     = GAME_STATE_PLAYING;

    MZ_LOG_INFO( "[Game] 随机地图就绪 %dx%d, start=(%d,%d) end=(%d,%d)",
             g->map.cols, g->map.rows,
             g->map.start.x, g->map.start.y,
             g->map.end.x, g->map.end.y);
    return true;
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
        /* 输入：G 生成新随机迷宫，H 切换路径提示 */
        if (IsKeyPressed(KEY_G)) {
            LoadRandomMap(g);
            break;
        }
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

        /* 胜负判定：先判胜，再判负。
           人物踩进终点的那一帧，怪物可能正好也走到同一格，
           如果先判负就会出现"明明到门口却被怪吃掉"的情况。 */
        if (g->player.reachedGoal) {
            SwitchToWin(g);
        } else if (g->player.dead) {
            SwitchToLose(g);
        } else if (g->monster.caughtPlayer && g->player.invincibleTimer <= 0.0f) {
            /* 被怪物撞到：扣一格血、送回起点、怪物退回出生点，
               还有 1.5 秒无敌，不至于一秒内连撞两次直接死。 */
            g->monster.caughtPlayer = false;
            g->player.hp--;
            MZ_LOG_INFO( "[Game] 被怪物撞到，剩余血量 %d", g->player.hp);

            if (g->player.hp <= 0) {
                g->player.dead = true;
                SwitchToLose(g);
            } else {
                g->player.pos             = g->map.start;
                g->player.moveTimer       = 0.0f;
                g->player.invincibleTimer = 1.5f;
                g->monster.pos            = FindMonsterSpawn(&g->map, g->map.start);
                g->monster.moveTimer      = 3.0f;
                g->hintDirty              = true;
            }
        }
        break;

    case GAME_STATE_WIN:
    case GAME_STATE_LOSE:
        if (IsKeyPressed(KEY_R)) {
            Game_Restart(g);
        } else if (IsKeyPressed(KEY_G)) {
            LoadRandomMap(g);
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

    /* ★ 起点与终点要单独补画 ★
       地图加载把文件里的 -1 / -2 都转成了 TILE_FLOOR 存进数组，
       所以上面的循环永远画不到 TILE_START / TILE_END 的贴图。
       这里按坐标把两张贴图覆盖上去：终点就是"通关的那扇门"。 */
    Engine_DrawTextureAt(g->assets.start, map->start.x, map->start.y);
    Engine_DrawTextureAt(g->assets.end,   map->end.x,   map->end.y);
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
    /* 重开时同样给 2.5 秒缓冲，不然一按 R 怪物立刻贴脸 */
    g->monster.moveTimer = 2.5f;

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
