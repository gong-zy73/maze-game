# 迷宫游戏 Maze Game

基于 **raylib** 的 C 语言 2D 迷宫游戏 —— 软件工程课程实验小组项目

> 采用**接口先行（Interface-First）**的协作架构：
> 组长先冻结全部模块的接口契约，四名成员再并行实现各自模块。

---

## 快速开始

工程在 `C:/Users/19949/WorkBuddy/2026-12-11-10-58-32/maze-game-D`。

**★ 全工程已迁到 C++（g++ / gnu++17），并自带 raylib 静态库，不用装 MSYS2 也能编译。**

```bat
build.bat                      :: 编译 -> bin\maze_game.exe
bin\maze_game.exe              :: 默认加载 assets\maze_20x20.txt（所有地图统一 20x20）
run_tests.bat                  :: 跑三套离线测试（成员D 28 项 + 成员A 45 项 + 成员C 14 项）
```

也可以用脚本：

```bash
./tools/build.sh                    # 编译
./tools/run_selftest.sh             # 成员D 的 28 项离线断言
./tools/run_screenshot.sh           # 离屏截图 -> build_test/*.png
./bin/gen_map.exe 20 20 42 out.txt  # 生成一张 20x20 随机地图并导出成说明书格式 txt
```

**首次使用请先阅读 → [docs/D模块交付说明.md](docs/D模块交付说明.md)**
（含逐文件改动说明、两个终点 bug 的根因分析、地图生成的做法与数据）

---

## 资源规范

本项目**全部使用老师下发的原始资源**（`资源文件.zip`），未做二次加工。

**地块编码**（`.txt` 地图文件，依据老师 `maze0.txt`）：

| 值 | 含义 | 值 | 含义 |
|---|---|---|---|
| `-1` | 起点 | `1` | 墙 |
| `0` | 地板 | `2` | 草地 |
| `-2` | 终点 | `3` | 熔岩 |

**精灵图**（`character.png` / `slime.png`，144×192）：
切分为 **3 列 × 4 行**，每帧 48×48。**行 = 朝向**（下/右/左/上），**列 = 3 帧行走循环**。

引擎层已封装 `Engine_DrawSpriteFrame()` 与 `Engine_UpdateSpriteState()`，业务模块直接用即可。

---

## 操作说明

| 按键 | 作用 |
|---|---|
| `空格` | 开始游戏 |
| `方向键` / `WASD` | 控制小人移动 |
| `H` | 开/关路径提示 |
| `G` | 随机生成一张 **20x20** 迷宫 |
| `R` | 重新开始 |
| `ESC` | 退出 |

**玩法规则**

- 小人每次走一格，不能穿墙
- 草地让移动速度降至 1/3
- 熔岩第一次踩到不死、但会停顿 1 秒；第二次踩到判定失败
- 怪物每步沿朝你的最短路移动，速度 0.30～0.50 秒/格（随机）
- 被怪物撞到扣 1 格血（共 3 条命），送回起点、怪物退回出生点、1.5 秒无敌；血扣完才失败
- 抵达终点胜利；判胜优先于判负
- 开局与 R 重开都有 2.5 秒缓冲，怪物先不动

---

## 项目结构

```
maze-game-D/
├── include/        接口契约（10 个头文件，团队共享；已加 extern "C" 保护）
├── src/            实现代码（.cpp）
├── reference/      参考实现（教学样例；B 的模块还没交付时用来顶替编译）
├── assets/         老师提供的原始资源 + 地图文件
├── sdk/            自带的 raylib.h + libraylib.a（免装 MSYS2）
├── tools/          构建与测试工具
├── bin/            编译产物
└── docs/           文档
```

### 模块归属

