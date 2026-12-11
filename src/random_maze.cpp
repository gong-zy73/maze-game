/* ============================================================
 * random_maze.cpp —— 随机迷宫生成器实现
 * 归属：成员D
 *
 * 管线（对齐市面上成熟的地牢生成做法）：
 *   房间放置 -> Kruskal 最小生成树 -> 环路回填 -> L 形走廊
 *   -> 壁龛(死胡同) -> 草地/熔岩(带可达性校验) -> 起终点 -> 质量门
 *
 * 算法细节与"为什么这么选"见 include/random_maze.h 的注释。
 * ============================================================ */
#include "random_maze.h"
#include "cell_maze.h"
#include "maze.h"

#include <algorithm>
#include <vector>
#include <cstring>
#include <ctime>

/* ============================================================
 * 一、随机数：xorshift32 + 预热
 * ============================================================
 *
 * ★ 第六轮踩过的坑：xorshift32 用"连续种子"时，第一个输出高度相关。
 *   实测 100 个连续种子的第一个随机数全部落在同一区间，
 *   导致"按种子轮换风格"彻底失效（30 张图里 26 张同一种风格）。
 *   修法：播种后先空转 4 次，丢弃前 4 个输出。
 * ============================================================ */
namespace {

struct Rng {
    unsigned s;

    explicit Rng(unsigned seed) { s = (seed == 0u) ? 0x9E3779B9u : seed; }

    unsigned Next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }

    /* 预热：丢弃前 4 个输出，消除连续种子的相关性 */
    void WarmUp() { for (int i = 0; i < 4; i++) Next(); }

    /* 取 [0, n) 内的整数。
     * 注意：这里用高位而不是低位 —— xorshift32 的低位随机性较差，
     * 直接 % n 会出现"要 50% 结果只有 19%"的偏差。 */
    int Range(int n)
    {
        if (n <= 1) return 0;
        return (int)((Next() >> 8) % (unsigned)n);
    }

    /* 取 [lo, hi] 闭区间 */
    int Range(int lo, int hi)
    {
        if (hi <= lo) return lo;
        return lo + Range(hi - lo + 1);
    }
};

/* FNV-1a 哈希：用种子决定风格，保证"同一个种子出同一张图"可复现 */
unsigned FnvHash(unsigned h, unsigned v)
{
    for (int i = 0; i < 4; i++) {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 16777619u;
    }
    return h;
}

/* ============================================================
 * 二、房间
 * ============================================================ */
struct Room {
    int x, y;    /* 外接矩形左上角 */
    int w, h;    /* 外接矩形宽高 */
    int cx, cy;  /* 中心（团块重心，取整） */
    std::vector<std::pair<int, int> > cells;  /* 团块实际占的格子 */

    int Right()  const { return x + w - 1; }
    int Bottom() const { return y + h - 1; }
    int Area()   const { return (int)cells.size(); }
};

/* 前向声明 */
bool CellInRoom(const Room &r, int x, int y);

/* 如果在 (nx,ny) 加一格，会不会撑出一个 3x3 全空块？
 *
 * ★ 这是"房间不能变成广场"的关键约束 ★
 *   老师原图 maze0.txt 用同一套指标量出来是 **0 块 3x3 全空**，
 *   它的房间是又小又碎的"小室"；
 *   而 3x3 全空块一多，玩家就会看到"一整片空地"，
 *   那就是 v6 那版被吐槽的"大厅"。
 *
 *   所以房间生长时，只要会撑出 3x3 全空块，这一步就不加。 */
bool WouldMakeBig3(const Room &r, int nx, int ny)
{
    /* 包含 (nx,ny) 的 3x3 窗口，原点可以是 (nx-2..nx, ny-2..ny) */
    for (int oy = ny - 2; oy <= ny; oy++) {
        for (int ox = nx - 2; ox <= nx; ox++) {
            bool all = true;
            for (int dy = 0; dy < 3 && all; dy++) {
                for (int dx = 0; dx < 3; dx++) {
                    int cx = ox + dx;
                    int cy = oy + dy;
                    bool inRoom = (cx == nx && cy == ny) || CellInRoom(r, cx, cy);
                    if (!inRoom) { all = false; break; }
                }
            }
            if (all) return true;
        }
    }
    return false;
}

/* 这个格子是不是属于某个房间 */
bool CellInRoom(const Room &r, int x, int y)
{
    for (size_t i = 0; i < r.cells.size(); i++) {
        if (r.cells[i].first == x && r.cells[i].second == y) return true;
    }
    return false;
}

/* ============================================================
 * 三、并查集（Kruskal 求最小生成树要用）
 * ============================================================ */
struct Dsu {
    std::vector<int> parent;
    explicit Dsu(int n) : parent((size_t)n) {
        for (int i = 0; i < n; i++) parent[(size_t)i] = i;
    }
    int Find(int x) {
        while (parent[(size_t)x] != x) {
            parent[(size_t)x] = parent[(size_t)parent[(size_t)x]];
            x = parent[(size_t)x];
        }
        return x;
    }
    bool Union(int a, int b) {
        a = Find(a); b = Find(b);
        if (a == b) return false;
        parent[(size_t)b] = a;
        return true;
    }
};

/* ============================================================
 * 四、地图小工具
 * ============================================================ */
inline int Idx(const Map *m, int x, int y) { return y * m->cols + x; }

inline bool InBounds(const Map *m, int x, int y)
{
    return x >= 0 && y >= 0 && x < m->cols && y < m->rows;
}

/* 该格是不是"能站人"（墙不行；熔岩算危险格，单独处理） */
inline bool IsFloor(const Map *m, int x, int y)
{
    if (!InBounds(m, x, y)) return false;
    TileType t = m->tiles[Idx(m, x, y)];
    return t != TILE_WALL;
}

/* 该格是不是"安全可走"（墙和熔岩都不算） */
inline bool IsSafe(const Map *m, int x, int y)
{
    if (!InBounds(m, x, y)) return false;
    TileType t = m->tiles[Idx(m, x, y)];
    return t != TILE_WALL && t != TILE_LAVA;
}

/* 上下左右四个方向的偏移 */
const int DX4[4] = { 0, 0, -1, 1 };
const int DY4[4] = { -1, 1, 0, 0 };

/* 从 from 出发做 BFS，把最少步数写进 dist（-1 = 到不了）。
 * blockedLava = true 时熔岩也算墙（用来校验"不踩熔岩能否通关"）。 */
void BfsDistances(const Map *m, Vec2i from, bool blockedLava, std::vector<int> &dist)
{
    int total = m->cols * m->rows;
    dist.assign((size_t)total, -1);
    if (!InBounds(m, from.x, from.y)) return;

    std::vector<int> q((size_t)total);
    int head = 0, tail = 0;
    dist[(size_t)Idx(m, from.x, from.y)] = 0;
    q[(size_t)tail++] = Idx(m, from.x, from.y);

    while (head < tail) {
        int cur = q[(size_t)head++];
        int cx = cur % m->cols;
        int cy = cur / m->cols;
        for (int k = 0; k < 4; k++) {
            int nx = cx + DX4[k], ny = cy + DY4[k];
            if (!InBounds(m, nx, ny)) continue;
            TileType t = m->tiles[Idx(m, nx, ny)];
            if (t == TILE_WALL) continue;
            if (blockedLava && t == TILE_LAVA) continue;
            int ni = Idx(m, nx, ny);
            if (dist[(size_t)ni] != -1) continue;
            dist[(size_t)ni] = dist[(size_t)cur] + 1;
            q[(size_t)tail++] = ni;
        }
    }
}

/* ============================================================
 * 五、风格一：房间 + 走廊（商业游戏主流）
 * ============================================================ */

