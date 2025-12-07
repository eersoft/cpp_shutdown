#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#define ID_TIMER_UPDATE 1005
#define TITLE_BAR_HEIGHT 30
#define BORDER_WIDTH 1

// 控件区域定义
typedef struct {
    int x, y, w, h;
    BOOL hover, pressed;
} ControlRect;

ControlRect g_radioCountdown = {20, 50, 80, 25, 0, 0};
ControlRect g_radioSchedule = {110, 50, 80, 25, 0, 0};
ControlRect g_editTime = {20, 85, 170, 25, 0, 0};
ControlRect g_btnStart = {20, 120, 80, 30, 0, 0};
ControlRect g_btnCancel = {110, 120, 80, 30, 0, 0};
ControlRect g_statusBar = {0, 0, 0, 25, 0, 0};
ControlRect g_btnMinimize = {0, 0, 30, TITLE_BAR_HEIGHT, 0, 0};
ControlRect g_btnClose = {0, 0, 30, TITLE_BAR_HEIGHT, 0, 0};

HWND hwndMain;
int g_hours, g_minutes, g_seconds;
BOOL g_isRunning, g_isCountdownMode = TRUE;
WCHAR g_statusMsg[64] = L"esMoneky@吾爱";
DWORD g_statusTime;
WCHAR g_editText[32] = L"00:00:60";
int g_caretPos = 8;
BOOL g_hasFocus;
DWORD g_caretBlink;

// 执行关机命令
static void ExecuteShutdown(int sec) {
    WCHAR args[16];
    WCHAR* p = args;
    int n = sec, len = 0, i;
    if (sec == 0) {
        p[0] = L'-'; p[1] = L's'; p[2] = 0;
    } else {
        p[0] = L'-'; p[1] = L's'; p[2] = L' '; p[3] = L'-'; p[4] = L't'; p[5] = L' ';
        p += 6;
        do len++, n /= 10; while (n);
        n = sec;
        for (i = len - 1; i >= 0; i--) p[i] = L'0' + (n % 10), n /= 10;
        p[len] = 0;
    }
    ShellExecuteW(0, L"open", L"shutdown.exe", args, 0, SW_HIDE);
}

// 取消关机
static void CancelShutdownCmd() {
    ShellExecuteW(0, L"open", L"shutdown.exe", L"-a", 0, SW_HIDE);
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
    while (msg[i] && i < 63) g_statusMsg[i] = msg[i], i++;
    g_statusMsg[i] = 0;
    g_statusTime = GetTickCount();
    RECT rc = {g_statusBar.x, g_statusBar.y, g_statusBar.x + g_statusBar.w, g_statusBar.y + g_statusBar.h};
    InvalidateRect(hwndMain, &rc, FALSE);
}

// 检查点是否在矩形内
static BOOL PtInControlRect(ControlRect* r, int x, int y) {
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

// 绘制标题栏
static void DrawTitleBar(HDC hdc, int w) {
    RECT rc = {0, 0, w, TITLE_BAR_HEIGHT};
    HBRUSH b = CreateSolidBrush(RGB(60, 40, 40));
    FillRect(hdc, &rc, b);
    DeleteObject(b);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0, 255, 255));
    HFONT f = CreateFont(14, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial");
    HFONT of = SelectObject(hdc, f);
    DrawTextW(hdc, L"定时关机", -1, &(RECT){10, 0, w - 120, TITLE_BAR_HEIGHT}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    WCHAR t[16];
    FormatTime(g_hours, g_minutes, g_seconds, t);
    DrawTextW(hdc, t, -1, &(RECT){w - 120, 0, w - 60, TITLE_BAR_HEIGHT}, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
    DeleteObject(f);
    g_btnMinimize.x = w - 60;
    g_btnClose.x = w - 30;
}

// 绘制最小化按钮
static void DrawMinimizeButton(HDC hdc, ControlRect* r) {
    HBRUSH b = CreateSolidBrush(r->hover ? RGB(60, 60, 80) : RGB(40, 40, 50));
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, b);
    DeleteObject(b);
    HPEN p = CreatePen(PS_SOLID, 1, RGB(0, 255, 255));
    SelectObject(hdc, p);
    MoveToEx(hdc, r->x + 8, r->y + r->h / 2, 0);
    LineTo(hdc, r->x + r->w - 8, r->y + r->h / 2);
    DeleteObject(p);
}

// 绘制关闭按钮
static void DrawCloseButton(HDC hdc, ControlRect* r) {
    HBRUSH b = CreateSolidBrush(r->hover ? RGB(200, 50, 50) : RGB(60, 40, 40));
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, b);
    DeleteObject(b);
    HPEN p = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
    SelectObject(hdc, p);
    MoveToEx(hdc, r->x + 8, r->y + 8, 0);
    LineTo(hdc, r->x + r->w - 8, r->y + r->h - 8);
    MoveToEx(hdc, r->x + r->w - 8, r->y + 8, 0);
    LineTo(hdc, r->x + 8, r->y + r->h - 8);
    DeleteObject(p);
}

