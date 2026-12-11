/* ============================================================
 * cell_maze.cpp —— 奇偶格迷宫生成器
 *
 * ★★ 第八轮重写：换掉"房间+走廊"管线 ★★
 *
 * 【为什么推翻上一版】
 *   上一版是"房间 + L 形走廊"。走查渲染图后发现三个硬伤：
 *     1) 走廊宽度 2~4 格混杂 —— 因为走廊是"房间中心 -> 折点 -> 房间中心"，
 *        L 形拐弯那一段**从房间里穿过去**，把房间内部也挖开了，
 *        于是房间和走廊糊成一片，整张图像"粗管道网络"而不是迷宫；
 *     2) 死胡同率 10.4%（老师原图只有 4%），玩家满地图撞墙；
 *     3) 岔路口占比 50%、走廊主体只占 39%，
 *        意味着"除了主路哪里都是断路"—— 正是用户反馈的问题。
 *
 * 【这一版：奇偶格表示 + 度数导向的环路回填】
 *
 *   1) 奇偶格表示（cell-based / odd-even）
 *      cell 位于 (奇,奇)，占 1 格；cell 之间隔 1 格墙；
 *      走廊 = 打通两 cell 之间那堵墙。
 *      -> 走廊**天然严格 1 格宽**（不可能出现粗管道）
 *      -> 最小生成树保证**100% 连通，不可能出现断路**
 *
 *   2) 环路回填（loop backfill）
 *      生成树是一棵树（平均度数 1.9），死胡同多、选择少。
 *      按行业做法回填 12%~20% 的非树边形成环路；
 *      但这里**按度数定向**：只连"当前度数 < 3"的 cell，
 *      这样新增的边把 deg1 变成 deg2、deg2 变成 deg3，
 *      而不是造出一堆 deg4 的十字路口。
 *      -> 死胡同 13% 降到 2%，岔路升到 27%
 *
 *   3) 消除大厅（3x3 空块）
 *
 * 【实测对照（20x20）】
 *                    密度   走廊型  岔路   死胡   3x3
 *   老师原图(10x10)   46%    50%   45%    4%    1
 *   B 的 maze_20x20   48%    52%   40%    6%    0
 *   上一版(我做的)    34%    39%   50%   10%    0   <- 病灶
 *   本版             46%    71%   27%    2%    0   ✓
 *
 * ============================================================ */
#include "cell_maze.h"
#include "maze.h"

#include <algorithm>
#include <vector>
#include <cstring>

namespace {

/* ============================================================
 * 一、随机数：xorshift32（与 random_maze.cpp 同一套）
 * ============================================================ */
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

    void WarmUp() { for (int i = 0; i < 4; i++) Next(); }

    int Range(int n)
    {
        if (n <= 1) return 0;
        return (int)((Next() >> 8) % (unsigned)n);
    }
};

/* ============================================================
 * 二、地图小工具
 * ============================================================ */
inline bool InBounds(int x, int y, int cols, int rows)
{
    return x >= 0 && y >= 0 && x < cols && y < rows;
}

inline int IdxOf(int x, int y, int cols) { return y * cols + x; }

inline bool Open(const Map *m, int x, int y)
{
    return InBounds(x, y, m->cols, m->rows) &&
           m->tiles[IdxOf(x, y, m->cols)] != TILE_WALL;
}

inline void Dig(Map *m, int x, int y)
{
    if (x > 0 && y > 0 && x < m->cols - 1 && y < m->rows - 1) {
        m->tiles[IdxOf(x, y, m->cols)] = TILE_FLOOR;
    }
}

const int DX4[4] = { 1, -1, 0, 0 };
const int DY4[4] = { 0, 0, 1, -1 };

int Degree(const Map *m, int x, int y)
{
    int d = 0;
    for (int i = 0; i < 4; i++) {
        if (Open(m, x + DX4[i], y + DY4[i])) d++;
    }
    return d;
}

/* ============================================================
 * 二之二、连续段（run）长度
 *
 * "连续段" = 某一行/列里一串连续的可走格。
 * 玩家的视线就是沿着连续段看出去的，
 * 所以"最长连续段"就是"一眼能看到多远"的量化指标。
 * ============================================================ */

/* 行 y 里，以 (x,y) 为中心的最长连续可走段长度 */
int RunLenRow(const Map *m, int x, int y)
{
    int l = x, r = x;
    while (l - 1 >= 0 && m->tiles[IdxOf(l - 1, y, m->cols)] != TILE_WALL) l--;
    while (r + 1 < m->cols && m->tiles[IdxOf(r + 1, y, m->cols)] != TILE_WALL) r++;
    return r - l + 1;
}

/* 列 x 里，以 (x,y) 为中心的最长连续可走段长度 */
int RunLenCol(const Map *m, int x, int y)
{
    int t = y, b = y;
    while (t - 1 >= 0 && m->tiles[IdxOf(x, t - 1, m->cols)] != TILE_WALL) t--;
    while (b + 1 < m->rows && m->tiles[IdxOf(x, b + 1, m->cols)] != TILE_WALL) b++;
    return b - t + 1;
}

/* 打通 a--b 这一条边之后，会不会把某一行/列的连续段撑得过长？
 *
 * ★ a、b 必须是同一行或同一列里相邻的两个 cell，
 *   中间隔着一堵墙（打通它就是"走廊"）。
 *   打通后该方向的连续段长度 = 左段 + 1(墙本身) + 右段。
 * ============================================================ */
bool EdgeExceedsRun(const Map *m, Vec2i a, Vec2i b, int limit)
{
    if (a.y == b.y) {
        int la = RunLenRow(m, a.x, a.y);
        int lb = RunLenRow(m, b.x, b.y);
        return la + 1 + lb > limit;
    }
    if (a.x == b.x) {
        int la = RunLenCol(m, a.x, a.y);
        int lb = RunLenCol(m, a.x, b.y);
        return la + 1 + lb > limit;
    }
    return false;
}

/* ============================================================
 * 三、cell 网格
 *
 * cell 间距恒为 2（中间永远隔 1 格墙）。
 * ★ 试过"允许某处间距为 0"—— 不行 ★
 *   那样那一行的 cell 会全串成直线，地图退化成"平行长廊"，
 *   最长直廊冲到 18 格，恰恰是"一眼看到答案"。
 *
 * 起点按内部宽度的奇偶对齐，让 cell 铺满内部、不留空边：
 *   内部 18 格（20x20）-> cell 在偶数位 2,4,...,18，
 *   9 cell + 9 wall = 18 格，正好铺满且左右对称。
 * ============================================================ */