/* 步骤1：放置房间
 *
 * ★ 尺寸与数量都是照着老师原图 maze0.txt 标定的 ★
 *   老师原图（用同一套指标量出来的）：
 *     可走 46 格(46%) / 房间 3 间 / 2x2开阔 8 块 / 分岔 21 个(46%)
 *     环路 11 / 死胡同 2 个(4%) / 起终步数 25
 *   它的房间其实是**又小又不规则**的"小室"（3x2、3x3 的小房间），
 *   大量格子在走廊里，所以 2x2 开阔块只有 8 块。
 *
 *   而第六轮那版 BSP 的房间动辄 4x4~5x5，
 *   一个房间就贡献 9 块 2x2 开阔、9 个环路 ——
 *   整张图 2x2 开阔 71 块、环路 73 条，远超老师原图，
 *   看上去就是"一片片广场"，不是迷宫。
 *
 *   所以这里把房间压回"小室"：宽高 2~3 格，
 *   面积 4~9 格，正好对上老师原图 6~9 格的量级。
 */
void PlaceRooms(Map *m, Rng &rng, std::vector<Room> &rooms, int targetRooms)
{
    rooms.clear();

    /* 房间四周留 1 格外框墙，可用区域是 [1, cols-2] */
    int usableW = m->cols - 2;
    int usableH = m->rows - 2;

    /* ★ 用"抖动网格"布点 ★
     *
     * 为什么要网格而不是纯随机撒：
     *   纯随机撒房间会随机聚成一堆 —— 之前那版就出现过
     *   "左上角一整块全是墙、右下角挤成一团"的情况，
     *   玩家一进图会觉得"这半张地图是空的"。
     *   商业生成器（Rogue / Isaac / Hades 那一类）的通行做法是
     *   "先把地图划成若干格子，每格放一间房，位置在格内随机抖动"。
     *   这样房间天然**均匀铺满全图**，又不会像纯网格那样呆板。 */
    int grid = 1;
    while (grid * grid < targetRooms) grid++;

    int cellW = usableW / grid;
    int cellH = usableH / grid;
    if (cellW < 3) cellW = 3;
    if (cellH < 3) cellH = 3;

    /* 每间房的面积随地图缩放：老师原图 10x10 的房间约 8~10 格 */
    int areaMin = 6;
    int areaMax = std::max(areaMin + 1, (m->cols * m->rows) / 25);
    if (areaMax > 16) areaMax = 16;

    for (int gy = 0; gy < grid && (int)rooms.size() < targetRooms; gy++) {
        for (int gx = 0; gx < grid && (int)rooms.size() < targetRooms; gx++) {
            /* 这一格的可放置范围 */
            int bx = 1 + gx * cellW;
            int by = 1 + gy * cellH;
            int bw = (gx == grid - 1) ? (usableW - gx * cellW) : cellW;
            int bh = (gy == grid - 1) ? (usableH - gy * cellH) : cellH;
            if (bw < 2 || bh < 2) continue;

            bool placed = false;
            for (int tries = 0; tries < 8 && !placed; tries++) {
                /* --- 长出一个不规则团块 ---
                 * 老师原图的房间其实都是这种"小室"：
                 *   10 格左右的面积，但只贡献 2 块 2x2 开阔
                 *   （每格 0.2 块）。
                 * 而一个规整的 5x5 房间是 25 格却贡献 16 块
                 * （每格 0.64 块）—— 那就是"广场"，不是房间。
                 *
                 * 所以这里不从矩形出发，而是从 2x2 核出发**随机生长**，
                 * 每加一格都要求它只挨着团块本身，
                 * 自然长出 L 形、T 形这种手绘小室。 */
                int core = (rng.Range(100) < 40) ? 3 : 2;
                if (core > bw) core = bw;
                if (core > bh) core = bh;
                if (core < 2) continue;

                int ox = bx + rng.Range(0, bw - core);
                int oy = by + rng.Range(0, bh - core);

                Room r;
                r.x = ox; r.y = oy; r.w = core; r.h = core;
                r.cx = ox; r.cy = oy;

                for (int yy = oy; yy < oy + core; yy++) {
                    for (int xx = ox; xx < ox + core; xx++) {
                        r.cells.push_back(std::make_pair(xx, yy));
                    }
                }

                int want = rng.Range(areaMin, areaMax);
                int guard = 0;
                while ((int)r.cells.size() < want && guard++ < 60) {
                    /* 随机挑一个已有格子，再随机挑一个方向 */
                    const std::pair<int, int> &base =
                        r.cells[(size_t)rng.Range((int)r.cells.size())];
                    int dir = rng.Range(4);
                    int nx = base.first  + DX4[dir];
                    int ny = base.second + DY4[dir];

                    /* 必须在本格范围内 */
                    if (nx < bx || ny < by || nx >= bx + bw || ny >= by + bh) continue;
                    /* 不能和已有的格子重复 */
                    if (CellInRoom(r, nx, ny)) continue;
                    /* 不能贴着别的房间（否则两间房会连成一片） */
                    bool clash = false;
                    for (size_t i = 0; i < rooms.size() && !clash; i++) {
                        const Room &o = rooms[i];
                        for (size_t j = 0; j < o.cells.size() && !clash; j++) {
                            int ox2 = o.cells[j].first, oy2 = o.cells[j].second;
                            if (std::abs(ox2 - nx) <= 1 && std::abs(oy2 - ny) <= 1) clash = true;
                        }
                    }
                    if (clash) continue;
                    /* 不许撑出 3x3 全空块（否则房间就变成广场了） */
                    if (WouldMakeBig3(r, nx, ny)) continue;

                    r.cells.push_back(std::make_pair(nx, ny));
                }

                if ((int)r.cells.size() < 4) continue;   /* 太小的不要 */

                /* 重算外接矩形与重心 */
                int minx = 9999, miny = 9999, maxx = -1, maxy = -1;
                long long sx = 0, sy = 0;
                for (size_t i = 0; i < r.cells.size(); i++) {
                    minx = std::min(minx, r.cells[i].first);
                    maxx = std::max(maxx, r.cells[i].first);
                    miny = std::min(miny, r.cells[i].second);
                    maxy = std::max(maxy, r.cells[i].second);
                    sx += r.cells[i].first;
                    sy += r.cells[i].second;
                }
                r.x = minx; r.y = miny;
                r.w = maxx - minx + 1;
                r.h = maxy - miny + 1;

                /* ★ 重心不一定是团块上的格子 ★
                   团块可能是 L 形，重心落在墙里，
                   拿它当"房间中心"去挖走廊就会把走廊接进墙里。
                   所以改成"离重心最近的那个实际格子"。 */
                double gx = (double)sx / (double)r.cells.size();
                double gy = (double)sy / (double)r.cells.size();
                double bestD = 1e18;
                r.cx = r.cells[0].first;
                r.cy = r.cells[0].second;
                for (size_t j = 0; j < r.cells.size(); j++) {
                    double dx = r.cells[j].first - gx;
                    double dy = r.cells[j].second - gy;
                    double dd = dx * dx + dy * dy;
                    if (dd < bestD) {
                        bestD = dd;
                        r.cx = r.cells[j].first;
                        r.cy = r.cells[j].second;
                    }
                }

                /* 和已放好的房间做一次整体碰撞检查 */
                bool overlap = false;
                for (size_t i = 0; i < rooms.size() && !overlap; i++) {
                    const Room &o = rooms[i];
                    for (size_t j = 0; j < o.cells.size() && !overlap; j++) {
                        int ox2 = o.cells[j].first, oy2 = o.cells[j].second;
                        if (std::abs(ox2 - r.cells[0].first) <= 1 &&
                            std::abs(oy2 - r.cells[0].second) <= 1) overlap = true;
                    }
                }
                if (overlap) continue;

                rooms.push_back(r);
                placed = true;
            }
        }
    }
}

/* 步骤2+3：房间邻接图 -> Kruskal 最小生成树 -> 回填环路边 */
struct Edge {
    int a, b;
    int w;          /* 权重：两房间中心的曼哈顿距离 */
};

