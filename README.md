# 关机倒计时工具

一个轻量级的Windows关机倒计时程序，使用C语言和Win32 API编写。

## 功能特点

- 简单易用的图形界面（支持中文显示）
- 支持两种关机模式：
  - **倒计时关机**：输入时分秒（hh:mm:ss），倒计时结束后关机
  - **定时关机**：输入目标时刻（hh:mm:ss），到达指定时间后关机
- 实时显示剩余时间（时:分:秒格式）
- 可以随时取消关机
- 体积小巧，兼容Windows XP及之后所有系统

## 编译方法

### 使用MinGW GCC编译

```bash
gcc -Wall -O2 -s shutdown_timer.c -o shutdown_timer.exe -mwindows -static-libgcc -static-libstdc++
```

或者使用提供的Makefile：

```bash
make
```

### 使用Visual Studio编译

```bash
cl shutdown_timer.c /Fe:shutdown_timer.exe /link /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup
```

## 使用方法

1. 运行 `shutdown_timer.exe`
2. 选择关机模式：
   - **倒计时关机**：输入倒计时的时分秒（例如：01:30:00 表示1小时30分钟后关机）
   - **定时关机**：输入目标时刻（例如：22:00:00 表示晚上10点关机）
3. 在时间输入框中输入时间，格式为 `hh:mm:ss` 或 `hh:mm`（秒数默认为0）
4. 点击"开始"按钮
5. 程序会显示剩余时间，并执行系统关机命令
6. 如需取消，点击"取消关机"按钮

## 技术说明

- 使用Win32 API创建GUI界面（Unicode版本，支持中文显示）
- 调用系统 `shutdown.exe` 命令实现关机功能
- 使用Windows定时器实时更新倒计时显示
- 支持倒计时和定时两种模式
- 静态链接运行时库，减小程序体积

## 系统要求

- Windows XP 或更高版本
- 需要管理员权限（关机操作需要）

