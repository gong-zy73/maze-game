/* ============================================================
 * log.h  —— 日志输出宏（成员A 维护）
 *
 * 为什么要自己包一层？
 *   raylib 的 TraceLog 只有链接了 raylib 才能用。如果你想单独
 *   测试 map / path 的逻辑（不打开图形窗口），就会链接失败。
 *   所以这里定义一套宏：
 *     - 正常编译（有 raylib）时 -> 转发给 raylib 的 TraceLog
 *     - 测试编译（无 raylib）时 -> 退化成 printf
 *
 * ★ 注意命名 ★
 *   这里刻意用 MZ_LOG_ 前缀，而不是 LOG_。
 *   因为 raylib 自己定义了枚举常量 LOG_INFO / LOG_WARNING / LOG_ERROR，
 *   如果我们也叫 LOG_INFO，编译器会认为"LOG_INFO 是个变量不是函数"，
 *   从而报 "called object is not a function" 的错。
 *
 * 用法：
 *     MZ_LOG_INFO("走到 (%d,%d)", x, y);
 *     MZ_LOG_WARN("路径不存在");
 *     MZ_LOG_ERR("文件打不开: %s", path);
 *
 * 编译时切换：
 *     定义 MAZE_NO_RAYLIB  -> 用 printf 版本
 * ============================================================ */
#ifndef MAZE_LOG_H
#define MAZE_LOG_H

#ifndef MAZE_NO_RAYLIB
/* 正常模式：使用 raylib 的日志（带颜色、带等级过滤） */
#include "raylib.h"

#define MZ_LOG_INFO(...) TraceLog(LOG_INFO,    __VA_ARGS__)
#define MZ_LOG_WARN(...) TraceLog(LOG_WARNING, __VA_ARGS__)
#define MZ_LOG_ERR(...)  TraceLog(LOG_ERROR,   __VA_ARGS__)

#else
/* 测试模式：退化成最普通的 printf */
#define MZ_LOG_INFO(...) do { printf("[INFO] "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define MZ_LOG_WARN(...) do { printf("[WARN] "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define MZ_LOG_ERR(...)  do { printf("[ERR ] "); printf(__VA_ARGS__); printf("\n"); } while (0)

#endif /* MAZE_NO_RAYLIB */

#endif /* MAZE_LOG_H */