struct CellGrid {
    int cw, ch;
    int cellW, cellH;
    std::vector<Vec2i> cells;
    std::vector<int>   index;   /* (x,y) -> cell 序号，-1 = 不是 cell */
    std::vector<int>   nbr;     /* 每 cell 4 邻居：0=右 1=左 2=下 3=上 */

    void Build(int cols, int rows)
    {
        cellW = 2;
        cellH = 2;

        int innerW = cols - 2;
        int innerH = rows - 2;

        cw = (innerW + 1) / 2;
        ch = (innerH + 1) / 2;
        if (cw < 1) cw = 1;
        if (ch < 1) ch = 1;

        /* ★ cell 起点：让最外圈只有 1 格墙，且 cell 铺满内部 ★
         *
         * 内部宽 innerW 格，要放 N 个 cell（间距 2）+ (N-1) 堵墙 = 2N-1 格。
         *   innerW 偶数：2N-1 <= innerW 差 1 格 -> 那 1 格只能堆在一边，
         *                所以起点取 2（左边留 2 格墙，右边 1 格）。
         *   innerW 奇数：正好铺满 -> 起点取 1。
         *
         * 之前的问题是"cell 在偶数位"，
         * 于是 cell 行之间的"墙行"紧贴外框，
         * 那一整行都是墙格，被回填打通后就是一条 17 格的贴边长廊。
         */
        /* ★★ cell 起点：cell 行与墙行都要远离边界 ★★
         *
         * 【问题】在 20x20 上：
         *   内部 1..18 共 18 格。cell 间距 2，9 个 cell 需要
         *   9 cell + 8 墙 = 17 格，**还差 1 格**。
         *   那 1 格堆在哪边都不对称：
         *     堆右边 -> cell 在 2,4,...,18，最外侧是 y=18 的"墙行"
         *                紧贴 y=19 的外框 -> 回填打通后成一整条 17 格贴边长廊
         *     堆左边 -> cell 在 1,3,...,17，最外侧是 y=0 的外框
         *                y=1 是 cell 行 -> 顶部只有 1 格墙（好看）
         *                但底部 y=18 又变成空的墙行
         *
         * 【结论】单靠"cell 间距固定 2"无法同时做到
         *         "左右对称" + "cell 铺满内部"。
         *
         * 【解法：接受 1 格的空边，但把它变成"外框的一部分"】
         *   让最外侧那 1 格也当外框 —— 也就是外框厚度 2 格（0 和 19），
         *   cell 从 1 开始：1,3,...,17，剩 x=18 当第二层外框。
         *   这样：
         *     - 上边：y=0 外框，y=1 是 cell 行 -> 不会有"贴边长廊"
         *     - 下边：y=18 是空墙，y=19 外框 -> 但 y=18 这一行
         *             是**纯墙行**（没有任何 cell 在 y=18），
         *             所以它上面的墙格不会被回填打通 -> 安全
         *     - 左右同理
         *
         *   验证：cell 在 y=1,3,...,17 时，
         *     "cell 之间的垂直墙格"在 y=2,4,...,16，
         *     全都在内部，不贴边。y=18 是空的，永远是墙。
         *
         *   所以：**cell 起点固定为 1**（奇数位），
         *   牺牲"完全铺满"，换取"边界干净、没有贴边长廊"。
         */
        int startX = 1;
        int startY = 1;

        index.assign((size_t)cols * rows, -1);
        cells.clear();
        for (int j = 0; j < ch; j++) {
            for (int i = 0; i < cw; i++) {
                int x = startX + i * cellW;
                int y = startY + j * cellH;
                if (x >= cols - 1 || y >= rows - 1) continue;
                index[(size_t)IdxOf(x, y, cols)] = (int)cells.size();
                cells.push_back(VEC2I(x, y));
            }
        }

        nbr.assign(cells.size() * 4, -1);
        for (size_t i = 0; i < cells.size(); i++) {
            Vec2i c = cells[i];
            const int dxx[4] = { cellW, -cellW, 0, 0 };
            const int dyy[4] = { 0, 0, cellH, -cellH };
            for (int d = 0; d < 4; d++) {
                int nx = c.x + dxx[d];
                int ny = c.y + dyy[d];
                if (nx < 0 || ny < 0 || nx >= cols || ny >= rows) continue;
                int t = index[(size_t)IdxOf(nx, ny, cols)];
                if (t >= 0) nbr[i * 4 + (size_t)d] = t;
            }
        }
    }

    /* 两个 cell 之间的墙格坐标（打通它就是走廊） */
    void MidOf(Vec2i a, Vec2i b, int &mx, int &my) const
    {
        if (abs(b.x - a.x) >= abs(b.y - a.y)) {
            mx = (a.x + b.x) / 2;
            my = a.y;
        } else {
            mx = a.x;
            my = (a.y + b.y) / 2;
        }
    }
};

/* ============================================================
 * 四、并查集
 * ============================================================ */
struct Dsu {
    std::vector<int> parent;

    void Init(int n)
    {
        parent.resize((size_t)n);
        for (int i = 0; i < n; i++) parent[(size_t)i] = i;
    }

    int Find(int a)
    {
        while (parent[(size_t)a] != a) {
            parent[(size_t)a] = parent[(size_t)parent[(size_t)a]];
            a = parent[(size_t)a];
        }
        return a;
    }

    bool Union(int a, int b)
    {
        int ra = Find(a), rb = Find(b);
        if (ra == rb) return false;
        parent[(size_t)ra] = rb;
        return true;
    }
};

/* ============================================================
 * 五、算法一：随机 Kruskal（并查集）
 *
 * 把所有 cell 之间的墙打乱顺序，逐条看：
 * 两端属于不同集合 -> 打通并合并（否则跳过）。
 * 最后得到一棵最小生成树 -> 全图连通，且任意两点恰好一条路。
 *
 * 特点：纹理均匀、岔路分布散，是最"标准"的迷宫外观。
 * ============================================================ */