void BuildTopology(const std::vector<Room> &rooms, Rng &rng,
                   int loopPct, std::vector<Edge> &tree, std::vector<Edge> &extras)
{
    tree.clear();
    extras.clear();

    int n = (int)rooms.size();
    if (n < 2) return;

    /* 候选边：任意两个房间之间都算一条候选边 */
    std::vector<Edge> all;
    all.reserve((size_t)(n * (n - 1) / 2));
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            Edge e;
            e.a = i; e.b = j;
            e.w = std::abs(rooms[(size_t)i].cx - rooms[(size_t)j].cx)
                + std::abs(rooms[(size_t)i].cy - rooms[(size_t)j].cy);
            all.push_back(e);
        }
    }

    /* 距离短的边先来 —— 这是 Kruskal 的核心 */
    std::sort(all.begin(), all.end(),
              [](const Edge &x, const Edge &y) { return x.w < y.w; });

    /* --- 最小生成树：保证所有房间连通 --- */
    Dsu dsu(n);
    std::vector<char> used(all.size(), 0);
    for (size_t i = 0; i < all.size(); i++) {
        if (dsu.Union(all[i].a, all[i].b)) {
            tree.push_back(all[i]);
            used[i] = 1;
        }
    }

    /* --- 环路回填：从剩下的边里挑一部分加回去 ---
       行业做法（Delaunay + MST 那套管线）是：
       **回填 12%~20% 的非树边**，让地图出现环路。
       这里按同样的口径：候选边总数的 loopPct%。
       8 间房有 28 条候选边，15% ≈ 4 条额外连接，
       每条额外连接就是一条"捷径"，玩家被怪物堵住时能绕路。 */
    int wantExtra = (int)all.size() * loopPct / 100;
    if (wantExtra < 1 && loopPct > 0) wantExtra = 1;

    std::vector<Edge> rest;
    for (size_t i = 0; i < all.size(); i++) {
        if (!used[i]) rest.push_back(all[i]);
    }
    /* 打散一下，免得总是加到同一批边上 */
    for (size_t i = rest.size(); i > 1; i--) {
        size_t j = (size_t)rng.Range((int)i);
        std::swap(rest[i - 1], rest[j]);
    }
    for (size_t i = 0; i < rest.size() && (int)extras.size() < wantExtra; i++) {
        extras.push_back(rest[i]);
    }
}

/* 前向声明 */
void CarveL(Map *m, Vec2i a, Vec2i b, Rng &rng);

/* 步骤4：挖 1 格宽 L 形走廊
 *
 * ★ 为什么不是"从一个中心直直连到另一个中心" ★
 *   直线走廊会产生大量"长直道"，看起来像电路板；
 *   老师原图的走廊是**带折弯的小路**。
 *   所以这里先取一个偏离两端的"折点"，
 *   再把 a->折点->b 两段 L 形走廊挖出来，走廊自然就弯了。
 */
void CarveCorridor(Map *m, Vec2i a, Vec2i b, Rng &rng)
{
    /* 折点：在 a、b 连线的中间往随机方向偏 1~3 格 */
    int mx = (a.x + b.x) / 2;
    int my = (a.y + b.y) / 2;
    int jitter = 1 + rng.Range(3);
    if (rng.Range(2) == 0) mx += (rng.Range(2) == 0) ? jitter : -jitter;
    else                  my += (rng.Range(2) == 0) ? jitter : -jitter;

    Vec2i mid = VEC2I(mx, my);
    CarveL(m, a, mid, rng);
    CarveL(m, mid, b, rng);
}

/* 一段 L 形走廊 */
void CarveL(Map *m, Vec2i a, Vec2i b, Rng &rng)
{
    bool horizontalFirst = (rng.Range(2) == 0);

    auto hRun = [&](int x0, int x1, int y) {
        if (x0 > x1) std::swap(x0, x1);
        for (int x = x0; x <= x1; x++) {
            if (InBounds(m, x, y) && m->tiles[Idx(m, x, y)] == TILE_WALL)
                m->tiles[Idx(m, x, y)] = TILE_FLOOR;
        }
    };
    auto vRun = [&](int x, int y0, int y1) {
        if (y0 > y1) std::swap(y0, y1);
        for (int y = y0; y <= y1; y++) {
            if (InBounds(m, x, y) && m->tiles[Idx(m, x, y)] == TILE_WALL)
                m->tiles[Idx(m, x, y)] = TILE_FLOOR;
        }
    };

    if (horizontalFirst) {
        hRun(a.x, b.x, a.y);
        vRun(b.x, a.y, b.y);
    } else {
        vRun(a.x, a.y, b.y);
        hRun(a.x, b.x, b.y);
    }
}

/* 步骤5：在房间墙上凿壁龛（死胡同 = 玩家的躲藏点）
 * 数量控制在"房间数 / 3"，不要多 —— 死胡同太多会让地图变成一片树枝。 */
void CarveNiches(Map *m, Rng &rng, const std::vector<Room> &rooms)
{
    int want = (int)rooms.size() / 4;
    if (want <= 0) return;

    int guard = 0;
    while (want > 0 && guard++ < 200) {
        const Room &r = rooms[(size_t)rng.Range((int)rooms.size())];

        /* 从团块边缘随机挑一格，朝外凿 1 格（形成死胡同 = 玩家的躲藏点） */
        const std::pair<int, int> &base =
            r.cells[(size_t)rng.Range((int)r.cells.size())];
        int dir = rng.Range(4);
        int nx = base.first  + DX4[dir];
        int ny = base.second + DY4[dir];
        if (!InBounds(m, nx, ny)) continue;
        if (m->tiles[Idx(m, nx, ny)] != TILE_WALL) continue;

        m->tiles[Idx(m, nx, ny)] = TILE_FLOOR;
        want--;
    }
}

/* ============================================================
 * 六、风格二：DFS 回溯（说明书原文的"完美迷宫"）
 * ============================================================
 *
 * 先全墙，再用随机 DFS 挖通道：
 *   - 每次从当前格随机挑一个没挖过的邻居，挖通并走过去
 *   - 没有可走的邻居就回退（回溯）
 *   - 挖完为止，全图连通且任意两点只有唯一通路
 *
 * 完美迷宫没有环路，所以额外按 loopPct 打通一部分内墙做环路，
 * 让玩家被怪物堵住时还有得绕。
 * ============================================================ */