// 绘制按钮（Keygen风格）
static void DrawButton(HDC hdc, ControlRect* r, const WCHAR* text, BOOL enabled) {
    COLORREF bgColor, borderColor, textColor;
    if (!enabled) {
        bgColor = RGB(30, 30, 40);
        borderColor = RGB(50, 50, 60);
        textColor = RGB(100, 100, 100);
    } else if (r->pressed) {
        bgColor = RGB(0, 150, 200);
        borderColor = RGB(0, 200, 255);
        textColor = RGB(255, 255, 255);
    } else if (r->hover) {
        bgColor = RGB(0, 100, 150);
        borderColor = RGB(0, 200, 255);
        textColor = RGB(255, 255, 255);
    } else {
        bgColor = RGB(0, 80, 120);
        borderColor = RGB(0, 150, 200);
        textColor = RGB(200, 240, 255);
    }
    HBRUSH bgBrush = CreateSolidBrush(bgColor);
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, bgBrush);
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r->x, r->y, r->x + r->w, r->y + r->h);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textColor);
    HFONT hFont = CreateFont(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Arial");
    HFONT oldFont = SelectObject(hdc, hFont);
    DrawTextW(hdc, text, -1, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
    DeleteObject(bgBrush);
    DeleteObject(pen);
}

// 绘制单选按钮（Keygen风格）
static void DrawRadio(HDC hdc, ControlRect* r, const WCHAR* text, BOOL checked, BOOL enabled) {
    int cx = r->x + 12, cy = r->y + r->h / 2;
    COLORREF borderColor = enabled ? (checked ? RGB(0, 255, 255) : RGB(100, 150, 200)) : RGB(60, 60, 80);
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    HBRUSH bgBrush = CreateSolidBrush(RGB(20, 20, 30));
    SelectObject(hdc, pen);
    SelectObject(hdc, bgBrush);
    Ellipse(hdc, cx - 7, cy - 7, cx + 7, cy + 7);
    if (checked && enabled) {
        HBRUSH fillBrush = CreateSolidBrush(RGB(0, 255, 255));
        SelectObject(hdc, fillBrush);
        Ellipse(hdc, cx - 4, cy - 4, cx + 4, cy + 4);
        DeleteObject(fillBrush);
    }
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, enabled ? (checked ? RGB(0, 255, 255) : RGB(150, 200, 255)) : RGB(80, 80, 100));
    HFONT hFont = CreateFont(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Arial");
    HFONT oldFont = SelectObject(hdc, hFont);
    DrawTextW(hdc, text, -1, &(RECT){r->x + 25, r->y, r->x + r->w, r->y + r->h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
    DeleteObject(bgBrush);
    DeleteObject(pen);
}

// 绘制文本框（Keygen风格）
static void DrawEditBox(HDC hdc, ControlRect* r) {
    COLORREF borderColor = g_hasFocus ? RGB(0, 255, 255) : RGB(100, 150, 200);
    HBRUSH bgBrush = CreateSolidBrush(RGB(10, 10, 20));
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, bgBrush);
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r->x, r->y, r->x + r->w, r->y + r->h);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0, 255, 255));
    HFONT hFont = CreateFont(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Consolas");
    HFONT oldFont = SelectObject(hdc, hFont);
    DrawTextW(hdc, g_editText, -1, &(RECT){r->x + 5, r->y, r->x + r->w - 5, r->y + r->h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    // 绘制光标
    if (g_hasFocus && (GetTickCount() - g_caretBlink) % 1000 < 500) {
        SIZE sz;
        WCHAR temp[32];
        int i = 0;
        while (i < g_caretPos && g_editText[i]) temp[i] = g_editText[i], i++;
        temp[i] = 0;
        GetTextExtentPoint32W(hdc, temp, i, &sz);
        MoveToEx(hdc, r->x + 5 + sz.cx, r->y + 5, 0);
        LineTo(hdc, r->x + 5 + sz.cx, r->y + r->h - 5);
    }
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
            SetTimer(hwnd, ID_TIMER_UPDATE, 1000, 0);
            return 0;
        }
        
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            // 绘制背景（深色Keygen风格）
            HBRUSH bgBrush = CreateSolidBrush(RGB(15, 15, 25));
            FillRect(hdc, &rc, bgBrush);
            DeleteObject(bgBrush);
            // 绘制标题栏
            DrawTitleBar(hdc, rc.right);
            DrawMinimizeButton(hdc, &g_btnMinimize);
            DrawCloseButton(hdc, &g_btnClose);
            // 绘制控件
            DrawRadio(hdc, &g_radioCountdown, L"倒计时", g_isCountdownMode, !g_isRunning);
            DrawRadio(hdc, &g_radioSchedule, L"定时", !g_isCountdownMode, !g_isRunning);
            DrawEditBox(hdc, &g_editTime);
            DrawButton(hdc, &g_btnStart, L"开始", !g_isRunning);
            DrawButton(hdc, &g_btnCancel, L"取消", g_isRunning);
            // 绘制状态栏
            HBRUSH statusBrush = CreateSolidBrush(RGB(10, 10, 20));
            FillRect(hdc, &(RECT){g_statusBar.x, g_statusBar.y, g_statusBar.x + g_statusBar.w, g_statusBar.y + g_statusBar.h}, statusBrush);
            HPEN statusPen = CreatePen(PS_SOLID, 1, RGB(40, 50, 60));
            SelectObject(hdc, statusPen);
            MoveToEx(hdc, g_statusBar.x, g_statusBar.y, 0);
            LineTo(hdc, g_statusBar.x + g_statusBar.w, g_statusBar.y);
            SetBkMode(hdc, TRANSPARENT);
            HFONT statusFont = CreateFont(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial");
            HFONT oldStatusFont = SelectObject(hdc, statusFont);
            if (g_statusTime > 0 && GetTickCount() - g_statusTime < 3000) {
                // 显示临时错误消息（红色）
                SetTextColor(hdc, RGB(255, 100, 100));
                DrawTextW(hdc, g_statusMsg, -1, &(RECT){g_statusBar.x + 5, g_statusBar.y, g_statusBar.x + g_statusBar.w - 5, g_statusBar.y + g_statusBar.h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            } else {
                // 显示默认信息（暗淡颜色）
                SetTextColor(hdc, RGB(100, 120, 140));
                DrawTextW(hdc, g_statusMsg, -1, &(RECT){g_statusBar.x + 5, g_statusBar.y, g_statusBar.x + g_statusBar.w - 5, g_statusBar.y + g_statusBar.h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
            SelectObject(hdc, oldStatusFont);
            DeleteObject(statusFont);
            DeleteObject(statusBrush);
            DeleteObject(statusPen);
            // 最后绘制边框（霓虹色）- 确保在所有内容之上，完整围绕窗口
            HPEN borderPen = CreatePen(PS_SOLID, BORDER_WIDTH, RGB(0, 200, 255));
            HPEN oldPen = SelectObject(hdc, borderPen);
            SelectObject(hdc, GetStockObject(NULL_BRUSH));
            // 绘制外层边框（窗口最边缘，从0,0开始）
            // 上边（从左上角到右上角）
            MoveToEx(hdc, 0, 0, 0);
            LineTo(hdc, rc.right, 0);
            // 右边（从右上角到右下角）
            MoveToEx(hdc, rc.right - 1, 0, 0);
            LineTo(hdc, rc.right - 1, rc.bottom);
            // 下边（从右下角到左下角）
            MoveToEx(hdc, rc.right - 1, rc.bottom - 1, 0);
            LineTo(hdc, 0, rc.bottom - 1);
            // 左边（从左下角到左上角）
            MoveToEx(hdc, 0, rc.bottom - 1, 0);
            LineTo(hdc, 0, 0);
            SelectObject(hdc, oldPen);
            DeleteObject(borderPen);
            EndPaint(hwnd, &ps);
            return 0;
        }
        
        case WM_NCHITTEST: {
            POINT pt = {LOWORD(lParam), HIWORD(lParam)};
            ScreenToClient(hwnd, &pt);
            RECT rc;
            GetClientRect(hwnd, &rc);
            // 检查是否在按钮区域
            if (PtInControlRect(&g_btnCancel, pt.x, pt.y) || PtInControlRect(&g_btnStart, pt.x, pt.y) || 
                PtInControlRect(&g_radioCountdown, pt.x, pt.y) || PtInControlRect(&g_radioSchedule, pt.x, pt.y) ||
                PtInControlRect(&g_editTime, pt.x, pt.y)) {
                return HTCLIENT;
            }
            // 标题栏区域可拖动
            if (pt.y < TITLE_BAR_HEIGHT && pt.x < rc.right - 60) {
                return HTCAPTION;
            }
            // 按钮区域
            if (PtInControlRect(&g_btnMinimize, pt.x, pt.y) || PtInControlRect(&g_btnClose, pt.x, pt.y)) {
                return HTCLIENT;
            }
            return DefWindowProc(hwnd, uMsg, wParam, lParam);
        }
        
        case WM_MOUSEMOVE: {
            int x = LOWORD(lParam), y = HIWORD(lParam);
            BOOL redraw = FALSE;
            ControlRect* controls[] = {&g_radioCountdown, &g_radioSchedule, &g_btnStart, &g_btnCancel, &g_btnMinimize, &g_btnClose};
            int i;
            for (i = 0; i < 6; i++) {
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
                int i = 0;
                while (i < 8) {
                    g_editText[i] = L"00:00:60"[i];
                    i++;
                }
                g_editText[i] = 0;
                g_caretPos = i;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_radioSchedule, x, y) && !g_isRunning) {
                g_isCountdownMode = FALSE;
                SYSTEMTIME st;
                GetLocalTime(&st);
                int h = (st.wHour + 1) % 24, m = st.wMinute;
                g_editText[0] = L'0' + (h / 10);
                g_editText[1] = L'0' + (h % 10);
                g_editText[2] = L':';
                g_editText[3] = L'0' + (m / 10);
                g_editText[4] = L'0' + (m % 10);
                g_editText[5] = L':';
                g_editText[6] = L'0';
                g_editText[7] = L'0';
                g_editText[8] = 0;
                g_caretPos = 8;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_editTime, x, y) && !g_isRunning) {
                g_hasFocus = TRUE;
                g_caretBlink = GetTickCount();
                RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                InvalidateRect(hwnd, &rc, FALSE);
                SetFocus(hwnd);
            } else if (PtInControlRect(&g_btnStart, x, y) && !g_isRunning) {
                g_btnStart.pressed = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_btnCancel, x, y)) {
                if (g_isRunning) {
                    g_btnCancel.pressed = TRUE;
                    InvalidateRect(hwnd, 0, FALSE);
                }
                return 0;
            } else if (PtInControlRect(&g_btnMinimize, x, y)) {
                g_btnMinimize.pressed = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_btnClose, x, y)) {
                g_btnClose.pressed = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (!PtInControlRect(&g_editTime, x, y)) {
                g_hasFocus = FALSE;
                RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                InvalidateRect(hwnd, &rc, FALSE);
            }
            return 0;
        }
        
        case WM_LBUTTONUP: {
            int x = LOWORD(lParam), y = HIWORD(lParam);
            if (g_btnStart.pressed && PtInControlRect(&g_btnStart, x, y)) {
                g_btnStart.pressed = FALSE;
                int h = 0, m = 0, s = 0, ts = 0;
                if (!ParseTimeString(g_editText, &h, &m, &s)) {
                    ShowStatus(L"格式错误");
                    InvalidateRect(hwnd, 0, FALSE);
                    return 0;
                }
                if (g_isCountdownMode) {
                    if (h < 0 || h > 99 || m < 0 || m > 99 || s < 0 || s > 99) {
                        ShowStatus(L"范围错误");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    m += s / 60; s = s % 60;
                    h += m / 60; m = m % 60;
                    if (h > 99) {
                        ShowStatus(L"范围错误");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    ts = h * 3600 + m * 60 + s;
                    if (ts <= 0) {
                        ShowStatus(L"须>0");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    g_hours = h; g_minutes = m; g_seconds = s;
                } else {
                    if (h < 0 || h >= 24 || m < 0 || m >= 60 || s < 0 || s >= 60) {
                        ShowStatus(L"格式错误");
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
                g_hasFocus = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (g_btnCancel.pressed) {
                g_btnCancel.pressed = FALSE;
                if (PtInControlRect(&g_btnCancel, x, y) && g_isRunning) {
                    CancelShutdownCmd();
                    KillTimer(hwnd, ID_TIMER_UPDATE);
                    g_isRunning = FALSE;
                    g_hours = g_minutes = g_seconds = 0;
                    g_hasFocus = FALSE;
                }
                InvalidateRect(hwnd, 0, FALSE);
                return 0;
            } else if (g_btnMinimize.pressed && PtInControlRect(&g_btnMinimize, x, y)) {
                g_btnMinimize.pressed = FALSE;
                ShowWindow(hwnd, SW_MINIMIZE);
            } else if (g_btnClose.pressed && PtInControlRect(&g_btnClose, x, y)) {
                g_btnClose.pressed = FALSE;
                if (g_isRunning) CancelShutdownCmd();
                DestroyWindow(hwnd);
            } else {
                g_btnStart.pressed = g_btnCancel.pressed = g_btnMinimize.pressed = g_btnClose.pressed = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
            }
            return 0;
        }
        
        case WM_KEYDOWN: {
            if (g_hasFocus && !g_isRunning) {
                if (wParam == VK_BACK && g_caretPos > 0) {
                    int i = g_caretPos - 1;
                    while (g_editText[i]) {
                        g_editText[i] = g_editText[i + 1];
                        i++;
                    }
                    g_caretPos--;
                    g_caretBlink = GetTickCount();
                    RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc, FALSE);
                } else if (wParam == VK_LEFT && g_caretPos > 0) {
                    g_caretPos--;
                    g_caretBlink = GetTickCount();
                    RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc, FALSE);
                } else if (wParam == VK_RIGHT && g_caretPos < 31 && g_editText[g_caretPos]) {
                    g_caretPos++;
                    g_caretBlink = GetTickCount();
                    RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc, FALSE);
                }
            }
            return 0;
        }
        
        case WM_CHAR: {
            if (g_hasFocus && !g_isRunning && wParam >= 32) {
                WCHAR ch = (WCHAR)wParam;
                if ((ch >= L'0' && ch <= L'9') || ch == L':') {
                    int len = 0;
                    while (g_editText[len]) len++;
                    if (len < 31) {
                        int i = len;
                        while (i > g_caretPos) {
                            g_editText[i] = g_editText[i - 1];
                            i--;
                        }
                        g_editText[g_caretPos] = ch;
                        g_caretPos++;
                        g_caretBlink = GetTickCount();
                        RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                        InvalidateRect(hwnd, &rc, FALSE);
                    }
                }
            }
            return 0;
        }
        
        case WM_TIMER: {
            if (wParam == ID_TIMER_UPDATE) {
                if (g_isRunning) {
                    if (!g_isCountdownMode) {
                        int h = 0, m = 0, s = 0;
                        if (ParseTimeString(g_editText, &h, &m, &s)) {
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
                            ShowStatus(L"关机中");
                            InvalidateRect(hwnd, 0, FALSE);
                            return 0;
                        }
                    }
                    // 更新标题栏中的倒计时显示
                    RECT rc;
                    GetClientRect(hwnd, &rc);
                    RECT titleRc = {rc.right - 120, 0, rc.right - 60, TITLE_BAR_HEIGHT};
                    InvalidateRect(hwnd, &titleRc, FALSE);
                }
                if (g_hasFocus) {
                    g_caretBlink = GetTickCount();
                    RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc, FALSE);
                }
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
    const WCHAR CLASS_NAME[] = L"STW";
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(1));
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, CLASS_NAME, L"定时关机",
        WS_POPUP | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 220, 190, 0, 0, hInstance, 0);
    if (hwnd == NULL) return 0;
    // 居中显示
    RECT rc;
    GetWindowRect(hwnd, &rc);
    int x = (GetSystemMetrics(SM_CXSCREEN) - (rc.right - rc.left)) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - (rc.bottom - rc.top)) / 2;
    SetWindowPos(hwnd, 0, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessage(&msg, 0, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