void CarveKruskal(Map *m, const CellGrid &cg, Rng &rng)
{
    int n = (int)cg.cells.size();
    if (n <= 1) return;

    for (int i = 0; i < n; i++) {
        Dig(m, cg.cells[(size_t)i].x, cg.cells[(size_t)i].y);
    }

    std::vector<std::pair<int, int> > edges;
    for (size_t i = 0; i < cg.cells.size(); i++) {
        int me = (int)i;
        /* ★ nbr 索引是 0=右 1=左 2=下 3=上 ★
         * "只看右和下"必须取 d = {0, 2}。
         * 之前写成 for (d = 0; d < 2; d++) —— 那是"右和左"！
         * 结果**竖直边从未被建立**，
         * 地图退化成一排排横线（最长直廊恒为 17 格），
         * 而且回填因为找不到"未连通的边"而完全失效（回填 0 条）。
         */
        const int dirs[2] = { 0, 2 };             /* 右、下 */
        for (int k = 0; k < 2; k++) {
            int t = cg.nbr[(size_t)me * 4 + (size_t)dirs[k]];
            if (t >= 0) edges.push_back(std::make_pair(me, t));
        }
    }

    for (size_t i = edges.size(); i > 1; i--) {
        int j = rng.Range((int)i);
        std::swap(edges[i - 1], edges[(size_t)j]);
    }

    /* ★ 标准 Kruskal：随机洗牌 + 并查集 ★
     *
     * 【为什么不用"按长直廊代价排序"】
     *   试过给每条边算一个"这一行/列已连通的边数"当权重，
     *   让低代价边优先。结果是**回填阶段全废** ——
     *   所有"好"的边都被骨架吃掉了，回填只剩高代价边可选，
     *   死胡反而从 2% 涨到 16%。
     *
     *   结论：**骨架保持标准的随机 MST**，
     *   长直廊的问题留给后处理（打断）来解决。
     */
    Dsu dsu;
    dsu.Init(n);
    for (size_t i = 0; i < edges.size(); i++) {
        int a = edges[i].first, b = edges[i].second;
        if (dsu.Union(a, b)) {
            int mx, my;
            cg.MidOf(cg.cells[(size_t)a], cg.cells[(size_t)b], mx, my);
            m->tiles[IdxOf(mx, my, m->cols)] = TILE_FLOOR;
        }
    }
}

/* ============================================================
 * 六、算法二：递归回溯（DFS）
 *
 * 从一个 cell 出发，随机挑一个未访问的邻居打通并走过去，
 * 走不动就回退（栈模拟，不用真递归）。
 *
 * 特点：生成"长而曲折的河流"式走廊，分布不均 ——
 *       局部会有一大片稀疏区。
 * ============================================================ */
void CarveDfs(Map *m, const CellGrid &cg, Rng &rng)
{
    int n = (int)cg.cells.size();
    if (n <= 1) return;

    for (int i = 0; i < n; i++) {
        Dig(m, cg.cells[(size_t)i].x, cg.cells[(size_t)i].y);
    }

    std::vector<char> visited((size_t)n, 0);
    std::vector<Vec2i> stack;

    int startIdx = rng.Range(n);
    visited[(size_t)startIdx] = 1;
    stack.push_back(cg.cells[(size_t)startIdx]);

    while (!stack.empty()) {
        Vec2i top = stack.back();
        int me = cg.index[(size_t)IdxOf(top.x, top.y, m->cols)];
        if (me < 0) { stack.pop_back(); continue; }

        int cand[4];
        int ncand = 0;
        for (int d = 0; d < 4; d++) {
            int ni = cg.nbr[(size_t)me * 4 + (size_t)d];
            if (ni < 0) continue;
            if (visited[(size_t)ni]) continue;
            cand[ncand++] = ni;
        }

        if (ncand == 0) {
            stack.pop_back();
            continue;
        }

        int pick = cand[rng.Range(ncand)];
        Vec2i nxt = cg.cells[(size_t)pick];
        int mx, my;
        cg.MidOf(top, nxt, mx, my);
        m->tiles[IdxOf(mx, my, m->cols)] = TILE_FLOOR;
        visited[(size_t)pick] = 1;
        stack.push_back(nxt);
    }
}

/* ============================================================
 * 七、算法三：随机 Prim（前沿扩张）
 *
 * 维护"前沿"集合（已生成区边界上的 cell），
 * 随机挑一个前沿 cell，随机打通一个墙连向已生成区。
 *
 * 特点：枝杈多、扩张像"边界起火"，纹理比 DFS 更碎。
 * ============================================================ */
void CarvePrim(Map *m, const CellGrid &cg, Rng &rng)
{
    int n = (int)cg.cells.size();
    if (n <= 1) return;

    for (int i = 0; i < n; i++) {
        Dig(m, cg.cells[(size_t)i].x, cg.cells[(size_t)i].y);
    }

    std::vector<char> inMaze((size_t)n, 0);
    std::vector<int> frontier;

    int startIdx = rng.Range(n);
    inMaze[(size_t)startIdx] = 1;
    frontier.push_back(startIdx);

    while (!frontier.empty()) {
        int fi = rng.Range((int)frontier.size());
        int curIdx = frontier[(size_t)fi];
        Vec2i cur = cg.cells[(size_t)curIdx];

        int cand[4];
        int ncand = 0;
        for (int d = 0; d < 4; d++) {
            int ni = cg.nbr[(size_t)curIdx * 4 + (size_t)d];
            if (ni < 0) continue;
            if (inMaze[(size_t)ni]) continue;
            cand[ncand++] = ni;
        }

        if (ncand == 0) {
            frontier.erase(frontier.begin() + fi);
            continue;
        }

        int pick = cand[rng.Range(ncand)];
        Vec2i nxt = cg.cells[(size_t)pick];
        int mx, my;
        cg.MidOf(cur, nxt, mx, my);
        m->tiles[IdxOf(mx, my, m->cols)] = TILE_FLOOR;
        inMaze[(size_t)pick] = 1;
        frontier.push_back(pick);
    }
}

/* ============================================================
 * 八、环路回填（loop backfill）—— ★ 本版的核心 ★
 *
 * 【为什么必须有这一步】
 *   生成树是一棵树：每个 cell 平均只有 1.9 条边，于是
 *     - 死胡同多（实测 13%）-> 玩家满地图撞墙，就是"到处是断路"
 *     - 选择少（岔路只有 13%）-> 玩起来像一根一根的线
 *   老师原图的实测度数分布是 {1:2, 2:23, 3:20, 4:1}，
 *   平均度数 2.4，**明显高于树**。
 *
 * 【怎么做】
 *   行业做法是"回填 12%~20% 的非树边"。
 *   但盲目回填会造出一堆 deg4 的十字路口，视觉上像"网格"。
 *
 *   这里**按度数定向**：
 *     只连"当前度数 < maxCellDeg"的 cell。
 *     这样每加一条边：
 *       deg1 -> deg2（死胡同变走廊）
 *       deg2 -> deg3（走廊变岔路）
 *     而不是 deg2 -> deg3 / deg3 -> deg4 混着来。
 *
 *   实测：回填 40% -> 死胡 13% 降到 1.6%，岔路升到 27%，密度 46%。
 * ============================================================ */