void CarveDfsMaze(Map *m, Rng &rng)
{
    int cols = m->cols, rows = m->rows;

    /* 格子坐标按奇偶交错使用：偶数格是"墙柱"，奇数格是"通道"。
     *
     * ★ 这里必须数清楚格子个数 ★
     *   通道格的坐标是 1, 3, 5, ...，只要 < 边长 就行。
     *   个数 = 边长 / 2（整除）：
     *     20 -> 10 个（坐标 1..19）
     *     10 ->  5 个（坐标 1..9）
     *      9 ->  4 个（坐标 1..7）
     *
     *   ★ 这里踩过一个非常隐蔽的坑 ★
     *     之前写成 while (1 + (cw-1)*2 < cols) cw++;
     *     结果 20 宽的地图算出 11 个格子，
     *     最后一个格子的坐标是 1 + 10*2 = 21 —— **越界**！
     *     于是 DFS 往数组外面写，
     *     堆被破坏，程序会在**随机的地方**段错误（而且很难查）。
     *     现在改成直接除法，并在写入前再加一道越界保护。 */
    int cw = cols / 2;
    int ch = rows / 2;
    if (cw < 1 || ch < 1) return;

    std::vector<char> visited((size_t)(cw * ch), 0);
    std::vector<int> stack;
    stack.reserve((size_t)(cw * ch));

    int startX = rng.Range(cw);
    int startY = rng.Range(ch);
    stack.push_back(startY * cw + startX);
    visited[(size_t)(startY * cw + startX)] = 1;
    if (InBounds(m, 1 + startX * 2, 1 + startY * 2))
        m->tiles[Idx(m, 1 + startX * 2, 1 + startY * 2)] = TILE_FLOOR;

    const int DX[4] = { 1, -1, 0, 0 };
    const int DY[4] = { 0, 0, 1, -1 };

    while (!stack.empty()) {
        int cur = stack.back();
        int cx = cur % cw;
        int cy = cur / cw;

        /* 收集还没挖过的邻居 */
        int cand[4];
        int candN = 0;
        for (int k = 0; k < 4; k++) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (nx < 0 || ny < 0 || nx >= cw || ny >= ch) continue;
            if (visited[(size_t)(ny * cw + nx)]) continue;
            cand[candN++] = k;
        }

        if (candN == 0) { stack.pop_back(); continue; }   /* 回溯 */

        int k = cand[rng.Range(candN)];
        int nx = cx + DX[k], ny = cy + DY[k];

        /* 打通中间那堵墙 */
        int wx = 1 + cx * 2 + DX[k];
        int wy = 1 + cy * 2 + DY[k];
        if (InBounds(m, wx, wy))
            m->tiles[Idx(m, wx, wy)] = TILE_FLOOR;
        int tx = 1 + nx * 2;
        int ty = 1 + ny * 2;
        if (InBounds(m, tx, ty))
            m->tiles[Idx(m, tx, ty)] = TILE_FLOOR;

        visited[(size_t)(ny * cw + nx)] = 1;
        stack.push_back(ny * cw + nx);
    }
}

/* DFS 版本额外打通的"环路"数量 */
void BraidMaze(Map *m, Rng &rng, int loopPct)
{
    /* 统计可走的墙：两侧都是通道的墙 */
    struct Wall { int x, y; };
    std::vector<Wall> walls;
    for (int y = 1; y < m->rows - 1; y++) {
        for (int x = 1; x < m->cols - 1; x++) {
            if (m->tiles[Idx(m, x, y)] != TILE_WALL) continue;
            bool hOpen = IsFloor(m, x - 1, y) && IsFloor(m, x + 1, y);
            bool vOpen = IsFloor(m, x, y - 1) && IsFloor(m, x, y + 1);
            if (hOpen || vOpen) walls.push_back(Wall{ x, y });
        }
    }
    if (walls.empty()) return;

    /* DFS 风格没有候选边可算，用"打通内墙的比例"来折算 */
    int want = (int)walls.size() * loopPct / 200;   /* 环路强度换算 */
    if (want < 1 && loopPct > 0) want = 1;

    for (size_t i = walls.size(); i > 1; i--) {
        int ri = rng.Range((int)i);
        size_t j = (size_t)ri;
        std::swap(walls[i - 1], walls[j]);
    }
    for (size_t i = 0; i < walls.size() && want > 0; i++) {
        m->tiles[Idx(m, walls[i].x, walls[i].y)] = TILE_FLOOR;
        want--;
    }
}

/* ============================================================
 * 六之二、消除"广场"：把 3x3 全空块削掉
 * ============================================================
 *
 * ★ 为什么需要这一步 ★
 *   就算房间本身不长出 3x3 空块，**走廊贴着房间边走**时也会拼出
 *   3x3 空块（房间那一行的 3 格 + 走廊那一行）。
 *   老师原图用同一套指标量出来是 **0 块 3x3 全空**，
 *   玩家看到的是"一间间小室 + 窄窄的巷子"，不是"一片片空地"。
 *
 * ★ 怎么削 ★
 *   在 3x3 块里挑一格填成墙，但**必须保证填完地图仍然全连通**
 *   （填错一格可能把某个房间的门口堵死）。
 *   所以逐格试：填完做一次 BFS，
 *   可走格数量不变（没有把哪块区域孤立）才保留这个修改。
 */
void RemoveBig3Blocks(Map *m, Vec2i protectA, Vec2i protectB)
{
    int total = m->cols * m->rows;
    std::vector<int> dist;

    /* 找一个起点（随便哪个可走格都行，只要不是墙） */
    int seedIdx = -1;
    for (int i = 0; i < total; i++) {
        if (m->tiles[i] != TILE_WALL) { seedIdx = i; break; }
    }
    if (seedIdx < 0) return;
    Vec2i seed = VEC2I(seedIdx % m->cols, seedIdx / m->cols);

    /* 反复扫描：找到一个 3x3 空块就削掉一个格子，直到削不动为止 */
    int guard = 0;
    while (guard++ < 200) {
        bool found = false;

        for (int y = 0; y + 2 < m->rows && !found; y++) {
            for (int x = 0; x + 2 < m->cols && !found; x++) {
                bool all = true;
                for (int dy = 0; dy < 3 && all; dy++) {
                    for (int dx = 0; dx < 3; dx++) {
                        if (!IsFloor(m, x + dx, y + dy)) { all = false; break; }
                    }
                }
                if (!all) continue;

                /* 在这 9 格里挑一格填墙 */
                for (int dy = 0; dy < 3 && !found; dy++) {
                    for (int dx = 0; dx < 3 && !found; dx++) {
                        int px = x + dx, py = y + dy;
                        if (!IsFloor(m, px, py)) continue;
                        /* 起点和终点不能被填成墙 */
                        if ((px == protectA.x && py == protectA.y) ||
                            (px == protectB.x && py == protectB.y)) continue;

                        TileType old = m->tiles[Idx(m, px, py)];
                        m->tiles[Idx(m, px, py)] = TILE_WALL;

                        /* 填完必须仍然全连通：可走格数量不变（没把哪块区域孤立） */
                        BfsDistances(m, seed, false, dist);
                        int reach = 0, openNow = 0;
                        for (int i = 0; i < total; i++) {
                            if (m->tiles[i] == TILE_WALL) continue;
                            openNow++;
                            if (dist[(size_t)i] >= 0) reach++;
                        }
                        if (reach == openNow) {
                            found = true;   /* 保留这个修改 */
                        } else {
                            m->tiles[Idx(m, px, py)] = old;   /* 撤销 */
                        }
                    }
                }
            }
        }
        if (!found) break;   /* 没有可削的了 */
    }
}

/* ============================================================
 * 七、地形：草地与熔岩
 * ============================================================ */

/* 撒草地：只减速不阻断，可以随便撒 */
int ScatterGrass(Map *m, Rng &rng, int grassPct, Vec2i start, Vec2i end)
{
    if (grassPct <= 0) return 0;

    int total = m->cols * m->rows;
    int placed = 0;
    /* ★ 比例按"可走格"算，不是按全图面积 ★
       老师原图 maze0.txt：可走 46 格里有约 13 格草地（28%）、3 格熔岩（6.5%）。
       如果按全图面积算，20x20 的图会撒出 24 格熔岩（占可走格的 15%），
       熔岩踩两次就判负，那样就不是迷宫而是扫雷了。 */
    int openCells = RandomMaze_CountOpenCells(m);
    int grassWant = openCells * grassPct / 100;
    for (int y = 1; y < m->rows - 1; y++) {
        for (int x = 1; x < m->cols - 1; x++) {
            if (m->tiles[Idx(m, x, y)] != TILE_FLOOR) continue;
            if (x == start.x && y == start.y) continue;
            if (x == end.x   && y == end.y)   continue;
            if (placed >= grassWant) continue;
            if (rng.Range(100) >= grassPct) continue;
            m->tiles[Idx(m, x, y)] = TILE_GRASS;
            placed++;
        }
    }

    /* 保底：至少 8 格草地（用户明确要求"每次都必须有草地"） */
    int guard = 0;
    while (placed < 8 && guard++ < total * 4) {
        int x = rng.Range(1, m->cols - 2);
        int y = rng.Range(1, m->rows - 2);
        if (m->tiles[Idx(m, x, y)] != TILE_FLOOR) continue;
        if ((x == start.x && y == start.y) || (x == end.x && y == end.y)) continue;
        m->tiles[Idx(m, x, y)] = TILE_GRASS;
        placed++;
    }
    return placed;
}

