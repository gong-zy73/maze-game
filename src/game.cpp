/* ============================================================
 * game.cpp —— 游戏总控 / 状态机
 * 归属：成员A（组长）
 *
 * 这是整个程序的"总导演"。它做四件事：
 *   1. 持有所有模块的对象（Map / Player / Monster / Path）
 *   2. 按 GameState 分派：开始界面 / 游戏中 / 胜利 / 失败
 *   3. 每帧依次调用各模块的 Update 与绘制
 *   4. 处理"提示路径"这个跨模块功能（需要 B 的最短路 + C 的位置）
 *
 * 关键设计：game.cpp 只调用 map.h / path.h / player.h / monster.h / ui.h
 * 里声明的函数，完全不关心它们内部怎么实现。
 * 这就是"接口先行"带来的好处 —— A 写完骨架后，
 * B/C/D 并行写自己的模块，谁也不影响谁。
 *
 * ============================================================
 * ★ 成员D 的改动（2026-12-11）★  共 6 处，都在本文件里标了 "成员D"
 *   1) 接入 D 的随机迷宫生成器（G 键）
 *   2) 起终点统一裁决（修"两个终点"bug）
 *   3) 怪物出生点改用 Monster_ChooseSpawn（避免堵死必经之路）
 *   4) 路径提示改由 UI_DrawHintPath 画（折线 + 圆点）
 *   5) 步数传给 UI（HUD 要显示步数）
 *   6) C++ 迁移：switch 的 case 块加花括号
 * ============================================================ */
#include "maze.h"
#include "random_maze.h"   /* ★ 成员D：随机迷宫生成器 ★ */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- 内部辅助 ---------------- */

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

    /* ★ 成员D 改动 2：起终点统一裁决 ★
       B 的 Map_FindStartEnd 语义是"文件里没有显式标记时的兜底"，
       但不同实现对"兜底"的写法不一样（有的会无条件覆盖成最后一个可走格），
       一旦覆盖，终点门就会画到错误的格子，甚至画出两扇门。
       所以这里统一走 D 的 RandomMaze_ResolveStartEnd：
       标记优先 -> 现值合法就保留 -> 都没有才兜底，
       并且把 tiles 里的起点/终点标记归一化成普通地板，
       保证**全图只有一扇终点门**，门的位置和胜利判定永远一致。 */
    RandomMaze_ResolveStartEnd(&g->map);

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

    /* ★ 成员D 改动 3：怪物出生点 ★
       原来的"离起点最远"判据，在迷宫里往往正好挑中小人的必经之路，
       怪物一出生就守在门口，这一关过不去。
       D 的 Monster_ChooseSpawn 加了"离主路线至少 3 步"的硬约束。 */
    Vec2i spawn = Monster_ChooseSpawn(&g->map, g->map.start);
    Monster_Init(&g->monster, &g->map, spawn);
    MZ_LOG_INFO( "[Game] 怪物出生点 (%d,%d)", spawn.x, spawn.y);

    /* 初始化角色与怪物的动画状态（老师的精灵图：3列x4行，每帧48x48） */
    Engine_InitSpriteState(&g->playerSprite,  0.12f);
    Engine_InitSpriteState(&g->monsterSprite, 0.16f);

    Path_Clear(&g->hintPath);
    g->hintVisible  = false;
    g->hintDirty    = true;
    g->stepCount    = 0;
    UI_SetStepCount(0);          /* ★ 成员D 改动 5：把步数交给 HUD ★ */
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
 * ★ 成员D 改动 1：改用 D 的 RandomMaze_Generate ★
 *   原来的实现调 B 的 Map_GenerateRandom（递归分割），
 *   而 B 的实现生成的是"完美迷宫"：任意两点只有唯一通路。
 *   那种图没有房间、没有环路、没有岔路，
 *   怪物往走廊中间一站玩家就绕不过去 —— 玩法直接崩掉。
 *
 *   D 的生成器照的是市面上成熟的地牢生成管线
 *   （房间+走廊、Kruskal 最小生成树、15% 环路回填），
 *   并且每张图都过一遍质量门（连通性、可通关、房间数、岔路口、
 *   环路数、3x3 广场检测），不合格就换种子重生成。
 *
 * 做法：先生成到一个临时 Map，成功后再替换旧地图。
 * 这样生成失败时旧地图还在，不会把游戏搞成黑屏。
 * 生成后重新摆人、摆怪、清路径提示，直接进入可玩状态。
 * ------------------------------------------------------------ */