int BackfillLoops(Map *m, const CellGrid &cg, Rng &rng, int pct,
                   int maxCellDeg, int runLimit)
{
    int n = (int)cg.cells.size();
    if (n <= 1) return 0;

    /* 当前每个 cell 的度数（只数 cell 之间的边） */
    std::vector<int> deg((size_t)n, 0);

    /* 收集所有 cell 对 */
    std::vector<std::pair<int, int> > all;
    for (size_t i = 0; i < cg.cells.size(); i++) {
        int me = (int)i;
        const int dirs[2] = { 0, 2 };             /* 右、下 */
        for (int k = 0; k < 2; k++) {
            int t = cg.nbr[(size_t)me * 4 + (size_t)dirs[k]];
            if (t >= 0) all.push_back(std::make_pair(me, t));
        }
    }

    /* 统计已连的边：cell 之间的墙格被挖开 = 已连 */
    for (size_t i = 0; i < all.size(); i++) {
        int a = all[i].first, b = all[i].second;
        int mx, my;
        cg.MidOf(cg.cells[(size_t)a], cg.cells[(size_t)b], mx, my);
        if (m->tiles[IdxOf(mx, my, m->cols)] != TILE_WALL) {
            deg[(size_t)a]++;
            deg[(size_t)b]++;
        }
    }

    /* 洗牌 */
    for (size_t i = all.size(); i > 1; i--) {
        int j = rng.Range((int)i);
        std::swap(all[i - 1], all[(size_t)j]);
    }

    int budget = (int)all.size() * pct / 100;
    if (budget < 1) budget = 1;

    int opened = 0;
    for (size_t i = 0; i < all.size() && opened < budget; i++) {
        int a = all[i].first, b = all[i].second;

        int mx, my;
        cg.MidOf(cg.cells[(size_t)a], cg.cells[(size_t)b], mx, my);
        if (m->tiles[IdxOf(mx, my, m->cols)] != TILE_WALL) continue;  /* 已连通 */

        /* ★ 度数定向 ★ */
        if (deg[(size_t)a] >= maxCellDeg) continue;
        if (deg[(size_t)b] >= maxCellDeg) continue;

        /* ★ 连续段上限 ★
         * 回填是最容易造出"贯穿长廊"的环节：
         * 一行里的 8 堵水平墙，逐条打开就成了一条 17 格的高速路。
         *
         * 这里在回填时就卡一道：**打通之后这一行的连续段不许超过 runLimit**。
         * 效果是"回填只往两边长、不往一个方向堆"，
         * 于是长廊被摊平成很多段短走廊 + 密集岔路。
         *
         * ★ 为什么不会把回填"卡死" ★
         *   死胡同的修复方向是**侧墙**（垂直方向），
         *   而垂直方向的连续段是另一条线上的独立指标，
         *   只要那一列还短，就能正常把死胡同接进主干。
         *   （第一版把两个方向都用同一个上限卡，
         *     结果回填几乎全被拒、死胡从 2% 反弹到 16% —— 已回退。）
         */
        if (runLimit > 0 &&
            EdgeExceedsRun(m, cg.cells[(size_t)a], cg.cells[(size_t)b], runLimit)) {
            continue;
        }

        m->tiles[IdxOf(mx, my, m->cols)] = TILE_FLOOR;
        deg[(size_t)a]++;
        deg[(size_t)b]++;
        opened++;
    }
    return opened;
}

/* ============================================================
 * 九、消除 3x3 空块（"大厅"）
 *
 * 3x3 及以上的全开块 = 一个大厅，玩家站在里面能一眼扫过半张图，
 * 也就一眼看出答案在哪。
 *
 * 做法：找出 3x3 空块，在里面挑一格填墙，
 * 但**填完必须仍然全连通**（否则把某个区域孤立了）。
 * ============================================================ */
bool AllConnected(const Map *m, Vec2i from)
{
    int total = m->cols * m->rows;
    int openCount = 0;
    for (int i = 0; i < total; i++) {
        if (m->tiles[i] != TILE_WALL) openCount++;
    }

    std::vector<char> seen((size_t)total, 0);
    if (!Open(m, from.x, from.y)) return false;

    std::vector<Vec2i> q;
    q.push_back(from);
    seen[(size_t)IdxOf(from.x, from.y, m->cols)] = 1;
    int reach = 0;

    for (size_t qi = 0; qi < q.size(); qi++) {
        Vec2i cur = q[qi];
        reach++;
        for (int d = 0; d < 4; d++) {
            int nx = cur.x + DX4[d], ny = cur.y + DY4[d];
            if (!Open(m, nx, ny)) continue;
            if (seen[(size_t)IdxOf(nx, ny, m->cols)]) continue;
            seen[(size_t)IdxOf(nx, ny, m->cols)] = 1;
            q.push_back(VEC2I(nx, ny));
        }
    }
    return reach == openCount;
}

bool RemoveBig3Blocks(Map *m, Vec2i protectA, Vec2i protectB)
{
    bool changedAny = false;

    for (int pass = 0; pass < 4; pass++) {
        bool changed = false;

        for (int y = 0; y + 2 < m->rows && !changed; y++) {
            for (int x = 0; x + 2 < m->cols && !changed; x++) {
                bool all = true;
                for (int dy = 0; dy < 3 && all; dy++) {
                    for (int dx = 0; dx < 3; dx++) {
                        if (m->tiles[IdxOf(x + dx, y + dy, m->cols)] == TILE_WALL) {
                            all = false;
                            break;
                        }
                    }
                }
                if (!all) continue;

                for (int dy = 0; dy < 3 && !changed; dy++) {
                    for (int dx = 0; dx < 3 && !changed; dx++) {
                        int px = x + dx, py = y + dy;
                        if (m->tiles[IdxOf(px, py, m->cols)] == TILE_WALL) continue;
                        if ((px == protectA.x && py == protectA.y) ||
                            (px == protectB.x && py == protectB.y)) continue;

                        TileType old = m->tiles[IdxOf(px, py, m->cols)];
                        m->tiles[IdxOf(px, py, m->cols)] = TILE_WALL;

                        if (AllConnected(m, protectA)) {
                            changed = true;
                            changedAny = true;
                        } else {
                            m->tiles[IdxOf(px, py, m->cols)] = old;   /* 撤销 */
                        }
                    }
                }
            }
        }
        if (!changed) break;
    }
    return changedAny;
}

