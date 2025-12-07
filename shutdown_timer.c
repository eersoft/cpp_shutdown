#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define ID_EDIT_TIME 1001
#define ID_TIMER_UPDATE 1005
#define ID_TIMER_STATUS 1006

// 控件区域定义
typedef struct {
    int x, y, w, h;
    BOOL hover;
    BOOL pressed;
} ControlRect;

ControlRect g_radioCountdown = {20, 15, 80, 25, 0, 0};
ControlRect g_radioSchedule = {110, 15, 80, 25, 0, 0};
ControlRect g_btnStart = {20, 85, 80, 30, 0, 0};
ControlRect g_btnCancel = {110, 85, 80, 30, 0, 0};
ControlRect g_timeDisplay = {20, 125, 170, 25, 0, 0};
ControlRect g_statusBar = {0, 0, 0, 25, 0, 0};

HWND hEditTime;
HWND hwndMain;
int g_hours = 0;
int g_minutes = 0;
int g_seconds = 0;
BOOL g_isRunning = FALSE;
BOOL g_isCountdownMode = TRUE;
WCHAR g_statusMsg[64] = {0};
DWORD g_statusTime = 0;

// 执行关机命令
static void ExecuteShutdown(int sec) {
    WCHAR cmd[32] = L"shutdown.exe -s -t ";
    WCHAR* p = cmd + 18;
    int n = sec, len = 0, i;
    do { len++; n /= 10; } while (n);
    n = sec;
    for (i = len - 1; i >= 0; i--) {
        p[i] = L'0' + (n % 10);
        n /= 10;
    }
    p[len] = 0;
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    CreateProcessW(0, cmd, 0, 0, 0, 0, 0, 0, &si, &pi);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

// 取消关机
static void CancelShutdownCmd() {
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    CreateProcessW(0, L"shutdown.exe -a", 0, 0, 0, 0, 0, 0, &si, &pi);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

// 格式化时间显示
static void FormatTime(int h, int m, int s, WCHAR* b) {
    b[0] = L'0' + (h / 10);
    b[1] = L'0' + (h % 10);
    b[2] = L':';
    b[3] = L'0' + (m / 10);
    b[4] = L'0' + (m % 10);
    b[5] = L':';
    b[6] = L'0' + (s / 10);
    b[7] = L'0' + (s % 10);
    b[8] = 0;
}

// 解析时间字符串
static BOOL ParseTimeString(const WCHAR* s, int* h, int* m, int* sec) {
    int a = 0, b = 0, c = 0, n = 0;
    const WCHAR* p = s;
    while (*p >= L'0' && *p <= L'9') {
        a = a * 10 + (*p++ - L'0');
        if (++n > 2) return FALSE;
    }
    if (*p++ != L':') return FALSE;
    n = 0;
    while (*p >= L'0' && *p <= L'9') {
        b = b * 10 + (*p++ - L'0');
        if (++n > 2) return FALSE;
    }
    if (*p == L':') {
        p++;
        n = 0;
        while (*p >= L'0' && *p <= L'9') {
            c = c * 10 + (*p++ - L'0');
            if (++n > 2) return FALSE;
        }
        if (*p != 0) return FALSE;
    } else if (*p != 0) {
        return FALSE;
    }
    *h = a; *m = b; *sec = c;
    return TRUE;
}

// 计算到指定时刻的秒数
static int CalculateSecondsToTime(int th, int tm, int ts) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    int now = st.wHour * 3600 + st.wMinute * 60 + st.wSecond;
    int target = th * 3600 + tm * 60 + ts;
    int diff = target - now;
    return diff <= 0 ? diff + 86400 : diff;
}

// 显示状态消息
static void ShowStatus(const WCHAR* msg) {
    int i = 0;
    while (msg[i] && i < 63) {
        g_statusMsg[i] = msg[i];
        i++;
    }
    g_statusMsg[i] = 0;
    g_statusTime = GetTickCount();
    RECT rc = {g_statusBar.x, g_statusBar.y, g_statusBar.x + g_statusBar.w, g_statusBar.y + g_statusBar.h};
    InvalidateRect(hwndMain, &rc, FALSE);
}

// 检查点是否在矩形内
static BOOL PtInControlRect(ControlRect* r, int x, int y) {
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

// 绘制圆角矩形
static void DrawRoundRect(HDC hdc, int x, int y, int w, int h, int r, HBRUSH brush) {
    RoundRect(hdc, x, y, x + w, y + h, r, r);
}

// 绘制按钮
static void DrawButton(HDC hdc, ControlRect* r, const WCHAR* text, BOOL enabled) {
    HBRUSH bgBrush, borderBrush;
    HPEN pen;
    if (!enabled) {
        bgBrush = CreateSolidBrush(RGB(240, 240, 240));
        borderBrush = CreateSolidBrush(RGB(200, 200, 200));
    } else if (r->pressed) {
        bgBrush = CreateSolidBrush(RGB(100, 150, 200));
        borderBrush = CreateSolidBrush(RGB(80, 120, 180));
    } else if (r->hover) {
        bgBrush = CreateSolidBrush(RGB(120, 170, 220));
        borderBrush = CreateSolidBrush(RGB(100, 150, 200));
    } else {
        bgBrush = CreateSolidBrush(RGB(110, 160, 210));
        borderBrush = CreateSolidBrush(RGB(90, 140, 190));
    }
    pen = CreatePen(PS_SOLID, 1, RGB(70, 110, 160));
    SelectObject(hdc, pen);
    SelectObject(hdc, bgBrush);
    DrawRoundRect(hdc, r->x, r->y, r->w, r->h, 5, bgBrush);
    SelectObject(hdc, borderBrush);
    FrameRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, borderBrush);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, enabled ? RGB(255, 255, 255) : RGB(150, 150, 150));
    DrawTextW(hdc, text, -1, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(bgBrush);
    DeleteObject(borderBrush);
    DeleteObject(pen);
}

// 绘制单选按钮
static void DrawRadio(HDC hdc, ControlRect* r, const WCHAR* text, BOOL checked, BOOL enabled) {
    int cx = r->x + 12, cy = r->y + r->h / 2;
    HBRUSH bgBrush = CreateSolidBrush(RGB(255, 255, 255));
    HPEN pen = CreatePen(PS_SOLID, 1, enabled ? RGB(100, 100, 100) : RGB(200, 200, 200));
    SelectObject(hdc, pen);
    SelectObject(hdc, bgBrush);
    Ellipse(hdc, cx - 7, cy - 7, cx + 7, cy + 7);
    if (checked && enabled) {
        HBRUSH fillBrush = CreateSolidBrush(RGB(50, 120, 200));
        SelectObject(hdc, fillBrush);
        Ellipse(hdc, cx - 4, cy - 4, cx + 4, cy + 4);
        DeleteObject(fillBrush);
    }
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, enabled ? RGB(0, 0, 0) : RGB(150, 150, 150));
    DrawTextW(hdc, text, -1, &(RECT){r->x + 25, r->y, r->x + r->w, r->y + r->h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(bgBrush);
    DeleteObject(pen);
}

// 绘制时间显示
static void DrawTimeDisplay(HDC hdc, ControlRect* r) {
    WCHAR tstr[16];
    FormatTime(g_hours, g_minutes, g_seconds, tstr);
    HBRUSH bgBrush = CreateSolidBrush(RGB(240, 248, 255));
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, bgBrush);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(200, 200, 200));
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r->x, r->y, r->x + r->w, r->y + r->h);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0, 100, 200));
    HFONT hFont = CreateFont(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial");
    HFONT oldFont = SelectObject(hdc, hFont);
    DrawTextW(hdc, tstr, -1, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
    DeleteObject(bgBrush);
    DeleteObject(pen);
}

// 窗口过程
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE: {
            hwndMain = hwnd;
            RECT rc;
            GetClientRect(hwnd, &rc);
            g_statusBar.x = 0;
            g_statusBar.y = rc.bottom - 25;
            g_statusBar.w = rc.right;
            g_statusBar.h = 25;
            hEditTime = CreateWindowW(L"EDIT", L"00:00:60",
                WS_VISIBLE | WS_CHILD | WS_BORDER | ES_CENTER,
                20, 50, 170, 25, hwnd, (HMENU)ID_EDIT_TIME, 0, 0);
            HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            SendMessage(hEditTime, WM_SETFONT, (WPARAM)hFont, TRUE);
            return 0;
        }
        
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            // 绘制背景
            FillRect(hdc, &rc, (HBRUSH)(COLOR_WINDOW + 1));
            // 绘制控件
            DrawRadio(hdc, &g_radioCountdown, L"倒计时", g_isCountdownMode, !g_isRunning);
            DrawRadio(hdc, &g_radioSchedule, L"定时", !g_isCountdownMode, !g_isRunning);
            DrawButton(hdc, &g_btnStart, L"开始", !g_isRunning);
            DrawButton(hdc, &g_btnCancel, L"取消", g_isRunning);
            DrawTimeDisplay(hdc, &g_timeDisplay);
            // 绘制状态栏
            HBRUSH statusBrush = CreateSolidBrush(RGB(245, 245, 245));
            FillRect(hdc, &(RECT){g_statusBar.x, g_statusBar.y, g_statusBar.x + g_statusBar.w, g_statusBar.y + g_statusBar.h}, statusBrush);
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(220, 220, 220));
            SelectObject(hdc, pen);
            MoveToEx(hdc, g_statusBar.x, g_statusBar.y, 0);
            LineTo(hdc, g_statusBar.x + g_statusBar.w, g_statusBar.y);
            if (g_statusMsg[0] && GetTickCount() - g_statusTime < 3000) {
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, RGB(200, 50, 50));
                DrawTextW(hdc, g_statusMsg, -1, &(RECT){g_statusBar.x + 5, g_statusBar.y, g_statusBar.x + g_statusBar.w - 5, g_statusBar.y + g_statusBar.h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
            DeleteObject(statusBrush);
            DeleteObject(pen);
            EndPaint(hwnd, &ps);
            return 0;
        }
        
        case WM_MOUSEMOVE: {
            int x = LOWORD(lParam), y = HIWORD(lParam);
            BOOL redraw = FALSE;
            ControlRect* controls[] = {&g_radioCountdown, &g_radioSchedule, &g_btnStart, &g_btnCancel};
            int i;
            for (i = 0; i < 4; i++) {
                BOOL hover = PtInControlRect(controls[i], x, y);
                if (controls[i]->hover != hover) {
                    controls[i]->hover = hover;
                    redraw = TRUE;
                }
            }
            if (redraw) InvalidateRect(hwnd, 0, FALSE);
            return 0;
        }
        
        case WM_LBUTTONDOWN: {
            int x = LOWORD(lParam), y = HIWORD(lParam);
            if (PtInControlRect(&g_radioCountdown, x, y) && !g_isRunning) {
                g_isCountdownMode = TRUE;
                SetWindowText(hEditTime, L"00:00:60");
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_radioSchedule, x, y) && !g_isRunning) {
                g_isCountdownMode = FALSE;
                SYSTEMTIME st;
                GetLocalTime(&st);
                WCHAR ts[16];
                int h = (st.wHour + 1) % 24, m = st.wMinute;
                ts[0] = L'0' + (h / 10);
                ts[1] = L'0' + (h % 10);
                ts[2] = L':';
                ts[3] = L'0' + (m / 10);
                ts[4] = L'0' + (m % 10);
                ts[5] = L':';
                ts[6] = L'0';
                ts[7] = L'0';
                ts[8] = 0;
                SetWindowText(hEditTime, ts);
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_btnStart, x, y) && !g_isRunning) {
                g_btnStart.pressed = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_btnCancel, x, y) && g_isRunning) {
                g_btnCancel.pressed = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
            }
            return 0;
        }
        
        case WM_LBUTTONUP: {
            int x = LOWORD(lParam), y = HIWORD(lParam);
            if (g_btnStart.pressed && PtInControlRect(&g_btnStart, x, y)) {
                g_btnStart.pressed = FALSE;
                WCHAR buf[32];
                GetWindowText(hEditTime, buf, 32);
                int h = 0, m = 0, s = 0, ts = 0;
                if (!ParseTimeString(buf, &h, &m, &s)) {
                    ShowStatus(L"格式错误");
                    InvalidateRect(hwnd, 0, FALSE);
                    return 0;
                }
                if (g_isCountdownMode) {
                    if (h < 0 || h > 99 || m < 0 || m > 99 || s < 0 || s > 99) {
                        ShowStatus(L"时间范围错误");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    m += s / 60; s = s % 60;
                    h += m / 60; m = m % 60;
                    if (h > 99) {
                        ShowStatus(L"时间范围错误");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    ts = h * 3600 + m * 60 + s;
                    if (ts <= 0) {
                        ShowStatus(L"时间必须大于0");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    g_hours = h; g_minutes = m; g_seconds = s;
                } else {
                    if (h < 0 || h >= 24 || m < 0 || m >= 60 || s < 0 || s >= 60) {
                        ShowStatus(L"时间格式错误");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    ts = CalculateSecondsToTime(h, m, s);
                    g_hours = ts / 3600;
                    g_minutes = (ts % 3600) / 60;
                    g_seconds = ts % 60;
                }
                g_isRunning = TRUE;
                ExecuteShutdown(ts);
                SetTimer(hwnd, ID_TIMER_UPDATE, 1000, 0);
                EnableWindow(hEditTime, FALSE);
                InvalidateRect(hwnd, 0, FALSE);
            } else if (g_btnCancel.pressed && PtInControlRect(&g_btnCancel, x, y)) {
                g_btnCancel.pressed = FALSE;
                CancelShutdownCmd();
                KillTimer(hwnd, ID_TIMER_UPDATE);
                g_isRunning = FALSE;
                EnableWindow(hEditTime, TRUE);
                g_hours = g_minutes = g_seconds = 0;
                InvalidateRect(hwnd, 0, FALSE);
            } else {
                g_btnStart.pressed = g_btnCancel.pressed = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
            }
            return 0;
        }
        
        case WM_TIMER: {
            if (wParam == ID_TIMER_UPDATE && g_isRunning) {
                if (!g_isCountdownMode) {
                    WCHAR buf[32];
                    GetWindowText(hEditTime, buf, 32);
                    int h = 0, m = 0, s = 0;
                    if (ParseTimeString(buf, &h, &m, &s)) {
                        int ts = CalculateSecondsToTime(h, m, s);
                        g_hours = ts / 3600;
                        g_minutes = (ts % 3600) / 60;
                        g_seconds = ts % 60;
                    }
                } else {
                    if (g_seconds > 0) {
                        g_seconds--;
                    } else if (g_minutes > 0) {
                        g_minutes--;
                        g_seconds = 59;
                    } else if (g_hours > 0) {
                        g_hours--;
                        g_minutes = 59;
                        g_seconds = 59;
                    } else {
                        KillTimer(hwnd, ID_TIMER_UPDATE);
                        g_isRunning = FALSE;
                        EnableWindow(hEditTime, TRUE);
                        ShowStatus(L"正在关机...");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                }
                RECT rc = {g_timeDisplay.x, g_timeDisplay.y, g_timeDisplay.x + g_timeDisplay.w, g_timeDisplay.y + g_timeDisplay.h};
                InvalidateRect(hwnd, &rc, FALSE);
            }
            return 0;
        }
        
        case WM_SIZE: {
            RECT rc;
            GetClientRect(hwnd, &rc);
            g_statusBar.y = rc.bottom - 25;
            g_statusBar.w = rc.right;
            InvalidateRect(hwnd, 0, FALSE);
            return 0;
        }
        
        case WM_CLOSE: {
            if (g_isRunning) {
                CancelShutdownCmd();
            }
            DestroyWindow(hwnd);
            return 0;
        }
        
        case WM_DESTROY: {
            if (g_isRunning) {
                KillTimer(hwnd, ID_TIMER_UPDATE);
            }
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

// 主函数
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    const WCHAR CLASS_NAME[] = L"ShutdownTimerWindow";
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, CLASS_NAME, L"关机工具",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 220, 200, 0, 0, hInstance, 0);
    if (hwnd == NULL) return 0;
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessage(&msg, 0, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
