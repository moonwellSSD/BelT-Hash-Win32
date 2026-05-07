#include "app_window.h"
#include "belt_hash.h"
#include "file_utils.h"

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
#include <wingdi.h>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <atomic>
#include <algorithm>

// Ресурсы
#include "../resources/resource.h"

// --------------------------------------------------------------------------
// ID элементов управления
// --------------------------------------------------------------------------
#define IDC_FILEPATH    101
#define IDC_BROWSE      102
#define IDC_PROGRESS    103
#define IDC_FILEINFO    104
#define IDC_HASHOUT     105
#define IDC_VERIFYINPUT 106
#define IDC_VERIFY      107
#define IDC_HASH        108
#define IDC_WEBSITE     109
#define IDC_ABOUT       110
#define IDC_EXIT        111
#define IDC_COPY        112
#define IDC_GITHUB_LINK 2001

// --------------------------------------------------------------------------
// Цвета темы
// --------------------------------------------------------------------------
#define CLR_BG     RGB(24,  24,  28 )
#define CLR_PANEL  RGB(36,  36,  44 )
#define CLR_ACCENT RGB(88,  166, 255)
#define CLR_TEXT   RGB(224, 224, 230)
#define CLR_SUBTLE RGB(130, 130, 148)
#define CLR_BTN    RGB(50,  50,  64 )

// --------------------------------------------------------------------------
// Глобальное состояние окна
// --------------------------------------------------------------------------
static HINSTANCE g_hInst = nullptr;
static HICON     g_hIconLarge = nullptr;

static HWND g_hWnd = nullptr;
static HWND hFilePath = nullptr;
static HWND hProgress = nullptr;
static HWND hFileInfo = nullptr;
static HWND hHashOut = nullptr;
static HWND hVerifyInput = nullptr;
static HWND hGithub = nullptr;

static std::wstring        g_currentFile;
static std::wstring        g_currentHash;
static std::atomic<bool>   g_hashing(false);

// GDI-ресурсы
static HBRUSH hBrBg = nullptr;
static HBRUSH hBrPanel = nullptr;
static HBRUSH hBrBtn = nullptr;
static HFONT  hFMain = nullptr;
static HFONT  hFMono = nullptr;
static HFONT  hFTitle = nullptr;
static HFONT  hFSmall = nullptr;

// --------------------------------------------------------------------------
// Поток: вычисление хэша файла
// --------------------------------------------------------------------------
struct HashArgs { std::wstring path; };

static DWORD WINAPI HashThread(LPVOID p)
{
    HashArgs* args = (HashArgs*)p;
    std::wstring path = args->path;
    delete args;

    g_hashing = true;
    SendMessage(hProgress, PBM_SETPOS, 0, 0);
    SetWindowTextW(hHashOut, L"Computing...");

    std::ifstream f(path.c_str(), std::ios::binary | std::ios::ate);
    if (!f) {
        SetWindowTextW(hHashOut, L"Error: cannot open file");
        g_hashing = false;
        return 0;
    }

    std::streamsize total = f.tellg();
    f.seekg(0);

    BeltHashCtx ctx;
    belt_hash_init(&ctx);

    std::vector<u8> buf(65536);
    std::streamsize done = 0;

    while (f) {
        f.read((char*)buf.data(), buf.size());
        std::streamsize n = f.gcount();
        if (n <= 0) break;
        belt_hash_update(&ctx, buf.data(), (size_t)n);
        done += n;
        int pct = total > 0 ? (int)(done * 100 / total) : 100;
        SendMessage(hProgress, PBM_SETPOS, pct, 0);
    }

    u8 digest[32];
    belt_hash_final(&ctx, digest);

    g_currentHash = hex32(digest);
    std::wstring display = ToLowerCopy(g_currentHash);
    SetWindowTextW(hHashOut, display.c_str());
    SendMessage(hProgress, PBM_SETPOS, 100, 0);

    g_hashing = false;
    return 0;
}

// --------------------------------------------------------------------------
// Обработчики команд
// --------------------------------------------------------------------------
static void DoBrowse(HWND hwnd)
{
    OPENFILENAMEW ofn = {};
    wchar_t buf[MAX_PATH] = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"All Files\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn)) {
        g_currentFile = buf;
        SetWindowTextW(hFilePath, buf);
        SetWindowTextW(hFileInfo, GetFileInfoStr(g_currentFile).c_str());
        SetWindowTextW(hHashOut, L"");
        SetWindowTextW(hVerifyInput, L"");
        SendMessage(hProgress, PBM_SETPOS, 0, 0);
        g_currentHash.clear();
    }
}

