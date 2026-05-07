/*
 * WinBelTFree — утилита для вычисления хэша BelT-256
 * Стандарт: STB 34.101.31-2020 (Республика Беларусь)
 *
 * Совместимость вывода: hex-строка совпадает с https://hashing.tools/belt
 *
 * Author: Andrey Onopreychuk
 * https://github.com/moonwellSSD
 */

#include <windows.h>
#include "app_window.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow)
{
    return RunApp(hInst, nShow);
}