/* 撒熔岩：踩两次就判负，所以每放一块都要校验
 * "把它当成墙之后，起点还能不能到终点"。
 * 通过校验的熔岩只可能出现在**有替代路线**的位置上，
 * 永远不会变成"必须踩熔岩才能过关"。 */
int ScatterLava(Map *m, Rng &rng, int lavaPct, Vec2i start, Vec2i end)
{
    if (lavaPct <= 0) return 0;

    int total = m->cols * m->rows;
    /* 熔岩比例按"可走格"算（理由同草地） */
    int openCells = RandomMaze_CountOpenCells(m);
    int want = openCells * lavaPct / 100;
    if (want < 2) want = 2;
    if (want > openCells / 8) want = openCells / 8;   /* 熔岩上限：可走格的 1/8 */

    std::vector<int> dist;
    int placed = 0;

    /* 第一轮按概率撒在通道上（不在房间里），第二轮兜底补足 */
    for (int pass = 0; pass < 2 && placed < want; pass++) {
        for (int y = 1; y < m->rows - 1 && placed < want; y++) {
            for (int x = 1; x < m->cols - 1 && placed < want; x++) {
                if (m->tiles[Idx(m, x, y)] != TILE_FLOOR) continue;
                if ((x == start.x && y == start.y) || (x == end.x && y == end.y)) continue;
                if (pass == 0 && rng.Range(100) >= lavaPct) continue;

                m->tiles[Idx(m, x, y)] = TILE_LAVA;
                BfsDistances(m, start, true, dist);      /* 熔岩当墙 */
                if (dist[(size_t)Idx(m, end.x, end.y)] < 0) {
                    m->tiles[Idx(m, x, y)] = TILE_FLOOR;  /* 会堵死唯一出口，撤销 */
                    continue;
                }
                placed++;
            }
        }
    }

    /* 保底：至少 2 格熔岩，补的时候同样过可达性校验 */
    int guard = 0;
    while (placed < 2 && guard++ < total * 4) {
        int x = rng.Range(1, m->cols - 2);
        int y = rng.Range(1, m->rows - 2);
        if (m->tiles[Idx(m, x, y)] != TILE_FLOOR) continue;
        if ((x == start.x && y == start.y) || (x == end.x && y == end.y)) continue;

        m->tiles[Idx(m, x, y)] = TILE_LAVA;
        BfsDistances(m, start, true, dist);
        if (dist[(size_t)Idx(m, end.x, end.y)] < 0) {
            m->tiles[Idx(m, x, y)] = TILE_FLOOR;
        } else {
            placed++;
        }
    }
    return placed;
}

}   /* 匿名命名空间结束：上面都是内部辅助函数，
       从这里往后的都是 random_maze.h 里对外声明的公开 API。 */

/* 上一次生成用的风格名（文件内私有） */
static const char *g_lastStyleName = "未生成";

/* ============================================================
 * 八、统计
 * ============================================================ */
int RandomMaze_CountOpenCells(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return 0;
    int n = 0;
    for (int i = 0; i < m->cols * m->rows; i++) {
        if (m->tiles[i] != TILE_WALL) n++;
    }
    return n;
}

int RandomMaze_CountBranches(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return 0;
    int n = 0;
    for (int y = 0; y < m->rows; y++) {
        for (int x = 0; x < m->cols; x++) {
            if (!IsFloor(m, x, y)) continue;
            int deg = 0;
            for (int k = 0; k < 4; k++) if (IsFloor(m, x + DX4[k], y + DY4[k])) deg++;
            if (deg >= 3) n++;
        }
    }
    return n;
}

int RandomMaze_CountDeadEnds(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return 0;
    int n = 0;
    for (int y = 0; y < m->rows; y++) {
        for (int x = 0; x < m->cols; x++) {
            if (!IsFloor(m, x, y)) continue;
            int deg = 0;
            for (int k = 0; k < 4; k++) if (IsFloor(m, x + DX4[k], y + DY4[k])) deg++;
            if (deg <= 1) n++;
        }
    }
    return n;
}

int RandomMaze_CountOpenSquares(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return 0;
    int n = 0;
    for (int y = 0; y + 1 < m->rows; y++) {
        for (int x = 0; x + 1 < m->cols; x++) {
            if (IsFloor(m, x, y) && IsFloor(m, x + 1, y) &&
                IsFloor(m, x, y + 1) && IsFloor(m, x + 1, y + 1)) n++;
        }
    }
    return n;
}

int RandomMaze_CountLoops(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return 0;
    int v = 0, e = 0;
    for (int y = 0; y < m->rows; y++) {
        for (int x = 0; x < m->cols; x++) {
            if (!IsFloor(m, x, y)) continue;
            v++;
            if (IsFloor(m, x + 1, y)) e++;
            if (IsFloor(m, x, y + 1)) e++;
        }
    }
    if (v == 0) return 0;
    return e - v + 1;
}

int RandomMaze_CountRooms(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return 0;

    int total = m->cols * m->rows;

    /* 第一步：找出所有"全开的 2x2 块"覆盖到的格子。
     * 1 格宽的走廊不属于任何 2x2 块，天然被排除。 */
    std::vector<char> inRoom((size_t)total, 0);
    for (int y = 0; y + 1 < m->rows; y++) {
        for (int x = 0; x + 1 < m->cols; x++) {
            if (IsFloor(m, x, y) && IsFloor(m, x + 1, y) &&
                IsFloor(m, x, y + 1) && IsFloor(m, x + 1, y + 1)) {
                inRoom[(size_t)Idx(m, x, y)] = 1;
                inRoom[(size_t)Idx(m, x + 1, y)] = 1;
                inRoom[(size_t)Idx(m, x, y + 1)] = 1;
                inRoom[(size_t)Idx(m, x + 1, y + 1)] = 1;
            }
        }
    }

    /* 第二步：对这些格子做连通分量，一个分量 = 一间房 */
    std::vector<char> seen((size_t)total, 0);
    std::vector<int> q((size_t)total);
    int rooms = 0;

    for (int i = 0; i < total; i++) {
        if (!inRoom[(size_t)i] || seen[(size_t)i]) continue;
        rooms++;
        int head = 0, tail = 0;
        q[(size_t)tail++] = i;
        seen[(size_t)i] = 1;
        while (head < tail) {
            int cur = q[(size_t)head++];
            int cx = cur % m->cols;
            int cy = cur / m->cols;
            for (int k = 0; k < 4; k++) {
                int nx = cx + DX4[k], ny = cy + DY4[k];
                if (!InBounds(m, nx, ny)) continue;
                int ni = Idx(m, nx, ny);
                if (!inRoom[(size_t)ni] || seen[(size_t)ni]) continue;
                seen[(size_t)ni] = 1;
                q[(size_t)tail++] = ni;
            }
        }
    }
    return rooms;
}

bool RandomMaze_Validate(const Map *m)
{
    if (m == NULL || m->tiles == NULL) return false;
    if (!InBounds(m, m->start.x, m->start.y)) return false;
    if (!InBounds(m, m->end.x, m->end.y)) return false;

    std::vector<int> distAll;   /* 熔岩也能踩 */
    std::vector<int> distSafe;  /* 熔岩当墙 */

    /* 1) 踩熔岩也能到终点（最基本的通关条件） */
    BfsDistances(m, m->start, false, distAll);
    if (distAll[(size_t)Idx(m, m->end.x, m->end.y)] < 0) return false;

    /* 2) 不踩熔岩也能到终点（不能把玩家逼进死路） */
    BfsDistances(m, m->start, true, distSafe);
    if (distSafe[(size_t)Idx(m, m->end.x, m->end.y)] < 0) return false;

    /* 3) 全图连通：从起点应该能走到每一格可走格。
     *    注意这里必须用 distAll（熔岩可以踩），
     *    用 distSafe 的话熔岩格本身永远不可达，会误判。 */
    int reachable = 0;
    for (int i = 0; i < m->cols * m->rows; i++) {
        if (m->tiles[i] == TILE_WALL) continue;
        if (distAll[(size_t)i] >= 0) reachable++;
    }
    if (reachable != RandomMaze_CountOpenCells(m)) return false;

    return true;
}