static void DoHash(HWND hwnd)
{
    if (g_hashing) return;

    if (g_currentFile.empty()) {
        MessageBoxW(hwnd, L"Select a file first.", L"WinBelTFree", MB_ICONWARNING);
        return;
    }

    CloseHandle(CreateThread(
        NULL, 0, HashThread,
        new HashArgs{ g_currentFile },
        0, NULL
    ));
}

static void DoVerify(HWND hwnd)
{
    if (g_currentHash.empty()) {
        MessageBoxW(hwnd, L"Compute hash first.", L"WinBelTFree", MB_ICONWARNING);
        return;
    }

    wchar_t buf[512] = {};
    GetWindowTextW(hVerifyInput, buf, 511);

    std::wstring computed = ToLowerCopy(g_currentHash);
    std::wstring reference = ToLowerCopy(std::wstring(buf));

    bool matched = (computed == reference);

    std::wstringstream ss;
    ss << L"Computed:  " << computed << L"\n"
        << L"Reference: " << reference << L"\n\n"
        << (matched ? L"Matched!" : L"Not matched!");

    MessageBoxW(
        hwnd,
        ss.str().c_str(),
        L"Verify",
        matched ? MB_ICONINFORMATION : MB_ICONERROR
    );
}

static void DoCopy(HWND hwnd)
{
    if (g_currentHash.empty()) return;
    if (!OpenClipboard(hwnd))  return;

    EmptyClipboard();
    std::wstring copy = ToLowerCopy(g_currentHash);
    size_t nb = (copy.size() + 1) * sizeof(wchar_t);

    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, nb);
    if (hg) {
        memcpy(GlobalLock(hg), copy.c_str(), nb);
        GlobalUnlock(hg);
        SetClipboardData(CF_UNICODETEXT, hg);
    }
    CloseClipboard();
}

static void DoAbout(HWND hwnd)
{
    MessageBoxW(
        hwnd,
        L"WinBelTFree v1.0\n"
        L"BelT-256 hash utility (STB 34.101.31-2020)\n\n"
        L"Author: Andrey Onopreychuk\n"
        L"https://github.com/moonwellSSD\n\n"
        L"(C) 2026. Non-commercial use.",
        L"About",
        MB_ICONINFORMATION
    );
}

static void OpenWebsite(HWND hwnd)
{
    ShellExecuteW(
        hwnd, L"open",
        L"https://github.com/moonwellSSD",
        NULL, NULL, SW_SHOWNORMAL
    );
}

// --------------------------------------------------------------------------
// Проверка: попадает ли курсор в rect hGithub
// --------------------------------------------------------------------------
static bool CursorOverGithub(HWND hwnd, int x, int y)
{
    if (!hGithub) return false;

    RECT rc;
    GetWindowRect(hGithub, &rc);

    POINT tl = { rc.left,  rc.top };
    POINT br = { rc.right, rc.bottom };
    ScreenToClient(hwnd, &tl);
    ScreenToClient(hwnd, &br);

    RECT local = { tl.x, tl.y, br.x, br.y };
    POINT pt = { x, y };
    return PtInRect(&local, pt) != FALSE;
}