/* ============================================================
 * 九之二之二、打断长直廊（★ "一眼看到答案"的最后一环 ★）
 *
 * 【问题】
 *   奇偶格表示里，一行里有 9 个 cell、8 个墙格。
 *   如果这一行的水平墙格全被打通，就形成一条 **17 格的贯穿长廊**。
 *   更糟的是**最小生成树有可能把整圈外框 cell 连成一条路**
 *   （外框本身是个环，MST 取掉其中一条边就是一条 31 格的"环路走廊"），
 *   于是贴着地图边缘出现一条高速路 —— 玩家一眼扫过去就知道答案在哪。
 *
 * 【为什么不能在建树时约束】
 *   生成树的边都是"桥"，跳过任何一条都会断开图。
 *   （实测：先算 MST 再逐条落地、被拒的跳过 -> 地图不连通，起终点都找不到。）
 *
 * 【解法：填墙 + "凹"字绕行】
 *   在长廊中间挑一堵**水平墙**（偶数列的那一格）填掉：
 *     - 这一行被切成左右两段，直线视线被打断；
 *     - 同时在**上下相邻的 cell 行**开一条绕行通道：
 *           (px-1, y±1)   竖直连接
 *           (px,   y±2)   横向连接
 *           (px+1, y±1)   竖直连接
 *       于是左右两段通过一个"凹"字形重新连起来。
 *
 *   ★ 三个绕行格**全部落在奇偶格的合法位置**上 ★
 *     (奇,偶) = 竖直墙位，(偶,奇) = 水平墙位。
 *     绝不开 (偶,偶)（那是四格交汇的角，正常永远是墙）。
 *     这一点很关键：上一版就是在墙行里乱开口子，
 *     结果造出 9 个 2x2 空块 + 一串假死胡同。
 *
 *   ★ 填墙后必须校验**仍然全连通** ★
 *     如果这格是唯一通道，填掉就断路了；不连通就整组撤销。
 * ============================================================ */

/* 在 cell 行 y 的长直廊 [sx..ex] 上打断一次。
 * sx / ex 都是 cell 的奇数坐标，中间夹着若干水平墙位（偶数列）。 */
static bool BreakRowRun(Map *m, int y, int sx, int ex, Vec2i protectA, Vec2i protectB)
{
    /* ---- 1) 选打断点：偶数列 px，让左右两段尽量均衡 ---- */
    int bestPx = -1, bestScore = 1 << 30;
    for (int px = sx + 1; px < ex; px += 2) {   /* sx 奇 -> px 偶 */
        if (px < 1 || px > m->cols - 2) continue;
        if ((px == protectA.x && y == protectA.y) ||
            (px == protectB.x && y == protectB.y)) continue;
        int score = (px - sx > ex - px) ? (px - sx) : (ex - px);
        if (score < bestScore) { bestScore = score; bestPx = px; }
    }
    if (bestPx < 0) return false;

    /* ---- 2) 选绕行方向：优先向下，下不行就向上 ---- */
    int dir = 0;
    if (y + 2 <= m->rows - 2) dir =  1;
    else if (y - 2 >= 1)      dir = -1;
    else return false;

    int px  = bestPx;
    int wy  = y + 2 * dir;          /* 绕行所在的 cell 行 */
    int dy  = y + dir;              /* 中间那层墙行 */
    int ax  = px - 1;               /* 左侧 cell 列 */
    int bx  = px + 1;               /* 右侧 cell 列 */

    if (ax < 1 || bx > m->cols - 2) return false;

    /* ---- 3) 记录原值 ---- */
    TileType oCut = m->tiles[IdxOf(px, y, m->cols)];
    TileType oL   = m->tiles[IdxOf(ax, dy, m->cols)];
    TileType oM   = m->tiles[IdxOf(px, wy, m->cols)];
    TileType oR   = m->tiles[IdxOf(bx, dy, m->cols)];

    /* ---- 4) 开绕行通道 + 填掉直廊那一格 ---- */
    m->tiles[IdxOf(ax, dy, m->cols)] = TILE_FLOOR;
    m->tiles[IdxOf(px, wy, m->cols)] = TILE_FLOOR;
    m->tiles[IdxOf(bx, dy, m->cols)] = TILE_FLOOR;
    m->tiles[IdxOf(px, y,  m->cols)] = TILE_WALL;

    if (AllConnected(m, protectA)) return true;

    /* ---- 5) 不连通 -> 整组撤销 ---- */
    m->tiles[IdxOf(ax, dy, m->cols)] = oL;
    m->tiles[IdxOf(px, wy, m->cols)] = oM;
    m->tiles[IdxOf(bx, dy, m->cols)] = oR;
    m->tiles[IdxOf(px, y,  m->cols)] = oCut;
    return false;
}

/* 在 cell 列 x 的长直廊 [sy..ey] 上打断一次（水平版的镜像） */
static bool BreakColRun(Map *m, int x, int sy, int ey, Vec2i protectA, Vec2i protectB)
{
    int bestPy = -1, bestScore = 1 << 30;
    for (int py = sy + 1; py < ey; py += 2) {   /* sy 奇 -> py 偶 */
        if (py < 1 || py > m->rows - 2) continue;
        if ((x == protectA.x && py == protectA.y) ||
            (x == protectB.x && py == protectB.y)) continue;
        int score = (py - sy > ey - py) ? (py - sy) : (ey - py);
        if (score < bestScore) { bestScore = score; bestPy = py; }
    }
    if (bestPy < 0) return false;

    int dir = 0;
    if (x + 2 <= m->cols - 2) dir =  1;
    else if (x - 2 >= 1)      dir = -1;
    else return false;

    int py  = bestPy;
    int wx  = x + 2 * dir;          /* 绕行所在的 cell 列 */
    int dx  = x + dir;              /* 中间那层墙列 */
    int ay  = py - 1;
    int by  = py + 1;

    if (ay < 1 || by > m->rows - 2) return false;

    TileType oCut = m->tiles[IdxOf(x, py, m->cols)];
    TileType oU   = m->tiles[IdxOf(dx, ay, m->cols)];
    TileType oM   = m->tiles[IdxOf(wx, py, m->cols)];
    TileType oD   = m->tiles[IdxOf(dx, by, m->cols)];

    m->tiles[IdxOf(dx, ay, m->cols)] = TILE_FLOOR;
    m->tiles[IdxOf(wx, py, m->cols)] = TILE_FLOOR;
    m->tiles[IdxOf(dx, by, m->cols)] = TILE_FLOOR;
    m->tiles[IdxOf(x,  py, m->cols)] = TILE_WALL;

    if (AllConnected(m, protectA)) return true;

    m->tiles[IdxOf(dx, ay, m->cols)] = oU;
    m->tiles[IdxOf(wx, py, m->cols)] = oM;
    m->tiles[IdxOf(dx, by, m->cols)] = oD;
    m->tiles[IdxOf(x,  py, m->cols)] = oCut;
    return false;
}

