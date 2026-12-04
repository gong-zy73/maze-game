/* player 模块离线测试：不开窗口，直接用假键盘驱动 Player_Update，
   逐条验证移动、碰撞、草地减速、熔岩两次判负、终点判胜。
   运行方式见同目录的 运行测试.bat。 */
#include "maze.h"

extern int g_fakeKey;

static int passCount = 0;
static int failCount = 0;

static void Check(int cond, const char *name)
{
    if (cond) { passCount++; printf("  [PASS] %s\n", name); }
    else      { failCount++; printf("  [FAIL] %s\n", name); }
}

/* 让时间走 seconds 秒，每帧 1/60 */
static void Advance(Player *p, const Map *m, float seconds)
{
    int frames = (int)(seconds * 60.0f);
    for (int i = 0; i < frames; i++) Player_Update(p, m, 1.0f / 60.0f);
}

/* 按住某个键，一直走到目标格为止（最多等 maxSec 秒）。走到返回 1。 */
static int AdvanceUntil(Player *p, const Map *m, int key, Vec2i target, float maxSec)
{
    int frames = (int)(maxSec * 60.0f);
    g_fakeKey = key;
    for (int i = 0; i < frames; i++) {
        Player_Update(p, m, 1.0f / 60.0f);
        if (p->pos.x == target.x && p->pos.y == target.y) return 1;
    }
    return 0;
}

static void ResetAt(Player *p, Vec2i pos)
{
    p->pos = pos;
    p->moveTimer = 0.0f;
    p->lavaHits = 0;
    p->dead = false;
    p->reachedGoal = false;
}

int main(void)
{
    Map map;
    Player p;

    if (!Map_LoadFromFile(&map, "assets/maze0.txt")) {
        printf("地图加载失败，无法测试\n");
        return 1;
    }
    printf("地图 %dx%d，起点(%d,%d) 终点(%d,%d)\n",
           map.cols, map.rows, map.start.x, map.start.y, map.end.x, map.end.y);

    /* ---- 1. 撞墙不动 ---- */
    printf("\n[1] 撞墙\n");
    Player_Init(&p, &map, map.start);
    g_fakeKey = KEY_UP;                 /* (1,1) 上方是墙 */
    Advance(&p, &map, 1.0f);
    Check(p.pos.x == 1 && p.pos.y == 1, "向上撞墙后仍停在 (1,1)");
    g_fakeKey = 0;

    /* ---- 2. 一路向右，被墙挡住 ---- */
    printf("\n[2] 向右连走 + 撞墙停止\n");
    ResetAt(&p, VEC2I(1, 1));
    g_fakeKey = KEY_RIGHT;
    Advance(&p, &map, 2.0f);
    Check(p.pos.x == 4 && p.pos.y == 1, "走到 (4,1) 后被 (5,1) 的墙挡住");
    g_fakeKey = 0;

    /* ---- 3. 草地明显更慢 ---- */
    printf("\n[3] 草地减速\n");
    ResetAt(&p, VEC2I(6, 1));           /* (6,1) 是草地，右边 (7,1) 也是草地 */
    g_fakeKey = KEY_RIGHT;
    Advance(&p, &map, 0.20f);           /* 普通格 0.14s 就够走一格 */
    int x1 = p.pos.x;
    Advance(&p, &map, 0.20f);           /* 若速度正常，这 0.2s 应该再走一格 */
    int x2 = p.pos.x;
    Advance(&p, &map, 0.40f);           /* 再等 0.4s，草地冷却(0.42s)够了 */
    int x3 = p.pos.x;
    Check(x1 == 7, "0.2 秒内踩上草地 (7,1)");
    Check(x2 == 7, "紧接着的 0.2 秒内被草地拖住，没有立刻再走一格");
    Check(x3 > x2, "冷却走完后继续前进");
    g_fakeKey = 0;

    /* ---- 4. 熔岩：第一次不死，第二次判负 ---- */
    printf("\n[4] 熔岩两次判负\n");
    ResetAt(&p, VEC2I(4, 3));           /* (4,3) 地板，下方 (4,4) 是熔岩 */
    ResetAt(&p, VEC2I(4, 3));           /* (4,3) 地板，下方 (4,4) 是熔岩 */
    int okDown = AdvanceUntil(&p, &map, KEY_DOWN, VEC2I(4, 4), 2.5f);
    Check(okDown && p.lavaHits == 1, "踩进熔岩 (4,4)，计数 = 1");
    Check(p.dead == false, "第一次踩熔岩没有死");

    int okBack = AdvanceUntil(&p, &map, KEY_UP, VEC2I(4, 3), 2.5f);
    Check(okBack, "退回到 (4,3)");

    int okDown2 = AdvanceUntil(&p, &map, KEY_DOWN, VEC2I(4, 4), 2.5f);
    Check(okDown2 && p.lavaHits == 2, "再次踩进熔岩，计数 = 2");
    Check(p.dead == true, "第二次踩熔岩判负");
    Check(Player_IsAlive(&p) == false, "IsAlive 为假");
    g_fakeKey = 0;

    /* ---- 5. 终点：坐标比对判胜 ---- */
    printf("\n[5] 终点判胜\n");
    Player_Init(&p, &map, VEC2I(8, 7)); /* (8,8) 是终点 */
    g_fakeKey = KEY_DOWN;
    Advance(&p, &map, 0.30f);
    Check(p.pos.x == 8 && p.pos.y == 8, "走到终点 (8,8)");
    Check(p.reachedGoal == true, "reachedGoal 置位（胜利）");

    /* ---- 6. 判胜后不再响应输入 ---- */
    printf("\n[6] 胜利后锁死输入\n");
    g_fakeKey = KEY_LEFT;
    Advance(&p, &map, 0.50f);
    Check(p.pos.x == 8 && p.pos.y == 8, "胜利后按左键不再移动");
    g_fakeKey = 0;

    printf("\n结果：通过 %d 项，失败 %d 项\n", passCount, failCount);
    Map_Free(&map);
    return (failCount == 0) ? 0 : 1;
}