/* ============================================================
 * 九、起终点裁决（★ 修"两个终点"bug ★）
 * ============================================================ */
void RandomMaze_ResolveStartEnd(Map *map)
{
    if (map == NULL || map->tiles == NULL) return;

    Vec2i start = map->start;
    Vec2i end   = map->end;

    /* --- 优先级 1：tiles 里的 TILE_START / TILE_END 标记 --- */
    Vec2i markedStart = VEC2I(-1, -1);
    Vec2i markedEnd   = VEC2I(-1, -1);
    int endMarks = 0;

    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = map->tiles[Idx(map, x, y)];
            if (t == TILE_START && markedStart.x < 0) markedStart = VEC2I(x, y);
            if (t == TILE_END) {
                if (markedEnd.x < 0) markedEnd = VEC2I(x, y);
                endMarks++;
            }
        }
    }

    /* 有标记就用标记；没有标记再看现值合不合法；
       两者都不行才作废（后面走兜底）。 */
    if (markedStart.x >= 0) {
        start = markedStart;
    } else if (!InBounds(map, start.x, start.y) ||
               map->tiles[Idx(map, start.x, start.y)] == TILE_WALL) {
        start = VEC2I(-1, -1);
    }

    if (markedEnd.x >= 0) {
        end = markedEnd;
    } else if (!InBounds(map, end.x, end.y) ||
               map->tiles[Idx(map, end.x, end.y)] == TILE_WALL) {
        end = VEC2I(-1, -1);
    }

    /* --- 优先级 3：兜底（第一个 / 最后一个可走格）--- */
    if (start.x < 0 || end.x < 0) {
        Vec2i first = VEC2I(-1, -1);
        Vec2i last  = VEC2I(-1, -1);
        for (int y = 0; y < map->rows; y++) {
            for (int x = 0; x < map->cols; x++) {
                if (map->tiles[Idx(map, x, y)] == TILE_WALL) continue;
                if (first.x < 0) first = VEC2I(x, y);
                last = VEC2I(x, y);
            }
        }
        if (start.x < 0) start = first;
        if (end.x   < 0) end   = last;
    }
    if (start.x < 0) start = VEC2I(0, 0);
    if (end.x   < 0) end   = VEC2I(map->cols - 1, map->rows - 1);

    map->start = start;
    map->end   = end;

    /* --- 归一化：把标记清成普通地板 ---
       这样绘制层只会画一扇终点门（由 map->end 决定），
       不会再出现"格子循环画一扇 + 覆盖层再画一扇"的两扇门。 */
    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            TileType t = map->tiles[Idx(map, x, y)];
            if (t == TILE_START || t == TILE_END) {
                map->tiles[Idx(map, x, y)] = TILE_FLOOR;
            }
        }
    }

    MZ_LOG_INFO("[RandomMaze] 起终点裁决: 起点(%d,%d) 终点(%d,%d), "
                "清掉的终点标记 %d 个（保证全图只有一扇终点门）",
                start.x, start.y, end.x, end.y, endMarks);
}

/* ============================================================
 * 十、生成主流程
 * ============================================================ */
const char *RandomMaze_GetLastStyleName(void) { return g_lastStyleName; }

/* 质量门：不合格就换派生种子重来
 *
 * ★ 两套门：不同风格的"好图"标准不一样 ★
 *   房间+走廊：房间 >= 3、岔路 >= 15%、死胡同 <= 14%
 *   DFS 完美迷宫：天然没有房间、天然死胡同很多（约 20~25%），
 *                 所以门槛要单独定，否则它一张都过不了。
 */
bool PassQualityGate(const Map *m, int *score, RandomMazeStyle style)
{
    int open = RandomMaze_CountOpenCells(m);
    int total = m->cols * m->rows;
    if (open <= 0) return false;

    int rooms   = RandomMaze_CountRooms(m);
    int branches= RandomMaze_CountBranches(m);
    int loops   = RandomMaze_CountLoops(m);
    int dead    = RandomMaze_CountDeadEnds(m);

    /* 密度：老师原图 46% */
    int ratio = open * 100 / total;
    if (ratio < 28 || ratio > 62) {
        MZ_LOG_INFO("[RandomMaze][门] 密度 %d%% 不在 28~62%%", ratio);
        return false;
    }

    if (style == RM_STYLE_DUNGEON) {
        /* 房间：至少 3 间（房间是玩家记地图的地标） */
        if (rooms < 3) {
            MZ_LOG_INFO("[RandomMaze][门] 房间只有 %d 间", rooms);
            return false;
        }
        /* 岔路口：占可走格至少 15%（老师原图 45.7%） */
        if (branches * 100 < open * 25) {
            MZ_LOG_INFO("[RandomMaze][门] 分岔 %d / 可走 %d = %d%% 不够 25%%",
                        branches, open, branches * 100 / (open > 0 ? open : 1));
            return false;
        }
        /* 死胡同：不超过可走格的 14%（太多会让地图变成一片树枝） */
        if (dead * 100 > open * 14) {
            MZ_LOG_INFO("[RandomMaze][门] 死胡同 %d / 可走 %d = %d%% 超过 14%%",
                        dead, open, dead * 100 / (open > 0 ? open : 1));
            return false;
        }
    } else {
        /* DFS 完美迷宫：没有房间是正常的，改看岔路与死胡同比例 */
        if (branches * 100 < open * 8) {
            MZ_LOG_INFO("[RandomMaze][门] DFS 分岔 %d / 可走 %d = %d%% 不够 8%%",
                        branches, open, branches * 100 / (open > 0 ? open : 1));
            return false;
        }
        if (dead * 100 > open * 32) {
            MZ_LOG_INFO("[RandomMaze][门] DFS 死胡同 %d / 可走 %d = %d%% 超过 32%%",
                        dead, open, dead * 100 / (open > 0 ? open : 1));
            return false;
        }
    }

    /* 环路：至少 1 条（被怪物堵住时能绕路） */
    if (loops < 1) {
        MZ_LOG_INFO("[RandomMaze][门] 环路 %d 条", loops);
        return false;
    }

    /* 防"大厅"：真正的广场是"3x3 及以上的全开块"。
     * 2x2 开阔块在走廊交叉口也会自然产生（老师原图也有 8 块），
     * 拿它当"大厅"判据会误杀，所以以 3x3 块为准：
     * 整张图最多允许 2 块 3x3 空地。
     * （v6 那版的毛病是右上角那种 6x6 的空地，一眼能看出"这片是广场"。） */
    int big3 = 0;
    for (int y = 0; y + 2 < m->rows; y++) {
        for (int x = 0; x + 2 < m->cols; x++) {
            bool all = true;
            for (int dy = 0; dy < 3 && all; dy++) {
                for (int dx = 0; dx < 3; dx++) {
                    if (!IsFloor(m, x + dx, y + dy)) { all = false; break; }
                }
            }
            if (all) big3++;
        }
    }
    if (big3 > 2) {
        MZ_LOG_INFO("[RandomMaze][门] 3x3 全开块 %d 个（>2），出现广场", big3);
        return false;
    }

    /* 2x2 开阔块：走廊交叉口会自然产生，老师原图是 8 块 / 46 可走格 = 17%。
     * 这里放宽到 40%，只用来防"整张图都是大块空地"。 */
    int squares = RandomMaze_CountOpenSquares(m);
    if (squares * 100 > open * 40) {
        MZ_LOG_INFO("[RandomMaze][门] 2x2 开阔 %d / 可走 %d = %d%% 超过 40%%",
                    squares, open, squares * 100 / (open > 0 ? open : 1));
        return false;
    }
    /* 但也不能完全没有房间 */
    if (style == RM_STYLE_DUNGEON && squares * 100 < open * 5) {
        MZ_LOG_INFO("[RandomMaze][门] 2x2 开阔 %d / 可走 %d = %d%% 少于 5%%（没有房间感）",
                    squares, open, squares * 100 / (open > 0 ? open : 1));
        return false;
    }

    /* 路线长度：起点到终点的最短路不能太短。
     *
     * ★ 这里用"绝对步数"而不是比例 ★
     *   比例（步数 / 可走格数）很不稳定：
     *   同样 20x20 的图，可走格 139~211，比例会在 12%~30% 之间跳，
     *   用比例当门就会一会儿太松一会儿太紧。
     *   真正影响手感的是"要走多少步"：
     *     20x20 的图至少要 33 步（按 0.14 秒/格算 = 4.6 秒纯走路）
     *     老师原图 10x10 是 25 步，换算到 20x20 大约 50 步。
     *   所以门限定成 max(20, 边长*边长/12)。 */
    int minPath = m->cols * m->rows / 12;
    if (minPath < 20) minPath = 20;

    Path route;
    Path_Clear(&route);
    if (Path_FindShortest(m, m->start, m->end, &route) && route.count > 0) {
        if (route.count < minPath) {
            MZ_LOG_INFO("[RandomMaze][门] 起终最短路 %d 步 < 下限 %d 步",
                        route.count, minPath);
            return false;
        }
    } else {
        MZ_LOG_INFO("[RandomMaze][门] 起终点之间没有路径");
        return false;
    }

    /* 连通 + 可通关 */
    if (!RandomMaze_Validate(m)) {
        MZ_LOG_INFO("[RandomMaze][门] 连通性/可通关校验没过");
        return false;
    }

    if (score != NULL) {
        *score = rooms * 100 + branches * 10 + loops;
    }
    return true;
}