static bool LoadRandomMap(Game *g)
{
    Map fresh;
    memset(&fresh, 0, sizeof(fresh));

    /* ★ 全组统一 20x20 ★
       不管当前加载的是哪张图，按 G 换出来的地图永远是 20x20。
       原因（也是上一版踩过的坑）：
         1) 格子大小恒定（48x48 贴图 1:1），玩家不用适应新的视野；
         2) 难度靠"熔岩更多、岔路更密、怪物更快"体现，
            而不是靠把格子越压越小；
         3) 窗口尺寸恒定（1000x1070），换图时画面不会跳。 */
    const int MAZE_SIZE = 20;

    /* 生成参数：
       草地 18%、熔岩 4%（都按"可走格"算，不是全图面积）、
       环路强度 15%（行业做法是回填 12%~20% 的非树边） */
    if (!RandomMaze_Generate(&fresh, MAZE_SIZE, MAZE_SIZE, 0u, 18, 4, 15)) {
        MZ_LOG_ERR( "[Game] 随机生成失败，继续用当前地图");
        return false;
    }

    /* ★ 成员D 改动 2：生成完也要统一裁决起终点 ★ */
    RandomMaze_ResolveStartEnd(&fresh);

    Map_Free(&g->map);
    g->map = fresh;

    /* 地图尺寸变了，窗口跟着变（10x10 -> 20x20） */
    Engine_ResizeForMap(g->map.cols, g->map.rows);

    Player_Reset(&g->player);
    g->player.pos = g->map.start;

    Monster_Reset(&g->monster);
    g->monster.pos       = Monster_ChooseSpawn(&g->map, g->map.start);
    g->monster.active    = true;
    g->monster.moveTimer = 2.5f;

    Path_Clear(&g->hintPath);
    g->hintDirty = true;
    g->stepCount = 0;
    UI_SetStepCount(0);        /* ★ 成员D 改动 5 ★ */
    g->state     = GAME_STATE_PLAYING;

    MZ_LOG_INFO( "[Game] 随机地图就绪 %dx%d（风格：%s）, start=(%d,%d) end=(%d,%d)",
             g->map.cols, g->map.rows, RandomMaze_GetLastStyleName(),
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

    case GAME_STATE_PLAYING: {
        /* ★ 成员D 改动 6：C++ 不允许 case 之间声明变量，
           所以这一整段用花括号包成块作用域（语义不变）。 ★ */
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
            UI_SetStepCount(g->stepCount);   /* ★ 成员D 改动 5 ★ */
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
                g->monster.pos            = Monster_ChooseSpawn(&g->map, g->map.start);
                g->monster.moveTimer      = 3.0f;
                g->hintDirty              = true;
            }
        }
        break;
    }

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
       RandomMaze_ResolveStartEnd 也把地图数组里的标记归一化成了地板，
       所以上面的循环永远不会画到起点/终点的贴图。
       这里按坐标把两张贴图覆盖上去：终点就是"通关的那扇门"。
       ★ 全图只有这一处画终点 -> 永远只有一扇终点门 ★ */
    Engine_DrawTextureAt(g->assets.start, map->start.x, map->start.y);
    Engine_DrawTextureAt(g->assets.end,   map->end.x,   map->end.y);
}

/* ★ 成员D 改动 4：路径提示交给 UI 画 ★
   原来这里用 Engine_DrawSolidCell 把整格涂成金色，
   路径一长就会把草地、熔岩、墙的颜色全部盖住，
   玩家看不出自己下一步要踩的是什么地块。
   现在交给 ui.cpp 的 UI_DrawHintPath 画"折线 + 每格一个小圆点"：
   路线照样清楚，底下的地块颜色还能看见。 */
static void DrawHintPath(const Game *g)
{
    if (!g->hintVisible || g->hintPath.count <= 0) return;
    UI_DrawHintPath(&g->hintPath);
}

void Game_Draw(Game *g)
{
    if (g == NULL) return;

    BeginDrawing();
    ClearBackground(Color{ 25, 28, 38, 255 });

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

        /* 怪物（史莱姆）：同样用精灵图，每帧 DrawTexture。
           贴图缺失时引擎会自动降级成纯色方块，不会白屏。 */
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
    g->monster.pos = Monster_ChooseSpawn(&g->map, g->map.start);
    g->monster.active = true;
    /* 重开时同样给 2.5 秒缓冲，不然一按 R 怪物立刻贴脸 */
    g->monster.moveTimer = 2.5f;

    Path_Clear(&g->hintPath);
    g->hintDirty   = true;
    g->stepCount   = 0;
    UI_SetStepCount(0);        /* ★ 成员D 改动 5 ★ */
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
