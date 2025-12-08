@echo off
rem build_nocrt.bat - 构建不依赖 CRT 的带图标可执行文件
rem 放在项目根目录并直接运行：双击或在 PowerShell/CMD 中执行 build_nocrt.bat

setlocal enabledelayedexpansion
cd /d "%~dp0"


















exit /b 0endlocal
necho Done.for %%F in ("%~dp0shutdown_timer_nocrt_icon.exe") do @echo %%~zF bytes
necho Build succeeded: "%~dp0shutdown_timer_nocrt_icon.exe"
necho File size:)    exit /b 1    echo Link/build failed.if errorlevel 1 ("C:\mingw64\bin\gcc.exe" -Os -ffunction-sections -fdata-sections -s -nostdlib -municode -mwindows shutdown_timer.c shutdown_timer.res -o shutdown_timer_nocrt_icon.exe -Wl,--gc-sections -Wl,-e,wWinMainCRTStartup -lkernel32 -luser32 -lgdi32 -lshell32
necho Building no-CRT executable (shutdown_timer_nocrt_icon.exe)...)    exit /b 1    echo Resource compilation failed.if errorlevel 1 ("C:\mingw64\bin\windres" "%~dp0shutdown_timer.rc" -O coff -o "%~dp0shutdown_timer.res"necho Compiling resources (shutdown_timer.rc -> shutdown_timer.res)...