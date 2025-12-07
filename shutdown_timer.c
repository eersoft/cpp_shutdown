#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define ID_EDIT_TIME 1001
#define ID_BUTTON_START 1002
#define ID_BUTTON_CANCEL 1003
#define ID_STATIC_TIME 1004
#define ID_TIMER_UPDATE 1005
#define ID_RADIO_COUNTDOWN 1006
#define ID_RADIO_SCHEDULE 1007

HWND hEditTime;
HWND hButtonStart;
HWND hButtonCancel;
HWND hStaticTime;
HWND hRadioCountdown;
HWND hRadioSchedule;
int g_hours = 0;
int g_minutes = 0;
int g_seconds = 0;
BOOL g_isRunning = FALSE;
BOOL g_isCountdownMode = TRUE; // TRUE=倒计时, FALSE=定时

// 执行关机命令（手动格式化命令字符串）
static void ExecuteShutdown(int sec) {
    WCHAR cmd[32] = L"shutdown.exe -s -t ";
    WCHAR* p = cmd + 18;
    int n = sec, len = 0, i;
    // 计算数字长度
    do { len++; n /= 10; } while (n);
    n = sec;
    // 写入数字（从后往前）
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

// 格式化时间显示（手动格式化，避免wsprintfW）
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

// 解析hh:mm:ss格式的时间字符串（手动解析，避免swscanf）
static BOOL ParseTimeString(const WCHAR* s, int* h, int* m, int* sec) {
    int a = 0, b = 0, c = 0, n = 0;
    const WCHAR* p = s;
    // 解析第一个数字
    while (*p >= L'0' && *p <= L'9') {
        a = a * 10 + (*p++ - L'0');
        if (++n > 2) return FALSE;
    }
    if (*p++ != L':') return FALSE;
    // 解析第二个数字
    n = 0;
    while (*p >= L'0' && *p <= L'9') {
        b = b * 10 + (*p++ - L'0');
        if (++n > 2) return FALSE;
    }
    if (*p == L':') {
        // hh:mm:ss格式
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
    // 只验证格式，不验证范围（范围验证在调用处根据模式进行）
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

// 窗口过程
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE: {
            hRadioCountdown = CreateWindowW(L"BUTTON", L"倒计时",
                                           WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON | WS_GROUP,
                                           20, 15, 80, 25, hwnd, (HMENU)ID_RADIO_COUNTDOWN, 0, 0);
            hRadioSchedule = CreateWindowW(L"BUTTON", L"定时",
                                          WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON,
                                          110, 15, 80, 25, hwnd, (HMENU)ID_RADIO_SCHEDULE, 0, 0);
            SendMessage(hRadioCountdown, BM_SETCHECK, BST_CHECKED, 0);
            
            hEditTime = CreateWindowW(L"EDIT", L"00:00:60",
                                     WS_VISIBLE | WS_CHILD | WS_BORDER,
                                     20, 50, 170, 25, hwnd, (HMENU)ID_EDIT_TIME, 0, 0);
            
            hButtonStart = CreateWindowW(L"BUTTON", L"开始",
                                       WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                                       20, 85, 80, 30, hwnd, (HMENU)ID_BUTTON_START, 0, 0);
            hButtonCancel = CreateWindowW(L"BUTTON", L"取消",
                                        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                                        110, 85, 80, 30, hwnd, (HMENU)ID_BUTTON_CANCEL, 0, 0);
            hStaticTime = CreateWindowW(L"STATIC", L"00:00:00",
                                       WS_VISIBLE | WS_CHILD | SS_CENTER,
                                       20, 125, 170, 25, hwnd, (HMENU)ID_STATIC_TIME, 0, 0);
            
            HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            SendMessage(hEditTime, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hButtonStart, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hButtonCancel, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hStaticTime, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hRadioCountdown, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hRadioSchedule, WM_SETFONT, (WPARAM)hFont, TRUE);
            
            EnableWindow(hButtonCancel, FALSE);
            return 0;
        }
        
        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            if (wmId == ID_RADIO_COUNTDOWN || wmId == ID_RADIO_SCHEDULE) {
                if (SendMessage(hRadioCountdown, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                    g_isCountdownMode = TRUE;
                    SetWindowText(hEditTime, L"00:00:60");
                } else {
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
                }
            }
            else if (wmId == ID_BUTTON_START) {
                if (!g_isRunning) {
                    WCHAR buf[32];
                    GetWindowText(hEditTime, buf, 32);
                    int h = 0, m = 0, s = 0, ts = 0;
                    if (!ParseTimeString(buf, &h, &m, &s)) {
                        MessageBoxW(hwnd, L"格式错误", L"错误", MB_OK | MB_ICONERROR);
                        return 0;
                    }
                    if (g_isCountdownMode) {
                        // 倒计时模式：自动规范化时间（秒>=60转为分钟，分钟>=60转为小时）
                        if (h < 0 || h > 99 || m < 0 || m > 99 || s < 0 || s > 99) {
                            MessageBoxW(hwnd, L"时间范围错误", L"错误", MB_OK | MB_ICONERROR);
                            return 0;
                        }
                        // 规范化：秒数>=60转为分钟
                        m += s / 60;
                        s = s % 60;
                        // 规范化：分钟>=60转为小时
                        h += m / 60;
                        m = m % 60;
                        // 检查最终值
                        if (h > 99) {
                            MessageBoxW(hwnd, L"时间范围错误", L"错误", MB_OK | MB_ICONERROR);
                            return 0;
                        }
                        ts = h * 3600 + m * 60 + s;
                        if (ts <= 0) {
                            MessageBoxW(hwnd, L"时间必须大于0", L"错误", MB_OK | MB_ICONERROR);
                            return 0;
                        }
                        g_hours = h; g_minutes = m; g_seconds = s;
                    } else {
                        // 定时模式：严格验证（小时0-23，分钟0-59，秒0-59）
                        if (h < 0 || h >= 24 || m < 0 || m >= 60 || s < 0 || s >= 60) {
                            MessageBoxW(hwnd, L"时间格式错误", L"错误", MB_OK | MB_ICONERROR);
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
                    EnableWindow(hButtonStart, FALSE);
                    EnableWindow(hEditTime, FALSE);
                    EnableWindow(hRadioCountdown, FALSE);
                    EnableWindow(hRadioSchedule, FALSE);
                    EnableWindow(hButtonCancel, TRUE);
                    WCHAR tstr[16];
                    FormatTime(g_hours, g_minutes, g_seconds, tstr);
                    SetWindowText(hStaticTime, tstr);
                }
            }
            else if (wmId == ID_BUTTON_CANCEL) {
                if (g_isRunning) {
                    CancelShutdownCmd();
                    KillTimer(hwnd, ID_TIMER_UPDATE);
                    g_isRunning = FALSE;
                    EnableWindow(hButtonStart, TRUE);
                    EnableWindow(hEditTime, TRUE);
                    EnableWindow(hRadioCountdown, TRUE);
                    EnableWindow(hRadioSchedule, TRUE);
                    EnableWindow(hButtonCancel, FALSE);
                    SetWindowText(hStaticTime, L"00:00:00");
                }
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
                        EnableWindow(hButtonStart, TRUE);
                        EnableWindow(hEditTime, TRUE);
                        EnableWindow(hRadioCountdown, TRUE);
                        EnableWindow(hRadioSchedule, TRUE);
                        EnableWindow(hButtonCancel, FALSE);
                        SetWindowText(hStaticTime, L"关机中...");
                        return 0;
                    }
                }
                WCHAR tstr[16];
                FormatTime(g_hours, g_minutes, g_seconds, tstr);
                SetWindowText(hStaticTime, tstr);
            }
            return 0;
        }
        
        case WM_CLOSE:
            if (g_isRunning) {
                if (MessageBoxW(hwnd, L"确定退出？", L"确认", MB_YESNO | MB_ICONQUESTION) == IDNO) {
                    return 0;
                }
                CancelShutdownCmd();
            }
            DestroyWindow(hwnd);
            return 0;
        
        case WM_DESTROY:
            if (g_isRunning) {
                KillTimer(hwnd, ID_TIMER_UPDATE);
            }
            PostQuitMessage(0);
            return 0;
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
        CW_USEDEFAULT, CW_USEDEFAULT, 220, 180, 0, 0, hInstance, 0);
    
    if (hwnd == NULL) {
        return 0;
    }
    
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    
    MSG msg;
    while (GetMessage(&msg, 0, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return 0;
}