bool RandomMaze_GenerateStyle(Map *map, int cols, int rows, unsigned seed,
                               int grassPct, int lavaPct, int loopPct,
                               RandomMazeStyle style)
{
    if (map == NULL) return false;
    if (cols < 7 || rows < 7 || cols > MAZE_MAX_COLS || cols > MAZE_MAX_ROWS) {
        MZ_LOG_ERR("[RandomMaze] 尺寸非法: %dx%d", cols, rows);
        return false;
    }

    /* ============================================================
     * ★ 风格三：奇偶格迷宫（当前默认）★
     *
     * 这一支直接交给 cell_maze.cpp：
     *   - 骨架：Kruskal / DFS / Prim 三选一
     *   - 环路回填：按度数定向，死胡同 -> 2% 以内
     *   - 连续段上限：保证没有一眼看穿的长直廊
     *   - 起终点：图上最远的一对
     *   - 质量门：密度 / 岔路 / 死胡 / 3x3 / 连通 / 不踩熔岩可通关 / 步数下限
     *
     * 旧的两支（房间+走廊、旧 DFS）保留下来，方便做 A/B 对比。
     * ============================================================ */
    if (style == RM_STYLE_CELL) {
        /* 骨架算法由种子哈希决定 —— 同一个种子永远出同一张图，
           但不同的种子会给出不同算法、不同纹理的迷宫。 */
        unsigned h = FnvHash(2166136261u, seed);
        h ^= h >> 15;
        h *= 0x2C1B3C6Du;
        h ^= h >> 12;
        CellMazeAlgo algo = (CellMazeAlgo)((h >> 8) % 3u);

        /* loopPct（旧口径：环路强度 0~100）换算成奇偶格生成器的回填比例。
           实测：回填比例 30 以上就饱和（度数上限卡住），40 留一点余量。 */
        int backfill = loopPct * 2;
        if (backfill < 20) backfill = 20;
        if (backfill > 40) backfill = 40;

        if (!CellMaze_Generate(map, cols, rows, seed, grassPct, lavaPct,
                               backfill, algo, 0)) {
            MZ_LOG_ERR("[RandomMaze] 奇偶格迷宫生成失败");
            return false;
        }
        g_lastStyleName = CellMaze_AlgoName(algo);
        MZ_LOG_INFO("[RandomMaze] %dx%d 风格=奇偶格迷宫(%s) 起点(%d,%d) 终点(%d,%d) "
                    "可走=%d 分岔=%d 环=%d 死胡同=%d",
                    cols, rows, g_lastStyleName,
                    map->start.x, map->start.y, map->end.x, map->end.y,
                    RandomMaze_CountOpenCells(map),
                    RandomMaze_CountBranches(map),
                    RandomMaze_CountLoops(map),
                    RandomMaze_CountDeadEnds(map));
        return true;
    }

    const int MAX_ATTEMPT = 24;

    for (int attempt = 0; attempt < MAX_ATTEMPT; attempt++) {
        /* 派生种子：不合格时换一个**确定性的**种子重试，
         * 同一个原始种子永远得到同一张图（可复现）。 */
        unsigned s = seed;
        for (int i = 0; i < attempt; i++) s = FnvHash(s, (unsigned)(i + 1) * 2654435761u);
        Rng rng(s);
        rng.WarmUp();

        TileType *tiles = (TileType *)calloc((size_t)cols * rows, sizeof(TileType));
        if (tiles == NULL) return false;
        for (int i = 0; i < cols * rows; i++) tiles[i] = TILE_WALL;

        Map tmp;
        memset(&tmp, 0, sizeof(tmp));
        tmp.cols = cols; tmp.rows = rows; tmp.tiles = tiles;

        Vec2i start = VEC2I(1, 1);
        Vec2i end   = VEC2I(cols - 2, rows - 2);

        if (style == RM_STYLE_MAZE) {
            /* ---------- 风格二：DFS 回溯完美迷宫 ---------- */
            CarveDfsMaze(&tmp, rng);
                BraidMaze(&tmp, rng, loopPct);
    
            /* 起点/终点：DFS 的"最远两点" */
            std::vector<int> dist;
            BfsDistances(&tmp, VEC2I(1, 1), false, dist);
            int best = -1, bestD = -1;
            for (int y = 1; y < rows - 1; y++) {
                for (int x = 1; x < cols - 1; x++) {
                    int d = dist[(size_t)Idx(&tmp, x, y)];
                    if (d > bestD) { bestD = d; best = Idx(&tmp, x, y); }
                }
            }
            if (best < 0) { free(tiles); continue; }
            start = VEC2I(best % cols, best / cols);

            BfsDistances(&tmp, start, false, dist);
            best = -1; bestD = -1;
            for (int y = 1; y < rows - 1; y++) {
                for (int x = 1; x < cols - 1; x++) {
                    int d = dist[(size_t)Idx(&tmp, x, y)];
                    if (d > bestD) { bestD = d; best = Idx(&tmp, x, y); }
                }
            }
            if (best < 0) { free(tiles); continue; }
            end = VEC2I(best % cols, best / cols);

            g_lastStyleName = "DFS 回溯迷宫";
        } else {
            /* ---------- 风格一：房间 + 走廊 ---------- */
            std::vector<Room> rooms;
            /* 房间数量：每间房连同 1 格的间隔约占 5x5 = 25 格，
               所以 20x20 想要 12~14 间，10x10 想要 3~4 间
               （老师原图 10x10 就是 3 间）。 */
            /* 房间数量按老师原图标定：
               10x10 -> 3 间（老师原图正好 3 间），20x20 -> 9 间 */
            int target = cols * rows / 44;
            if (target < 3) target = 3;
            if (target > 12) target = 12;

            PlaceRooms(&tmp, rng, rooms, target);
            if ((int)rooms.size() < 3) { free(tiles); continue; }

            /* 房间内部挖空 */
            for (size_t i = 0; i < rooms.size(); i++) {
                const Room &r = rooms[i];
                for (size_t j = 0; j < r.cells.size(); j++) {
                    tmp.tiles[Idx(&tmp, r.cells[j].first, r.cells[j].second)] = TILE_FLOOR;
                }
            }

            /* 拓扑：最小生成树 + 环路回填 */
            std::vector<Edge> tree, extras;
            BuildTopology(rooms, rng, loopPct, tree, extras);
            for (size_t i = 0; i < tree.size(); i++) {
                CarveCorridor(&tmp, VEC2I(rooms[(size_t)tree[i].a].cx, rooms[(size_t)tree[i].a].cy),
                               VEC2I(rooms[(size_t)tree[i].b].cx, rooms[(size_t)tree[i].b].cy), rng);
            }
            for (size_t i = 0; i < extras.size(); i++) {
                CarveCorridor(&tmp, VEC2I(rooms[(size_t)extras[i].a].cx, rooms[(size_t)extras[i].a].cy),
                               VEC2I(rooms[(size_t)extras[i].b].cx, rooms[(size_t)extras[i].b].cy), rng);
            }

            /* 壁龛（死胡同） */
            CarveNiches(&tmp, rng, rooms);

            /* ★ 起终点：挑"全图最长的一条路线" ★
             *
             * 原来的做法是"随便挑一间房当起点，再找离它最远的房当终点"，
             * 结果路线长度很不稳定：有时 50 步，有时只有 23 步，
             * 短的那几张一关几秒就玩完了（质量门也因此拒掉不少图）。
             *
             * 现在改成：把每间房都当起点试一遍，
             * 找出"起点-终点距离最大"的那一对，
             * 也就是**这张地图能给出的最长路线**。
             * 房间数只有 8~14 间，多跑几次 BFS 完全可以接受。 */
            std::vector<int> dist;
            int bestRoomA = -1, bestRoomB = -1, bestLen = -1;

            for (size_t i = 0; i < rooms.size(); i++) {
                Vec2i cand = VEC2I(rooms[i].cx, rooms[i].cy);
                BfsDistances(&tmp, cand, false, dist);
                for (size_t j = 0; j < rooms.size(); j++) {
                    int d = dist[(size_t)Idx(&tmp, rooms[j].cx, rooms[j].cy)];
                    if (d > bestLen) {
                        bestLen = d;
                        bestRoomA = (int)i;
                        bestRoomB = (int)j;
                    }
                }
            }
            if (bestRoomA < 0 || bestRoomB < 0) { free(tiles); continue; }

            start = VEC2I(rooms[(size_t)bestRoomA].cx, rooms[(size_t)bestRoomA].cy);
            end   = VEC2I(rooms[(size_t)bestRoomB].cx, rooms[(size_t)bestRoomB].cy);
            if (start.x == end.x && start.y == end.y) { free(tiles); continue; }

            g_lastStyleName = "房间+走廊地牢";
        }

        tmp.start = start;
        tmp.end   = end;

        /* 消除广场（走廊贴着房间边会拼出 3x3 空块） */
        RemoveBig3Blocks(&tmp, start, end);

        /* 地形 */
        ScatterGrass(&tmp, rng, grassPct, start, end);
        ScatterLava(&tmp, rng, lavaPct, start, end);

        /* 质量门 */
        int score = 0;
        if (!PassQualityGate(&tmp, &score, style)) {
            free(tiles);
            continue;
        }

        /* 换成输出用的 Map：地形里保持纯地板，
           起终点标记在导出时按 map->start / map->end 写 -1 / -2。 */
        map->cols  = cols;
        map->rows  = rows;
        map->tiles = tiles;
        map->start = start;
        map->end   = end;

        MZ_LOG_INFO("[RandomMaze] %dx%d 风格=%s 尝试=%d 起点(%d,%d) 终点(%d,%d) "
                    "可走=%d 房间=%d 分岔=%d 环=%d 死胡同=%d 草地=%d 熔岩=%d",
                    cols, rows, g_lastStyleName, attempt + 1,
                    start.x, start.y, end.x, end.y,
                    RandomMaze_CountOpenCells(map),
                    RandomMaze_CountRooms(map),
                    RandomMaze_CountBranches(map),
                    RandomMaze_CountLoops(map),
                    RandomMaze_CountDeadEnds(map),
                    [&] { int c = 0; for (int i = 0; i < cols*rows; i++) if (map->tiles[i]==TILE_GRASS) c++; return c; }(),
                    [&] { int c = 0; for (int i = 0; i < cols*rows; i++) if (map->tiles[i]==TILE_LAVA)  c++; return c; }());
        return true;
    }

    MZ_LOG_ERR("[RandomMaze] 连续 %d 次都没通过质量门，放弃", MAX_ATTEMPT);
    return false;
}

