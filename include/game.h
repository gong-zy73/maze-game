/* ============================================================
 * game.h  —— 游戏总控 / 状态机
 * 归属：成员A（组长）独占实现 —— src/game.c
 *
 * game.c 是整个程序的"总导演"：
 *   - 持有 Map / Player / Monster / Path / Assets 所有对象
 *   - 根据 GameState 决定调用谁
 *   - 调用各模块的 Update 和绘制
 *   - A 的"整体联调"工作就落在这个文件里
 *
 * 成员B/C/D 不需要改 game.c，只需要按 map.h / path.h /
 * player.h / monster.h / ui.h 里的接口实现自己的模块。
 * ============================================================ */
#ifndef MAZE_GAME_H
#define MAZE_GAME_H

#include "types.h"
#include "log.h"
#include "engine.h"
#include "map.h"
#include "path.h"
#include "player.h"
#include "monster.h"
#include "ui.h"

/* 全局游戏上下文 */
typedef struct {
    GameState state;        /* 当前状态机状态 */
    Map       map;          /* 地图 */
    Player    player;       /* 小人 */
    Monster   monster;      /* 怪物 */
    Path      hintPath;     /* 提示路径 */
    Assets    assets;       /* 贴图 */
    SpriteState playerSprite;  /* 小人动画状态 */
    SpriteState monsterSprite; /* 怪物动画状态 */
    bool      hintVisible;  /* 路径提示是否显示 */
    bool      hintDirty;    /* 提示路径是否需要重新计算 */
    int       stepCount;    /* 玩家总步数（用于 HUD 和报告） */
} Game;

/* 初始化整个游戏：加载地图、初始化各对象、进入开始界面 */
bool Game_Init(Game *g, const char *mazeFile);

/* 每帧逻辑更新（输入、状态流转、各模块 Update） */
void Game_Update(Game *g);

/* 每帧绘制 */
void Game_Draw(Game *g);

/* 重新开始一局（保留已加载的贴图） */
void Game_Restart(Game *g);

/* 释放游戏占用的资源 */
void Game_Shutdown(Game *g);

#endif /* MAZE_GAME_H */
