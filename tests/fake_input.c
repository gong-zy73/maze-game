/* 假的键盘输入源：让 player.c 里的 IsKeyDown() 有一个可控的实现，
   这样就能不开窗口、纯逻辑地验证移动与地块规则。 */
#include "raylib.h"

int g_fakeKey = 0;   /* 当前"按着"的键，0 表示没按键 */

bool IsKeyDown(int key)
{
    return (g_fakeKey != 0) && (key == g_fakeKey);
}