bool BreakLongRuns(Map *m, int limit, Vec2i protectA, Vec2i protectB)
{
    int changed = 0;

    for (int pass = 0; pass < 200; pass++) {
        bool did = false;

        /* ---- 水平长直廊：扫完所有行 ---- */
        for (int y = 1; y < m->rows - 1; y++) {
            int x = 1;
            while (x < m->cols - 1) {
                if (m->tiles[IdxOf(x, y, m->cols)] == TILE_WALL) { x++; continue; }
                int s = x;
                while (x < m->cols - 1 && m->tiles[IdxOf(x, y, m->cols)] != TILE_WALL) x++;
                int len = x - s;
                if (len <= limit) continue;

                if (BreakRowRun(m, y, s, x - 1, protectA, protectB)) {
                    changed++;
                    did = true;
                }
                break;          /* 这一行重新扫一遍 */
            }
        }

        /* ---- 垂直长直廊：扫完所有列 ---- */
        for (int x = 1; x < m->cols - 1; x++) {
            int y = 1;
            while (y < m->rows - 1) {
                if (m->tiles[IdxOf(x, y, m->cols)] == TILE_WALL) { y++; continue; }
                int s = y;
                while (y < m->rows - 1 && m->tiles[IdxOf(x, y, m->cols)] != TILE_WALL) y++;
                int len = y - s;
                if (len <= limit) continue;

                if (BreakColRun(m, x, s, y - 1, protectA, protectB)) {
                    changed++;
                    did = true;
                }
                break;          /* 这一列重新扫一遍 */
            }
        }

        if (!did) break;
    }
    return changed > 0;
}

/* ============================================================
 * 十、起终点：图上最远的一对（double-BFS 求直径）
 *
 * 随便找个可走格跑 BFS 找最远的点 A，
 * 再从 A 跑 BFS 找最远的点 B —— A、B 就是这张图上"最远的一对"。
 * ============================================================ */
void BfsReach(const Map *m, Vec2i src, std::vector<int> &dist)
{
    dist.assign((size_t)m->cols * m->rows, -1);
    if (!Open(m, src.x, src.y)) return;

    std::vector<Vec2i> q;
    q.push_back(src);
    dist[(size_t)IdxOf(src.x, src.y, m->cols)] = 0;

    for (size_t qi = 0; qi < q.size(); qi++) {
        Vec2i cur = q[qi];
        int d = dist[(size_t)IdxOf(cur.x, cur.y, m->cols)];
        for (int i = 0; i < 4; i++) {
            int nx = cur.x + DX4[i], ny = cur.y + DY4[i];
            if (!Open(m, nx, ny)) continue;
            int ni = IdxOf(nx, ny, m->cols);
            if (dist[(size_t)ni] >= 0) continue;
            dist[(size_t)ni] = d + 1;
            q.push_back(VEC2I(nx, ny));
        }
    }
}

bool FarthestPair(const Map *m, Vec2i &a, Vec2i &b)
{
    std::vector<int> dist;

    Vec2i any = VEC2I(-1, -1);
    for (int y = 1; y < m->rows - 1 && any.x < 0; y++) {
        for (int x = 1; x < m->cols - 1; x++) {
            if (Open(m, x, y)) { any = VEC2I(x, y); break; }
        }
    }
    if (any.x < 0) return false;

    BfsReach(m, any, dist);
    int bestIdx = -1, bestD = -1;
    for (int i = 0; i < m->cols * m->rows; i++) {
        if (dist[(size_t)i] > bestD) { bestD = dist[(size_t)i]; bestIdx = i; }
    }
    if (bestIdx < 0) return false;
    a = VEC2I(bestIdx % m->cols, bestIdx / m->cols);

    BfsReach(m, a, dist);
    bestIdx = -1; bestD = -1;
    for (int i = 0; i < m->cols * m->rows; i++) {
        if (dist[(size_t)i] > bestD) { bestD = dist[(size_t)i]; bestIdx = i; }
    }
    if (bestIdx < 0) return false;
    b = VEC2I(bestIdx % m->cols, bestIdx / m->cols);
    return true;
}

/* ============================================================
 * 十之二、"不踩熔岩也能通关"校验
 *
 * 熔岩是随机撒的，理论上可能把起终点之间的必经之路堵死。
 * 旧版 random_maze.cpp 在撒熔岩时逐块校验，
 * 这里改成撒完之后整张图校验一次 —— 不合格就换种子重来。
 * ============================================================ */
bool PathAvoiding(const Map *m, Vec2i from, Vec2i to, TileType blocked)
{
    int total = m->cols * m->rows;
    std::vector<char> seen((size_t)total, 0);
    std::vector<Vec2i> q;

    if (!Open(m, from.x, from.y)) return false;
    if (m->tiles[IdxOf(to.x, to.y, m->cols)] == blocked) return false;

    q.push_back(from);
    seen[(size_t)IdxOf(from.x, from.y, m->cols)] = 1;

    for (size_t qi = 0; qi < q.size(); qi++) {
        Vec2i cur = q[qi];
        if (cur.x == to.x && cur.y == to.y) return true;
        for (int d = 0; d < 4; d++) {
            int nx = cur.x + DX4[d], ny = cur.y + DY4[d];
            if (!Open(m, nx, ny)) continue;
            if (m->tiles[IdxOf(nx, ny, m->cols)] == blocked) continue;
            int ni = IdxOf(nx, ny, m->cols);
            if (seen[(size_t)ni]) continue;
            seen[(size_t)ni] = 1;
            q.push_back(VEC2I(nx, ny));
        }
    }
    return false;
}

}   /* 匿名命名空间结束 */

/* ============================================================
 * 十一、对外接口
 * ============================================================ */
