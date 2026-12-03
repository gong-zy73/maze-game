"""
tools/gen_maze.py —— 迷宫地图生成器（成员A 编写，用于骨架自测）

★ 编码规则严格依据老师下发的 资源文件/maze0.txt ★
    -1 = 起点     0 = 地板     1 = 墙
     2 = 草地     3 = 熔岩    -2 = 终点

用法：
    python tools/gen_maze.py [宽] [高] [种子] [输出文件]
输出：
    assets/maze_20x20.txt   （默认）

说明：成员B 的正式实现应当用 C 语言写（Map_GenerateRandom），
      本脚本只是给 A 一个可用的样例地图做联调自测。
      脚本本身做了连通性校验，保证生成的地图一定可通关。
"""
import random
import sys
from collections import deque


# ---- 老师编码 ----
TILE_START = -1
TILE_FLOOR = 0
TILE_WALL = 1
TILE_GRASS = 2
TILE_LAVA = 3
TILE_END = -2


def generate(w, h, seed):
    """递归分割法生成完美迷宫（任意两点连通且只有一条通路）"""
    rnd = random.Random(seed)
    g = [[TILE_FLOOR] * w for _ in range(h)]

    # 外框墙
    for x in range(w):
        g[0][x] = g[h - 1][x] = TILE_WALL
    for y in range(h):
        g[y][0] = g[y][w - 1] = TILE_WALL

    def divide(x, y, cw, ch):
        if cw < 3 or ch < 3:
            return
        if cw < ch:
            wx = rnd.randint(x + 1, x + cw - 2)
            hole = rnd.randint(y, y + ch - 1)
            for i in range(y, y + ch):
                g[i][wx] = TILE_WALL
            g[hole][wx] = TILE_FLOOR
            divide(x, y, wx - x, ch)
            divide(wx + 1, y, x + cw - wx - 1, ch)
        else:
            wy = rnd.randint(y + 1, y + ch - 2)
            hole = rnd.randint(x, x + cw - 1)
            for i in range(x, x + cw):
                g[wy][i] = TILE_WALL
            g[wy][hole] = TILE_FLOOR
            divide(x, y, cw, wy - y)
            divide(x, wy + 1, cw, y + ch - wy - 1)

    divide(0, 0, w, h)
    return g


def reachable(g, sx, sy):
    """从起点做 BFS，返回所有可达格集合"""
    h, w = len(g), len(g[0])
    seen = {(sx, sy)}
    q = deque([(sx, sy)])
    while q:
        x, y = q.popleft()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h and g[ny][nx] != TILE_WALL and (nx, ny) not in seen:
                seen.add((nx, ny))
                q.append((nx, ny))
    return seen


def main():
    w = int(sys.argv[1]) if len(sys.argv) > 1 else 20
    h = int(sys.argv[2]) if len(sys.argv) > 2 else 20
    seed = int(sys.argv[3]) if len(sys.argv) > 3 else 2024
    out = sys.argv[4] if len(sys.argv) > 4 else 'assets/maze_20x20.txt'

    g = generate(w, h, seed)
    START, END = (1, 1), (w - 2, h - 2)

    # 终点必须可达，否则换个种子重来
    for attempt in range(300):
        if END in reachable(g, *START):
            break
        g = generate(w, h, seed + attempt + 1)

    reach = reachable(g, *START)
    assert END in reach, "终点不可达！"

    # 放置草地与熔岩，且不破坏连通性
    rnd = random.Random(seed)
    open_cells = [(x, y) for y in range(1, h - 1) for x in range(1, w - 1)
                  if g[y][x] == TILE_FLOOR and (x, y) not in (START, END)]
    rnd.shuffle(open_cells)

    placed = 0
    for (x, y) in open_cells:
        if placed >= int(len(open_cells) * 0.20):
            break
        old = g[y][x]
        g[y][x] = TILE_GRASS if placed % 4 != 3 else TILE_LAVA
        if END in reachable(g, *START):
            placed += 1
        else:
            g[y][x] = old

    # 标记起点终点（用老师的 -1 / -2 编码）
    g[START[1]][START[0]] = TILE_START
    g[END[1]][END[0]] = TILE_END

    # 写文件：第 1 行 cols rows，之后每行 cols 个数字
    lines = [f"{w} {h}"]
    lines += [" ".join(str(v) for v in row) for row in g]
    with open(out, 'w', encoding='utf-8') as f:
        f.write("\n".join(lines) + "\n")

    # 预览
    sym = {TILE_WALL: '#', TILE_FLOOR: '.', TILE_GRASS: ',',
           TILE_LAVA: '~', TILE_START: 'S', TILE_END: 'E'}
    print("\n".join("".join(sym[v] for v in row) for row in g))
    print(f"\n{w}x{h}  草地 {sum(r.count(TILE_GRASS) for r in g)} 格 / "
          f"熔岩 {sum(r.count(TILE_LAVA) for r in g)} 格")
    print(f"连通性校验通过，终点可达 -> {out}")


if __name__ == '__main__':
    main()