bool RandomMaze_Generate(Map *map, int cols, int rows, unsigned seed,
                         int grassPct, int lavaPct, int loopPct)
{
    if (map == NULL) return false;
    if (seed == 0u) seed = (unsigned)time(NULL);

    /* ============================================================
     * ★ 第九轮：默认改成"奇偶格迷宫" ★
     *
     * 旧版按种子哈希在"房间+走廊"和"DFS 完美迷宫"之间随机选，
     * 但走查渲染图后发现两支都有硬伤：
     *   房间+走廊：L 形走廊从房间里穿过去 -> 走廊 2~4 格宽混杂，
     *              死胡同 10.4%、走廊主体只占 39%，
     *              玩家反馈"除了主路哪里都是断路"；
     *   DFS 完美迷宫：树形、没有环路，怪物往走廊一站玩家就卡死。
     *
     * 现在统一走奇偶格迷宫（见 cell_maze.cpp）：
     *   1 格宽走廊、100% 连通、死胡同 < 2%、岔路 28%、无长直廊。
     * "风格"的多样性改成由**骨架算法**（Kruskal/DFS/Prim）提供，
     * 由种子哈希决定 —— 每次按 G 出来的纹理都不一样，
     * 但每一张都是标准迷宫。
     * ============================================================ */
    return RandomMaze_GenerateStyle(map, cols, rows, seed,
                                    grassPct, lavaPct, loopPct, RM_STYLE_CELL);
}

/* ============================================================
 * 十一、导出（说明书 txt 格式）
 * ============================================================ */
bool RandomMaze_Export(const Map *map, const char *path)
{
    if (map == NULL || path == NULL || map->tiles == NULL) return false;

    FILE *fp = fopen(path, "w");
    if (fp == NULL) {
        MZ_LOG_ERR("[RandomMaze] 无法写入文件: %s", path);
        return false;
    }

    fprintf(fp, "%d %d\n", map->cols, map->rows);
    for (int y = 0; y < map->rows; y++) {
        for (int x = 0; x < map->cols; x++) {
            int v = (int)map->tiles[Idx(map, x, y)];
            /* ★ 起点/终点只在这一处写出去 —— 全文件有且仅有一个 -1 和一个 -2 ★ */
            if (x == map->start.x && y == map->start.y) v = (int)TILE_START;
            if (x == map->end.x   && y == map->end.y)   v = (int)TILE_END;
            fprintf(fp, "%d", v);
            if (x + 1 < map->cols) fprintf(fp, " ");
        }
        fprintf(fp, "\n");
    }
    fclose(fp);

    MZ_LOG_INFO("[RandomMaze] 已导出: %s（起点 -1 @(%d,%d)，终点 -2 @(%d,%d)）",
                path, map->start.x, map->start.y, map->end.x, map->end.y);
    return true;
}