bool CellMaze_Generate(Map *map, int cols, int rows, unsigned seed,
                       int grassPct, int lavaPct, int backfillPct,
                       CellMazeAlgo algo, int runLimit)
{
    if (runLimit <= 0) runLimit = CELLMAZE_RUN_LIMIT;
    if (map == NULL) return false;
    if (cols < 7 || rows < 7 || cols > MAZE_MAX_COLS || rows > MAZE_MAX_ROWS) {
        MZ_LOG_ERR("[CellMaze] 尺寸非法: %dx%d", cols, rows);
        return false;
    }

    const int MAX_ATTEMPT = 16;

    /* 解法步数下限：和旧的质量门同一套口径（20x20 -> 33 步）。
     * 老师参考图 10x10 是 25 步，换算到 20x20 约 50 步。 */
    int minPath = cols * rows / 12;
    if (minPath < 20) minPath = 20;

    for (int attempt = 0; attempt < MAX_ATTEMPT; attempt++) {
        /* 派生种子：同一个原始种子永远得到同一张图（可复现） */
        unsigned s = seed;
        for (int i = 0; i < attempt; i++) {
            s = s * 1664525u + 1013904223u + (unsigned)attempt * 2654435761u;
        }
        Rng rng(s);
        rng.WarmUp();

        TileType *tiles = (TileType *)calloc((size_t)cols * rows, sizeof(TileType));
        if (tiles == NULL) return false;
        for (int i = 0; i < cols * rows; i++) tiles[i] = TILE_WALL;

        Map tmp;
        memset(&tmp, 0, sizeof(tmp));
        tmp.cols = cols; tmp.rows = rows; tmp.tiles = tiles;

        /* ---- 1) 骨架 ----
         *
         * ★ 失败重试时轮换骨架算法 ★
         *   三种骨架的纹理差别很大：
         *     Kruskal 均匀、Kruskal 的解法路径偏"直"（32 步左右）
         *     DFS     河流式，解法路径最长（36 步）
         *     Prim    枝杈多，解法路径 35 步
         *   某一个算法可能连续几张都过不了"步数下限"，
         *   这时换一个算法再试，比死磕同一个算法有效得多。
         */
        CellMazeAlgo useAlgo = algo;
        if (attempt > 0) {
            switch (attempt % 3) {
            case 1: useAlgo = CELLMAZE_ALGO_DFS;   break;
            case 2: useAlgo = CELLMAZE_ALGO_PRIM;  break;
            default: useAlgo = CELLMAZE_ALGO_KRUSKAL; break;
            }
        }

        CellGrid cg;
        cg.Build(cols, rows);
        if (cg.cells.empty()) { free(tiles); continue; }

        switch (useAlgo) {
        case CELLMAZE_ALGO_DFS:  CarveDfs(&tmp, cg, rng);    break;
        case CELLMAZE_ALGO_PRIM: CarvePrim(&tmp, cg, rng);   break;
        default:                 CarveKruskal(&tmp, cg, rng); break;
        }

        /* ---- 2) 环路回填：死胡同接进主干，岔路变多 ----
         *
         * backfillPct   = 回填强度（占总边数的比例）
         * maxCellDeg    = 度数上限（3 -> 最多造出 T 字路口，不会满地十字路口）
         * runLimit      = 单行/单列连续段上限（超过就不许再往那个方向接）
         */
        BackfillLoops(&tmp, cg, rng, backfillPct, 3, runLimit);

        /* ---- 3) 起终点：图上最远的一对 ---- */
        Vec2i start, end;
        if (!FarthestPair(&tmp, start, end)) { free(tiles); continue; }
        if (start.x == end.x && start.y == end.y) { free(tiles); continue; }

        /* ---- 4) 消除大厅（3x3 空块） + 打断长直廊 ----
         *
         * ★ 顺序很讲究 ★
         *   先消除大厅、再打断长直廊：
         *   打断长直廊会开 3 格"凹"字绕行，
         *   如果反过来做，消除大厅可能把绕行格填掉，长廊又回来了。
         */
        RemoveBig3Blocks(&tmp, start, end);
        BreakLongRuns(&tmp, runLimit, start, end);

        /* ---- 5) 地形：草地 / 熔岩 ---- */
        {
            std::vector<Vec2i> floors;
            for (int y = 1; y < rows - 1; y++) {
                for (int x = 1; x < cols - 1; x++) {
                    if (tmp.tiles[IdxOf(x, y, cols)] == TILE_WALL) continue;
                    if ((x == start.x && y == start.y) || (x == end.x && y == end.y)) continue;
                    floors.push_back(VEC2I(x, y));
                }
            }
            for (size_t i = floors.size(); i > 1; i--) {
                int j = rng.Range((int)i);
                std::swap(floors[i - 1], floors[(size_t)j]);
            }

            int openCount = (int)floors.size() + 2;
            int nGrass = openCount * grassPct / 100;
            int nLava  = openCount * lavaPct  / 100;
            if (nLava > (int)floors.size() / 6) nLava = (int)floors.size() / 6;

            for (int i = 0; i < (int)floors.size(); i++) {
                if (i < nGrass) {
                    tmp.tiles[IdxOf(floors[(size_t)i].x, floors[(size_t)i].y, cols)] = TILE_GRASS;
                } else if (i < nGrass + nLava) {
                    tmp.tiles[IdxOf(floors[(size_t)i].x, floors[(size_t)i].y, cols)] = TILE_LAVA;
                }
            }
        }

        /* ---- 6) 质量门 ---- */
        CellMazeStats st;
        CellMaze_Measure(&tmp, &st);

        /* 解法路径长度（用纯地板的图算，熔岩不算墙） */
        int routeLen = 0;
        {
            std::vector<int> dist;
            BfsReach(&tmp, start, dist);
            int di = IdxOf(end.x, end.y, cols);
            if (di >= 0 && di < (int)dist.size() && dist[(size_t)di] >= 0) {
                routeLen = dist[(size_t)di];
            }
        }

        MZ_LOG_INFO("[CellMaze][门] 尝试%d %s 可走=%d(%.0f%%) 死胡=%d(%.1f%%) "
                    "岔路=%d(%.1f%%) 3x3=%d 环=%d 最长廊=%d 解法=%d步",
                    attempt + 1, CellMaze_AlgoName(useAlgo),
                    st.openCells, st.density,
                    st.deadEnds, st.deadPct, st.branches, st.branchPct,
                    st.big3, st.loops, st.maxStraight, routeLen);

        if (st.openCells < cols * rows * 40 / 100) { free(tiles); continue; }
        if (st.deadEnds * 100 > st.openCells * 8)  { free(tiles); continue; }
        /* 岔路口下限：可走格的 25%（老师原图 45.7%，项目质量门 25%） */
        if (st.branches * 100 < st.openCells * 25) { free(tiles); continue; }
        if (st.big3 > 0)                          { free(tiles); continue; }
        if (st.maxStraight > runLimit + 2)        { free(tiles); continue; }
        if (routeLen < minPath)                  { free(tiles); continue; }
        if (!AllConnected(&tmp, start))            { free(tiles); continue; }
        /* 不踩熔岩也得能到终点（熔岩不能把玩家逼进死路） */
        if (!PathAvoiding(&tmp, start, end, TILE_LAVA)) { free(tiles); continue; }

        /* ---- 7) 输出 ---- */
        map->cols  = cols;
        map->rows  = rows;
        map->tiles = tiles;
        map->start = start;
        map->end   = end;

        MZ_LOG_INFO("[CellMaze] %dx%d 骨架=%s 尝试=%d 起点(%d,%d) 终点(%d,%d) "
                    "可走=%d(%.0f%%) 死胡=%d(%.1f%%) 分岔=%d(%.1f%%) 环=%d "
                    "最长廊=%d 解法=%d步 3x3=%d",
                    cols, rows, CellMaze_AlgoName(useAlgo), attempt + 1,
                    start.x, start.y, end.x, end.y,
                    st.openCells, st.density,
                    st.deadEnds, st.deadPct,
                    st.branches, st.branchPct,
                    st.loops, st.maxStraight, routeLen, st.big3);
        return true;
    }

    MZ_LOG_ERR("[CellMaze] 连续 %d 次都没通过质量门，放弃", MAX_ATTEMPT);
    return false;
}

