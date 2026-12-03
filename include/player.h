/* ============================================================
 * player.h  —— 小人（玩家角色）模块接口（C 负责实现）
 * 归属：接口由成员A 定义，**实现由成员C 完成**（src/player.c）
 *
 * 玩法规则（说明书要求）：
 *   - 方向键控制小人上下左右移动，一次只能走一格
 *   - 不能穿墙
 *   - 走到草地：移动变慢（每格耗时更长）
 *   - 走到熔岩：**第一次踩到不死，第二次踩到判定失败**
 *   - 走到终点：胜利
 * ============================================================ */
#ifndef MAZE_PLAYER_H
#define MAZE_PLAYER_H

#include "types.h"
#include "map.h"

/* 小人的血量。碰到怪物扣一格；扣完才判负。（趣味扩展，说明书未要求） */
#define PLAYER_MAX_HP 3

/* 小人状态 */
typedef struct {
    Vec2i pos;          /* 当前所在格 */
    float  moveTimer;   /* 移动冷却计时器（秒），归零才能走下一格 */
    int    lavaHits;    /* 已踩熔岩次数，达到 2 判定失败 */
    int    hp;          /* 剩余血量，PLAYER_MAX_HP 为满血 */
    float  invincibleTimer; /* 被撞后的无敌时间，>0 时不再被判定抓到 */
    bool   dead;        /* 是否已失败 */
    bool   reachedGoal; /* 是否已到达终点 */
} Player;

/* 初始化：放到起点，重置所有计数 */
void Player_Init(Player *p, const Map *map, Vec2i start);

/* 每帧调用。内部处理输入、碰撞、移动延迟、熔岩与终点判定。 */
void Player_Update(Player *p, const Map *map, float dt);

/* 复位到起点（重新开始游戏时调用） */
void Player_Reset(Player *p);

/* 小人当前是否还活着（没死也没到终点） */
bool Player_IsAlive(const Player *p);

#endif /* MAZE_PLAYER_H */
