#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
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
ControlRect g_editTime = {20, 80, 117, 25, 0, 0};
ControlRect g_btnHourUp = {136, 80, 14, 12, 0, 0};
ControlRect g_btnHourDown = {136, 92, 14, 13, 0, 0};
ControlRect g_btnMinUp = {152, 80, 14, 12, 0, 0};
ControlRect g_btnMinDown = {152, 92, 14, 13, 0, 0};
ControlRect g_btnSecUp = {168, 80, 14, 12, 0, 0};
ControlRect g_btnSecDown = {168, 92, 14, 13, 0, 0};
ControlRect g_btnStart = {20, 140, 80, 30, 0, 0};
ControlRect g_btnCancel = {110, 140, 80, 30, 0, 0};
ControlRect g_radioShutdown = {20, 110, 80, 20, 0, 0};
ControlRect g_radioRestart = {110, 110, 80, 20, 0, 0};
ControlRect g_statusBar = {0, 0, 0, 25, 0, 0};
ControlRect g_btnMinimize = {0, 0, 30, TITLE_BAR_HEIGHT, 0, 0};
ControlRect g_btnClose = {0, 0, 30, TITLE_BAR_HEIGHT, 0, 0};

HWND hwndMain;
int g_hours, g_minutes, g_seconds;
BOOL g_isRunning, g_isCountdownMode = TRUE;
BOOL g_doRestart = FALSE; // FALSE = shutdown, TRUE = restart
WCHAR g_statusMsg[64] = L"esMoneky@吾爱";
DWORD g_statusTime;
WCHAR g_editText[8] = L"000500"; // 只存储6位数字，hhmmss
int g_caretPos = 6; // caret只在0~6之间移动
BOOL g_hasFocus;
DWORD g_caretBlink;
HFONT g_fontArial, g_fontArialBold, g_fontConsolas;

// 执行关机命令
static void ExecuteShutdown(int sec) {
    WCHAR args[32];
    const WCHAR* act = g_doRestart ? L"-r" : L"-s";
    if (sec == 0) {
        wsprintfW(args, L"%s", act);
    } else {
        wsprintfW(args, L"%s -t %d", act, sec);
    }
    ShellExecuteW(NULL, L"open", L"shutdown.exe", args, NULL, SW_HIDE);
}

// 取消关机
static void CancelShutdownCmd() {
    ShellExecuteW(NULL, L"open", L"shutdown.exe", L"-a", NULL, SW_HIDE);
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

// 新解析函数：只接受6位数字，hhmmss
static BOOL ParseTimeDigits(const WCHAR* s, int* h, int* m, int* sec) {
    if (!s) return FALSE;
    int len = 0;
    while (s[len] && len < 6) len++;
    if (len != 6) return FALSE;
    for (int i = 0; i < 6; i++) {
        if (s[i] < L'0' || s[i] > L'9') return FALSE;
    }
    *h = (s[0] - L'0') * 10 + (s[1] - L'0');
    *m = (s[2] - L'0') * 10 + (s[3] - L'0');
    *sec = (s[4] - L'0') * 10 + (s[5] - L'0');
    return TRUE;
}

// 解析时间字符串
// 已改为使用 ParseTimeDigits（只接受6位数字 hhmmss）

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
    SetTextColor(hdc, RGB(0, 210, 230));
    HFONT of = SelectObject(hdc, g_fontArialBold);
    DrawTextW(hdc, L"迷你关机1.0", -1, &(RECT){10, 0, w - 120, TITLE_BAR_HEIGHT}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
    g_btnMinimize.x = w - 60;
    g_btnClose.x = w - 30;
}

// 绘制状态栏
static void DrawStatusBar(HDC hdc) {
    HBRUSH b = CreateSolidBrush(RGB(10, 10, 20));
    FillRect(hdc, &(RECT){g_statusBar.x, g_statusBar.y, g_statusBar.x + g_statusBar.w, g_statusBar.y + g_statusBar.h}, b);
    HPEN p = CreatePen(PS_SOLID, 1, RGB(40, 50, 60));
    SelectObject(hdc, p);
    MoveToEx(hdc, g_statusBar.x, g_statusBar.y, 0);
    LineTo(hdc, g_statusBar.x + g_statusBar.w, g_statusBar.y);
    SetBkMode(hdc, TRANSPARENT);
    HFONT of = SelectObject(hdc, g_fontArial);
    SetTextColor(hdc, (g_statusTime > 0 && GetTickCount() - g_statusTime < 3000) ? RGB(255, 100, 100) : RGB(100, 120, 140));
    DrawTextW(hdc, g_statusMsg, -1, &(RECT){g_statusBar.x + 5, g_statusBar.y, g_statusBar.x + g_statusBar.w - 5, g_statusBar.y + g_statusBar.h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
    DeleteObject(b);
    DeleteObject(p);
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
        textColor = RGB(240, 250, 255);
    } else if (r->hover) {
        bgColor = RGB(0, 100, 150);
        borderColor = RGB(0, 200, 255);
        textColor = RGB(240, 250, 255);
    } else {
        bgColor = RGB(0, 80, 120);
        borderColor = RGB(0, 150, 200);
        textColor = RGB(180, 220, 240);
    }
    HBRUSH bgBrush = CreateSolidBrush(bgColor);
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, bgBrush);
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r->x, r->y, r->x + r->w, r->y + r->h);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textColor);
    HFONT of = SelectObject(hdc, g_fontArial);
    DrawTextW(hdc, text, -1, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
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
        HBRUSH fillBrush = CreateSolidBrush(RGB(0, 210, 230));
        SelectObject(hdc, fillBrush);
        Ellipse(hdc, cx - 4, cy - 4, cx + 4, cy + 4);
        DeleteObject(fillBrush);
    }
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, enabled ? (checked ? RGB(0, 210, 230) : RGB(140, 190, 220)) : RGB(80, 80, 100));
    HFONT of = SelectObject(hdc, g_fontArial);
    DrawTextW(hdc, text, -1, &(RECT){r->x + 25, r->y, r->x + r->w, r->y + r->h}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of);
    DeleteObject(bgBrush);
    DeleteObject(pen);
}