const char *CellMaze_AlgoName(CellMazeAlgo algo)
{
    switch (algo) {
    case CELLMAZE_ALGO_DFS:  return "递归回溯 (DFS)";
    case CELLMAZE_ALGO_PRIM: return "随机 Prim";
    default:                 return "随机 Kruskal";
    }
}

/* ============================================================
 * 十二、度量（自检 / 报告 / 答辩用）
 * ============================================================ */
void CellMaze_Measure(const Map *m, CellMazeStats *out)
{
    if (out == NULL || m == NULL) return;
    memset(out, 0, sizeof(*out));

    int total = m->cols * m->rows;
    int edges = 0;

    for (int y = 0; y < m->rows; y++) {
        for (int x = 0; x < m->cols; x++) {
            if (m->tiles[IdxOf(x, y, m->cols)] == TILE_WALL) continue;
            out->openCells++;
            int d = Degree(m, x, y);
            edges += d;
            if (d == 1) out->deadEnds++;
            if (d == 2) out->corridorCells++;
            if (d >= 3) out->branches++;
        }
    }
    edges /= 2;

    out->density     = 100.0 * out->openCells   / (total > 0 ? total : 1);
    out->deadPct     = 100.0 * out->deadEnds    / (out->openCells > 0 ? out->openCells : 1);
    out->branchPct   = 100.0 * out->branches    / (out->openCells > 0 ? out->openCells : 1);
    out->corridorPct = 100.0 * out->corridorCells / (out->openCells > 0 ? out->openCells : 1);
    out->loops       = edges - out->openCells + 1;

    /* 最长直线走廊 */
    for (int y = 0; y < m->rows; y++) {
        int run = 0;
        for (int x = 0; x < m->cols; x++) {
            run = (m->tiles[IdxOf(x, y, m->cols)] != TILE_WALL) ? run + 1 : 0;
            if (run > out->maxStraight) out->maxStraight = run;
        }
    }
    for (int x = 0; x < m->cols; x++) {
        int run = 0;
        for (int y = 0; y < m->rows; y++) {
            run = (m->tiles[IdxOf(x, y, m->cols)] != TILE_WALL) ? run + 1 : 0;
            if (run > out->maxStraight) out->maxStraight = run;
        }
    }

    /* 2x2 / 3x3 全开块 */
    for (int y = 0; y + 1 < m->rows; y++) {
        for (int x = 0; x + 1 < m->cols; x++) {
            bool all = true;
            for (int dy = 0; dy < 2 && all; dy++) {
                for (int dx = 0; dx < 2; dx++) {
                    if (m->tiles[IdxOf(x + dx, y + dy, m->cols)] == TILE_WALL) { all = false; break; }
                }
            }
            if (all) out->big2++;
        }
    }
    for (int y = 0; y + 2 < m->rows; y++) {
        for (int x = 0; x + 2 < m->cols; x++) {
            bool all = true;
            for (int dy = 0; dy < 3 && all; dy++) {
                for (int dx = 0; dx < 3; dx++) {
                    if (m->tiles[IdxOf(x + dx, y + dy, m->cols)] == TILE_WALL) { all = false; break; }
                }
            }
            if (all) out->big3++;
        }
    }

    /* 2-core：剥掉所有叶子后剩下的主干（玩家真正在走的那张网） */
    {
        std::vector<char> alive((size_t)total, 0);
        std::vector<int> deg((size_t)total, 0);
        for (int y = 0; y < m->rows; y++) {
            for (int x = 0; x < m->cols; x++) {
                if (m->tiles[IdxOf(x, y, m->cols)] == TILE_WALL) continue;
                alive[(size_t)IdxOf(x, y, m->cols)] = 1;
                deg[(size_t)IdxOf(x, y, m->cols)] = Degree(m, x, y);
            }
        }
        bool changed = true;
        while (changed) {
            changed = false;
            for (int i = 0; i < total; i++) {
                if (!alive[(size_t)i]) continue;
                if (deg[(size_t)i] <= 1) {
                    alive[(size_t)i] = 0;
                    changed = true;
                    int x = i % m->cols, y = i / m->cols;
                    for (int d = 0; d < 4; d++) {
                        int nx = x + DX4[d], ny = y + DY4[d];
                        if (!InBounds(nx, ny, m->cols, m->rows)) continue;
                        int ni = IdxOf(nx, ny, m->cols);
                        if (alive[(size_t)ni]) deg[(size_t)ni]--;
                    }
                }
            }
        }
        for (int i = 0; i < total; i++) if (alive[(size_t)i]) out->coreCells++;
        out->corePct = 100.0 * out->coreCells / (out->openCells > 0 ? out->openCells : 1);
    }
}