// --------------------------------------------------------------------------
// Оконная процедура
// --------------------------------------------------------------------------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
        // ----------------------------------------------------------------------
    case WM_CREATE:
    {
        // GDI-объекты
        hBrBg = CreateSolidBrush(CLR_BG);
        hBrPanel = CreateSolidBrush(CLR_PANEL);
        hBrBtn = CreateSolidBrush(CLR_BTN);

        hFMain = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hFMono = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
        hFTitle = CreateFontW(-20, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        hFSmall = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        // Лямбды-хелперы для создания контролов
        auto mkEdit = [&](int x, int y, int w, int h, int id, DWORD ex = 0) -> HWND {
            HWND hw = CreateWindowW(
                L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ex,
                x, y, w, h, hwnd, (HMENU)(size_t)id, g_hInst, NULL
            );
            SendMessageW(hw, WM_SETFONT, (WPARAM)hFMono, TRUE);
            return hw;
            };

        auto mkBtn = [&](const wchar_t* t, int x, int y, int w, int h, int id, HFONT f) -> HWND {
            HWND hw = CreateWindowW(
                L"BUTTON", t,
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                x, y, w, h, hwnd, (HMENU)(size_t)id, g_hInst, NULL
            );
            SendMessageW(hw, WM_SETFONT, (WPARAM)f, TRUE);
            return hw;
            };

        auto mkLabel = [&](const wchar_t* t, int x, int y, int w, int h, HFONT f) -> HWND {
            HWND hw = CreateWindowW(
                L"STATIC", t,
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                x, y, w, h, hwnd, (HMENU)0, g_hInst, NULL
            );
            SendMessageW(hw, WM_SETFONT, (WPARAM)f, TRUE);
            return hw;
            };

        // Ссылка на GitHub (статичный текст, клик обрабатываем вручную)
        hGithub = CreateWindowW(
            L"STATIC", L"https://github.com/moonwellSSD",
            WS_CHILD | WS_VISIBLE,
            405, 34, 180, 20,
            hwnd, (HMENU)IDC_GITHUB_LINK, g_hInst, NULL
        );
        SendMessageW(hGithub, WM_SETFONT, (WPARAM)hFSmall, TRUE);

        // Панель выбора файла
        mkLabel(L"Select a file to compute BelT checksum:", 15, 94, 570, 16, hFSmall);
        hFilePath = mkEdit(15, 114, 460, 28, IDC_FILEPATH, ES_READONLY);
        mkBtn(L"Browse\u2026", 480, 114, 105, 28, IDC_BROWSE, hFMain);
        mkBtn(L"Compute Hash", 15, 152, 570, 30, IDC_HASH, hFMain);

        // Прогресс
        hProgress = CreateWindowW(
            PROGRESS_CLASSW, NULL,
            WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
            15, 192, 570, 14,
            hwnd, (HMENU)IDC_PROGRESS, g_hInst, NULL
        );
        SendMessage(hProgress, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        SendMessage(hProgress, PBM_SETBARCOLOR, 0, (LPARAM)CLR_ACCENT);
        SendMessage(hProgress, PBM_SETBKCOLOR, 0, (LPARAM)CLR_PANEL);

        // Информация о файле
        hFileInfo = CreateWindowW(
            L"STATIC", L"No file selected",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            15, 214, 570, 16,
            hwnd, (HMENU)IDC_FILEINFO, g_hInst, NULL
        );
        SendMessageW(hFileInfo, WM_SETFONT, (WPARAM)hFSmall, TRUE);

        // Результат хэша
        mkLabel(L"Hash (BelT-256):", 15, 238, 570, 16, hFSmall);
        hHashOut = mkEdit(15, 256, 465, 28, IDC_HASHOUT, ES_READONLY);
        mkBtn(L"Copy", 485, 256, 100, 28, IDC_COPY, hFSmall);

        // Верификация
        mkLabel(L"Reference hash for verification:", 15, 294, 570, 16, hFSmall);
        hVerifyInput = mkEdit(15, 312, 465, 28, IDC_VERIFYINPUT);
        mkBtn(L"Verify", 485, 312, 100, 28, IDC_VERIFY, hFMain);

        // Нижние кнопки
        mkBtn(L"Website", 15, 359, 120, 30, IDC_WEBSITE, hFMain);
        mkBtn(L"About", 145, 359, 155, 30, IDC_ABOUT, hFMain);
        mkBtn(L"Exit", 465, 359, 120, 30, IDC_EXIT, hFMain);

        return 0;
    }

    // ----------------------------------------------------------------------
    case WM_SETCURSOR:
    {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(hwnd, &pt);
        if (CursorOverGithub(hwnd, pt.x, pt.y)) {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    }

    // ----------------------------------------------------------------------
    case WM_LBUTTONDOWN:
    {
        int x = LOWORD(lp);
        int y = HIWORD(lp);
        if (CursorOverGithub(hwnd, x, y))
            OpenWebsite(hwnd);
        break;
    }

    // ----------------------------------------------------------------------
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, CLR_TEXT);
        SetBkColor(hdc, CLR_PANEL);
        return (LRESULT)hBrPanel;
    }

    case WM_CTLCOLORBTN:
    {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, CLR_TEXT);
        SetBkColor(hdc, CLR_BTN);
        return (LRESULT)hBrBtn;
    }

    // ----------------------------------------------------------------------
    case WM_ERASEBKGND:
    {
        HDC hdc = (HDC)wp;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, hBrBg);

        // Градиентная шапка
        TRIVERTEX vert[2];
        vert[0].x = 0;   vert[0].y = 0;
        vert[0].Red = 28 << 8; vert[0].Green = 28 << 8;
        vert[0].Blue = 36 << 8; vert[0].Alpha = 0;
        vert[1].x = 600; vert[1].y = 88;
        vert[1].Red = 12 << 8; vert[1].Green = 12 << 8;
        vert[1].Blue = 18 << 8; vert[1].Alpha = 0;
        GRADIENT_RECT gRect = { 0, 1 };
        GradientFill(hdc, vert, 2, &gRect, 1, GRADIENT_FILL_RECT_H);

        // Диагональная штриховка на шапке
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(50, 60, 80));
        HPEN old = (HPEN)SelectObject(hdc, pen);
        for (int i = -80; i < 700; i += 24) {
            MoveToEx(hdc, i, 0, NULL);
            LineTo(hdc, i + 120, 88);
        }
        SelectObject(hdc, old);
        DeleteObject(pen);

        // Разделительная линия
        HPEN glow = CreatePen(PS_SOLID, 4, RGB(40, 120, 255));
        HPEN old2 = (HPEN)SelectObject(hdc, glow);
        MoveToEx(hdc, 0, 88, NULL);
        LineTo(hdc, 600, 88);
        SelectObject(hdc, old2);
        DeleteObject(glow);

        return 1;
    }

    // ----------------------------------------------------------------------
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        SetBkMode(hdc, TRANSPARENT);

        // Иконка и заголовок
        DrawIconEx(hdc, 20, 28, g_hIconLarge, 32, 32, 0, NULL, DI_NORMAL);
        SetTextColor(hdc, CLR_ACCENT);
        SelectObject(hdc, hFTitle);
        TextOutW(hdc, 60, 30, L"WinBelTFree", 11);

        // Ссылка на GitHub в шапке (рисуем текст поверх STATIC-контрола)
        SetTextColor(hdc, CLR_ACCENT);
        SelectObject(hdc, hFSmall);

        EndPaint(hwnd, &ps);
        return 0;
    }

    // ----------------------------------------------------------------------
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BROWSE:  DoBrowse(hwnd);  break;
        case IDC_HASH:    DoHash(hwnd);    break;
        case IDC_VERIFY:  DoVerify(hwnd);  break;
        case IDC_COPY:    DoCopy(hwnd);    break;
        case IDC_ABOUT:   DoAbout(hwnd);   break;
        case IDC_WEBSITE: OpenWebsite(hwnd); break;
        case IDC_EXIT:    DestroyWindow(hwnd); break;
        }
        return 0;

        // ----------------------------------------------------------------------
    case WM_DESTROY:
        DeleteObject(hBrBg);
        DeleteObject(hBrPanel);
        DeleteObject(hBrBtn);
        DeleteObject(hFMain);
        DeleteObject(hFMono);
        DeleteObject(hFTitle);
        DeleteObject(hFSmall);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

// --------------------------------------------------------------------------
// Точка входа в GUI: регистрация класса, создание окна, цикл сообщений
// --------------------------------------------------------------------------
int RunApp(HINSTANCE hInst, int nShow)
{
    g_hInst = hInst;

    InitCommonControls();

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_APP_ICON));
    wc.hIconSm = LoadIcon(hInst, MAKEINTRESOURCE(IDI_APP_ICON));
    wc.lpszClassName = L"BeltHashWnd";

    g_hIconLarge = LoadIcon(hInst, MAKEINTRESOURCE(IDI_APP_ICON));

    RegisterClassExW(&wc);

    g_hWnd = CreateWindowExW(
        0,
        L"BeltHashWnd",
        L"WinBelTFree v1.0",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        608, 440,
        NULL, NULL, hInst, NULL
    );

    ShowWindow(g_hWnd, nShow);
    UpdateWindow(g_hWnd);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    return (int)m.wParam;
}