// 绘制文本框（Keygen风格）
// 7段映射： bit0=a top, bit1=b top-right, bit2=c bottom-right, bit3=d bottom, bit4=e bottom-left, bit5=f top-left, bit6=g middle
static const unsigned char SEG_MAP[10] = { 0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F };

// 绘制单个7段字符（简单矩形段实现）
static void DrawSevenSegChar(HDC hdc, int sx, int sy, int sw, int sh, WCHAR ch, COLORREF onColor, COLORREF offColor) {
    int seg = 0;
    if (ch >= L'0' && ch <= L'9') seg = SEG_MAP[ch - L'0'];
    HBRUSH brushOn = CreateSolidBrush(onColor);
    HBRUSH brushOff = CreateSolidBrush(offColor);
    int t = max(1, sw / 8);
    RECT r;
    // a - top
    r.left = sx + t; r.top = sy; r.right = sx + sw - t; r.bottom = sy + t;
    FillRect(hdc, &r, (seg & 0x01) ? brushOn : brushOff);
    // b - top-right
    r.left = sx + sw - t; r.top = sy + t; r.right = sx + sw; r.bottom = sy + sh/2 - t/2;
    FillRect(hdc, &r, (seg & 0x02) ? brushOn : brushOff);
    // c - bottom-right
    r.left = sx + sw - t; r.top = sy + sh/2 + t/2; r.right = sx + sw; r.bottom = sy + sh - t;
    FillRect(hdc, &r, (seg & 0x04) ? brushOn : brushOff);
    // d - bottom
    r.left = sx + t; r.top = sy + sh - t; r.right = sx + sw - t; r.bottom = sy + sh;
    FillRect(hdc, &r, (seg & 0x08) ? brushOn : brushOff);
    // e - bottom-left
    r.left = sx; r.top = sy + sh/2 + t/2; r.right = sx + t; r.bottom = sy + sh - t;
    FillRect(hdc, &r, (seg & 0x10) ? brushOn : brushOff);
    // f - top-left
    r.left = sx; r.top = sy + t; r.right = sx + t; r.bottom = sy + sh/2 - t/2;
    FillRect(hdc, &r, (seg & 0x20) ? brushOn : brushOff);
    // g - middle (ensure at least t height)
    {
        int half = t / 2;
        if (half < 1) half = 1;
        r.left = sx + t; r.top = sy + sh/2 - half; r.right = sx + sw - t; r.bottom = r.top + t;
        FillRect(hdc, &r, (seg & 0x40) ? brushOn : brushOff);
    }
    // 冒号处理：绘制两个小圆点，保证在小尺寸下仍可见
    if (ch == L':') {
        int cx = sx + sw/2;
        int dotR = max(1, t);
        int cy1 = sy + sh/3;
        int cy2 = sy + (sh*2)/3;
        Ellipse(hdc, cx - dotR, cy1 - dotR, cx + dotR, cy1 + dotR);
        Ellipse(hdc, cx - dotR, cy2 - dotR, cx + dotR, cy2 + dotR);
    }
    DeleteObject(brushOn);
    DeleteObject(brushOff);
}