| 模块 | 文件 | 负责人 |
|---|---|---|
| 引擎层（窗口/资源/绘制） | `engine.cpp` `engine.h` | A |
| 总控与状态机 | `game.cpp` `game.h` | A |
| 程序入口 | `main.cpp` | A |
| 地图加载 / 随机生成 | `map.cpp` `map.h` | B |
| Dijkstra 最短路 | `path.cpp` `path.h` | B |
| 小人控制与玩法机制 | `player.cpp` `player.h` | C |
| 怪物 AI | `monster.cpp` `monster.h` | D |
| 界面与 HUD | `ui.cpp` `ui.h` | D |
| **随机迷宫生成器（进阶）** | `random_maze.cpp` `random_maze.h` | **D** |
| **奇偶格迷宫生成器（核心）** | `cell_maze.cpp` `cell_maze.h` | **D** |

---

## 工具

| 命令 | 作用 |
|---|---|
| `build_dev.bat` | 本机可用：B/D 仍是桩时拼 reference 实现，出 `bin\maze_game_dev.exe` |
| `run_tests.bat` | 玩家模块 14 项离线断言（假键盘 + `-DMAZE_NO_RAYLIB`） |
| `./tools/build.sh` | 一键编译（g++，优先用工程自带的 sdk/） |
| `./tools/run_selftest.sh` | 运行 45 项逻辑断言（无需图形界面） |
| `./tools/run_screenshot.sh [地图] [输出]` | 离屏渲染截图，用于检查画面 |
| `bin/cell_map.exe 20 20 42 --run=10` | 生成一张 20×20 奇偶格迷宫并打印指标（`--kruskal/--dfs/--prim` 换骨架算法） |
| `bin/cell_sweep.exe 20 1000` | 参数扫描：跑完 (回填 × 连续段上限 × 骨架算法) 的指标矩阵 |
| `python tools/diagnose_maze.py assets/maze_20x20.txt` | 单图体检（连通性 / 死胡同 / 岔路 / 长直廊 / 解法可读性） |
| `python tools/render_maps.py out.png --cols 3 a.txt b.txt` | 把多张地图渲染成 PNG 并排对比 |
| `./tools/verify.sh` | 全链路编译验证 |
| `./tools/git_log_export.sh` | 导出 Git 日志与统计（写报告用） |
| `python tools/gen_maze.py 20 20` | 生成迷宫文件（带连通性校验） |

---

## 技术要点

**接口先行的协作模式**
所有模块的函数签名与数据结构在开发前统一冻结到 `include/` 目录，
实现者只需填函数体。四人可完全并行开发，最终合并耗时不到 1 小时。

**分层解耦**
`engine.c` 只处理贴图、格子与坐标，完全不认识玩家怪物等业务概念；
胜负判定集中在 `game.c` 单一裁决点，修改规则只需改一处。

**带权最短路**
地板代价 1、草地 3、熔岩 1000。因各地块代价不同，
BFS 求的是步数最少而非代价最小，故采用 Dijkstra 算法。

**精灵图动画**
角色与史莱姆使用 12 帧精灵图（3 列 × 4 行）实现行走动画。
引擎层封装帧切片与播放逻辑，业务模块只管设置朝向、传入是否在移动。

**三层质量保证**

1. 编译期 —— `-Wall -Wextra` 零警告
2. 逻辑层 —— 45 项自动化断言（地图逐格比对、Dijkstra 正确性、越界安全）
3. 渲染层 —— 离屏截图程序化验证画面

**健壮性**
贴图缺失时自动降级为纯色方块而非崩溃；
所有坐标访问经 `Map_GetTile` 越界检查，越界一律返回墙。

---

## 文档

- [D模块交付说明](docs/D模块交付说明.md) —— **成员D 的逐文件改动说明、bug 根因分析、地图生成数据**
- [成员A任务手册](docs/成员A任务手册.md) —— 组长的工作清单、联调清单与答辩准备
- `docs/git_log.txt` —— Git 日志导出（由 `tools/git_log_export.sh` 生成）

---

## 环境要求

- Windows 10/11（macOS/Linux 需自行适配 build.sh 的路径）
- MSYS2 UCRT64 + gcc + raylib

安装：

```powershell
winget install MSYS2.MSYS2
```

```bash
# 在 MSYS2 UCRT64 终端
pacman -S --noconfirm mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib mingw-w64-ucrt-x86_64-make
```

---

*小组 4 人协作开发 · 成员A 维护工程骨架与接口契约*
