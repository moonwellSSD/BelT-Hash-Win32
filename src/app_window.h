#pragma once

#include <windows.h>

// Создаёт и запускает главное окно приложения.
// Возвращает код завершения (wParam из GetMessage).
int RunApp(HINSTANCE hInst, int nShow);