// 绘制文本框（数码管样式）
static void DrawEditBox(HDC hdc, ControlRect* r) {
    COLORREF borderColor = g_hasFocus ? RGB(0, 255, 255) : RGB(100, 150, 200);
    HBRUSH bgBrush = CreateSolidBrush(RGB(10, 10, 20));
    FillRect(hdc, &(RECT){r->x, r->y, r->x + r->w, r->y + r->h}, bgBrush);
    HPEN pen = CreatePen(PS_SOLID, 1, borderColor);
    SelectObject(hdc, pen);
    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r->x, r->y, r->x + r->w, r->y + r->h);
    SetBkMode(hdc, TRANSPARENT);

    // 准备显示字符串：运行时显示倒计时，否则显示可编辑文本（自动插入冒号）
    WCHAR buf[9]; // "hh:mm:ss" + '\0'
    if (g_isRunning) {
        FormatTime(g_hours, g_minutes, g_seconds, buf);
    } else {
        // g_editText: "hhmmss"
        buf[0] = g_editText[0];
        buf[1] = g_editText[1];
        buf[2] = L':';
        buf[3] = g_editText[2];
        buf[4] = g_editText[3];
        buf[5] = L':';
        buf[6] = g_editText[4];
        buf[7] = g_editText[5];
        buf[8] = 0;
    }

    // 数码管绘制参数
    const int totalChars = 8; // "hh:mm:ss"
    int padding = 5;
    int availW = r->w - 2 * padding;
    int charW = availW / totalChars;
    int charH = r->h - 10;
    int sx = r->x + padding;
    COLORREF onColor = RGB(0, 210, 230);
    COLORREF offColor = RGB(20, 20, 60);

    // 绘制每个字符位
    for (int i = 0; i < totalChars; i++) {
        WCHAR ch = buf[i];
        DrawSevenSegChar(hdc, sx + i * charW, r->y + 5, charW - 2, charH, ch, onColor, offColor);
    }

    // 绘制光标（仅在编辑、非运行时显示）
    if (!g_isRunning && g_hasFocus && (GetTickCount() - g_caretBlink) % 1000 < 500) {
        // caret 只在数字位（0..5）之间
        int caret = g_caretPos;
        if (caret < 0) caret = 0; if (caret > 6) caret = 6;
        // 计算显示位置：前两个数字占位 0,1, colon at pos2, numbers 3,4, colon pos5, numbers 6,7
        int displayIndex = caret + (caret > 1 ? 1 : 0) + (caret > 3 ? 1 : 0);
        int caretX = sx + displayIndex * charW;
        HPEN cp = CreatePen(PS_SOLID, 1, RGB(0, 210, 230));
        HPEN op = SelectObject(hdc, cp);
        MoveToEx(hdc, caretX, r->y + 4, 0);
        LineTo(hdc, caretX, r->y + r->h - 4);
        SelectObject(hdc, op);
        DeleteObject(cp);
    }

    SelectObject(hdc, GetStockObject(NULL_BRUSH));
    SelectObject(hdc, GetStockObject(SYSTEM_FONT));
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
            {
                LOGFONTW lf;
                ZeroMemory(&lf, sizeof(lf));
                lf.lfHeight = 14;
                lf.lfWeight = FW_NORMAL;
                lf.lfCharSet = DEFAULT_CHARSET;
                lstrcpyW(lf.lfFaceName, L"Arial");
                g_fontArial = CreateFontIndirectW(&lf);
                lf.lfWeight = FW_BOLD;
                lstrcpyW(lf.lfFaceName, L"Arial");
                g_fontArialBold = CreateFontIndirectW(&lf);
                lf.lfWeight = FW_NORMAL;
                lstrcpyW(lf.lfFaceName, L"Consolas");
                g_fontConsolas = CreateFontIndirectW(&lf);
            }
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
            // 绘制关机/重启选项
            DrawRadio(hdc, &g_radioShutdown, L"关机", !g_doRestart, TRUE);
            DrawRadio(hdc, &g_radioRestart, L"重启", g_doRestart, TRUE);
            if (!g_isRunning) {
                DrawButton(hdc, &g_btnHourUp, L"+", TRUE);
                DrawButton(hdc, &g_btnHourDown, L"-", TRUE);
                DrawButton(hdc, &g_btnMinUp, L"+", TRUE);
                DrawButton(hdc, &g_btnMinDown, L"-", TRUE);
                DrawButton(hdc, &g_btnSecUp, L"+", TRUE);
                DrawButton(hdc, &g_btnSecDown, L"-", TRUE);
            }
            DrawButton(hdc, &g_btnStart, L"开始", !g_isRunning);
            DrawButton(hdc, &g_btnCancel, L"取消", g_isRunning);
            // 绘制状态栏
            DrawStatusBar(hdc);
            // 最后绘制边框（暗红色）
            HPEN p = CreatePen(PS_SOLID, BORDER_WIDTH, RGB(86, 156, 214));
            HPEN op = SelectObject(hdc, p);
            SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, 0, 0, rc.right, rc.bottom);
            SelectObject(hdc, op);
            DeleteObject(p);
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
            ControlRect* controls[] = {&g_radioCountdown, &g_radioSchedule, &g_radioShutdown, &g_radioRestart, &g_btnStart, &g_btnCancel, &g_btnMinimize, &g_btnClose,
                &g_btnHourUp, &g_btnHourDown, &g_btnMinUp, &g_btnMinDown, &g_btnSecUp, &g_btnSecDown};
            int i;
            for (i = 0; i < 14; i++) {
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
                // 默认 00:05:00 -> 存为 "000500"
                g_editText[0] = L'0'; g_editText[1] = L'0';
                g_editText[2] = L'0'; g_editText[3] = L'5';
                g_editText[4] = L'0'; g_editText[5] = L'0';
                g_caretPos = 6;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_radioSchedule, x, y) && !g_isRunning) {
                g_isCountdownMode = FALSE;
                SYSTEMTIME st;
                GetLocalTime(&st);
                int h = (st.wHour + 1) % 24, m = st.wMinute;
                g_editText[0] = L'0' + (h / 10);
                g_editText[1] = L'0' + (h % 10);
                g_editText[2] = L'0' + (m / 10);
                g_editText[3] = L'0' + (m % 10);
                g_editText[4] = L'0';
                g_editText[5] = L'0';
                g_caretPos = 6;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_editTime, x, y) && !g_isRunning) {
                g_hasFocus = TRUE;
                g_caretBlink = GetTickCount();
                // 计算鼠标点击位置对应的数字位（0~6），跳过冒号显示位
                int padding = 5;
                int availW = g_editTime.w - 2 * padding;
                int charW = availW / 8; // 显示8位（含冒号）
                int clickX = x - g_editTime.x - padding;
                int dispPos = clickX / charW; if (dispPos < 0) dispPos = 0; if (dispPos > 7) dispPos = 7;
                // 把显示位映射为数字位
                int pos = dispPos;
                if (pos > 1) pos--; if (pos > 3) pos--;
                if (pos < 0) pos = 0; if (pos > 6) pos = 6;
                g_caretPos = pos;
                RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                InvalidateRect(hwnd, &rc, FALSE);
                SetFocus(hwnd);
            } else if (PtInControlRect(&g_radioShutdown, x, y) && !g_isRunning) {
                g_doRestart = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (PtInControlRect(&g_radioRestart, x, y) && !g_isRunning) {
                g_doRestart = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (!g_isRunning && (PtInControlRect(&g_btnHourUp, x, y) || PtInControlRect(&g_btnHourDown, x, y) ||
                PtInControlRect(&g_btnMinUp, x, y) || PtInControlRect(&g_btnMinDown, x, y) ||
                PtInControlRect(&g_btnSecUp, x, y) || PtInControlRect(&g_btnSecDown, x, y))) {
                if (PtInControlRect(&g_btnHourUp, x, y)) g_btnHourUp.pressed = TRUE;
                else if (PtInControlRect(&g_btnHourDown, x, y)) g_btnHourDown.pressed = TRUE;
                else if (PtInControlRect(&g_btnMinUp, x, y)) g_btnMinUp.pressed = TRUE;
                else if (PtInControlRect(&g_btnMinDown, x, y)) g_btnMinDown.pressed = TRUE;
                else if (PtInControlRect(&g_btnSecUp, x, y)) g_btnSecUp.pressed = TRUE;
                else if (PtInControlRect(&g_btnSecDown, x, y)) g_btnSecDown.pressed = TRUE;
                InvalidateRect(hwnd, 0, FALSE);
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
                if (!ParseTimeDigits(g_editText, &h, &m, &s)) {
                    ShowStatus(L"格式错误");
                    InvalidateRect(hwnd, 0, FALSE);
                    return 0;
                }
                if (g_isCountdownMode) {
                    // 倒计时模式：输入在编辑阶段已限制为小时<=99、分/秒<=59。
                    // 这里直接计算总秒并检查是否大于0。
                    ts = h * 3600 + m * 60 + s;
                    if (ts <= 0) {
                        ShowStatus(L"须>0");
                        InvalidateRect(hwnd, 0, FALSE);
                        return 0;
                    }
                    g_hours = h; g_minutes = m; g_seconds = s;
                } else {
                    // 定时模式：严格限制为 0..23 / 0..59 / 0..59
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
                SetTimer(hwnd, ID_TIMER_UPDATE, 1000, 0);
                ExecuteShutdown(ts);
                g_hasFocus = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
            } else if (g_btnHourUp.pressed || g_btnHourDown.pressed || g_btnMinUp.pressed || 
                g_btnMinDown.pressed || g_btnSecUp.pressed || g_btnSecDown.pressed) {
                int h = 0, m = 0, s = 0;
                if (ParseTimeDigits(g_editText, &h, &m, &s)) {
                    if (g_btnHourUp.pressed && PtInControlRect(&g_btnHourUp, x, y)) {
                        if (g_isCountdownMode) h = (h + 1) % 100; else h = (h + 1) % 24;
                    } else if (g_btnHourDown.pressed && PtInControlRect(&g_btnHourDown, x, y)) {
                        if (g_isCountdownMode) h = (h - 1 + 100) % 100; else h = (h - 1 + 24) % 24;
                    } else if (g_btnMinUp.pressed && PtInControlRect(&g_btnMinUp, x, y)) {
                        m = (m + 1) % 60;
                    } else if (g_btnMinDown.pressed && PtInControlRect(&g_btnMinDown, x, y)) {
                        m = (m - 1 + 60) % 60;
                    } else if (g_btnSecUp.pressed && PtInControlRect(&g_btnSecUp, x, y)) {
                        s = (s + 1) % 60;
                    } else if (g_btnSecDown.pressed && PtInControlRect(&g_btnSecDown, x, y)) {
                        s = (s - 1 + 60) % 60;
                    }
                    g_editText[0] = L'0' + (h / 10);
                    g_editText[1] = L'0' + (h % 10);
                    g_editText[2] = L'0' + (m / 10);
                    g_editText[3] = L'0' + (m % 10);
                    g_editText[4] = L'0' + (s / 10);
                    g_editText[5] = L'0' + (s % 10);
                    g_caretPos = 6;
                }
                g_btnHourUp.pressed = g_btnHourDown.pressed = g_btnMinUp.pressed = 
                    g_btnMinDown.pressed = g_btnSecUp.pressed = g_btnSecDown.pressed = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
                return 0;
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
                g_btnHourUp.pressed = g_btnHourDown.pressed = g_btnMinUp.pressed = 
                    g_btnMinDown.pressed = g_btnSecUp.pressed = g_btnSecDown.pressed = FALSE;
                g_btnStart.pressed = g_btnCancel.pressed = g_btnMinimize.pressed = g_btnClose.pressed = FALSE;
                InvalidateRect(hwnd, 0, FALSE);
            }
            return 0;
        }
        
        case WM_KEYDOWN: {
            if (g_hasFocus && !g_isRunning) {
                if (wParam == VK_BACK) {
                    if (g_caretPos > 0) {
                        g_caretPos--;
                        g_editText[g_caretPos] = L'0';
                        g_caretBlink = GetTickCount();
                        RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                        InvalidateRect(hwnd, &rc, FALSE);
                    }
                } else if (wParam == VK_LEFT) {
                    if (g_caretPos > 0) g_caretPos--;
                    g_caretBlink = GetTickCount();
                    RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc, FALSE);
                } else if (wParam == VK_RIGHT) {
                    if (g_caretPos < 6) g_caretPos++;
                    g_caretBlink = GetTickCount();
                    RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc, FALSE);
                }
            }
            return 0;
        }
        
        case WM_CHAR: {
            if (g_hasFocus && !g_isRunning) {
                if (wParam >= L'0' && wParam <= L'9') {
                    if (g_caretPos < 6) {
                        WCHAR tmp[7]; int i; for (i = 0; i < 6; i++) tmp[i] = g_editText[i]; tmp[6]=0;
                        tmp[g_caretPos] = (WCHAR)wParam;
                        int th=0, tm=0, ts=0;
                        if (g_isCountdownMode) {
                            // 倒计时模式：小时允许到 99，分/秒限制为 0..59 （即时校验以避免非法输入）
                            if (ParseTimeDigits(tmp, &th, &tm, &ts) && th >= 0 && th <= 99 && tm >= 0 && tm <= 59 && ts >= 0 && ts <= 59) {
                                g_editText[g_caretPos] = (WCHAR)wParam;
                                g_caretPos++;
                                g_caretBlink = GetTickCount();
                                RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                                InvalidateRect(hwnd, &rc, FALSE);
                            } else {
                                MessageBeep(MB_ICONEXCLAMATION);
                            }
                        } else {
                            // 定时模式：临时校验，保证插入后为合法的 hh:mm:ss
                            if (ParseTimeDigits(tmp, &th, &tm, &ts) && th <= 23 && tm <= 59 && ts <= 59) {
                                g_editText[g_caretPos] = (WCHAR)wParam;
                                g_caretPos++;
                                g_caretBlink = GetTickCount();
                                RECT rc = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                                InvalidateRect(hwnd, &rc, FALSE);
                            } else {
                                MessageBeep(MB_ICONEXCLAMATION);
                            }
                        }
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
                        if (ParseTimeDigits(g_editText, &h, &m, &s)) {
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
                            ShowStatus(g_doRestart ? L"重启中" : L"关机中");
                            InvalidateRect(hwnd, 0, FALSE);
                            return 0;
                        }
                    }
                    // 更新编辑框中的倒计时显示（标题栏不再显示倒计时）
                    RECT rc_edit = {g_editTime.x, g_editTime.y, g_editTime.x + g_editTime.w, g_editTime.y + g_editTime.h};
                    InvalidateRect(hwnd, &rc_edit, FALSE);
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
            DeleteObject(g_fontArial);
            DeleteObject(g_fontArialBold);
            DeleteObject(g_fontConsolas);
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
        CW_USEDEFAULT, CW_USEDEFAULT, 220, 200, 0, 0, hInstance, 0);
    if (hwnd == NULL) return 0;
    // 启动时将窗口的位置设置为使“开始”按钮中心位于鼠标位置
    RECT rc;
    GetWindowRect(hwnd, &rc);
    int winW = rc.right - rc.left;
    int winH = rc.bottom - rc.top;
    POINT cursor;
    GetCursorPos(&cursor);
    // 计算开始按钮中心在客户区的坐标
    int startCenterX = g_btnStart.x + g_btnStart.w / 2;
    int startCenterY = g_btnStart.y + g_btnStart.h / 2;
    int x = cursor.x - startCenterX;
    int y = cursor.y - startCenterY;
    // 限制窗口不要超出屏幕边界
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + winW > screenW) x = screenW - winW;
    if (y + winH > screenH) y = screenH - winH;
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

// 自定义 CRT 入口：仅使用 Win32 API，避免依赖 C 运行时
// 链接时请使用： -nostdlib -Wl,-e,wWinMainCRTStartup  （并链接需要的库）
void __attribute__((noreturn)) wWinMainCRTStartup(void) {
    int argc = 0;
    LPWSTR *argv = NULL;
    LPWSTR cmd = GetCommandLineW();
    argv = CommandLineToArgvW(cmd, &argc);
    HINSTANCE hInstance = GetModuleHandleW(NULL);
    int ret = wWinMain(hInstance, NULL, cmd, SW_SHOWDEFAULT);
    if (argv) LocalFree(argv);
    ExitProcess((UINT)ret);
}
