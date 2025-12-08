@echo off
rem build_nocrt.bat - build a no-CRT executable with embedded icon
rem Usage: run this script from the project root (it uses C:\mingw64 by default)

setlocal enabledelayedexpansion
cd /d "%~dp0"

echo Compiling resources (shutdown_timer.rc -> shutdown_timer.res)...
"C:\mingw64\bin\windres" "%~dp0shutdown_timer.rc" -O coff -o "%~dp0shutdown_timer.res"
if errorlevel 1 (
    echo Resource compilation failed.
    exit /b 1
)

echo Building no-CRT executable (shutdown_timer_nocrt_icon.exe)...
"C:\mingw64\bin\gcc.exe" -Os -ffunction-sections -fdata-sections -s -nostdlib -municode -mwindows shutdown_timer.c shutdown_timer.res -o shutdown_timer_nocrt_icon.exe -Wl,--gc-sections -Wl,-e,wWinMainCRTStartup -lkernel32 -luser32 -lgdi32 -lshell32
if errorlevel 1 (
    echo Link/build failed.
    exit /b 1
)

echo Build succeeded: "%~dp0shutdown_timer_nocrt_icon.exe"
echo File size:
for %%F in ("%~dp0shutdown_timer_nocrt_icon.exe") do @echo %%~zF bytes

echo Done.
endlocal
exit /b 0

@echo off
rem build_nocrt.bat - ���������� CRT �Ĵ�ͼ���ִ���ļ�
rem ������Ŀ��Ŀ¼��ֱ�����У�˫������ PowerShell/CMD ��ִ�� build_nocrt.bat

setlocal enabledelayedexpansion
cd /d "%~dp0"


















exit /b 0endlocal
necho Done.for %%F in ("%~dp0shutdown_timer_nocrt_icon.exe") do @echo %%~zF bytes
necho Build succeeded: "%~dp0shutdown_timer_nocrt_icon.exe"
necho File size:)    exit /b 1    echo Link/build failed.if errorlevel 1 ("C:\mingw64\bin\gcc.exe" -Os -ffunction-sections -fdata-sections -s -nostdlib -municode -mwindows shutdown_timer.c shutdown_timer.res -o shutdown_timer_nocrt_icon.exe -Wl,--gc-sections -Wl,-e,wWinMainCRTStartup -lkernel32 -luser32 -lgdi32 -lshell32
necho Building no-CRT executable (shutdown_timer_nocrt_icon.exe)...)    exit /b 1    echo Resource compilation failed.if errorlevel 1 ("C:\mingw64\bin\windres" "%~dp0shutdown_timer.rc" -O coff -o "%~dp0shutdown_timer.res"necho Compiling resources (shutdown_timer.rc -> shutdown_timer.res)...